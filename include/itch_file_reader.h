#pragma once
/*****
 * Reads the messages of a NASDAQ ITCH 5.0 file, such as the daily 12302019.NASDAQ_ITCH50 files.
 * Each message in the file is preceded by its length, as a 2 byte big-endian integer.
 *
 * The file is read in large blocks into one buffer, allocated when the reader is made, and each
 * message is handed out in place, inside that buffer: there is one system call per block instead of
 * two library calls per message, and no copy. A message stays valid until the next call to next().
 *
 *     itch::file_reader reader("12302019.NASDAQ_ITCH50");
 *     size_t length;
 *     while (const uint8_t* bytes = reader.next(&length))
 *         if (bytes[0] == 'A') { itch::add_order msg(bytes); ... }
 */
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <memory>
#include "byte_order.h"

namespace itch {

class file_reader {
public:
    // big enough for the longest possible message (65535 bytes) and its length
    static constexpr size_t MIN_BUFFER_SIZE = 2 + UINT16_MAX;
    static constexpr size_t DEFAULT_BUFFER_SIZE = size_t{1} << 20;

    explicit file_reader(const char* path, size_t buffer_size = DEFAULT_BUFFER_SIZE)
            : capacity(buffer_size < MIN_BUFFER_SIZE ? MIN_BUFFER_SIZE : buffer_size),
              buffer(new uint8_t[capacity]),
              file(std::fopen(path, "rb"))
    {
        if (file != nullptr)
            std::setvbuf(file, nullptr, _IONBF, 0); // this class does its own buffering
    }
    ~file_reader()
    {
        if (file != nullptr)
            std::fclose(file);
    }
    file_reader(const file_reader&) = delete;
    file_reader& operator=(const file_reader&) = delete;

    bool is_open() const { return file != nullptr; }

    /***
     * The next message: a pointer to its first byte (the message type), valid until the next call.
     * @param length if not null, set to the message's length
     * @returns nullptr at the end of the file, or if the file cannot be read
     */
    const uint8_t* next(size_t* length = nullptr)
    {
        if (end - pos < 2 && !refill(2))
            return nullptr;
        size_t message_length = static_cast<size_t>(nasdaq::read_big_endian(&buffer[pos], 2));
        if (end - pos < 2 + message_length && !refill(2 + message_length))
            return nullptr;
        const uint8_t* message = &buffer[pos + 2];
        pos += 2 + message_length;
        if (length != nullptr)
            *length = message_length;
        return message;
    }

    /***
     * @returns true once every byte of the file has been handed out as whole messages; false if the file
     *          ended partway through a message or could not be read
     */
    bool finished_cleanly() const { return eof && pos == end && !failed; }

private:
    /***
     * Move the bytes not yet handed out to the start of the buffer and read more after them.
     * @returns true if at least `needed` bytes are now available
     */
    bool refill(size_t needed)
    {
        if (file == nullptr || eof)
            return false;
        size_t remaining = end - pos;
        std::memmove(buffer.get(), &buffer[pos], remaining);
        pos = 0;
        end = remaining;
        while (end < needed && !eof)
        {
            size_t got = std::fread(&buffer[end], 1, capacity - end, file);
            end += got;
            if (got == 0)
            {
                eof = true;
                failed = std::ferror(file) != 0;
            }
        }
        return end >= needed;
    }

    size_t capacity;
    std::unique_ptr<uint8_t[]> buffer;
    std::FILE* file;
    size_t pos = 0;  // the next unread byte
    size_t end = 0;  // one past the last byte read
    bool eof = false;
    bool failed = false;
};

} // namespace itch
