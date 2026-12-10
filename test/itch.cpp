#include "itch.h"
#include <gtest/gtest.h>
#include <sstream>
#include <fstream>
#include <filesystem>
#include <vector>

TEST(itch, swap)
{
    uint16_t in16 = 0x1234;
    uint16_t out16 = itch::swap_endian_bytes<uint16_t>(in16);
    EXPECT_EQ(out16, 0x3412);
    uint32_t in32 = 0x12345678;
    uint32_t out32 = itch::swap_endian_bytes<uint32_t>(in32);
    EXPECT_EQ(out32, 0x78563412);
    uint64_t in64 = 0x0123456789ABCDEF;
    uint64_t out64 = itch::swap_endian_bytes<uint64_t>(in64);
    EXPECT_EQ(out64, 0xEFCDAB8967452301);
}

TEST(itch, test1)
{
    const uint8_t arr[] = { 'S', 0x01, 0x00, 0x02, 0x00, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 'O'};
    itch::system_event msg(arr);
    EXPECT_EQ(msg.message_type, 'S');
    const uint8_t* record = msg.get_record();
    for(int i = 0; i < 12; ++i)
        EXPECT_EQ(arr[i], record[i]);
    EXPECT_EQ(msg.get_raw_byte(0), 'S');
    EXPECT_EQ(msg.get_raw_byte(1), 0x01);
    EXPECT_EQ(msg.get_raw_byte(2), 0x00);
    EXPECT_EQ(msg.get_raw_byte(3), 0x02);
}

TEST(itch, construct)
{
    itch::system_event msg;
    for(int i = 1; i < itch::SYSTEM_EVENT_LEN; ++i)
        EXPECT_EQ(msg.get_raw_byte(i), 0);
    msg.set_int(msg.STOCK_LOCATE, 1);
    msg.set_int(msg.TRACKING_NUMBER, 2);
    msg.set_int(msg.TIMESTAMP, 6);
    msg.set_string(msg.EVENT_CODE, "O");
    const uint8_t* record = msg.get_record();
    // all integers are big-endian, including the 6 byte timestamp
    const uint8_t arr[] = { 'S', 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 'O'};
    EXPECT_EQ(arr[0], record[0]);
    EXPECT_EQ(arr[1], record[1]);
    EXPECT_EQ(arr[2], record[2]);
    for(int i = 0; i < 12; ++i)
        EXPECT_EQ(arr[i], record[i]);
    EXPECT_EQ(msg.get_int(msg.STOCK_LOCATE), 1);
    EXPECT_EQ(msg.get_int(msg.TRACKING_NUMBER), 2);
    EXPECT_EQ(msg.get_int(msg.TIMESTAMP), 6);
    EXPECT_EQ(msg.get_string(msg.EVENT_CODE), "O");
    EXPECT_EQ(msg.get_raw_byte(1), 0x00);
    EXPECT_EQ(msg.get_raw_byte(2), 0x01);
}

TEST(itch, largeNumbers)
{
    /*
    POS Field
    0   Message Type
    1   Stock Locate
    3   Tracking number
    5   Timestamp
    11  Order reference number
    19  BUY_SELL_INDICATOR
    20  Shares
    24  Stock
    32  Price (4 bytes)
    */
    itch::add_order msg;
    int32_t price1 = 1000;
    msg.set_int(itch::add_order::PRICE, price1);
    int32_t price2 = msg.get_int(itch::add_order::PRICE);
    EXPECT_EQ(price1, price2);
}

TEST(itch, sixByteTimestamp)
{
    // timestamps are nanoseconds since midnight in 6 bytes, big-endian
    itch::system_event msg;
    const int64_t nanos = 0x0102030405A6; // about 18.5 hours after midnight
    msg.set_int(msg.TIMESTAMP, nanos);
    const uint8_t expected[] = { 0x01, 0x02, 0x03, 0x04, 0x05, 0xA6 };
    for (int i = 0; i < 6; ++i)
        EXPECT_EQ(msg.get_raw_byte(5 + i), expected[i]) << "timestamp byte " << i;
    EXPECT_EQ(msg.get_int(msg.TIMESTAMP), nanos);
    // neighbouring fields are untouched
    EXPECT_EQ(msg.get_int(msg.TRACKING_NUMBER), 0);
    EXPECT_EQ(msg.get_raw_byte(11), 0);

    // the largest 6 byte value
    msg.set_int(msg.TIMESTAMP, 0xFFFFFFFFFFFF);
    EXPECT_EQ(msg.get_int(msg.TIMESTAMP), 0xFFFFFFFFFFFF);
}

