// Builds an OUCH Enter Order message with optional tags, turns it into the bytes to send,
// then reads the exchange's Order Accepted reply from the bytes received.
// In a real application the bytes travel inside SoupBinTCP packets (see soupbincpp):
// orders go out as unsequenced data, and replies come back as sequenced data.
#include "ouch.h"
#include <iostream>
#include <vector>

namespace {

// the bytes of a message on the wire: the fixed part, followed by its appendage of optional tags
template <size_t FIXED_LEN, typename MESSAGE>
std::vector<char> to_wire(const MESSAGE& msg)
{
    std::vector<char> bytes(msg.get_record(), msg.get_record() + FIXED_LEN);
    size_t appendage_length = static_cast<size_t>(msg.get_int(msg.APPENDAGE_LENGTH));
    if (appendage_length > 0)
        bytes.insert(bytes.end(), msg.get_tag_values(), msg.get_tag_values() + appendage_length);
    return bytes;
}

} // namespace

int main()
{
    // the client's order: buy 100 AAPL at $192.50, a day order
    ouch::enter_order order;
    order.set_int(order.USER_REF_NUM, 1);
    order.set_string(order.SIDE, "B");
    order.set_int(order.QUANTITY, 100);
    order.set_string(order.SYMBOL, "AAPL");
    order.set_int(order.PRICE, 1925000); // 4 implied decimal places
    order.set_string(order.TIME_IN_FORCE, "0");
    order.set_string(order.DISPLAY, "Y");
    order.set_string(order.CAPACITY, "A");
    order.set_string(order.INTERMARKET_SWEEP_ELIGIBILITY, "N");
    order.set_string(order.CROSS_TYPE, "N");
    order.set_string(order.CI_ORD_ID, "MY-ORDER-1");
    // optional tags go in the appendage; each may appear once
    order.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
    order.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 100);

    std::vector<char> sent = to_wire<ouch::ENTER_ORDER_FIXED_LEN>(order);
    std::cout << "Enter Order is " << sent.size() << " bytes, " << order.get_int(order.APPENDAGE_LENGTH)
              << " of them optional tags\n";

    // the exchange accepts it and replies (built here so the example runs on its own)
    ouch::order_accepted reply;
    reply.set_int(reply.USER_REF_NUM, order.get_int(order.USER_REF_NUM));
    reply.set_string(reply.SIDE, order.get_string(order.SIDE));
    reply.set_int(reply.QUANTITY, order.get_int(order.QUANTITY));
    reply.set_string(reply.SYMBOL, order.get_string(order.SYMBOL));
    reply.set_int(reply.PRICE, order.get_int(order.PRICE));
    reply.set_int(reply.ORDER_REFERENCE_NUMBER, 987654321);
    reply.set_string(reply.ORDER_STATE, "L"); // L: live
    reply.set_string(reply.CI_ORD_ID, order.get_string(order.CI_ORD_ID));
    reply.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
    std::vector<char> received = to_wire<ouch::ORDER_ACCEPTED_FIXED_LEN>(reply);

    // the client reads the reply: first the fixed part, then the tags that follow it
    ouch::order_accepted accepted(received.data());
    if (!accepted.set_tag_values(received.data() + ouch::ORDER_ACCEPTED_FIXED_LEN))
    {
        std::cerr << "Order Accepted has an invalid appendage\n";
        return 1;
    }
    std::cout << "Order " << accepted.get_string(accepted.CI_ORD_ID) << " accepted: "
              << accepted.get_int(accepted.QUANTITY) << ' ' << accepted.get_string(accepted.SYMBOL) << " at $"
              << accepted.get_int(accepted.PRICE) / 10000.0 << ", exchange order number "
              << accepted.get_int(accepted.ORDER_REFERENCE_NUMBER) << ", firm "
              << accepted.get_tag_value_string(ouch::tag_record::tag_name::FIRM) << '\n';
    return 0;
}
