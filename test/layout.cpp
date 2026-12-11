// Checks the byte layout of every ITCH and OUCH message: its fields must start at offset 0, follow each
// other with no gap or overlap, and end exactly at the message's size. The expected sizes come from the
// ITCH 5.0 and OUCH 5.0 specifications, not from the headers.
#include "itch.h"
#include "ouch.h"
#include <gtest/gtest.h>
#include <algorithm>
#include <cstddef>
#include <initializer_list>
#include <string>
#include <vector>

namespace {

struct field {
    const char* name;
    size_t offset;
    size_t length;
};

// the fields must tile [0, size) exactly
void check_fields(const std::string& message, size_t size, std::initializer_list<field> fields)
{
    std::vector<field> sorted(fields);
    std::sort(sorted.begin(), sorted.end(), [](const field& a, const field& b) { return a.offset < b.offset; });
    size_t expected_offset = 0;
    for (const field& f : sorted)
    {
        EXPECT_GT(f.length, 0u) << message << "::" << f.name << " has no length";
        if (f.offset > expected_offset)
            ADD_FAILURE() << message << ": " << (f.offset - expected_offset) << " byte gap before " << f.name
                          << " at offset " << expected_offset;
        else if (f.offset < expected_offset)
            ADD_FAILURE() << message << "::" << f.name << " at offset " << f.offset
                          << " overlaps the field before it, which ends at " << expected_offset;
        expected_offset = f.offset + f.length;
    }
    EXPECT_EQ(expected_offset, size) << message << ": the fields end at " << expected_offset
                                     << " but the message is " << size << " bytes";
}

} // namespace

#define F(NAME) field{#NAME, T::NAME.offset, T::NAME.length}

