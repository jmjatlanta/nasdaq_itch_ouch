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
    EXPECT_EQ(ouch::MAX_APPENDAGE_LEN, 89u);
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
    EXPECT_EQ(msg.get_int(msg.APPENDAGE_LENGTH), 6);
    EXPECT_EQ(msg.get_tag_value_string(ouch::tag_record::tag_name::FIRM), "ABCD");

    // messages without an appendage take no tags
    ouch::order_canceled canceled;
    EXPECT_FALSE(canceled.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD"));
    EXPECT_EQ(canceled.get_tag_values(), nullptr);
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
    EXPECT_EQ(ouch::ORDER_MODIFIED_FIXED_LEN, 18);
    const char wire[ouch::ORDER_MODIFIED_FIXED_LEN] = {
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
    EXPECT_EQ(msg.QUANTITY.offset + msg.QUANTITY.length, ouch::ORDER_MODIFIED_FIXED_LEN);
}

TEST(ouch, accountQueryLayout)
{
    // the request is only its type byte
    EXPECT_EQ(ouch::ACCOUNT_QUERY_FIXED_LEN, 1);
    ouch::account_query msg;
    EXPECT_EQ(msg.get_record()[0], 'Q');
}

TEST(ouch, aiqCanceledLayout)
{
    // AIQ_STRATEGY at offset 31 was missing
    EXPECT_EQ(ouch::AIQ_CANCELED_FIXED_LEN, 32);
    ouch::aiq_canceled msg;
    msg.set_int(msg.EXECUTION_PRICE, 1234500);
    msg.set_string(msg.LIQUIDITY_FLAG, "A");
    msg.set_string(msg.AIQ_STRATEGY, "D");
    EXPECT_EQ(msg.get_int(msg.EXECUTION_PRICE), 1234500);
    EXPECT_EQ(msg.get_string(msg.LIQUIDITY_FLAG), "A");
    EXPECT_EQ(msg.get_string(msg.AIQ_STRATEGY), "D");
    EXPECT_EQ(msg.AIQ_STRATEGY.offset + msg.AIQ_STRATEGY.length, ouch::AIQ_CANCELED_FIXED_LEN);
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
