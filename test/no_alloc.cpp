/*****
 * Checks that reading and writing messages never allocates memory.
 * Replaces the global operator new for this test program to count allocations.
 */
#include "itch.h"
#include "ouch.h"
#include <gtest/gtest.h>
#include <atomic>
#include <cstdlib>
#include <new>

namespace {
std::atomic<size_t> allocations{0};
}

// Every form of new that allocates with malloc, and every form of delete that frees with free, is replaced
// together, so that memory is never allocated one way and freed the other (sanitizers report that as an error).
// The aligned forms are left alone: their default new and delete still pair with each other.
namespace {
void* counted_alloc(size_t sz) noexcept
{
    ++allocations;
    return std::malloc(sz == 0 ? 1 : sz);
}
}

void* operator new(size_t sz)
{
    if (void* p = counted_alloc(sz))
        return p;
    throw std::bad_alloc();
}
void* operator new[](size_t sz)
{
    if (void* p = counted_alloc(sz))
        return p;
    throw std::bad_alloc();
}
void* operator new(size_t sz, const std::nothrow_t&) noexcept { return counted_alloc(sz); }
void* operator new[](size_t sz, const std::nothrow_t&) noexcept { return counted_alloc(sz); }

void operator delete(void* p) noexcept { std::free(p); }
void operator delete[](void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }
void operator delete[](void* p, size_t) noexcept { std::free(p); }
void operator delete(void* p, const std::nothrow_t&) noexcept { std::free(p); }
void operator delete[](void* p, const std::nothrow_t&) noexcept { std::free(p); }

TEST(noAlloc, itch)
{
    const uint8_t arr[] = { 'S', 0x00, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 'O'};
    size_t before = allocations.load();
    int64_t sum = 0;
    {
        itch::system_event parsed(arr);
        sum += parsed.get_int(parsed.TIMESTAMP);
        sum += parsed.get_string(parsed.EVENT_CODE).size();

        itch::stock_directory dir(1, 2, 3, "AAPL", 'Q', 'N', 100, 'N', 'C', "Z", 'P', 'N', 'N', '1', 'N', 0, 'N');
        dir.set_string(dir.STOCK, "MSFT");
        sum += dir.get_string(dir.STOCK).size();
        itch::add_order_with_mpid order;
        sum += order.attribution().size();
    }
    EXPECT_EQ(allocations.load() - before, 0u);
    EXPECT_GT(sum, 0);
}

TEST(noAlloc, ouch)
{
    size_t before = allocations.load();
    int64_t sum = 0;
    {
        ouch::enter_order msg;
        msg.set_string(msg.SYMBOL, "AAPL");
        msg.set_int(msg.QUANTITY, 100);
        msg.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");
        msg.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 100);
        ouch::enter_order copy(msg);
        sum += copy.get_tag_value_int(ouch::tag_record::tag_name::MIN_QTY);
        sum += copy.get_tag_value_string(ouch::tag_record::tag_name::FIRM).size();
        sum += copy.get_string(copy.SYMBOL).size();

        ouch::enter_order received(msg.get_record());
        received.set_tag_values(msg.get_tag_values());
        sum += received.get_int(received.QUANTITY);
    }
    EXPECT_EQ(allocations.load() - before, 0u);
    EXPECT_GT(sum, 0);
}