TEST(layout, itch)
{
    {
        using T = itch::system_event;
        EXPECT_EQ(itch::SYSTEM_EVENT_LEN, 12) << "system_event";
        check_fields("itch::system_event", 12, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(EVENT_CODE) });
    }
    {
        using T = itch::stock_directory;
        EXPECT_EQ(itch::STOCK_DIRECTORY_LEN, 39) << "stock_directory";
        check_fields("itch::stock_directory", 39, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK), F(MARKET_CATEGORY),
        F(FINANCIAL_STATUS_INDICATOR), F(ROUND_LOT_SIZE), F(ROUND_LOTS_ONLY), F(ISSUE_CLASSIFICATION),
        F(ISSUE_SUB_TYPE), F(AUTHENTICITY), F(SHORT_SALE_THRESHOLD_INDICATOR), F(IPO_FLAG),
        F(LULDREFERENCE_PRICE_TIER), F(ETP_FLAG), F(ETP_LEVERAGE_FACTOR), F(INVERSE_INDICATOR) });
    }
    {
        using T = itch::stock_trading_action;
        EXPECT_EQ(itch::STOCK_TRADING_ACTION_LEN, 25) << "stock_trading_action";
        check_fields("itch::stock_trading_action", 25, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK), F(TRADING_STATE),
        F(RESERVED), F(REASON) });
    }
    {
        using T = itch::reg_sho_restriction;
        EXPECT_EQ(itch::REG_SHO_RESTRICTION_LEN, 20) << "reg_sho_restriction";
        check_fields("itch::reg_sho_restriction", 20, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK), F(REG_SHO_ACTION) });
    }
    {
        using T = itch::market_participant_position;
        EXPECT_EQ(itch::MARKET_PARTICIPANT_POSITION_LEN, 26) << "market_participant_position";
        check_fields("itch::market_participant_position", 26, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(MPID), F(STOCK),
        F(PRIMARY_MARKET_MAKER), F(MARKET_MAKER_MODE), F(MARKET_PARTICIPANT_STATE) });
    }
    {
        using T = itch::mwcp_decline_level;
        EXPECT_EQ(itch::MWCP_DECLINE_LEVEL_LEN, 35) << "mwcp_decline_level";
        check_fields("itch::mwcp_decline_level", 35, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(LEVEL_1), F(LEVEL_2),
        F(LEVEL_3) });
    }
    {
        using T = itch::mwcp_status;
        EXPECT_EQ(itch::MWCP_STATUS_LEN, 12) << "mwcp_status";
        check_fields("itch::mwcp_status", 12, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(BREACHED_LEVEL) });
    }
    {
        using T = itch::ipo_quoting_period_update;
        EXPECT_EQ(itch::IPO_QUOTING_PERIOD_UPDATE_LEN, 28) << "ipo_quoting_period_update";
        check_fields("itch::ipo_quoting_period_update", 28, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK),
        F(IPO_QUOTATION_RELEASE_TIME), F(IPO_QUOTATION_RELEASE_QUALIFIER), F(IPO_PRICE) });
    }
    {
        using T = itch::luld_auction_collar;
        EXPECT_EQ(itch::LULD_AUCTION_COLLAR_LEN, 35) << "luld_auction_collar";
        check_fields("itch::luld_auction_collar", 35, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK),
        F(AUCTION_COLLAR_REFERENCE_PRICE), F(UPPER_AUCTION_COLLAR_PRICE), F(LOWER_AUCTION_COLLAR_PRICE),
        F(AUCTION_COLLAR_EXTENSION) });
    }
    {
        using T = itch::operational_halt;
        EXPECT_EQ(itch::OPERATIONAL_HALT_LEN, 21) << "operational_halt";
        check_fields("itch::operational_halt", 21, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK), F(MARKET_CODE),
        F(OPERATIONAL_HALT_ACTION) });
    }
    {
        using T = itch::add_order;
        EXPECT_EQ(itch::ADD_ORDER_LEN, 36) << "add_order";
        check_fields("itch::add_order", 36, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(BUY_SELL_INDICATOR), F(SHARES), F(STOCK), F(PRICE) });
    }
    {
        using T = itch::add_order_with_mpid;
        EXPECT_EQ(itch::ADD_ORDER_WITH_MPID_LEN, 40) << "add_order_with_mpid";
        check_fields("itch::add_order_with_mpid", 40, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(BUY_SELL_INDICATOR), F(SHARES), F(STOCK), F(PRICE), F(ATTRIBUTION) });
    }
    {
        using T = itch::order_executed;
        EXPECT_EQ(itch::ORDER_EXECUTED_LEN, 31) << "order_executed";
        check_fields("itch::order_executed", 31, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(EXECUTED_SHARES), F(MATCH_NUMBER) });
    }
    {
        using T = itch::order_executed_with_price;
        EXPECT_EQ(itch::ORDER_EXECUTED_WITH_PRICE_LEN, 36) << "order_executed_with_price";
        check_fields("itch::order_executed_with_price", 36, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(EXECUTED_SHARES), F(MATCH_NUMBER), F(PRINTABLE), F(EXECUTION_PRICE) });
    }
    {
        using T = itch::order_cancel;
        EXPECT_EQ(itch::ORDER_CANCEL_LEN, 23) << "order_cancel";
        check_fields("itch::order_cancel", 23, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(CANCELLED_SHARES) });
    }
    {
        using T = itch::order_delete;
        EXPECT_EQ(itch::ORDER_DELETE_LEN, 19) << "order_delete";
        check_fields("itch::order_delete", 19, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER) });
    }
    {
        using T = itch::order_replace;
        EXPECT_EQ(itch::ORDER_REPLACE_LEN, 35) << "order_replace";
        check_fields("itch::order_replace", 35, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP),
        F(ORIGINAL_ORDER_REFERENCE_NUMBER), F(NEW_ORDER_REFERENCE_NUMBER), F(SHARES), F(PRICE) });
    }
    {
        using T = itch::trade;
        EXPECT_EQ(itch::TRADE_LEN, 44) << "trade";
        check_fields("itch::trade", 44, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(ORDER_REFERENCE_NUMBER),
        F(BUY_SELL_INDICATOR), F(SHARES), F(STOCK), F(PRICE), F(MATCH_NUMBER) });
    }
    {
        using T = itch::cross_trade;
        EXPECT_EQ(itch::CROSS_TRADE_LEN, 40) << "cross_trade";
        check_fields("itch::cross_trade", 40, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(SHARES), F(STOCK),
        F(CROSS_PRICE), F(MATCH_NUMBER), F(CROSS_TYPE) });
    }
    {
        using T = itch::broken_trade;
        EXPECT_EQ(itch::BROKEN_TRADE_LEN, 19) << "broken_trade";
        check_fields("itch::broken_trade", 19, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(MATCH_NUMBER) });
    }
    {
        using T = itch::noii;
        EXPECT_EQ(itch::NOII_LEN, 50) << "noii";
        check_fields("itch::noii", 50, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(PAIRED_SHARES),
        F(IMBALANCE_SHARES), F(IMBALANCE_DIRECTION), F(STOCK), F(FAR_PRICE), F(NEAR_PRICE),
        F(CURRENT_REFERENCE_PRICE), F(CROSS_TYPE), F(PRICE_VARIATION_INDICATOR) });
    }
    {
        using T = itch::rpii;
        EXPECT_EQ(itch::RPII_LEN, 20) << "rpii";
        check_fields("itch::rpii", 20, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK), F(INTEREST_FLAG) });
    }
    {
        using T = itch::direct_listing_with_capital_raise_price_discovery;
        EXPECT_EQ(itch::DIRECT_LISTING_WITH_CAPITAL_RAISE_PRICE_DISCOVERY_LEN, 48) << "direct_listing_with_capital_raise_price_discovery";
        check_fields("itch::direct_listing_with_capital_raise_price_discovery", 48, {
        F(MESSAGE_TYPE), F(STOCK_LOCATE), F(TRACKING_NUMBER), F(TIMESTAMP), F(STOCK),
        F(OPEN_ELIGIBILITY_STATUS), F(MINIMUM_ALLOWABLE_PRICE), F(MAXIMUM_ALLOWABLE_PRICE),
        F(NEAR_EXECUTION_PRICE), F(NEAR_EXECUTION_TIME), F(LOWER_PRICE_RANGE_COLLAR),
        F(UPPER_PRICE_RANGE_COLLAR) });
    }
}