TEST(itch, parseBigEndianRecord)
{
    const uint8_t arr[] = { 'S', 0x12, 0x34, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 'Q'};
    itch::system_event msg(arr);
    EXPECT_EQ(msg.get_int(msg.STOCK_LOCATE), 0x1234);
    EXPECT_EQ(msg.get_int(msg.TRACKING_NUMBER), 7);
    EXPECT_EQ(msg.get_int(msg.TIMESTAMP), 256);
    EXPECT_EQ(msg.get_string(msg.EVENT_CODE), "Q");
}

TEST(itch, characterFieldsHoldTheCharacter)
{
    // single character constructor arguments are stored as the character, not its decimal value
    itch::system_event evt(1, 2, 3, 'O');
    EXPECT_EQ(evt.get_string(evt.EVENT_CODE), "O");

    itch::stock_directory dir(1, 2, 3, "AAPL", 'Q', 'N', 100, 'N', 'C', "Z", 'P', 'N', 'N', '1', 'N', 0, 'N');
    EXPECT_EQ(dir.get_string(dir.STOCK), "AAPL");
    EXPECT_EQ(dir.get_string(dir.MARKET_CATEGORY), "Q");
    EXPECT_EQ(dir.get_string(dir.ISSUE_SUB_TYPE), "Z");
    EXPECT_EQ(dir.get_string(dir.INVERSE_INDICATOR), "N");
    EXPECT_EQ(dir.get_int(dir.TIMESTAMP), 3);

    itch::stock_trading_action action(1, 2, 3, "MSFT", 'H', ' ', "LUDP");
    EXPECT_EQ(action.get_string(action.TRADING_STATE), "H");
    EXPECT_EQ(action.get_string(action.REASON), "LUDP");
}

TEST(itch, stringFields)
{
    itch::stock_directory msg;
    // a field filled to its full width has no NUL, and is still read correctly
    msg.set_string(msg.STOCK, "ABCDEFGH");
    EXPECT_EQ(msg.get_string(msg.STOCK), "ABCDEFGH");
    // too long: cut off at the field width, without touching the next field
    msg.set_string(msg.MARKET_CATEGORY, "Q");
    msg.set_string(msg.STOCK, "TOOLONGNAME");
    EXPECT_EQ(msg.get_string(msg.STOCK), "TOOLONGN");
    EXPECT_EQ(msg.get_string(msg.MARKET_CATEGORY), "Q");
    // shorter: left-justified and padded on the right with spaces, as the spec requires
    msg.set_string(msg.STOCK, "AB");
    EXPECT_EQ(msg.get_string(msg.STOCK), "AB");
    for (int i = 2; i < 8; ++i)
        EXPECT_EQ(msg.get_raw_byte(msg.STOCK.offset + i), ' ');
    // padding is dropped when reading, as NASDAQ sends it
    const uint8_t* rec = msg.get_record();
    std::vector<uint8_t> wire(rec, rec + msg.get_size());
    memcpy(&wire[msg.STOCK.offset], "IBM     ", 8);
    itch::stock_directory received(wire.data());
    EXPECT_EQ(received.get_string(received.STOCK), "IBM");
    // older data padded with NULs still reads correctly
    memcpy(&wire[msg.STOCK.offset], "IBM\0\0\0\0\0", 8);
    itch::stock_directory nul_padded(wire.data());
    EXPECT_EQ(nul_padded.get_string(nul_padded.STOCK), "IBM");
    // an all-space field reads as empty
    msg.set_string(msg.STOCK, "");
    EXPECT_EQ(msg.get_string(msg.STOCK), "");
    EXPECT_EQ(msg.get_raw_byte(msg.STOCK.offset), ' ');
}

TEST(itch, crossTradeShares)
{
    // shares in a cross trade are 8 bytes; they used to be read as 4, leaving a gap before the stock
    itch::cross_trade msg;
    const int64_t shares = 5000000000; // more than fits in 4 bytes
    msg.set_int(msg.SHARES, shares);
    msg.set_string(msg.STOCK, "SPY");
    EXPECT_EQ(msg.get_int(msg.SHARES), shares);
    EXPECT_EQ(msg.get_string(msg.STOCK), "SPY");
    EXPECT_EQ(msg.SHARES.offset + msg.SHARES.length, msg.STOCK.offset);
}

