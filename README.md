# Order Book Engine (C++20)

A Limit Order Book matching engine written in C++20 with no external dependencies. Supports price-time (FIFO) matching, O(1) order cancellation, Limit/Market/IOC/FOK order types, in-place order modification, and L1/L2 market data queries.

## Features

- **Order Types**: `Limit` (GTC), `Market`, `IOC` (Immediate-Or-Cancel), and `FOK` (Fill-Or-Kill).
- **O(1) Cancellation**: `order_map_` stores direct iterators into both the price level map and the FIFO list, so canceling an order does not search the price tree.
- **Order Modification (`modifyOrder`)**: Reducing quantity at the same price updates in place and keeps FIFO queue position. Changing price or increasing quantity cancels and re-submits the order.
- **Market Data**: `bestBid()`, `bestAsk()`, `spread()`, `getOrder()`, and `getDepth()` using cached per-level volume.
- **Reusable Trade Buffer**: `addOrder(order, trades_out)` writes into a caller-provided `std::vector<Trade>` to avoid per-order allocations on the hot path.
- **CLI & Tests**: Interactive command-line interface (`--interactive`), demo mode, benchmark binary, and CTest unit test suite.

## Architecture

```text
               +-----------------------------------------------+
               |                   order_map_                  |
               |   std::unordered_map<OrderId, OrderLocation>  |
               +----------------------+------------------------+
                                      |
                         Direct Iterators (O(1) lookup)
                                      |
                                      v
 +-----------------------------------------------------------------------------+
 |                  bids_ (std::greater) / asks_ (std::less)                   |
 |                 std::map<Price, PriceLevel, Comparator>                     |
 +-------------+-------------------+-------------------------------------------+
 | Price Level | Cached Total Qty  | FIFO Queue (std::list<Order>)             |
 +-------------+-------------------+-------------------------------------------+
 |   $105      | 60                | [Order #2: qty 10] -> [Order #4: qty 50]  |
 |   $100      | 25                | [Order #1: qty 25]                        |
 +-------------+-------------------+-------------------------------------------+
```

### Complexity

| Operation | Complexity | Notes |
| --- | --- | --- |
| `addOrder()` (resting) | `O(log P)` | `P` = active price levels |
| `addOrder()` (matching) | `O(M + L)` | `M` = matched orders, `L` = levels cleared |
| `cancelOrder()` | `O(1)` amortized | Direct iterator erase from list and map |
| `modifyOrder()` (qty down) | `O(1)` | In-place update, keeps FIFO priority |
| `modifyOrder()` (price/qty up) | `O(log P + M)` | Cancels and re-enters matching |
| `bestBid()` / `bestAsk()` / `spread()` | `O(1)` | Reads map `begin()` |
| `getDepth(K)` | `O(K)` | Uses cached level volume |
| Space | `O(N)` | `N` = active resting orders |

## Project Layout

```text
.
├── include/
│   ├── Types.hpp            # Price/Quantity/OrderId types, enums, PriceLevelInfo
│   ├── Order.hpp            # Order struct
│   ├── Trade.hpp            # Trade execution record
│   └── OrderBook.hpp        # OrderBook interface and container layout
├── src/
│   ├── OrderBook.cpp        # Matching engine implementation
│   ├── main.cpp             # Demo and interactive CLI
│   └── benchmark.cpp        # Throughput and latency benchmarks
├── tests/
│   └── test_order_book.cpp  # Unit tests
└── CMakeLists.txt
```

## Build and Run

Requires a C++20 compiler (GCC 10+, Clang 10+, or MSVC 2019+) and CMake 3.16+.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

Run the executables:

```bash
./build/order_book_cli                # Guided demo
./build/order_book_cli --interactive  # Interactive prompt (type 'help')
./build/benchmark                     # 1M-op benchmark
```

*(With MSVC / multi-config generators, binaries are under `build/Release/`.)*

## Benchmarks

Measured over 1,000,000 pre-generated operations (GCC 16.2, `-O3 -std=c++20 -flto=auto`, Windows x86_64):

| Workload | Throughput | Avg Latency | p50 | p95 | p99 |
| --- | --- | --- | --- | --- | --- |
| Pure Limit Adds (50/50 Buy/Sell) | 4.59 M ops/sec | 217.9 ns/op | - | - | - |
| Mixed (70% Limit / 18% Cancel / 7% Modify / 5% Market) | 6.63 M ops/sec | 150.9 ns/op | 141.0 ns | 213.0 ns | 389.0 ns |

## Possible Next Steps

- Custom object pool / intrusive list to eliminate `std::list` node heap allocations.
- Flat tick-indexed array for `O(1)` price level indexing.
- Open-addressing hash map instead of `std::unordered_map` to improve cache locality.