TEST(layout, ouch)
{
    {
        using T = ouch::enter_order;
        EXPECT_EQ(T::FIXED_LENGTH, 47u) << "enter_order";
        EXPECT_EQ(T::MIN_LENGTH, 47u) << "enter_order";
        EXPECT_EQ(ouch::ENTER_ORDER_FIXED_LEN, 47) << "enter_order";
        EXPECT_EQ(T().get_record()[0], 'O') << "enter_order";
        check_fields("ouch::enter_order", 47, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(SIDE), F(QUANTITY), F(SYMBOL), F(PRICE), F(TIME_IN_FORCE),
        F(DISPLAY), F(CAPACITY), F(INTERMARKET_SWEEP_ELIGIBILITY), F(CROSS_TYPE), F(CI_ORD_ID),
        F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::replace_order;
        EXPECT_EQ(T::FIXED_LENGTH, 40u) << "replace_order";
        EXPECT_EQ(T::MIN_LENGTH, 40u) << "replace_order";
        EXPECT_EQ(ouch::REPLACE_ORDER_FIXED_LEN, 40) << "replace_order";
        EXPECT_EQ(T().get_record()[0], 'U') << "replace_order";
        check_fields("ouch::replace_order", 40, {
        F(MESSAGE_TYPE), F(ORIG_USER_REF_NUM), F(USER_REF_NUM), F(QUANTITY), F(PRICE), F(TIME_IN_FORCE),
        F(DISPLAY), F(INTERMARKET_SWEEP_ELIGIBILITY), F(CI_ORD_ID), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::cancel_order;
        EXPECT_EQ(T::FIXED_LENGTH, 11u) << "cancel_order";
        EXPECT_EQ(T::MIN_LENGTH, 9u) << "cancel_order";
        EXPECT_EQ(ouch::CANCEL_ORDER_FIXED_LEN, 11) << "cancel_order";
        EXPECT_EQ(T().get_record()[0], 'X') << "cancel_order";
        check_fields("ouch::cancel_order", 11, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(QUANTITY), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::modify_order;
        EXPECT_EQ(T::FIXED_LENGTH, 12u) << "modify_order";
        EXPECT_EQ(T::MIN_LENGTH, 10u) << "modify_order";
        EXPECT_EQ(ouch::MODIFY_ORDER_FIXED_LEN, 12) << "modify_order";
        EXPECT_EQ(T().get_record()[0], 'M') << "modify_order";
        check_fields("ouch::modify_order", 12, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(SIDE), F(QUANTITY), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::account_query;
        EXPECT_EQ(T::FIXED_LENGTH, 3u) << "account_query";
        EXPECT_EQ(T::MIN_LENGTH, 1u) << "account_query";
        EXPECT_EQ(ouch::ACCOUNT_QUERY_FIXED_LEN, 3) << "account_query";
        EXPECT_EQ(T().get_record()[0], 'Q') << "account_query";
        check_fields("ouch::account_query", 3, {
        F(MESSAGE_TYPE), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::mass_cancel;
        EXPECT_EQ(T::FIXED_LENGTH, 19u) << "mass_cancel";
        EXPECT_EQ(T::MIN_LENGTH, 19u) << "mass_cancel";
        EXPECT_EQ(ouch::MASS_CANCEL_FIXED_LEN, 19) << "mass_cancel";
        EXPECT_EQ(T().get_record()[0], 'C') << "mass_cancel";
        check_fields("ouch::mass_cancel", 19, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(FIRM), F(SYMBOL), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::disable_order_entry;
        EXPECT_EQ(T::FIXED_LENGTH, 11u) << "disable_order_entry";
        EXPECT_EQ(T::MIN_LENGTH, 11u) << "disable_order_entry";
        EXPECT_EQ(ouch::DISABLE_ORDER_ENTRY_FIXED_LEN, 11) << "disable_order_entry";
        EXPECT_EQ(T().get_record()[0], 'D') << "disable_order_entry";
        check_fields("ouch::disable_order_entry", 11, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(FIRM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::enable_order_entry;
        EXPECT_EQ(T::FIXED_LENGTH, 11u) << "enable_order_entry";
        EXPECT_EQ(T::MIN_LENGTH, 11u) << "enable_order_entry";
        EXPECT_EQ(ouch::ENABLE_ORDER_ENTRY_FIXED_LEN, 11) << "enable_order_entry";
        EXPECT_EQ(T().get_record()[0], 'E') << "enable_order_entry";
        check_fields("ouch::enable_order_entry", 11, {
        F(MESSAGE_TYPE), F(USER_REF_NUM), F(FIRM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::system_event;
        EXPECT_EQ(T::FIXED_LENGTH, 10u) << "system_event";
        EXPECT_EQ(T::MIN_LENGTH, 10u) << "system_event";
        EXPECT_EQ(ouch::SYSTEM_EVENT_FIXED_LEN, 10) << "system_event";
        EXPECT_EQ(T().get_record()[0], 'S') << "system_event";
        check_fields("ouch::system_event", 10, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(EVENT_CODE) });
    }
    {
        using T = ouch::order_accepted;
        EXPECT_EQ(T::FIXED_LENGTH, 64u) << "order_accepted";
        EXPECT_EQ(T::MIN_LENGTH, 64u) << "order_accepted";
        EXPECT_EQ(ouch::ORDER_ACCEPTED_FIXED_LEN, 64) << "order_accepted";
        EXPECT_EQ(T().get_record()[0], 'A') << "order_accepted";
        check_fields("ouch::order_accepted", 64, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(SIDE), F(QUANTITY), F(SYMBOL), F(PRICE),
        F(TIME_IN_FORCE), F(DISPLAY), F(ORDER_REFERENCE_NUMBER), F(CAPACITY),
        F(INTERMARKET_SWEEP_ELIGIBILITY), F(CROSS_TYPE), F(ORDER_STATE), F(CI_ORD_ID), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_replaced;
        EXPECT_EQ(T::FIXED_LENGTH, 68u) << "order_replaced";
        EXPECT_EQ(T::MIN_LENGTH, 68u) << "order_replaced";
        EXPECT_EQ(ouch::ORDER_REPLACED_FIXED_LEN, 68) << "order_replaced";
        EXPECT_EQ(T().get_record()[0], 'U') << "order_replaced";
        check_fields("ouch::order_replaced", 68, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(ORIG_USER_REF_NUM), F(USER_REF_NUM), F(SIDE), F(QUANTITY),
        F(SYMBOL), F(PRICE), F(TIME_IN_FORCE), F(DISPLAY), F(ORDER_REFERENCE_NUMBER), F(CAPACITY),
        F(INTERMARKET_SWEEP_ELIGIBILITY), F(CROSS_TYPE), F(ORDER_STATE), F(CI_ORD_ID), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_canceled;
        EXPECT_EQ(T::FIXED_LENGTH, 20u) << "order_canceled";
        EXPECT_EQ(T::MIN_LENGTH, 18u) << "order_canceled";
        EXPECT_EQ(ouch::ORDER_CANCELED_FIXED_LEN, 20) << "order_canceled";
        EXPECT_EQ(T().get_record()[0], 'C') << "order_canceled";
        check_fields("ouch::order_canceled", 20, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(QUANTITY), F(REASON), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::aiq_canceled;
        EXPECT_EQ(T::FIXED_LENGTH, 34u) << "aiq_canceled";
        EXPECT_EQ(T::MIN_LENGTH, 32u) << "aiq_canceled";
        EXPECT_EQ(ouch::AIQ_CANCELED_FIXED_LEN, 34) << "aiq_canceled";
        EXPECT_EQ(T().get_record()[0], 'D') << "aiq_canceled";
        check_fields("ouch::aiq_canceled", 34, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(DECREMENT_SHARES), F(REASON),
        F(QUANTITY_PREVENTED_FROM_TRADING), F(EXECUTION_PRICE), F(LIQUIDITY_FLAG), F(AIQ_STRATEGY),
        F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_executed;
        EXPECT_EQ(T::FIXED_LENGTH, 36u) << "order_executed";
        EXPECT_EQ(T::MIN_LENGTH, 36u) << "order_executed";
        EXPECT_EQ(ouch::ORDER_EXECUTED_FIXED_LEN, 36) << "order_executed";
        EXPECT_EQ(T().get_record()[0], 'E') << "order_executed";
        check_fields("ouch::order_executed", 36, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(QUANTITY), F(PRICE), F(LIQUIDITY_FLAG),
        F(MATCH_NUMBER), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::broken_trade;
        EXPECT_EQ(T::FIXED_LENGTH, 38u) << "broken_trade";
        EXPECT_EQ(T::MIN_LENGTH, 36u) << "broken_trade";
        EXPECT_EQ(ouch::BROKEN_TRADE_FIXED_LEN, 38) << "broken_trade";
        EXPECT_EQ(T().get_record()[0], 'B') << "broken_trade";
        check_fields("ouch::broken_trade", 38, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(MATCH_NUMBER), F(REASON), F(CI_ORD_ID),
        F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::rejected_order;
        EXPECT_EQ(T::FIXED_LENGTH, 31u) << "rejected_order";
        EXPECT_EQ(T::MIN_LENGTH, 29u) << "rejected_order";
        EXPECT_EQ(ouch::REJECTED_ORDER_FIXED_LEN, 31) << "rejected_order";
        EXPECT_EQ(T().get_record()[0], 'J') << "rejected_order";
        check_fields("ouch::rejected_order", 31, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(REASON), F(CI_ORD_ID), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::cancel_pending;
        EXPECT_EQ(T::FIXED_LENGTH, 15u) << "cancel_pending";
        EXPECT_EQ(T::MIN_LENGTH, 13u) << "cancel_pending";
        EXPECT_EQ(ouch::CANCEL_PENDING_FIXED_LEN, 15) << "cancel_pending";
        EXPECT_EQ(T().get_record()[0], 'P') << "cancel_pending";
        check_fields("ouch::cancel_pending", 15, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::cancel_reject;
        EXPECT_EQ(T::FIXED_LENGTH, 15u) << "cancel_reject";
        EXPECT_EQ(T::MIN_LENGTH, 13u) << "cancel_reject";
        EXPECT_EQ(ouch::CANCEL_REJECT_FIXED_LEN, 15) << "cancel_reject";
        EXPECT_EQ(T().get_record()[0], 'I') << "cancel_reject";
        check_fields("ouch::cancel_reject", 15, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_priority_update;
        EXPECT_EQ(T::FIXED_LENGTH, 32u) << "order_priority_update";
        EXPECT_EQ(T::MIN_LENGTH, 30u) << "order_priority_update";
        EXPECT_EQ(ouch::ORDER_PRIORITY_UPDATE_FIXED_LEN, 32) << "order_priority_update";
        EXPECT_EQ(T().get_record()[0], 'T') << "order_priority_update";
        check_fields("ouch::order_priority_update", 32, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(PRICE), F(DISPLAY), F(ORDER_REFERENCE_NUMBER),
        F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_modified;
        EXPECT_EQ(T::FIXED_LENGTH, 20u) << "order_modified";
        EXPECT_EQ(T::MIN_LENGTH, 18u) << "order_modified";
        EXPECT_EQ(ouch::ORDER_MODIFIED_FIXED_LEN, 20) << "order_modified";
        EXPECT_EQ(T().get_record()[0], 'M') << "order_modified";
        check_fields("ouch::order_modified", 20, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(SIDE), F(QUANTITY), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::order_restated;
        EXPECT_EQ(T::FIXED_LENGTH, 16u) << "order_restated";
        EXPECT_EQ(T::MIN_LENGTH, 16u) << "order_restated";
        EXPECT_EQ(ouch::ORDER_RESTATED_FIXED_LEN, 16) << "order_restated";
        EXPECT_EQ(T().get_record()[0], 'R') << "order_restated";
        check_fields("ouch::order_restated", 16, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(REASON), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::account_query_response;
        EXPECT_EQ(T::FIXED_LENGTH, 15u) << "account_query_response";
        EXPECT_EQ(T::MIN_LENGTH, 13u) << "account_query_response";
        EXPECT_EQ(ouch::ACCOUNT_QUERY_RESPONSE_FIXED_LEN, 15) << "account_query_response";
        EXPECT_EQ(T().get_record()[0], 'Q') << "account_query_response";
        check_fields("ouch::account_query_response", 15, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(NEXT_USER_REF_NUM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::mass_cancel_response;
        EXPECT_EQ(T::FIXED_LENGTH, 27u) << "mass_cancel_response";
        EXPECT_EQ(T::MIN_LENGTH, 27u) << "mass_cancel_response";
        EXPECT_EQ(ouch::MASS_CANCEL_RESPONSE_FIXED_LEN, 27) << "mass_cancel_response";
        EXPECT_EQ(T().get_record()[0], 'X') << "mass_cancel_response";
        check_fields("ouch::mass_cancel_response", 27, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(FIRM), F(SYMBOL), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::disable_order_entry_response;
        EXPECT_EQ(T::FIXED_LENGTH, 19u) << "disable_order_entry_response";
        EXPECT_EQ(T::MIN_LENGTH, 19u) << "disable_order_entry_response";
        EXPECT_EQ(ouch::DISABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN, 19) << "disable_order_entry_response";
        EXPECT_EQ(T().get_record()[0], 'G') << "disable_order_entry_response";
        check_fields("ouch::disable_order_entry_response", 19, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(FIRM), F(APPENDAGE_LENGTH) });
    }
    {
        using T = ouch::enable_order_entry_response;
        EXPECT_EQ(T::FIXED_LENGTH, 19u) << "enable_order_entry_response";
        EXPECT_EQ(T::MIN_LENGTH, 19u) << "enable_order_entry_response";
        EXPECT_EQ(ouch::ENABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN, 19) << "enable_order_entry_response";
        EXPECT_EQ(T().get_record()[0], 'K') << "enable_order_entry_response";
        check_fields("ouch::enable_order_entry_response", 19, {
        F(MESSAGE_TYPE), F(TIMESTAMP), F(USER_REF_NUM), F(FIRM), F(APPENDAGE_LENGTH) });
    }
}

#undef F
