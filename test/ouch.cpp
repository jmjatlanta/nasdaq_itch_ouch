#include "ouch.h"
#include <gtest/gtest.h>

TEST(ouch, test1)
{
    ouch::enter_order msg;
    msg.set_string(msg.USER_REF_NUM, "ABC1");
    msg.set_string(msg.SIDE, "B");
    EXPECT_EQ(msg.get_string(msg.USER_REF_NUM), "ABC1");
    EXPECT_EQ(msg.get_string(msg.SIDE), "B");
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 0);
    EXPECT_EQ(msg.get_tag_values(), nullptr);
    // add a tag value (appendage)
    msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 6); // 2 for the tag_value + 4 for ABCD
    char expected[] = { 0x05, 0x02, 'A', 'B', 'C', 'D'};
    const char* retrieved = msg.get_tag_values();
    EXPECT_EQ(expected[0], retrieved[0]);
    EXPECT_EQ(expected[1], retrieved[1]);
    EXPECT_EQ(expected[2], retrieved[2]);
    EXPECT_EQ(expected[3], retrieved[3]);
    EXPECT_EQ(expected[4], retrieved[4]);
    EXPECT_EQ(expected[5], retrieved[5]);
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");
    msg.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 100);
    char expected2[] = { 0x05, 0x02, 'A', 'B', 'C', 'D', 0x05, 0x03, 0x00, 0x00, 0x00, 0x64};
    retrieved = msg.get_tag_values();
    EXPECT_EQ(expected2[0], retrieved[0]);
    EXPECT_EQ(expected2[1], retrieved[1]);
    EXPECT_EQ(expected2[2], retrieved[2]);
    EXPECT_EQ(expected2[3], retrieved[3]);
    EXPECT_EQ(expected2[4], retrieved[4]);
    EXPECT_EQ(expected2[5], retrieved[5]);
    EXPECT_EQ(expected2[6], retrieved[6]);
    EXPECT_EQ(expected2[7], retrieved[7]);
    EXPECT_EQ(expected2[8], retrieved[8]);
    EXPECT_EQ(expected2[9], retrieved[9]);
    EXPECT_EQ(expected2[10], retrieved[10]);
    EXPECT_EQ(expected2[11], retrieved[11]);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::MIN_QTY), 100);
}


TEST(ouch, appendageCapacity)
{
    // every tag once, each with a length byte and a tag byte
    EXPECT_EQ(ouch::MAX_APPENDAGE_LEN, 131u);
}

TEST(ouch, tagsOfDifferentLengths)
{
    // looking up a later tag must use that tag's own length, not the first tag's
    ouch::enter_order msg;
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));                  // 4 bytes
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::SECONDARY_ORD_REF_NUM, 0x0102030405060708)); // 8 bytes
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::CUSTOMER_TYPE, "R"));            // 1 byte
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 250));                  // 4 bytes
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), (4 + 2) + (8 + 2) + (1 + 2) + (4 + 2));

    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::SECONDARY_ORD_REF_NUM), 0x0102030405060708);
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::CUSTOMER_TYPE), "R");
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::MIN_QTY), 250);
    // not present
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::MAX_FLOOR), 0);
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::ROUTE), "");
}

TEST(ouch, rejectedTags)
{
    ouch::enter_order msg;
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));
    // a tag may only appear once
    EXPECT_FALSE(msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "WXYZ"));
    // unused tag numbers
    EXPECT_FALSE(msg.add_tag_value(ouch::tag_record::tag_name::UNUSED0, 1));
    EXPECT_FALSE(msg.add_tag_value(ouch::tag_record::tag_name::UNUSED8, 1));
    EXPECT_FALSE(msg.add_tag_value(ouch::tag_record::tag_name::UNUSED20, 1));
    EXPECT_FALSE(msg.add_tag_value(static_cast<ouch::tag_record::tag_name>(31), 1));
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 6);
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");

    // messages without an appendage take no tags
    ouch::system_event event;
    EXPECT_FALSE(event.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));
    EXPECT_EQ(event.get_tag_values(), nullptr);
}

