// Decodes a stream of ITCH 5.0 messages framed the way NASDAQ's daily files are:
// each message is preceded by its length, as a 2 byte big-endian integer.
//
//   itch_feed            decodes a small feed that it builds itself (this is the README's example)
//   itch_feed <file>     counts every message in a NASDAQ ITCH 5.0 file, such as
//                        test/test_resources/12302019.NASDAQ_ITCH50
#include "itch.h"
#include "itch_file_reader.h"
#include <chrono>
#include <cstdio>
#include <iostream>
#include <vector>

namespace {

// prices have 4 implied decimal places
double to_dollars(int64_t price) { return price / 10000.0; }

// timestamps are nanoseconds since midnight
void print_time(int64_t nanos)
{
    int64_t seconds = nanos / 1000000000;
    std::printf("%02lld:%02lld:%02lld.%09lld  ", static_cast<long long>(seconds / 3600),
            static_cast<long long>(seconds / 60 % 60), static_cast<long long>(seconds % 60),
            static_cast<long long>(nanos % 1000000000));
}

// handle one message: the first byte says which type it is
void handle(const uint8_t* bytes)
{
    switch (bytes[0])
    {
        case 'S': {
            itch::system_event msg(bytes);
            print_time(msg.get_int(msg.TIMESTAMP));
            std::cout << "system event " << msg.get_string(msg.EVENT_CODE) << '\n';
            break;
        }
        case 'R': {
            itch::stock_directory msg(bytes);
            print_time(msg.get_int(msg.TIMESTAMP));
            std::cout << "stock " << msg.get_string(msg.STOCK) << " has locate code " << msg.get_int(msg.STOCK_LOCATE)
                      << ", round lot " << msg.get_int(msg.ROUND_LOT_SIZE) << '\n';
            break;
        }
        case 'A': {
            itch::add_order msg(bytes);
            print_time(msg.get_int(msg.TIMESTAMP));
            std::cout << "order " << msg.get_int(msg.ORDER_REFERENCE_NUMBER) << ": "
                      << (msg.get_string(msg.BUY_SELL_INDICATOR) == "B" ? "buy " : "sell ") << msg.get_int(msg.SHARES)
                      << ' ' << msg.get_string(msg.STOCK) << " at $" << to_dollars(msg.get_int(msg.PRICE)) << '\n';
            break;
        }
        case 'E': {
            itch::order_executed msg(bytes);
            print_time(msg.get_int(msg.TIMESTAMP));
            std::cout << "order " << msg.get_int(msg.ORDER_REFERENCE_NUMBER) << ": " << msg.get_int(msg.EXECUTED_SHARES)
                      << " shares executed\n";
            break;
        }
        case 'D': {
            itch::order_delete msg(bytes);
            print_time(msg.get_int(msg.TIMESTAMP));
            std::cout << "order " << msg.get_int(msg.ORDER_REFERENCE_NUMBER) << ": deleted\n";
            break;
        }
        default:
            std::cout << "message type " << static_cast<char>(bytes[0]) << '\n';
            break;
    }
}

// append a message to a feed, preceded by its length
template <typename MESSAGE>
void append(std::vector<uint8_t>& feed, const MESSAGE& msg)
{
    uint8_t length[2];
    nasdaq::write_big_endian(length, 2, msg.get_size());
    feed.insert(feed.end(), length, length + 2);
    feed.insert(feed.end(), msg.get_record(), msg.get_record() + msg.get_size());
}

// build a few messages, as an exchange would send them, then decode them as a client would
int decode_demo_feed()
{
    const int64_t nine_thirty = 34200LL * 1000000000; // 09:30:00 in nanoseconds since midnight
    const uint16_t aapl = 13;                          // the stock locate code NASDAQ assigned for the day

    std::vector<uint8_t> feed;
    append(feed, itch::system_event(0, 0, nine_thirty, 'Q')); // Q: start of market hours
    append(feed, itch::stock_directory(aapl, 0, nine_thirty + 1, "AAPL", 'Q', 'N', 100, 'N', 'C', "Z", 'P', 'N', 'N',
                         '1', 'N', 0, 'N'));

    itch::add_order add;
    add.set_int(add.STOCK_LOCATE, aapl);
    add.set_int(add.TIMESTAMP, nine_thirty + 2);
    add.set_int(add.ORDER_REFERENCE_NUMBER, 1001);
    add.set_string(add.BUY_SELL_INDICATOR, "B");
    add.set_int(add.SHARES, 300);
    add.set_string(add.STOCK, "AAPL");
    add.set_int(add.PRICE, 1925000); // $192.50
    append(feed, add);

    itch::order_executed executed;
    executed.set_int(executed.STOCK_LOCATE, aapl);
    executed.set_int(executed.TIMESTAMP, nine_thirty + 3);
    executed.set_int(executed.ORDER_REFERENCE_NUMBER, 1001);
    executed.set_int(executed.EXECUTED_SHARES, 100);
    executed.set_int(executed.MATCH_NUMBER, 1);
    append(feed, executed);

    itch::order_delete del;
    del.set_int(del.STOCK_LOCATE, aapl);
    del.set_int(del.TIMESTAMP, nine_thirty + 4);
    del.set_int(del.ORDER_REFERENCE_NUMBER, 1001);
    append(feed, del);

    // the client side: walk the feed one message at a time
    size_t pos = 0;
    while (pos + 2 <= feed.size())
    {
        size_t length = nasdaq::read_big_endian(&feed[pos], 2);
        handle(&feed[pos + 2]);
        pos += 2 + length;
    }
    return 0;
}

// count the messages of each type in a NASDAQ ITCH 5.0 file
int count_file(const char* path)
{
    // reads the file in large blocks and hands out each message in place
    itch::file_reader reader(path);
    if (!reader.is_open())
    {
        std::cerr << "Unable to open " << path << '\n';
        return 1;
    }
    uint64_t counts[256] = {};
    uint64_t total = 0;
    size_t length = 0;
    auto start = std::chrono::steady_clock::now();
    while (const uint8_t* bytes = reader.next(&length))
    {
        if (length == 0)
            continue;
        ++counts[bytes[0]];
        ++total;
    }
    std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    if (!reader.finished_cleanly())
        std::cerr << "The file ends partway through a message, or could not be read\n";
    for (int type = 0; type < 256; ++type)
        if (counts[type] > 0)
            std::cout << static_cast<char>(type) << ' ' << counts[type] << '\n';
    std::cout << total << " messages in " << elapsed.count() << " s\n";
    return 0;
}

} // namespace

int main(int argc, char* argv[])
{
    if (argc > 1)
        return count_file(argv[1]);
    return decode_demo_feed();
}
