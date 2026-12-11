# nasdaq_itch_ouch

[![CI](https://github.com/jmjatlanta/nasdaq_itch_ouch/actions/workflows/ci.yml/badge.svg)](https://github.com/jmjatlanta/nasdaq_itch_ouch/actions/workflows/ci.yml)
[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![C++17](https://img.shields.io/badge/C%2B%2B-17-blue.svg)

Header-only C++17 messages for NASDAQ's binary trading protocols:

- **ITCH 5.0**, the market data feed: every order added, executed, cancelled or deleted on the exchange.
- **OUCH 5.0**, order entry: sending orders to the exchange and reading its replies.

Each message is a fixed-size object that reads and writes its fields in place. Decoding a message
never allocates memory, which matters on a feed that carries hundreds of millions of messages a day.
The SoupBinTCP 4.0 session layer that carries these messages comes from
[soupbincpp](https://github.com/jmjatlanta/soupbincpp), included as a submodule.

- **No heap allocation.** Messages hold their bytes in a fixed array, OUCH optional tags use a fixed
  buffer sized for every tag, and text comes back as a `std::string_view` into the message. A test
  counts allocations to keep it that way.
- **Follows the specs on the details:** big-endian integers (including ITCH's 6 byte timestamps),
  signed OUCH tags, and text left-justified and padded with spaces.
- **Fast:** decodes a full trading day, 268.7 million messages in an 8.3 GB file, in about 3 seconds
  on an Apple M3 Max: 90 million messages a second. See [Performance](#performance).
- **Tested on real data:** given NASDAQ's sample file of a full trading day, the test suite reads
  all 268.7 million messages and checks every message's type and length.
- **CI** builds with GCC, Clang and Apple Clang, warnings as errors, and runs the tests under
  AddressSanitizer and UndefinedBehaviorSanitizer.

## Contents

- [Quick start](#quick-start)
- [Reading ITCH](#reading-itch)
- [Sending an OUCH order](#sending-an-ouch-order)
- [Things to know](#things-to-know)
- [Performance](#performance)
- [Supported messages](#supported-messages)
- [Using it in your project](#using-it-in-your-project)
- [Building and testing](#building-and-testing)

## Quick start

Requirements: a C++17 compiler, CMake 3.25 or newer, and Boost 1.83 or newer (headers only, used by
soupbincpp). GoogleTest is downloaded automatically.

```sh
git clone --recurse-submodules https://github.com/jmjatlanta/nasdaq_itch_ouch.git
cd nasdaq_itch_ouch
cmake --preset release -DITCH_DOWNLOAD_SAMPLE=OFF
cmake --build --preset release
ctest --preset release
./build/release/itch_feed
```

`-DITCH_DOWNLOAD_SAMPLE=OFF` skips the test that reads NASDAQ's sample day. Leave it out to have the
build download the file once (about 3.5 GB, 8.25 GB unpacked) to `test/test_resources/`. It's
kept there, outside the build directory, for later builds.

## Reading ITCH

Every ITCH message starts with a one-byte type. Construct the matching message from the bytes, then
read its fields. This is shortened from [`examples/itch_feed.cpp`](examples/itch_feed.cpp), which
CI builds and runs:

```cpp
#include "itch.h"

void handle(const uint8_t* bytes)
{
    switch (bytes[0])
    {
        case 'A': {
            itch::add_order msg(bytes);
            int64_t order_number = msg.get_int(msg.ORDER_REFERENCE_NUMBER);
            int64_t shares = msg.get_int(msg.SHARES);
            std::string_view stock = msg.get_string(msg.STOCK); // "AAPL", without the padding
            double price = msg.get_int(msg.PRICE) / 10000.0;    // 4 implied decimal places
            bool buy = msg.get_string(msg.BUY_SELL_INDICATOR) == "B";
            // ...
            break;
        }
        case 'E': {
            itch::order_executed msg(bytes);
            // msg.get_int(msg.EXECUTED_SHARES) ...
            break;
        }
        // ...
    }
}
```

NASDAQ's daily files put the length of each message in 2 big-endian bytes before it.
`itch::file_reader`, in `itch_file_reader.h`, reads such a file in large blocks and hands out each
message in place:

```cpp
#include "itch_file_reader.h"

itch::file_reader reader("12302019.NASDAQ_ITCH50");
while (const uint8_t* bytes = reader.next())
    handle(bytes);
```

Give `itch_feed` the path of an ITCH 5.0 file and it counts every message in it this way.

```text
$ ./build/release/itch_feed
09:30:00.000000000  system event Q
09:30:00.000000001  stock AAPL has locate code 13, round lot 100
09:30:00.000000002  order 1001: buy 300 AAPL at $192.5
09:30:00.000000003  order 1001: 100 shares executed
09:30:00.000000004  order 1001: deleted
```

## Sending an OUCH order

Set the fields of an order, add any optional tags, and send its bytes: the fixed part followed by
the appendage of tags. Reading a reply works the other way round. Shortened from
[`examples/ouch_order.cpp`](examples/ouch_order.cpp):

```cpp
#include "ouch.h"

ouch::enter_order order;
order.set_int(order.USER_REF_NUM, 1);
order.set_string(order.SIDE, "B");
order.set_int(order.QUANTITY, 100);
order.set_string(order.SYMBOL, "AAPL");
order.set_int(order.PRICE, 1925000);                            // $192.50
order.set_string(order.CI_ORD_ID, "MY-ORDER-1");
order.add_tag_value(ouch::tag_record::tag_name::FIRM, "ABCD");  // optional tags
order.add_tag_value(ouch::tag_record::tag_name::MIN_QTY, 100);

// the bytes to send
char bytes[ouch::ENTER_ORDER_FIXED_LEN + ouch::MAX_APPENDAGE_LEN];
size_t length = order.write_to(bytes, sizeof(bytes));

// reading the exchange's reply from the bytes received, tags included
const char* received = /* the bytes from the exchange */;
size_t received_length = /* how many there are */;
ouch::order_accepted accepted(received, received_length);
int64_t exchange_order_number = accepted.get_int(accepted.ORDER_REFERENCE_NUMBER);
```

In a real application these bytes travel inside SoupBinTCP packets: orders go out as unsequenced
data and the exchange's replies come back as sequenced data. See
[soupbincpp](https://github.com/jmjatlanta/soupbincpp) for the session layer.

## Things to know

- **Fields.** Each message type names its fields as constants, such as `itch::add_order::SHARES`.
  `get_int`/`set_int` read and write integers, and `get_string`/`set_string` read and write text.
  `get_record()` gives the raw bytes and `get_size()` their length.
- **Integers** are big-endian on the wire and returned as `int64_t`. ITCH timestamps are 6 bytes:
  nanoseconds since midnight. Prices are fixed-point; ITCH prices have 4 implied decimal places.
- **Text** is returned as a `std::string_view` that points into the message, so it is only valid
  while the message is. Trailing padding is dropped, so a field holding only spaces reads as empty.
  Writing pads with spaces, and cuts off text too long for the field.
- **Building from bytes.** ITCH messages copy their fixed size from the pointer given, so the buffer
  must hold at least that many bytes. OUCH messages take the number of bytes received as well, and
  read the tags that follow the fixed part; check it is at least the message's `MIN_LENGTH` first.
- **OUCH lengths.** Most OUCH messages that carry tags may leave out their appendage length field
  when there are none, so they arrive in two sizes: `MIN_LENGTH` without it, or `FIXED_LENGTH` and
  then the tags. `wire_length()` and `write_to()` leave the field out when there are no tags.
- **OUCH tags** may each appear once. `add_tag_value` returns `false`, changing nothing, for a tag
  already present, an unused tag number, or a message that carries no tags. `set_tag_values`
  returns `false` for an appendage longer than any valid one. A tag that isn't present reads as 0
  or empty.
- **Size.** Every OUCH message object includes a 131 byte buffer for optional tags: room for every
  tag once.

## Performance

`itch_bench` reads NASDAQ's sample day (268,744,780 messages, 8.25 GB) and decodes every message the
way a market data consumer would. Medians of 5 runs on an Apple M3 Max, with the file in the
operating system's cache:

| | Whole file | Messages per second | Per message |
|---|---|---|---|
| `std::ifstream`, two reads per message | 7.73 s | 34.8 million | 28.7 ns |
| `itch::file_reader` | 2.98 s | 90.2 million | 11.1 ns |
| Decoding only, from memory | | 110.6 million | 9.0 ns |

[How it got there](docs/itch-performance.md): profiling, a block reader and branchless text fields
took the whole file from 8.25 s to 2.98 s. To measure it yourself:

```sh
cmake --preset release && cmake --build --preset release
./build/release/itch_bench test/test_resources/12302019.NASDAQ_ITCH50
```

## Supported messages

<details>
<summary><b>ITCH 5.0</b>: 23 message types</summary>

| Type | Message | Type | Message |
|---|---|---|---|
| `S` | `system_event` | `E` | `order_executed` |
| `R` | `stock_directory` | `C` | `order_executed_with_price` |
| `H` | `stock_trading_action` | `X` | `order_cancel` |
| `Y` | `reg_sho_restriction` | `D` | `order_delete` |
| `L` | `market_participant_position` | `U` | `order_replace` |
| `V` | `mwcp_decline_level` | `P` | `trade` |
| `W` | `mwcp_status` | `Q` | `cross_trade` |
| `K` | `ipo_quoting_period_update` | `B` | `broken_trade` |
| `J` | `luld_auction_collar` | `I` | `noii` |
| `h` | `operational_halt` | `N` | `rpii` |
| `A` | `add_order` | `O` | `direct_listing_with_capital_raise_price_discovery` |
| `F` | `add_order_with_mpid` | | |

</details>

<details>
<summary><b>OUCH 5.0</b>: 25 message types and 26 optional tags</summary>

To the exchange:

| Type | Message |
|---|---|
| `O` | `enter_order` |
| `U` | `replace_order` |
| `X` | `cancel_order` |
| `M` | `modify_order` |
| `Q` | `account_query` |
| `C` | `mass_cancel` |
| `D` | `disable_order_entry` |
| `E` | `enable_order_entry` |

From the exchange:

| Type | Message | Type | Message |
|---|---|---|---|
| `S` | `system_event` | `B` | `broken_trade` |
| `A` | `order_accepted` | `J` | `rejected_order` |
| `U` | `order_replaced` | `P` | `cancel_pending` |
| `C` | `order_canceled` | `I` | `cancel_reject` |
| `D` | `aiq_canceled` | `T` | `order_priority_update` |
| `E` | `order_executed` | `M` | `order_modified` |
| `R` | `order_restated` | `Q` | `account_query_response` |
| `X` | `mass_cancel_response` | `G` | `disable_order_entry_response` |
| | | `K` | `enable_order_entry_response` |

Optional tags (`ouch::tag_record::tag_name`): `SECONDARY_ORD_REF_NUM`, `FIRM`, `MIN_QTY`,
`CUSTOMER_TYPE`, `MAX_FLOOR`, `PRICE_TYPE`, `PEG_OFFSET`, `DISCRETION_PRICE`,
`DISCRETION_PRICE_TYPE`, `DISCRETION_PEG_OFFSET`, `POST_ONLY`, `RANDOM_RESERVES`, `ROUTE`,
`EXPIRE_TIME`, `TRADE_NOW`, `HANDLE_INST`, `BBO_WEIGHT_INDICATOR`, `DISPLAY_QUANTITY`,
`DISPLAY_PRICE`, `GROUP_ID`, `SHARES_LOCATED`, `LOCATE_BROKER`, `SIDE`, `USER_REF_IDX`,
`AIQ_STRATEGY` and `AIQ_GROUP_ID`.

</details>

Specifications: [ITCH 5.0](https://www.nasdaqtrader.com/content/technicalsupport/specifications/dataproducts/NQTVITCHspecification.pdf),
[OUCH 5.0](https://www.nasdaqtrader.com/content/technicalsupport/specifications/TradingProducts/Ouch5.0.pdf).
NASDAQ publishes [sample ITCH files](https://emi.nasdaq.com/ITCH/Nasdaq%20ITCH/) of full trading days.

## Using it in your project

The messages are header-only. `itch.h`, `ouch.h` and `byte_order.h` in `include/` need nothing but
the standard library, so you can copy them into your project. To use the SoupBinTCP library too,
add this repository with CMake and link its target:

```cmake
include(FetchContent)
FetchContent_Declare(nasdaq_itch_ouch
    GIT_REPOSITORY https://github.com/jmjatlanta/nasdaq_itch_ouch.git
    GIT_TAG main)
FetchContent_MakeAvailable(nasdaq_itch_ouch)

target_link_libraries(my_app PRIVATE nasdaq_itch_ouch::nasdaq_itch_ouch)
```

`nasdaq_itch_ouch::nasdaq_itch_ouch` brings the ITCH and OUCH headers and `soupbincpp::soupbincpp`.
Tests and examples are not built when the project is included this way, and its warning flags are
not passed on to your code.

## Building and testing

The project uses CMake presets:

```sh
cmake --preset debug          # or release, asan
cmake --build --preset debug
ctest --preset debug
```

| Preset | What it builds |
|---|---|
| `debug` / `release` | The normal builds |
| `asan` | Debug with AddressSanitizer and UndefinedBehaviorSanitizer |

| Option | Default | Meaning |
|---|---|---|
| `NASDAQ_BUILD_TESTS` | ON when top level | Build the GoogleTest suite |
| `NASDAQ_BUILD_EXAMPLES` | ON when top level | Build the examples, and run them as tests |
| `NASDAQ_BUILD_BENCHMARKS` | ON when top level | Build `itch_bench` |
| `NASDAQ_WARNINGS_AS_ERRORS` | OFF | Turn `-Wall -Wextra -Wpedantic` warnings into errors (CI turns it on) |
| `NASDAQ_SANITIZER` | empty | Sanitizers to build with, e.g. `address,undefined` |
| `ITCH_DOWNLOAD_SAMPLE` | ON | Download NASDAQ's sample day for `itch.parseFile` if it is missing |
| `ITCH_SAMPLE_FILE` | `test/test_resources/12302019.NASDAQ_ITCH50` | Where the sample file is, or is downloaded to |

The tests check reading and writing every kind of field, the byte layout of messages, OUCH tags
(including copying messages, refused tags and oversized appendages), and that no operation
allocates memory. `itch.parseFile` reads the whole sample day. Without the sample file it is
skipped, not failed.

## License

[MIT](LICENSE)