TEST(ouch, everyTagFits)
{
    ouch::enter_order msg;
    for (uint8_t i = 0; i < std::size(ouch::tag_records); ++i)
    {
        auto tn = static_cast<ouch::tag_record::tag_name>(i);
        bool added = msg.add_tag_value(tn, i);
        EXPECT_EQ(added, ouch::tag_records[i].length > 0) << "tag " << int(i);
    }
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), ouch::MAX_APPENDAGE_LEN);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::BBO_WEIGHT_INDICATOR), 18);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::EXPIRE_TIME), 15);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::GROUP_ID), 24);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::AIQ_GROUP_ID), 30);
}

TEST(ouch, laterTags)
{
    // tags 22 to 30
    ouch::order_restated restated;
    EXPECT_TRUE(restated.add_tag_value(ouch::tag_record::tag_name::DISPLAY_QUANTITY, 300));
    EXPECT_TRUE(restated.add_tag_value(ouch::tag_record::tag_name::DISPLAY_PRICE, 1234500));
    EXPECT_TRUE(restated.add_tag_value(ouch::tag_record::tag_name::USER_REF_IDX, 7));
    EXPECT_EQ(restated.get_int(restated.APPENDAGE_LENGTH), (4 + 2) + (8 + 2) + (1 + 2));
    EXPECT_EQ(restated.get_tag_value_int(ouch::tag_record::tag_name::DISPLAY_QUANTITY), 300);
    EXPECT_EQ(restated.get_tag_value_int(ouch::tag_record::tag_name::DISPLAY_PRICE), 1234500);
    EXPECT_EQ(restated.get_tag_value_int(ouch::tag_record::tag_name::USER_REF_IDX), 7);

    ouch::replace_order replace;
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::GROUP_ID, 513));
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::SHARES_LOCATED, "Y"));
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::LOCATE_BROKER, "BRK"));
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::SIDE, "T"));
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::AIQ_STRATEGY, "D"));
    EXPECT_TRUE(replace.add_tag_value(ouch::tag_record::tag_name::AIQ_GROUP_ID, "**"));
    EXPECT_EQ(replace.get_tag_value_int(ouch::tag_record::tag_name::GROUP_ID), 513);
    EXPECT_EQ(replace.get_tag_value_string(ouch::tag_record::tag_name::SHARES_LOCATED), "Y");
    EXPECT_EQ(replace.get_tag_value_string(ouch::tag_record::tag_name::LOCATE_BROKER), "BRK");
    EXPECT_EQ(replace.get_record()[0], 'U');
    EXPECT_EQ(replace.get_tag_value_string(ouch::tag_record::tag_name::SIDE), "T");
    EXPECT_EQ(replace.get_tag_value_string(ouch::tag_record::tag_name::AIQ_STRATEGY), "D");
    EXPECT_EQ(replace.get_tag_value_string(ouch::tag_record::tag_name::AIQ_GROUP_ID), "**");
    // LOCATE_BROKER is padded with a space on the wire
    const char* tags = replace.get_tag_values();
    EXPECT_EQ(std::string_view(tags + (2 + 2) + (1 + 2) + 2, 4), "BRK ");
}

