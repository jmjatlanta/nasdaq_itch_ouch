#include "itch.h"
#include "itch_file_reader.h"
#include <gtest/gtest.h>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

namespace {

// the text-reading algorithm read_text used before it read short fields as one integer
std::string_view reference_read_text(const char* p, size_t len)
{
    size_t n = 0;
    while (n < len && p[n] != 0)
        ++n;
    while (n > 0 && p[n - 1] == ' ')
        --n;
    return std::string_view(p, n);
}

// a temporary file, removed when the test ends
struct temp_file {
    std::string path;
    explicit temp_file(const std::vector<uint8_t>& bytes)
    {
        path = (std::filesystem::temp_directory_path()
                / ("nasdaq_file_reader_" + std::to_string(reinterpret_cast<uintptr_t>(this)))).string();
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    ~temp_file() { std::remove(path.c_str()); }
};

// a file of `count` order_delete messages, each preceded by its length, with order numbers 1 to count
std::vector<uint8_t> framed_deletes(size_t count)
{
    std::vector<uint8_t> bytes;
    for (size_t i = 1; i <= count; ++i)
    {
        itch::order_delete msg;
        msg.set_int(msg.ORDER_REFERENCE_NUMBER, static_cast<int64_t>(i));
        uint8_t length[2];
        nasdaq::write_big_endian(length, 2, itch::ORDER_DELETE_LEN);
        bytes.insert(bytes.end(), length, length + 2);
        bytes.insert(bytes.end(), msg.get_record(), msg.get_record() + itch::ORDER_DELETE_LEN);
    }
    return bytes;
}

} // namespace

TEST(byteOrder, shortTextMatchesTheLoop)
{
    // every string of up to 8 bytes made of these, which cover text, padding and NUL
    const char alphabet[] = {'A', ' ', '\0', 'z'};
    char field[8];
    for (size_t len = 0; len <= 8; ++len)
    {
        size_t combinations = size_t{1} << (2 * len);
        for (size_t c = 0; c < combinations; ++c)
        {
            for (size_t i = 0; i < len; ++i)
                field[i] = alphabet[(c >> (2 * i)) & 3];
            ASSERT_EQ(nasdaq::read_text(field, len), reference_read_text(field, len))
                    << "length " << len << ", combination " << c;
        }
    }
}

TEST(byteOrder, longTextMatchesTheLoop)
{
    const char* fields[] = {"CLIENT-ORDER-1", "CLIENT        ", "CLIENT\0\0\0\0\0\0\0\0", "              ", "A B C D E F G "};
    for (const char* f : fields)
        EXPECT_EQ(nasdaq::read_text(f, 14), reference_read_text(f, 14)) << f;
}

TEST(fileReader, readsEveryMessage)
{
    temp_file file(framed_deletes(10000));
    // a small buffer, so that many messages are split between two reads of the file
    itch::file_reader reader(file.path.c_str(), itch::file_reader::MIN_BUFFER_SIZE);
    ASSERT_TRUE(reader.is_open());
    size_t count = 0;
    size_t length = 0;
    while (const uint8_t* bytes = reader.next(&length))
    {
        ++count;
        EXPECT_EQ(length, size_t{itch::ORDER_DELETE_LEN});
        itch::order_delete msg(bytes);
        EXPECT_EQ(msg.get_int(msg.ORDER_REFERENCE_NUMBER), static_cast<int64_t>(count));
    }
    EXPECT_EQ(count, 10000u);
    EXPECT_TRUE(reader.finished_cleanly());
}

TEST(fileReader, truncatedFile)
{
    std::vector<uint8_t> bytes = framed_deletes(3);
    bytes.resize(bytes.size() - 5); // the last message is cut short
    temp_file file(bytes);
    itch::file_reader reader(file.path.c_str());
    EXPECT_NE(reader.next(), nullptr);
    EXPECT_NE(reader.next(), nullptr);
    EXPECT_EQ(reader.next(), nullptr);
    EXPECT_FALSE(reader.finished_cleanly());
}

TEST(fileReader, emptyAndMissingFiles)
{
    temp_file empty(std::vector<uint8_t>{});
    itch::file_reader reader(empty.path.c_str());
    EXPECT_TRUE(reader.is_open());
    EXPECT_EQ(reader.next(), nullptr);
    EXPECT_TRUE(reader.finished_cleanly());

    itch::file_reader missing("/this/file/does/not/exist.NASDAQ_ITCH50");
    EXPECT_FALSE(missing.is_open());
    EXPECT_EQ(missing.next(), nullptr);
    EXPECT_FALSE(missing.finished_cleanly());
}
