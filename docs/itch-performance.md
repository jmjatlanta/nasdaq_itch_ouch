# Decoding a day of NASDAQ market data 2.8× faster: a measured walk-through

[nasdaq_itch_ouch](https://github.com/jmjatlanta/nasdaq_itch_ouch) is a header-only C++17 library for
NASDAQ's binary trading protocols: ITCH 5.0, the market data feed, and OUCH 5.0, order entry. This
article follows one performance pass on its ITCH side, from a measured baseline through two changes,
each measured the same way.

The result: reading and decoding a full trading day went from **8.25 s to 2.98 s**, from 32.6 million
to 90.2 million messages a second. Both changes are small and self-contained, and a third idea that
looked promising made no difference at all.

## The data and the workload

NASDAQ publishes sample files of real trading days. The one used here, `12302019.NASDAQ_ITCH50`, holds
all of December 30, 2019: **268,744,780 messages in 8,251,407,909 bytes**. Each message in the file
starts with its length, a 2-byte big-endian integer. The first byte of the message gives its type.

The benchmark, [`bench/itch_bench.cpp`](https://github.com/jmjatlanta/nasdaq_itch_ouch/blob/main/bench/itch_bench.cpp),
decodes every message the way a market data consumer would. It switches on the type and reads the
fields that matter:

- **Orders added, executed, canceled, deleted and replaced:** shares, prices, order numbers, stock
  symbols and timestamps.
- **Trades, cross trades and imbalance messages:** shares, prices, match numbers and symbols.
- **The stock directory:** locate codes, round lots and symbols.

It adds up the shares and the dollar value, and mixes every other field it reads into a checksum.
That has two uses: the compiler can't skip work whose result is printed, and every version of the
code must print the same checksum. The checksum didn't change across any step below, so the
decoded data didn't either.

The benchmark makes three measurements:

| Measurement | What it times |
|---|---|
| **ifstream** | The whole file, read with `std::ifstream`: one read for each message's length, one for its bytes. |
| **reader** | The whole file, read with the library's block reader (added in iteration 1). |
| **memory** | Decoding only: the first 1 GiB of the file (34 million messages) is loaded first, so no file reading is timed. |

Each is run 5 times, and the tables show the median. The runs varied by less than 1%. Every
whole-file run after the first finds the file in the operating system's cache, so the numbers
measure this code, not the SSD. The setup:

- Apple M3 Max with 36 GB of memory, on macOS 26.7.
- Apple Clang 21 at `-O3`, with libc++.

## Baseline

The library models each message as a fixed-size object. Its constructor copies the message's bytes
from a pointer, and named field descriptors give each field's offset, length and type:

```cpp
case 'A': {
    itch::add_order msg(bytes);
    uint64_t shares = msg.get_int(msg.SHARES);
    t.shares_added += shares;
    t.notional += shares * msg.get_int(msg.PRICE);
    mix(t, msg.get_int(msg.TIMESTAMP) + msg.get_int(msg.ORDER_REFERENCE_NUMBER));
    mix_text(t, msg.get_string(msg.STOCK));
    ...
```

Reading the file the straightforward way:

```cpp
std::ifstream in(path, std::ios::binary);
uint8_t length_bytes[2];
std::vector<uint8_t> buffer(UINT16_MAX);
while (in.read(reinterpret_cast<char*>(length_bytes), 2))
{
    size_t length = nasdaq::read_big_endian(length_bytes, 2);
    if (!in.read(reinterpret_cast<char*>(buffer.data()), length))
        break;
    decode(buffer.data(), t);
}
```

| Measurement | Time | Messages per second | Per message |
|---|---|---|---|
| Whole file (ifstream) | 8.25 s | 32.6 million | 30.7 ns |
| Decoding only (memory) | 0.386 s | 88.3 million | 11.3 ns |

Decoding alone takes 11.3 ns per message, but the whole file takes 30.7 ns per message. So about
two thirds of the time goes to getting the bytes, not decoding them. A profile of the whole-file run
(macOS `sample`, 3,883 samples, grouped by the function at the top of the stack) agrees:

| Where the time went | Share |
|---|---|
| `std::istream` machinery: `sentry`, `xsgetn`, `read`, `clear`, and `memmove` copying out of the stream's buffer | 61% |
| The kernel's `read` | 14% |
| Decoding, including `memchr` | 24% |

`ifstream` buffers internally, so the kernel calls are not per message. The cost is everything
around them: 537 million calls to `istream::read`, each building a `sentry` object, checking stream
state, and copying from the stream's buffer into the caller's.

## Iteration 1: a block reader

The fix is to stop asking for one message at a time. The library gained
[`itch::file_reader`](https://github.com/jmjatlanta/nasdaq_itch_ouch/blob/main/include/itch_file_reader.h):

1. It reads the file in 1 MiB blocks, with C stdio buffering turned off so the bytes aren't copied
   twice.
2. It hands out each message as a pointer into its own buffer.
3. When a message runs past the end of the block, it moves the leftover bytes to the front of the
   buffer and reads the next block after them.

The buffer is allocated once, when the reader is made. After that, reading allocates nothing. Almost
every byte is copied once, from the kernel into the buffer; only a message split across two blocks is
moved again.

```cpp
const uint8_t* next(size_t* length = nullptr)
{
    if (end - pos < 2 && !refill(2))
        return nullptr;
    size_t message_length = nasdaq::read_big_endian(&buffer[pos], 2);
    if (end - pos < 2 + message_length && !refill(2 + message_length))
        return nullptr;
    const uint8_t* message = &buffer[pos + 2];
    pos += 2 + message_length;
    if (length != nullptr)
        *length = message_length;
    return message;
}
```

Using it is a two-line loop:

```cpp
itch::file_reader reader(path);
while (const uint8_t* bytes = reader.next())
    decode(bytes, t);
```

The tests cover a buffer of the smallest allowed size, so that thousands of messages are split
between two blocks. They also cover a file cut off partway through a message, an empty file and a
missing file.

| Measurement | Before | After | Change |
|---|---|---|---|
| Whole file | 8.25 s (ifstream) | **3.64 s** (reader) | **2.27× faster** |
| Messages per second | 32.6 million | 73.8 million | |
| Per message | 30.7 ns | 13.5 ns | |
| Decoding only | 11.3 ns | 11.7 ns | unchanged¹ |

¹ This change didn't touch decoding. Differences of a few percent like this one come from where
the compiler happens to place code and data.

The whole file now costs 13.5 ns per message, close to the 11.7 ns of decoding alone. Profiling
again (2,303 samples) shows the new balance:

| Where the time went | Share |
|---|---|
| Decoding, which now includes the inlined reader | 77% |
| The kernel's `read` | 13% |
| `memchr` | 6% |

So the next target is decoding itself.

## What didn't help: avoiding the copy

The obvious suspect in decoding was the copy: each message object copies its bytes from the buffer
before any field is read. A "zero-copy view" that reads fields straight from the buffer seemed the
natural fix.

A quick prototype compared the two on the same 34 million messages from memory:

| Version | Per message |
|---|---|
| Copy into a message object | 9.52 ns |
| Read fields in place | 9.54 ns |

There was no difference. The message objects never leave the function that makes them, so after
inlining the compiler removes the copy and reads straight from the buffer anyway. That would have
been a new API and new code for nothing. Measuring before building saved the work.

## Iteration 2: text fields without branches

To find the real cost, the prototype timed the decoding loop with parts of the work removed:

| Work per message | Cost |
|---|---|
| Walking the length-prefixed messages and reading the type byte | 2.1 ns |
| Reading the integer fields | 2.8 ns |
| Reading the 6-byte timestamp (the compiler already handles it well) | ~0 ns |
| **Reading one 8-byte stock symbol** | **~4.3 ns** |

The stock symbol is only read in some message types, yet it cost as much as all the integer fields.
NASDAQ pads text fields on the right with spaces, and the library returns them as a
`std::string_view` without the padding. It also stops at a NUL, for data padded with NULs. The
original code:

```cpp
inline std::string_view read_text(const void* src, size_t len) noexcept {
    const char* p = static_cast<const char*>(src);
    const void* nul = memchr(p, 0, len);
    size_t n = nul != nullptr ? static_cast<size_t>(static_cast<const char*>(nul) - p) : len;
    while (n > 0 && p[n - 1] == ' ')
        --n;
    return std::string_view(p, n);
}
```

There are two costs here:

- **The `memchr` call.** It's a call into the C library, built for long strings, made for 8 bytes.
- **The loop that drops trailing spaces.** It runs a different number of times for "A", "AAPL" and
  "GOOGL", so the processor mispredicts its exit branch all the time. Symbol lengths vary from one
  message to the next.

Almost every ITCH and OUCH text field is 8 bytes or shorter: symbols, MPIDs, firms and one-character
flags. Eight bytes fit in one 64-bit integer, so every byte can be tested at once:

```cpp
// the high bit of each byte of x that is not zero, with no carry from one byte to the next
constexpr uint64_t nonzero_bytes(uint64_t x) noexcept {
    constexpr uint64_t low7 = 0x7F7F7F7F7F7F7F7Full;
    return (((x & low7) + low7) | x) & ~low7;
}

inline size_t text_length_short(const char* p, size_t len) noexcept {
    uint64_t bytes = 0;
    memcpy(&bytes, p, len);                                  // byte i is in bits 8i..8i+7
    uint64_t not_nul = nonzero_bytes(bytes);
    uint64_t not_space = nonzero_bytes(bytes ^ 0x2020202020202020ull);
    uint64_t nuls = ~not_nul & 0x8080808080808080ull;
    uint64_t before_first_nul = nuls != 0 ? (nuls & (0 - nuls)) - 1 : ~uint64_t{0};
    uint64_t in_field = len >= 8 ? ~uint64_t{0} : (uint64_t{1} << (8 * len)) - 1;
    uint64_t text = not_nul & not_space & before_first_nul & in_field;
    if (text == 0)
        return 0;
    return 8 - static_cast<size_t>(__builtin_clzll(text)) / 8;   // ends after the highest text byte
}
```

How it works:

1. `nonzero_bytes` sets the high bit of every byte that isn't zero. XOR-ing with `0x20…20` first
   turns spaces into zeros, so the same function also finds the bytes that aren't spaces.
2. `nuls & -nuls` isolates the first NUL, and subtracting 1 gives a mask of every byte before it.
3. ANDing the masks together leaves one bit per byte of real text.
4. A single count-leading-zeros instruction finds the last such byte, which is where the text ends.

The only branch left, `text == 0`, is taken only for empty fields. The full version also keeps the
old loop for fields longer than 8 bytes, and byte-swaps on big-endian machines.

Bit tricks are easy to get subtly wrong, so the test suite checks the new version against the old
algorithm on *every* string of 0 to 8 bytes made from `'A'`, `' '`, `'\0'` and `'z'`. That covers
all orders of text, padding and NULs: 87,381 cases. It runs in the normal tests and under
AddressSanitizer and UndefinedBehaviorSanitizer.

| Measurement | Before | After | Change |
|---|---|---|---|
| Whole file (reader) | 3.64 s | **2.98 s** | **1.22× faster** |
| Messages per second | 73.8 million | 90.2 million | |
| Per message | 13.5 ns | 11.1 ns | |
| Decoding only | 11.7 ns | **9.0 ns** | **1.29× faster** |

The `ifstream` measurement improved too, by 1.9 ns per message: 8.22 s to 7.73 s. It uses the same
decoding, so the two improvements add up.

## Summary

| Step | Whole file | Messages per second | Per message | Decoding only |
|---|---|---|---|---|
| Baseline: `ifstream`, `memchr` text | 8.25 s | 32.6 million | 30.7 ns | 11.3 ns |
| 1: block reader | 3.64 s | 73.8 million | 13.5 ns | 11.7 ns |
| 2: branchless text | **2.98 s** | **90.2 million** | **11.1 ns** | **9.0 ns** |

From the start: **2.77× faster** reading a whole day, and 1.25× faster decoding alone. Counting every
message in the file now takes 1.5 s, down from 7 s.

What made the difference was measuring first, every time:

- **The profile pointed at the reader.** Most of the time was going to the stream library, not to
  decoding, so a decoding fix couldn't have done much until the reader was fixed.
- **A prototype ruled out the copy.** It would have been the obvious fix, and it saved nothing.
- **Timing the work piece by piece found the text fields.** The real cost was 8-byte text fields,
  not the integers or the odd-sized timestamps that looked more likely.

## Caveats

- **One machine.** These are numbers from one Apple Silicon machine with libc++. Other standard
  libraries implement `ifstream` differently, so the baseline will vary more across systems than
  the block reader will.
- **Warm cache.** All whole-file runs read from the operating system's cache. Reading from disk
  wasn't measured, and from a cold cache the disk sets the pace.
- **One thread.** The benchmark decodes on one thread, as a single feed handler would.

## What's next

At 11.1 ns per message for the whole file against 9.0 ns for decoding alone, getting the bytes
costs about 2 ns per message. Decoding itself is the bigger share. Candidates for the next pass,
not yet measured:

- **The switch on the message type.** The type changes unpredictably from one message to the next,
  so the branch on it is hard for the processor to predict.
- **Memory-mapping the file**, instead of reading it into a buffer.

## Reproduce it

```sh
git clone --recurse-submodules https://github.com/jmjatlanta/nasdaq_itch_ouch.git
cd nasdaq_itch_ouch
cmake --preset release && cmake --build --preset release
# get the sample day from https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/ (the test build can download it)
./build/release/itch_bench test/test_resources/12302019.NASDAQ_ITCH50
```

The `ifstream` and `reader` lines are the whole-file measurements, and `memory` is decoding alone.