TEST(ouch, copyKeepsTags)
{
    // used to free the tag memory twice
    ouch::enter_order original;
    original.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
    {
        ouch::enter_order copy(original);
        EXPECT_EQ(copy.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");
        copy.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 5);
    }
    // the copy is independent of the original
    EXPECT_EQ(original.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");
    EXPECT_EQ(original.get_tag_value_int(ouch::tag_record::tag_name::MIN_QTY), 0);
}

TEST(ouch, setTagValuesFromWire)
{
    // an incoming message: fixed part, then the appendage
    ouch::enter_order sent;
    sent.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
    sent.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 100);

    ouch::enter_order received(sent.get_record());
    EXPECT_TRUE(received.set_tag_values(sent.get_tag_values()));
    EXPECT_EQ(received.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");
    EXPECT_EQ(received.get_tag_value_int(ouch::tag_record::tag_name::MIN_QTY), 100);

    // an appendage longer than any valid one is refused
    char wire[ouch::ENTER_ORDER_FIXED_LEN];
    memcpy(wire, sent.get_record(), sizeof(wire));
    ouch::enter_order oversized(wire);
    oversized.set_int(oversized.APPENDAGE_LENGTH, ouch::MAX_APPENDAGE_LEN + 1);
    char big[ouch::MAX_APPENDAGE_LEN + 1] = {};
    EXPECT_FALSE(oversized.set_tag_values(big));
}

TEST(ouch, oneByteIntegers)
{
    // used to return the field's memory address instead of its value
    ouch::order_canceled msg;
    constexpr ouch::message_record one_byte{17, 1, ouch::message_record::field_type::INTEGER};
    msg.set_int(one_byte, 7);
    EXPECT_EQ(msg.get_raw_byte(one_byte.offset), 7);
    EXPECT_EQ(msg.get_int(one_byte), 7);
    EXPECT_EQ(msg.get_int(msg.QUANTITY), 0);
}

TEST(ouch, cancelReasonsAreCharacters)
{
    ouch::order_canceled canceled;
    canceled.set_string(canceled.REASON, "U");
    EXPECT_EQ(canceled.get_string(canceled.REASON), "U");

    ouch::aiq_canceled aiq;
    aiq.set_string(aiq.REASON, "Q");
    EXPECT_EQ(aiq.get_string(aiq.REASON), "Q");
}

TEST(ouch, orderModifiedLayout)
{
    // used to be 30 bytes, with an order reference number the spec does not have
    EXPECT_EQ(ouch::order_modified::MIN_LENGTH, 18u);
    EXPECT_EQ(ouch::ORDER_MODIFIED_FIXED_LEN, 20);
    const char wire[ouch::order_modified::MIN_LENGTH] = {
        'M',
        0, 0, 0, 0, 0, 0, 0, 9,  // timestamp
        0, 0, 0, 5,              // user ref num
        'S',                     // side
        0, 0, 0x01, 0x2C,        // quantity 300
    };
    ouch::order_modified msg(wire);
    EXPECT_EQ(msg.get_int(msg.TIMESTAMP), 9);
    EXPECT_EQ(msg.get_int(msg.USER_REF_NUM), 5);
    EXPECT_EQ(msg.get_string(msg.SIDE), "S");
    EXPECT_EQ(msg.get_int(msg.QUANTITY), 300);
    EXPECT_EQ(msg.QUANTITY.offset + msg.QUANTITY.length, ouch::order_modified::MIN_LENGTH);
    EXPECT_EQ(msg.APPENDAGE_LENGTH.offset + msg.APPENDAGE_LENGTH.length, ouch::ORDER_MODIFIED_FIXED_LEN);
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 0);
}