TEST(itch, parseFile)
{
    std::string fileName = ITCH_SAMPLE_FILE;
    if (!std::filesystem::exists(fileName))
        GTEST_SKIP() << "ITCH sample file not found: " << fileName;
    std::ifstream in(fileName.c_str(), std::ios::binary | std::ios_base::in);
    if ( (in.rdstate() & std::ifstream::failbit) != 0)
    {
        std::cerr << "Unable to read file " << fileName << ": opening failed\n";
        FAIL();
    }
    std::vector<char> types{'S', 'R', 'H', 'Y', 'L', 'V', 'W', 
            'K', 'J', 'h', 'A', 'F', 'E', 'C', 'X', 'D', 'U', 
            'P', 'Q',  'B', 'I', 'N', 'O'};
    std::vector<int> sizes{ 
            itch::system_event().get_size(),  // S
            itch::stock_directory().get_size(), // R
            itch::stock_trading_action().get_size(), // H
            itch::reg_sho_restriction().get_size(), // Y
            itch::market_participant_position().get_size(), // L
            itch::mwcp_decline_level().get_size(), // V
            itch::mwcp_status().get_size(), // W
            itch::ipo_quoting_period_update().get_size(), // K
            itch::luld_auction_collar().get_size(), // J
            itch::operational_halt().get_size(), // h
            itch::add_order().get_size(), // A
            itch::add_order_with_mpid().get_size(), // F
            itch::order_executed().get_size(), // E
            itch::order_executed_with_price().get_size(), // C
            itch::order_cancel().get_size(), // X
            itch::order_delete().get_size(), // D
            itch::order_replace().get_size(), // U
            itch::trade().get_size(), // P
            itch::cross_trade().get_size(), // Q
            itch::broken_trade().get_size(), // B
            itch::noii().get_size(), // I
            itch::rpii().get_size(), // N
            itch::direct_listing_with_capital_raise_price_discovery().get_size() // O
    };
    std::map<char, int> record_sizes; // stores the record size for each type
    size_t max_size = 0;
    for(size_t i = 0; i < types.size(); ++i)
    {
        size_t curr_size = sizes[i];
        record_sizes[types[i]] = curr_size;
        if (curr_size > max_size)
            max_size = curr_size;
    }
    std::map<char, int> counts;
    // grab first character and then the rest of the record
    char* buf = (char*) malloc(max_size);
    char record_type;
    uint64_t record_number = 0;
    uint16_t incoming_size = 0;
    while(true)
    {
        // get first two bytes for size
        in.read((char*)&incoming_size, 2);
        if (!in.good())
        {
            if ( (in.rdstate() & std::ifstream::eofbit) != 0)
                break;
            if ( (in.rdstate() & std::ifstream::failbit) != 0)
            {
                std::cerr << "Unable to read record " << record_number << ": reading of record size failed\n";
                FAIL();
            }
        }
        incoming_size = itch::swap_endian_bytes(incoming_size);
        // read the rest of the record
        in.read(buf, incoming_size);
        record_type = buf[0];
        if (!in.good())
        {
            if ( (in.rdstate() & std::ifstream::eofbit) != 0)
                break;
            if ( (in.rdstate() & std::ifstream::failbit) != 0)
            {
                std::cerr << "Unable to read record " << record_number << ": reading of record type failed\n";
                FAIL();
            }
        }
        // check to make sure this is a valid record type
        if (record_sizes.find(record_type) == record_sizes.end())
        {
            std::cerr << "Unable to read record " << record_number << ": Invalid record type " << record_type << std::endl;
            FAIL();
        }
        // check to make sure the reported size and the size we expect match
        if (record_sizes[record_type] != incoming_size)
        {
            std::cerr << "Size mismatch on record " << record_number << ": They say " << incoming_size << " and we say " 
                    << record_sizes[record_type] << " for record type " << record_type << "\n";
            FAIL();
        }
        // update counter
        counts[record_type]++;
        record_number++;
    }
    for(auto& i : counts)
    {
        std::cout << "Record " << i.first << ": " << i.second << "\n";
    }
    free(buf);
}
