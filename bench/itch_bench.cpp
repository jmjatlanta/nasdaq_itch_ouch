// Measures how fast a full day of NASDAQ ITCH 5.0 data can be read and decoded.
//
//   itch_bench <file> [runs]
//
// Three measurements:
//   ifstream  reads the whole file with std::ifstream, two reads per message (its length, then its
//             bytes), and decodes every message, the way a program replaying a day might.
//   reader    the same, with itch::file_reader, which reads the file in 1 MiB blocks.
//   memory    decodes the first 1 GiB of the file from memory, so file reading is left out entirely.
// The file is read 5 times by default: after the first time it is in the operating system's cache,
// so the later runs measure this code instead of the disk.
//
// Each message is decoded the way a market data consumer would: the type byte picks the message,
// then the fields it needs are read. The totals are printed so the compiler cannot skip the work,
// and so that every version of the code can be checked for the same answer.
#include "itch.h"
#include "itch_file_reader.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>
#include <vector>

namespace {

struct totals {
    uint64_t messages = 0;
    uint64_t shares_added = 0;
    uint64_t shares_executed = 0;
    uint64_t shares_canceled = 0;
    uint64_t notional = 0;  // shares * price, in units of $0.0001
    uint64_t checksum = 0;  // mixes in the fields not summed above

    bool operator==(const totals& o) const {
        return messages == o.messages && shares_added == o.shares_added && shares_executed == o.shares_executed
                && shares_canceled == o.shares_canceled && notional == o.notional && checksum == o.checksum;
    }
};

// mix a value into the checksum (order matters, so a misread field changes the result)
inline void mix(totals& t, uint64_t v) { t.checksum = (t.checksum ^ v) * 0x100000001B3ull; }

inline void mix_text(totals& t, std::string_view s) {
    uint64_t v = s.size();
    for (char c : s)
        v = (v << 8) | static_cast<uint8_t>(c);
    mix(t, v);
}

// decode one message, the way the library is meant to be used
inline void decode(const uint8_t* bytes, totals& t)
{
    ++t.messages;
    switch (bytes[0])
    {
        case 'A': {
            itch::add_order msg(bytes);
            uint64_t shares = msg.get_int(msg.SHARES);
            t.shares_added += shares;
            t.notional += shares * msg.get_int(msg.PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
            mix_text(t, msg.get_string(msg.STOCK));
            mix_text(t, msg.get_string(msg.BUY_SELL_INDICATOR));
            break;
        }
        case 'F': {
            itch::add_order_with_mpid msg(bytes);
            uint64_t shares = msg.get_int(msg.SHARES);
            t.shares_added += shares;
            t.notional += shares * msg.get_int(msg.PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
            mix_text(t, msg.get_string(msg.STOCK));
            mix_text(t, msg.get_string(msg.ATTRIBUTION));
            break;
        }
        case 'E': {
            itch::order_executed msg(bytes);
            t.shares_executed += msg.get_int(msg.EXECUTED_SHARES);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER) + msg.get_int(msg.MATCH_NUMBER));
            break;
        }
        case 'C': {
            itch::order_executed_with_price msg(bytes);
            uint64_t shares = msg.get_int(msg.EXECUTED_SHARES);
            t.shares_executed += shares;
            t.notional += shares * msg.get_int(msg.EXECUTION_PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
            break;
        }
        case 'X': {
            itch::order_cancel msg(bytes);
            t.shares_canceled += msg.get_int(msg.CANCELLED_SHARES);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
            break;
        }
        case 'D': {
            itch::order_delete msg(bytes);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
            break;
        }
        case 'U': {
            itch::order_replace msg(bytes);
            uint64_t shares = msg.get_int(msg.SHARES);
            t.shares_added += shares;
            t.notional += shares * msg.get_int(msg.PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORIGINAL_ORDER_REFERENCE_NUMBER)
                    + msg.get_int(msg.NEW_ORDER_REFERENCE_NUMBER));
            break;
        }
        case 'P': {
            itch::trade msg(bytes);
            uint64_t shares = msg.get_int(msg.SHARES);
            t.shares_executed += shares;
            t.notional += shares * msg.get_int(msg.PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.MATCH_NUMBER));
            mix_text(t, msg.get_string(msg.STOCK));
            break;
        }
        case 'Q': {
            itch::cross_trade msg(bytes);
            uint64_t shares = msg.get_int(msg.SHARES);
            t.shares_executed += shares;
            t.notional += shares * msg.get_int(msg.CROSS_PRICE);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.MATCH_NUMBER));
            mix_text(t, msg.get_string(msg.STOCK));
            break;
        }
        case 'I': {
            itch::noii msg(bytes);
            mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.IMBALANCE_SHARES) + msg.get_int(msg.NEAR_PRICE));
            mix_text(t, msg.get_string(msg.STOCK));
            break;
        }
        case 'R': {
            itch::stock_directory msg(bytes);
            mix(t, msg.get_int(msg.STOCK_LOCATE) + msg.get_int(msg.ROUND_LOT_SIZE));
            mix_text(t, msg.get_string(msg.STOCK));
            break;
        }
        default:
            mix(t, bytes[0]);
            break;
    }
}