TEST(ouch, accountQueryLayout)
{
    // the request is only its type byte
    EXPECT_EQ(ouch::account_query::MIN_LENGTH, 1u);
    EXPECT_EQ(ouch::ACCOUNT_QUERY_FIXED_LEN, 3);
    ouch::account_query msg;
    char out[ouch::ACCOUNT_QUERY_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    EXPECT_EQ(msg.write_to(out, sizeof(out)), 1u);
    EXPECT_EQ(out[0], 'Q');
}

TEST(ouch, aiqCanceledLayout)
{
    // AIQ_STRATEGY at offset 31 was missing
    EXPECT_EQ(ouch::aiq_canceled::MIN_LENGTH, 32u);
    EXPECT_EQ(ouch::AIQ_CANCELED_FIXED_LEN, 34);
    ouch::aiq_canceled msg;
    msg.set_int(msg.EXECUTION_PRICE, 1234500);
    msg.set_string(msg.LIQUIDITY_FLAG, "A");
    msg.set_string(msg.AIQ_STRATEGY, "D");
    EXPECT_EQ(msg.get_int(msg.EXECUTION_PRICE), 1234500);
    EXPECT_EQ(msg.get_string(msg.LIQUIDITY_FLAG), "A");
    EXPECT_EQ(msg.get_string(msg.AIQ_STRATEGY), "D");
    EXPECT_EQ(msg.AIQ_STRATEGY.offset + msg.AIQ_STRATEGY.length, ouch::aiq_canceled::MIN_LENGTH);
}

TEST(ouch, signedTags)
{
    // PEG_OFFSET and DISCRETION_PEG_OFFSET are signed 4 byte values
    ouch::enter_order msg;
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::PEG_OFFSET, -25));
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::DISCRETION_PEG_OFFSET, 300));
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::MAX_FLOOR, 0xFFFFFFFF)); // unsigned 4 bytes
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::PEG_OFFSET), -25);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::DISCRETION_PEG_OFFSET), 300);
    EXPECT_EQ(msg.get_tag_value_int(ouch::tag_record::tag_name::MAX_FLOOR), 0xFFFFFFFF);
    // two's complement on the wire: length, tag, then 0xFFFFFFE7
    const char* tags = msg.get_tag_values();
    const unsigned char expected[] = { 0x05, 0x07, 0xFF, 0xFF, 0xFF, 0xE7 };
    for (int i = 0; i < 6; ++i)
        EXPECT_EQ(static_cast<unsigned char>(tags[i]), expected[i]) << "byte " << i;

    // the limits of a signed 4 byte value
    ouch::enter_order limits;
    limits.add_tag_value(ouch::tag_record::tag_name::PEG_OFFSET, INT32_MIN);
    limits.add_tag_value(ouch::tag_record::tag_name::DISCRETION_PEG_OFFSET, INT32_MAX);
    EXPECT_EQ(limits.get_tag_value_int(ouch::tag_record::tag_name::PEG_OFFSET), INT32_MIN);
    EXPECT_EQ(limits.get_tag_value_int(ouch::tag_record::tag_name::DISCRETION_PEG_OFFSET), INT32_MAX);
}

TEST(ouch, textTagsArePaddedWithSpaces)
{
    ouch::enter_order msg;
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::ROUTE, "AB")); // 4 bytes
    const char* tags = msg.get_tag_values();
    EXPECT_EQ(std::string_view(tags + 2, 4), "AB  ");
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::ROUTE), "AB");

    msg.set_string(msg.SYMBOL, "AAPL");
    EXPECT_EQ(std::string_view(msg.get_record() + msg.SYMBOL.offset, 8), "AAPL    ");
    EXPECT_EQ(msg.get_string(msg.SYMBOL), "AAPL");
}

TEST(ouch, orderAcceptedLayout)
{
    // CI_ORD_ID and APPENDAGE_LENGTH used to overlap the symbol and price
    ouch::order_accepted msg;
    msg.set_string(msg.SYMBOL, "AAPL");
    msg.set_int(msg.PRICE, 1234500);
    msg.set_int(msg.ORDER_REFERENCE_NUMBER, 42);
    msg.set_string(msg.ORDER_STATE, "L");
    msg.set_string(msg.CI_ORD_ID, "CLIENT-ORDER-1");
    EXPECT_TRUE(msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));

    EXPECT_EQ(msg.get_string(msg.SYMBOL), "AAPL");
    EXPECT_EQ(msg.get_int(msg.PRICE), 1234500);
    EXPECT_EQ(msg.get_int(msg.ORDER_REFERENCE_NUMBER), 42);
    EXPECT_EQ(msg.get_string(msg.ORDER_STATE), "L");
    EXPECT_EQ(msg.get_string(msg.CI_ORD_ID), "CLIENT-ORDER-1");
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 6);
    // the appendage length is the last field of the fixed part
    EXPECT_EQ(msg.APPENDAGE_LENGTH.offset + msg.APPENDAGE_LENGTH.length, ouch::ORDER_ACCEPTED_FIXED_LEN);
}

