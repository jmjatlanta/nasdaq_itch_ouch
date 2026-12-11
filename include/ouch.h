#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <iterator>
#include <string_view>
#include <type_traits>
#include "byte_order.h"

namespace ouch
{

using nasdaq::swap_endian_bytes;

struct message_record {
    enum class field_type {
        ALPHA = 0,
        INTEGER = 1,
        PRICE4 = 2,
        PRICE8 = 3,
        USER_REF_NUM = 4,
        VAR = 5,
        SIGNED = 6,
    };
    uint8_t offset = 0;
    uint8_t length = 0;
    field_type type;
};

/*****
 * Optional Fields
 * These can appear in appendages to many of the messages sent and received
 */

struct tag_value {
    uint8_t length = 0;
    uint8_t option_tag = 0;
    char* value;
};

struct tag_record {
    enum class tag_name : uint8_t {
        UNUSED0 = 0,
        SECONDARY_ORD_REF_NUM = 1,
        FIRM = 2,
        MIN_QTY = 3,
        CUSTOMER_TYPE = 4,
        MAX_FLOOR = 5,
        PRICE_TYPE = 6,
        PEG_OFFSET = 7,
        UNUSED8 = 8,
        DISCRETION_PRICE = 9,
        DISCRETION_PRICE_TYPE = 10,
        DISCRETION_PEG_OFFSET = 11,
        POST_ONLY = 12,
        RANDOM_RESERVES = 13,
        ROUTE = 14,
        EXPIRE_TIME = 15,
        TRADE_NOW = 16,
        HANDLE_INST = 17,
        BBO_WEIGHT_INDICATOR = 18,
        UNUSED19 = 19,
        UNUSED20 = 20,
        UNUSED21 = 21,
        DISPLAY_QUANTITY = 22,
        DISPLAY_PRICE = 23,
        GROUP_ID = 24,
        SHARES_LOCATED = 25,
        LOCATE_BROKER = 26,
        SIDE = 27,
        USER_REF_IDX = 28,
        AIQ_STRATEGY = 29,
        AIQ_GROUP_ID = 30,
    };
    uint8_t length = 0;
    message_record::field_type type;
};

template <typename E>
constexpr typename std::underlying_type<E>::type to_underlying(E e) noexcept {
    return static_cast<typename std::underlying_type<E>::type>(e);
}

inline constexpr tag_record tag_records[] = {
    {0, message_record::field_type::ALPHA}, // unused0
    {8, message_record::field_type::INTEGER},
    {4, message_record::field_type::ALPHA},
    {4, message_record::field_type::INTEGER},
    {1, message_record::field_type::ALPHA},
    {4, message_record::field_type::INTEGER},
    {1, message_record::field_type::ALPHA},
    {4, message_record::field_type::SIGNED},
    {0, message_record::field_type::ALPHA}, // unused8
    {8, message_record::field_type::INTEGER},
    {1, message_record::field_type::ALPHA},
    {4, message_record::field_type::SIGNED},
    {1, message_record::field_type::ALPHA},
    {4, message_record::field_type::INTEGER},
    {4, message_record::field_type::ALPHA},
    {4, message_record::field_type::INTEGER},
    {1, message_record::field_type::ALPHA},
    {1, message_record::field_type::ALPHA},
    {1, message_record::field_type::ALPHA},
    {0, message_record::field_type::ALPHA}, // unused19
    {0, message_record::field_type::ALPHA}, // unused20
    {0, message_record::field_type::ALPHA}, // unused21
    {4, message_record::field_type::INTEGER},  // display quantity
    {8, message_record::field_type::INTEGER},  // display price
    {2, message_record::field_type::INTEGER},  // group id
    {1, message_record::field_type::ALPHA},    // shares located
    {4, message_record::field_type::ALPHA},    // locate broker
    {1, message_record::field_type::ALPHA},    // side
    {1, message_record::field_type::INTEGER},  // user ref idx
    {1, message_record::field_type::ALPHA},    // aiq strategy
    {2, message_record::field_type::ALPHA},    // aiq group id
};
static_assert(std::size(tag_records) == 31, "tag_records must have one entry per tag number, 0 to 30");

/***
 * The most appendage (optional tag) bytes a message can carry: every tag once.
 * Each tag takes its value's length plus 2 bytes (a length byte and the tag byte).
 */
constexpr size_t max_appendage_length() {
    size_t total = 0;
    for (const tag_record& tr : tag_records)
        if (tr.length > 0)
            total += tr.length + 2;
    return total;
}
inline constexpr size_t MAX_APPENDAGE_LEN = max_appendage_length();

/***
 * SIZE is the fixed part of the message, up to and including its appendage length field.
 * MIN_SIZE is the shortest the message can be on the wire. On most messages that carry tags, the spec makes
 * the appendage length field optional, and absent when there are no tags; those have MIN_SIZE = SIZE - 2.
 */
template<unsigned int SIZE, unsigned int MIN_SIZE = SIZE>
struct message {
    static_assert(MIN_SIZE <= SIZE && MIN_SIZE > 0, "MIN_SIZE must be between 1 and SIZE");
    static constexpr size_t FIXED_LENGTH = SIZE;
    static constexpr size_t MIN_LENGTH = MIN_SIZE;