double seconds_since(std::chrono::steady_clock::time_point start)
{
    return std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
}

void print(const char* what, const totals& t, double seconds)
{
    std::printf("%-8s %llu messages in %6.3f s  %7.1f million/s  %6.2f ns/message  [checksum %016llx]\n", what,
            static_cast<unsigned long long>(t.messages), seconds, t.messages / seconds / 1e6,
            seconds * 1e9 / t.messages, static_cast<unsigned long long>(t.checksum));
}

// --- file: the whole file, start to end -------------------------------------------------------

// the straightforward reader: two reads per message, its length and then its bytes
totals decode_file_ifstream(const char* path)
{
    totals t;
    std::ifstream in(path, std::ios::binary);
    uint8_t length_bytes[2];
    std::vector<uint8_t> buffer(UINT16_MAX);
    while (in.read(reinterpret_cast<char*>(length_bytes), 2))
    {
        size_t length = nasdaq::read_big_endian(length_bytes, 2);
        if (!in.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(length)))
            break;
        decode(buffer.data(), t);
    }
    return t;
}

// the library's block reader
totals decode_file_reader(const char* path)
{
    totals t;
    itch::file_reader reader(path);
    while (const uint8_t* bytes = reader.next())
        decode(bytes, t);
    return t;
}

// --- memory: the first 1 GiB, already loaded --------------------------------------------------

std::vector<uint8_t> load_whole_messages(const char* path, size_t max_bytes)
{
    std::ifstream in(path, std::ios::binary);
    std::vector<uint8_t> data(max_bytes);
    in.read(reinterpret_cast<char*>(data.data()), static_cast<std::streamsize>(data.size()));
    data.resize(static_cast<size_t>(in.gcount()));
    // keep only whole messages
    size_t pos = 0;
    while (pos + 2 <= data.size())
    {
        size_t length = nasdaq::read_big_endian(&data[pos], 2);
        if (pos + 2 + length > data.size())
            break;
        pos += 2 + length;
    }
    data.resize(pos);
    return data;
}

totals decode_memory(const std::vector<uint8_t>& data)
{
    totals t;
    size_t pos = 0;
    while (pos + 2 <= data.size())
    {
        size_t length = nasdaq::read_big_endian(&data[pos], 2);
        decode(&data[pos + 2], t);
        pos += 2 + length;
    }
    return t;
}

template <typename RUN>
void measure(const char* what, int runs, RUN run)
{
    std::vector<double> times;
    totals first;
    for (int i = 0; i < runs; ++i)
    {
        auto start = std::chrono::steady_clock::now();
        totals t = run();
        double elapsed = seconds_since(start);
        times.push_back(elapsed);
        print(what, t, elapsed);
        if (i == 0)
            first = t;
        else if (!(t == first))
            std::printf("  the totals differ between runs\n");
    }
    std::sort(times.begin(), times.end());
    std::printf("%-8s median %.3f s, best %.3f s, %.2f ns/message (median)\n\n", what, times[times.size() / 2],
            times.front(), times[times.size() / 2] * 1e9 / first.messages);
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc < 2)
    {
        std::fprintf(stderr, "usage: %s <ITCH 5.0 file> [runs]\n", argv[0]);
        return 1;
    }
    const char* path = argv[1];
    int runs = argc > 2 ? std::max(1, std::atoi(argv[2])) : 5;
    {
        std::ifstream check(path, std::ios::binary);
        if (!check)
        {
            std::fprintf(stderr, "Unable to open %s\n", path);
            return 1;
        }
    }

    measure("ifstream", runs, [&] { return decode_file_ifstream(path); });
    measure("reader", runs, [&] { return decode_file_reader(path); });

    std::vector<uint8_t> data = load_whole_messages(path, size_t{1} << 30);
    measure("memory", runs, [&] { return decode_memory(data); });
    return 0;
}