TEST(ouch, optionalAppendageAbsent)
{
    // without tags, order_canceled is 18 bytes on the wire, with no appendage length field
    ouch::order_canceled sent;
    sent.set_int(sent.USER_REF_NUM, 12);
    sent.set_int(sent.QUANTITY, 100);
    sent.set_string(sent.REASON, "U");
    EXPECT_EQ(sent.wire_length(), 18u);
    char wire[ouch::ORDER_CANCELED_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = sent.write_to(wire, sizeof(wire));
    ASSERT_EQ(len, 18u);

    ouch::order_canceled received(wire, len);
    EXPECT_EQ(received.get_int(received.USER_REF_NUM), 12);
    EXPECT_EQ(received.get_int(received.QUANTITY), 100);
    EXPECT_EQ(received.get_string(received.REASON), "U");
    EXPECT_EQ(received.get_int(received.APPENDAGE_LENGTH), 0);
    EXPECT_EQ(received.get_tag_values(), nullptr);

    // the one argument constructor only reads the 18 bytes every order_canceled has
    ouch::order_canceled fixed_only(wire);
    EXPECT_EQ(fixed_only.get_int(fixed_only.QUANTITY), 100);
    EXPECT_EQ(fixed_only.get_int(fixed_only.APPENDAGE_LENGTH), 0);
}

TEST(ouch, optionalAppendagePresent)
{
    ouch::order_canceled sent;
    sent.set_int(sent.USER_REF_NUM, 12);
    EXPECT_TRUE(sent.add_tag_value(ouch::tag_record::tag_name::USER_REF_IDX, 3));
    EXPECT_EQ(sent.wire_length(), 20u + 3u);
    char wire[ouch::ORDER_CANCELED_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = sent.write_to(wire, sizeof(wire));
    ASSERT_EQ(len, 23u);
    EXPECT_EQ(wire[18], 0);
    EXPECT_EQ(wire[19], 3); // appendage length
    EXPECT_EQ(wire[20], 2); // tag length: value + 1
    EXPECT_EQ(wire[21], 28); // UserRefIdx
    EXPECT_EQ(wire[22], 3);

    ouch::order_canceled received(wire, len);
    EXPECT_EQ(received.get_int(received.USER_REF_NUM), 12);
    EXPECT_EQ(received.get_tag_value_int(ouch::tag_record::tag_name::USER_REF_IDX), 3);
}

TEST(ouch, wholeMessageFromWire)
{
    ouch::enter_order sent;
    sent.set_string(sent.SYMBOL, "MSFT");
    EXPECT_TRUE(sent.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));
    char wire[ouch::ENTER_ORDER_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = sent.write_to(wire, sizeof(wire));
    EXPECT_EQ(len, ouch::ENTER_ORDER_FIXED_LEN + 6u);
    // a message that always has the appendage length field is never shortened
    EXPECT_EQ(ouch::enter_order().wire_length(), size_t{ouch::ENTER_ORDER_FIXED_LEN});

    ouch::enter_order received(wire, len);
    EXPECT_EQ(received.get_string(received.SYMBOL), "MSFT");
    EXPECT_EQ(received.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");

    // too little room to write it
    EXPECT_EQ(sent.write_to(wire, len - 1), 0u);
}

TEST(ouch, truncatedAppendage)
{
    // the appendage length says 6 bytes, but only 3 arrived: read as no tags
    ouch::order_canceled sent;
    EXPECT_TRUE(sent.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));
    char wire[ouch::ORDER_CANCELED_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = sent.write_to(wire, sizeof(wire));
    ASSERT_EQ(len, 26u);
    ouch::order_canceled received(wire, len - 3);
    EXPECT_EQ(received.get_int(received.APPENDAGE_LENGTH), 0);
    EXPECT_EQ(received.get_tag_values(), nullptr);
    EXPECT_EQ(received.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "");
}

TEST(ouch, unknownTagNumber)
{
    // a tag number past the end of the table reads as absent instead of reading out of bounds
    char wire[ouch::ORDER_CANCELED_FIXED_LEN + 3] = {'C'};
    wire[19] = 3;  // appendage length
    wire[20] = 2;  // tag length
    wire[21] = 40; // tag number the spec does not define
    wire[22] = 1;
    ouch::order_canceled received(wire, sizeof(wire));
    EXPECT_EQ(received.get_int(received.APPENDAGE_LENGTH), 3);
    EXPECT_EQ(received.get_tag_value_int(static_cast<ouch::tag_record::tag_name>(40)), 0);
}

TEST(ouch, massCancel)
{
    ouch::mass_cancel request;
    request.set_int(request.USER_REF_NUM, 77);
    request.set_string(request.FIRM, "ABCD");
    request.set_string(request.SYMBOL, ""); // all symbols: space filled
    EXPECT_TRUE(request.add_tag_value(ouch::tag_record::tag_name::SIDE, "B"));
    EXPECT_TRUE(request.add_tag_value(ouch::tag_record::tag_name::GROUP_ID, 0));
    char wire[ouch::MASS_CANCEL_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = request.write_to(wire, sizeof(wire));
    ASSERT_EQ(len, 19u + 3u + 4u);
    EXPECT_EQ(wire[0], 'C');
    EXPECT_EQ(std::string_view(wire + 9, 8), "        ");

    // the exchange echoes the request back
    ouch::mass_cancel_response response;
    response.set_int(response.TIMESTAMP, 34200000000000);
    response.set_int(response.USER_REF_NUM, request.get_int(request.USER_REF_NUM));
    response.set_string(response.FIRM, request.get_string(request.FIRM));
    response.set_string(response.SYMBOL, "AAPL");
    EXPECT_TRUE(response.add_tag_value(ouch::tag_record::tag_name::SIDE, "B"));
    char reply[ouch::MASS_CANCEL_RESPONSE_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t reply_len = response.write_to(reply, sizeof(reply));
    ASSERT_EQ(reply_len, 27u + 3u);

    ouch::mass_cancel_response received(reply, reply_len);
    EXPECT_EQ(received.get_record()[0], 'X');
    EXPECT_EQ(received.get_int(received.TIMESTAMP), 34200000000000);
    EXPECT_EQ(received.get_int(received.USER_REF_NUM), 77);
    EXPECT_EQ(received.get_string(received.FIRM), "ABCD");
    EXPECT_EQ(received.get_string(received.SYMBOL), "AAPL");
    EXPECT_EQ(received.get_tag_value_string(ouch::tag_record::tag_name::SIDE), "B");
}

TEST(ouch, disableAndEnableOrderEntry)
{
    ouch::disable_order_entry disable;
    ouch::enable_order_entry enable;
    EXPECT_EQ(disable.get_record()[0], 'D');
    EXPECT_EQ(enable.get_record()[0], 'E');
    disable.set_int(disable.USER_REF_NUM, 5);
    disable.set_string(disable.FIRM, "WXYZ");
    char wire[ouch::DISABLE_ORDER_ENTRY_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    ASSERT_EQ(disable.write_to(wire, sizeof(wire)), 11u);
    EXPECT_EQ(std::string_view(wire + 5, 4), "WXYZ");
    EXPECT_EQ(wire[9], 0); // appendage length is always sent
    EXPECT_EQ(wire[10], 0);

    ouch::disable_order_entry_response disabled;
    ouch::enable_order_entry_response enabled;
    EXPECT_EQ(disabled.get_record()[0], 'G');
    EXPECT_EQ(enabled.get_record()[0], 'K');
    enabled.set_int(enabled.TIMESTAMP, 1);
    enabled.set_int(enabled.USER_REF_NUM, 6);
    enabled.set_string(enabled.FIRM, "WXYZ");
    EXPECT_TRUE(enabled.add_tag_value(ouch::tag_record::tag_name::USER_REF_IDX, 2));
    char reply[ouch::ENABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
    size_t len = enabled.write_to(reply, sizeof(reply));
    ASSERT_EQ(len, 19u + 3u);
    ouch::enable_order_entry_response received(reply, len);
    EXPECT_EQ(received.get_int(received.USER_REF_NUM), 6);
    EXPECT_EQ(received.get_string(received.FIRM), "WXYZ");
    EXPECT_EQ(received.get_tag_value_int(ouch::tag_record::tag_name::USER_REF_IDX), 2);
}