    const char message_type = ' ';
    const message_record* variable_field_record = nullptr;
    message(char message_type, const message_record* variable_field) 
            : message_type(message_type), variable_field_record(variable_field)
    {
        record[0] = message_type;
        memset( &record[1], 0, SIZE-1 );
    }
    /***
     * Read the fixed part of a message. Copies MIN_LENGTH bytes, so a message whose appendage length field is
     * optional reads as having no tags. Use the constructor that takes the length to read a whole message.
     */
    message(const char* in, const message_record* variable_field) 
            : message_type(in[0]), variable_field_record(variable_field)
    {
        memcpy(record, in, MIN_SIZE);
        memset(&record[MIN_SIZE], 0, SIZE - MIN_SIZE);
    }
    /***
     * Read a whole message, as received: the fixed part and any tags that follow it.
     * Check that len is at least MIN_LENGTH first: missing bytes read as zero.
     * An appendage that is longer than MAX_APPENDAGE_LEN, or longer than the bytes received, reads as no tags.
     */
    message(const char* in, size_t len, const message_record* variable_field)
            : message_type(in[0]), variable_field_record(variable_field)
    {
        size_t fixed = len < SIZE ? len : SIZE;
        memcpy(record, in, fixed);
        memset(&record[fixed], 0, SIZE - fixed);
        if (variable_field_record != nullptr && !set_tag_values(in + fixed, len - fixed))
            set_int(*variable_field_record, 0);
    }
    /***
     * Copy in the appendage (optional tags) that follow the fixed part of the message.
     * Its length is taken from the message's appendage length field.
     * @returns false, copying nothing, if the message has no appendage or it is longer than MAX_APPENDAGE_LEN
     */
    bool set_tag_values(const char* in) {
        return set_tag_values(in, MAX_APPENDAGE_LEN);
    }
    /***
     * As above, but also fails if the appendage is longer than the available bytes.
     */
    bool set_tag_values(const char* in, size_t available) {
        if (variable_field_record == nullptr)
            return false;
        uint64_t sz = get_int(*variable_field_record);
        if (sz > MAX_APPENDAGE_LEN || sz > available)
            return false;
        memcpy(tag_values, in, sz);
        return true;
    }
    /***
     * How many bytes the message takes on the wire. Leaves out an optional appendage length field when
     * there are no tags.
     */
    size_t wire_length() const {
        size_t tags = appendage_length();
        if (tags == 0)
            return MIN_SIZE;
        return SIZE + tags;
    }
    /***
     * Write the message as it goes on the wire: the fixed part, then the tags.
     * @returns the bytes written (wire_length()), or 0, writing nothing, if capacity is too small
     */
    size_t write_to(char* out, size_t capacity) const {
        size_t len = wire_length();
        if (capacity < len)
            return 0;
        size_t fixed = len < SIZE ? len : SIZE;
        memcpy(out, record, fixed);
        memcpy(out + fixed, tag_values, len - fixed);
        return len;
    }
    uint8_t get_raw_byte(uint8_t pos) const { return record[pos]; }
    void set_raw_byte(uint8_t pos, uint8_t in) { record[pos] = in; }
    int64_t get_int(const message_record& mr) const {
        if (mr.type == message_record::field_type::SIGNED)
            return nasdaq::read_big_endian_signed(&record[mr.offset], mr.length);
        return static_cast<int64_t>(nasdaq::read_big_endian(&record[mr.offset], mr.length));
    }
    void set_int(const message_record& mr, int64_t in)
    {
        nasdaq::write_big_endian(&record[mr.offset], mr.length, static_cast<uint64_t>(in));
    }
    void set_string(const message_record& mr, std::string_view in)
    {
        nasdaq::write_text(&record[mr.offset], mr.length, in);
    }
    /***
     * The field's text without its padding spaces. Points into this message, so do not keep it longer than the message.
     */
    std::string_view get_string(const message_record& mr) const
    {
        return nasdaq::read_text(&record[mr.offset], mr.length);
    }
    const char* get_record() const { return record; }
    /***
     * @returns the appendage bytes, or nullptr if there are none
     */
    const char* get_tag_values() const { return appendage_length() > 0 ? tag_values : nullptr; }
    /***
     * Add a numeric optional tag.
     * @returns false, changing nothing, if the tag is already present, unused, or the message has no appendage
     */
    bool add_tag_value(const tag_record::tag_name& tn, int64_t in) {
        char* dest = append_tag(tn);
        if (dest == nullptr)
            return false;
        nasdaq::write_big_endian(dest, tag_records[to_underlying(tn)].length, static_cast<uint64_t>(in));
        return true;
    }
    /***
     * Add a text optional tag. Text longer than the tag is cut off; shorter text is padded with spaces.
     * @returns false, changing nothing, if the tag is already present, unused, or the message has no appendage
     */
    bool add_tag_value(const tag_record::tag_name& tn, std::string_view in) {
        char* dest = append_tag(tn);
        if (dest == nullptr)
            return false;
        nasdaq::write_text(dest, tag_records[to_underlying(tn)].length, in);
        return true;
    }
    /***
     * The tag's text, or an empty view if the tag is not present.
     * Points into this message, so do not keep it longer than the message.
     */
    std::string_view get_tag_value_string(const tag_record::tag_name& tn) const
    {
        const char* tag = find_tag(tn);
        if (tag == nullptr)
            return {};
        return nasdaq::read_text(tag + 2, static_cast<uint8_t>(tag[0]) - 1);
    }
    /***
     * The tag's value, or 0 if the tag is not present. Signed tags, such as PEG_OFFSET, may be negative.
     */
    int64_t get_tag_value_int(const tag_record::tag_name& tn) const
    {
        const char* tag = find_tag(tn);
        if (tag == nullptr)
            return 0;
        size_t len = static_cast<uint8_t>(tag[0]) - 1;
        if (tag_records[to_underlying(tn)].type == message_record::field_type::SIGNED)
            return nasdaq::read_big_endian_signed(tag + 2, len);
        return static_cast<int64_t>(nasdaq::read_big_endian(tag + 2, len));
    }
    protected:
    char record[SIZE];
    char tag_values[MAX_APPENDAGE_LEN] = {};

