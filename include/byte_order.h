#pragma once
/*****
 * Helpers shared by the ITCH and OUCH messages for reading and writing fields in place.
 * NASDAQ sends integers big-endian. None of these allocate memory.
 */
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>
#include <type_traits>

namespace nasdaq {

template <typename T>
constexpr T swap_endian_bytes(T value) noexcept {
    static_assert(std::is_integral_v<T> && !std::is_same_v<T, bool>,
                  "byteswap can only be used with integral types (excluding bool)");

    T result = 0;
    for (size_t i = 0; i < sizeof(T); ++i) {
        result |= ((value >> (i * 8)) & 0xFF) << ((sizeof(T) - 1 - i) * 8);
    }
    return result;
}

/***
 * Read an unsigned big-endian integer of 1 to 8 bytes.
 * Copies through memcpy instead of casting the pointer, so it is safe at any alignment.
 */
inline uint64_t read_big_endian(const void* src, size_t len) noexcept {
    switch (len) {
        case 2: { uint16_t v; memcpy(&v, src, 2); return swap_endian_bytes(v); }
        case 4: { uint32_t v; memcpy(&v, src, 4); return swap_endian_bytes(v); }
        case 8: { uint64_t v; memcpy(&v, src, 8); return swap_endian_bytes(v); }
        default: break;
    }
    // other sizes, such as the 6 byte ITCH timestamp
    const auto* p = static_cast<const uint8_t*>(src);
    uint64_t v = 0;
    for (size_t i = 0; i < len && i < 8; ++i)
        v = (v << 8) | p[i];
    return v;
}

/***
 * Read a signed (two's complement) big-endian integer of 1 to 8 bytes.
 */
inline int64_t read_big_endian_signed(const void* src, size_t len) noexcept {
    uint64_t v = read_big_endian(src, len);
    if (len > 0 && len < 8 && (v >> (len * 8 - 1)) & 1)
        v |= ~uint64_t{0} << (len * 8); // extend the sign bit
    return static_cast<int64_t>(v);
}

/***
 * Write the low len bytes (1 to 8) of value as a big-endian integer.
 * Negative values are written as two's complement, so this serves signed fields too.
 */
inline void write_big_endian(void* dst, size_t len, uint64_t value) noexcept {
    switch (len) {
        case 2: { uint16_t v = swap_endian_bytes(static_cast<uint16_t>(value)); memcpy(dst, &v, 2); return; }
        case 4: { uint32_t v = swap_endian_bytes(static_cast<uint32_t>(value)); memcpy(dst, &v, 4); return; }
        case 8: { uint64_t v = swap_endian_bytes(value); memcpy(dst, &v, 8); return; }
        default: break;
    }
    auto* p = static_cast<uint8_t*>(dst);
    for (size_t i = (len < 8 ? len : 8); i-- > 0; ) {
        p[i] = static_cast<uint8_t>(value);
        value >>= 8;
    }
}

/***
 * View a text field in place, without its padding.
 * NASDAQ left-justifies text and pads it on the right with spaces, so trailing spaces are dropped:
 * a field of only spaces reads as empty. Reading also stops at a NUL, for data padded with NULs.
 * The view points into the message, so it is only valid while the message is.
 */
inline std::string_view read_text(const void* src, size_t len) noexcept {
    const char* p = static_cast<const char*>(src);
    const void* nul = memchr(p, 0, len);
    size_t n = nul != nullptr ? static_cast<size_t>(static_cast<const char*>(nul) - p) : len;
    while (n > 0 && p[n - 1] == ' ')
        --n;
    return std::string_view(p, n);
}

/***
 * Write a text field: left-justified, copying at most len bytes, and padding the rest with spaces.
 */
inline void write_text(void* dst, size_t len, std::string_view in) noexcept {
    size_t n = std::min(len, in.size());
    memcpy(dst, in.data(), n);
    memset(static_cast<char*>(dst) + n, ' ', len - n);
}

} // namespace nasdaq