    private:
    /***
     * @returns how many appendage bytes are in use, never more than the buffer holds
     */
    size_t appendage_length() const {
        if (variable_field_record == nullptr)
            return 0;
        uint64_t sz = get_int(*variable_field_record);
        return sz < MAX_APPENDAGE_LEN ? sz : MAX_APPENDAGE_LEN;
    }
    /***
     * Find a tag in the appendage.
     * Each tag is: a length byte (the value's length + 1), the tag byte, then the value.
     * @returns a pointer to the tag's length byte, or nullptr if not found
     */
    const char* find_tag(const tag_record::tag_name& tn) const {
        if (to_underlying(tn) >= std::size(tag_records))
            return nullptr;
        size_t total = appendage_length();
        size_t pos = 0;
        while (pos + 1 < total)
        {
            uint8_t len = static_cast<uint8_t>(tag_values[pos]);
            if (len == 0 || pos + 1 + len > total)
                return nullptr; // malformed appendage
            if (static_cast<uint8_t>(tag_values[pos + 1]) == to_underlying(tn))
                return &tag_values[pos];
            pos += 1 + len;
        }
        return nullptr;
    }
    /***
     * Append the length and tag bytes of a new tag and update the appendage length field.
     * @returns where to write the tag's value, or nullptr if the tag cannot be added
     */
    char* append_tag(const tag_record::tag_name& tn) {
        if (variable_field_record == nullptr)
            return nullptr;
        size_t index = to_underlying(tn);
        if (index >= std::size(tag_records) || tag_records[index].length == 0)
            return nullptr;
        if (find_tag(tn) != nullptr)
            return nullptr;
        size_t length = tag_records[index].length;
        size_t orig_sz = appendage_length();
        size_t sz = orig_sz + 2 + length;
        if (sz > MAX_APPENDAGE_LEN)
            return nullptr;
        tag_values[orig_sz] = static_cast<char>(length + 1); // add 1 for OptionTag
        tag_values[orig_sz + 1] = static_cast<char>(index);
        set_int(*variable_field_record, sz);
        return &tag_values[orig_sz + 2];
    }
};

/*****
 * Outgoing messages (to NASDAQ)
 */

const static uint8_t ENTER_ORDER_FIXED_LEN = 47; // followed by the optional tags
struct enter_order : public message<ENTER_ORDER_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record SIDE{5, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY{6, 4, message_record::field_type::INTEGER};
    static constexpr message_record SYMBOL{10, 8, message_record::field_type::ALPHA};
    static constexpr message_record PRICE{18, 8, message_record::field_type::PRICE8};
    static constexpr message_record TIME_IN_FORCE{26, 1, message_record::field_type::ALPHA};
    static constexpr message_record DISPLAY{27, 1, message_record::field_type::ALPHA};
    static constexpr message_record CAPACITY{28, 1, message_record::field_type::ALPHA};
    static constexpr message_record INTERMARKET_SWEEP_ELIGIBILITY{29, 1, message_record::field_type::ALPHA};
    static constexpr message_record CROSS_TYPE{30, 1, message_record::field_type::ALPHA};
    static constexpr message_record CI_ORD_ID{31, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{45, 2, message_record::field_type::INTEGER};

    enter_order() : message('O', &APPENDAGE_LENGTH) { }
    enter_order(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    enter_order(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t REPLACE_ORDER_FIXED_LEN = 40; // followed by the optional tags
struct replace_order : public message<REPLACE_ORDER_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORIG_USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record USER_REF_NUM{5, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record QUANTITY{9, 4, message_record::field_type::INTEGER};
    static constexpr message_record PRICE{13, 8, message_record::field_type::PRICE8};
    static constexpr message_record TIME_IN_FORCE{21, 1, message_record::field_type::ALPHA};
    static constexpr message_record DISPLAY{22, 1, message_record::field_type::ALPHA};
    static constexpr message_record INTERMARKET_SWEEP_ELIGIBILITY{23, 1, message_record::field_type::ALPHA};
    static constexpr message_record CI_ORD_ID{24, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{38, 2, message_record::field_type::INTEGER};

    replace_order() : message('U', &APPENDAGE_LENGTH) { }
    replace_order(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    replace_order(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t CANCEL_ORDER_FIXED_LEN = 11; // with the appendage length field; it is optional, so the message may be 9 bytes
struct cancel_order : public message<CANCEL_ORDER_FIXED_LEN, 9> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record QUANTITY{5, 4, message_record::field_type::INTEGER};
    static constexpr message_record APPENDAGE_LENGTH{9, 2, message_record::field_type::INTEGER};

    cancel_order() : message('X', &APPENDAGE_LENGTH) { }
    cancel_order(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    cancel_order(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t MODIFY_ORDER_FIXED_LEN = 12; // with the appendage length field; it is optional, so the message may be 10 bytes
struct modify_order : public message<MODIFY_ORDER_FIXED_LEN, 10> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record SIDE{5, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY{6, 4, message_record::field_type::INTEGER};
    static constexpr message_record APPENDAGE_LENGTH{10, 2, message_record::field_type::INTEGER};

    modify_order() : message('M', &APPENDAGE_LENGTH) { }
    modify_order(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    modify_order(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ACCOUNT_QUERY_FIXED_LEN = 3; // with the appendage length field; it is optional, so the message may be 1 byte
struct account_query : public message<ACCOUNT_QUERY_FIXED_LEN, 1> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{1, 2, message_record::field_type::INTEGER};

    account_query() : message('Q', &APPENDAGE_LENGTH) { }
    account_query(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    account_query(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t MASS_CANCEL_FIXED_LEN = 19; // followed by the optional tags
struct mass_cancel : public message<MASS_CANCEL_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{5, 4, message_record::field_type::ALPHA};
    static constexpr message_record SYMBOL{9, 8, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{17, 2, message_record::field_type::INTEGER};

    mass_cancel() : message('C', &APPENDAGE_LENGTH) { }
    mass_cancel(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    mass_cancel(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t DISABLE_ORDER_ENTRY_FIXED_LEN = 11; // followed by the optional tags
struct disable_order_entry : public message<DISABLE_ORDER_ENTRY_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{5, 4, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{9, 2, message_record::field_type::INTEGER};

    disable_order_entry() : message('D', &APPENDAGE_LENGTH) { }
    disable_order_entry(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    disable_order_entry(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ENABLE_ORDER_ENTRY_FIXED_LEN = 11; // followed by the optional tags
struct enable_order_entry : public message<ENABLE_ORDER_ENTRY_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record USER_REF_NUM{1, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{5, 4, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{9, 2, message_record::field_type::INTEGER};

    enable_order_entry() : message('E', &APPENDAGE_LENGTH) { }
    enable_order_entry(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    enable_order_entry(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

/****
 * Incoming messages (from NASDAQ)
 */

const static uint8_t SYSTEM_EVENT_FIXED_LEN = 10;
struct system_event : public message<SYSTEM_EVENT_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record EVENT_CODE{9, 1, message_record::field_type::ALPHA};

    system_event() : message('S', nullptr) { }
    system_event(const char* in) : message(in, nullptr) {}
    system_event(const char* in, size_t len) : message(in, len, nullptr) {}
};

const static uint8_t ORDER_ACCEPTED_FIXED_LEN = 64; // followed by the optional tags
struct order_accepted : public message<ORDER_ACCEPTED_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record SIDE{13, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY{14, 4, message_record::field_type::INTEGER};
    static constexpr message_record SYMBOL{18, 8, message_record::field_type::ALPHA};
    static constexpr message_record PRICE{26, 8, message_record::field_type::PRICE8};
    static constexpr message_record TIME_IN_FORCE{34, 1, message_record::field_type::ALPHA};
    static constexpr message_record DISPLAY{35, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORDER_REFERENCE_NUMBER{36, 8, message_record::field_type::INTEGER};
    static constexpr message_record CAPACITY{44, 1, message_record::field_type::ALPHA};
    static constexpr message_record INTERMARKET_SWEEP_ELIGIBILITY{45, 1, message_record::field_type::ALPHA};
    static constexpr message_record CROSS_TYPE{46, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORDER_STATE{47, 1, message_record::field_type::ALPHA};
    static constexpr message_record CI_ORD_ID{48, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{62, 2, message_record::field_type::INTEGER};

    order_accepted() : message('A', &APPENDAGE_LENGTH) { }
    order_accepted(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_accepted(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_REPLACED_FIXED_LEN = 68; // followed by the optional tags
struct order_replaced : public message<ORDER_REPLACED_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record ORIG_USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record USER_REF_NUM{13, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record SIDE{17, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY{18, 4, message_record::field_type::INTEGER};
    static constexpr message_record SYMBOL{22, 8, message_record::field_type::ALPHA};
    static constexpr message_record PRICE{30, 8, message_record::field_type::PRICE8};
    static constexpr message_record TIME_IN_FORCE{38, 1, message_record::field_type::ALPHA};
    static constexpr message_record DISPLAY{39, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORDER_REFERENCE_NUMBER{40, 8, message_record::field_type::INTEGER};
    static constexpr message_record CAPACITY{48, 1, message_record::field_type::ALPHA};
    static constexpr message_record INTERMARKET_SWEEP_ELIGIBILITY{49, 1, message_record::field_type::ALPHA};
    static constexpr message_record CROSS_TYPE{50, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORDER_STATE{51, 1, message_record::field_type::ALPHA};
    static constexpr message_record CI_ORD_ID{52, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{66, 2, message_record::field_type::INTEGER};

    order_replaced() : message('U', &APPENDAGE_LENGTH) { }
    order_replaced(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_replaced(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_CANCELED_FIXED_LEN = 20; // with the appendage length field; it is optional, so the message may be 18 bytes
struct order_canceled : public message<ORDER_CANCELED_FIXED_LEN, 18> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record QUANTITY{13, 4, message_record::field_type::INTEGER};
    static constexpr message_record REASON{17, 1, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{18, 2, message_record::field_type::INTEGER};

    order_canceled() : message('C', &APPENDAGE_LENGTH) { }
    order_canceled(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_canceled(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t AIQ_CANCELED_FIXED_LEN = 34; // with the appendage length field; it is optional, so the message may be 32 bytes
struct aiq_canceled : public message<AIQ_CANCELED_FIXED_LEN, 32> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record DECREMENT_SHARES{13, 4, message_record::field_type::INTEGER};
    static constexpr message_record REASON{17, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY_PREVENTED_FROM_TRADING{18, 4, message_record::field_type::INTEGER};
    static constexpr message_record EXECUTION_PRICE{22, 8, message_record::field_type::PRICE8};
    static constexpr message_record LIQUIDITY_FLAG{30, 1, message_record::field_type::ALPHA};
    static constexpr message_record AIQ_STRATEGY{31, 1, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{32, 2, message_record::field_type::INTEGER};

    aiq_canceled() : message('D', &APPENDAGE_LENGTH) { }
    aiq_canceled(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    aiq_canceled(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_EXECUTED_FIXED_LEN = 36; // followed by the optional tags
struct order_executed : public message<ORDER_EXECUTED_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record QUANTITY{13, 4, message_record::field_type::INTEGER};
    static constexpr message_record PRICE{17, 8, message_record::field_type::PRICE8};
    static constexpr message_record LIQUIDITY_FLAG{25, 1, message_record::field_type::ALPHA};
    static constexpr message_record MATCH_NUMBER{26, 8, message_record::field_type::INTEGER};
    static constexpr message_record APPENDAGE_LENGTH{34, 2, message_record::field_type::INTEGER};

    order_executed() : message('E', &APPENDAGE_LENGTH) { }
    order_executed(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_executed(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t BROKEN_TRADE_FIXED_LEN = 38; // with the appendage length field; it is optional, so the message may be 36 bytes
struct broken_trade : public message<BROKEN_TRADE_FIXED_LEN, 36> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record MATCH_NUMBER{13, 8, message_record::field_type::INTEGER};
    static constexpr message_record REASON{21, 1, message_record::field_type::ALPHA};
    static constexpr message_record CI_ORD_ID{22, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{36, 2, message_record::field_type::INTEGER};

    broken_trade() : message('B', &APPENDAGE_LENGTH) { }
    broken_trade(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    broken_trade(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t REJECTED_ORDER_FIXED_LEN = 31; // with the appendage length field; it is optional, so the message may be 29 bytes
struct rejected_order : public message<REJECTED_ORDER_FIXED_LEN, 29> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record REASON{13, 2, message_record::field_type::INTEGER};
    static constexpr message_record CI_ORD_ID{15, 14, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{29, 2, message_record::field_type::INTEGER};

    rejected_order() : message('J', &APPENDAGE_LENGTH) { }
    rejected_order(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    rejected_order(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t CANCEL_PENDING_FIXED_LEN = 15; // with the appendage length field; it is optional, so the message may be 13 bytes
struct cancel_pending : public message<CANCEL_PENDING_FIXED_LEN, 13> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record APPENDAGE_LENGTH{13, 2, message_record::field_type::INTEGER};

    cancel_pending() : message('P', &APPENDAGE_LENGTH) { }
    cancel_pending(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    cancel_pending(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t CANCEL_REJECT_FIXED_LEN = 15; // with the appendage length field; it is optional, so the message may be 13 bytes
struct cancel_reject : public message<CANCEL_REJECT_FIXED_LEN, 13> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record APPENDAGE_LENGTH{13, 2, message_record::field_type::INTEGER};

    cancel_reject() : message('I', &APPENDAGE_LENGTH) { }
    cancel_reject(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    cancel_reject(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_PRIORITY_UPDATE_FIXED_LEN = 32; // with the appendage length field; it is optional, so the message may be 30 bytes
struct order_priority_update : public message<ORDER_PRIORITY_UPDATE_FIXED_LEN, 30> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record PRICE{13, 8, message_record::field_type::PRICE8};
    static constexpr message_record DISPLAY{21, 1, message_record::field_type::ALPHA};
    static constexpr message_record ORDER_REFERENCE_NUMBER{22, 8, message_record::field_type::INTEGER};
    static constexpr message_record APPENDAGE_LENGTH{30, 2, message_record::field_type::INTEGER};

    order_priority_update() : message('T', &APPENDAGE_LENGTH) { }
    order_priority_update(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_priority_update(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_MODIFIED_FIXED_LEN = 20; // with the appendage length field; it is optional, so the message may be 18 bytes
struct order_modified : public message<ORDER_MODIFIED_FIXED_LEN, 18> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record SIDE{13, 1, message_record::field_type::ALPHA};
    static constexpr message_record QUANTITY{14, 4, message_record::field_type::INTEGER};
    static constexpr message_record APPENDAGE_LENGTH{18, 2, message_record::field_type::INTEGER};

    order_modified() : message('M', &APPENDAGE_LENGTH) { }
    order_modified(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_modified(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ORDER_RESTATED_FIXED_LEN = 16; // followed by the optional tags
struct order_restated : public message<ORDER_RESTATED_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record REASON{13, 1, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{14, 2, message_record::field_type::INTEGER};

    order_restated() : message('R', &APPENDAGE_LENGTH) { }
    order_restated(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    order_restated(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ACCOUNT_QUERY_RESPONSE_FIXED_LEN = 15; // with the appendage length field; it is optional, so the message may be 13 bytes
struct account_query_response : public message<ACCOUNT_QUERY_RESPONSE_FIXED_LEN, 13> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record NEXT_USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record APPENDAGE_LENGTH{13, 2, message_record::field_type::INTEGER};

    account_query_response() : message('Q', &APPENDAGE_LENGTH) { }
    account_query_response(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    account_query_response(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t MASS_CANCEL_RESPONSE_FIXED_LEN = 27; // followed by the optional tags
struct mass_cancel_response : public message<MASS_CANCEL_RESPONSE_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{13, 4, message_record::field_type::ALPHA};
    static constexpr message_record SYMBOL{17, 8, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{25, 2, message_record::field_type::INTEGER};

    mass_cancel_response() : message('X', &APPENDAGE_LENGTH) { }
    mass_cancel_response(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    mass_cancel_response(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t DISABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN = 19; // followed by the optional tags
struct disable_order_entry_response : public message<DISABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{13, 4, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{17, 2, message_record::field_type::INTEGER};

    disable_order_entry_response() : message('G', &APPENDAGE_LENGTH) { }
    disable_order_entry_response(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    disable_order_entry_response(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

const static uint8_t ENABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN = 19; // followed by the optional tags
struct enable_order_entry_response : public message<ENABLE_ORDER_ENTRY_RESPONSE_FIXED_LEN> {
    static constexpr message_record MESSAGE_TYPE{0, 1, message_record::field_type::ALPHA};
    static constexpr message_record TIMESTAMP{1, 8, message_record::field_type::INTEGER};
    static constexpr message_record USER_REF_NUM{9, 4, message_record::field_type::USER_REF_NUM};
    static constexpr message_record FIRM{13, 4, message_record::field_type::ALPHA};
    static constexpr message_record APPENDAGE_LENGTH{17, 2, message_record::field_type::INTEGER};

    enable_order_entry_response() : message('K', &APPENDAGE_LENGTH) { }
    enable_order_entry_response(const char* in) : message(in, &APPENDAGE_LENGTH) {}
    enable_order_entry_response(const char* in, size_t len) : message(in, len, &APPENDAGE_LENGTH) {}
};

} // end namespace ouch
