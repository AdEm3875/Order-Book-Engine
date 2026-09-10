High-Performance C++20 Limit Order Book EngineA low-latency, deterministic Limit Order Book (LOB) matching engine implemented in modern C++20. Designed to deliver multi-million order throughput per second using price-time priority (FIFO) execution and constant-time $O(1)$ order cancellations.Architectural DesignThe engine leverages a hybrid container architecture to balance algorithmic efficiency, deterministic matching, and cache performance:
                  ┌─────────────────────────────────────────┐
                  │              order_map_                 │
                  │   std::unordered_map<OrderId, Location> │
                  └────────────────────┬────────────────────┘
                                       │
                         Direct Iterator Reference O(1)
                                       │
                                       ▼
 ┌───────────────────────────────────────────────────────────────────────────┐
 │                                   bids_                                   │
 │       std::map<Price, std::list<Order>, std::greater<Price>>               │
 ├──────────────┬────────────────────────────────────────────────────────────┤
 │ Price Level  │ Order Queue (std::list<Order> - FIFO Time Priority)        │
 ├──────────────┼────────────────────────────────────────────────────────────┤
 │  $105.00     │ [Order 2: 10 qty] -> [Order 4: 50 qty]                      │
 │  $100.00     │ [Order 1: 25 qty]                                          │
 └──────────────┴────────────────────────────────────────────────────────────┘
Price Priority: Bids are sorted in descending order (std::greater), and Asks are sorted in ascending order (std::less) using balanced red-black trees (std::map).Time Priority (FIFO): Orders at the same price level sit in an ordered std::list<Order>. New orders are appended to the back (push_back), while incoming aggressive orders match against the front (front).Instant Cancellation ($O(1)$): An internal std::unordered_map maps every OrderId to an OrderLocation struct holding direct iterators into the std::list. This guarantees $O(1)$ cancellations without scanning price levels.Time & Space ComplexityOperationTime ComplexityNotesaddOrder() (Resting)$O(\log P)$Inserts into price tree where $P$ is the number of distinct active price levels.cancelOrder()$O(1)$Direct hash lookup and constant-time doubly linked list node erasure.matchOrder()$O(M \cdot \log P)$Matches against top of book where $M$ is the number of trades generated.hasOrder()$O(1)$Direct hash table check.Space Complexity$O(N)$Linear memory footprint relative to active resting orders $N$.Performance BenchmarksEngine performance was measured by executing 1,000,000 pre-generated orders (50/50 Buy/Sell ratio, randomized prices and quantities) to isolate execution latency from RNG overhead.Compiler / EnvironmentCompiler FlagsThroughputAverage LatencyGCC 13+ (Linux / WSL)-O3 -std=c++205.55 Million ops/sec~180 ns / orderMSVC (Visual Studio 2022)/O2 /Ob2 /Oi /Ot + LTO4.27 Million ops/sec~234 ns / orderProject StructurePlaintext.
├── include/
│   ├── Order.hpp         # Order data structure & constructor
│   ├── OrderBook.hpp     # Matching engine declaration & container layout
│   ├── Trade.hpp         # Execution record struct
│   └── Types.hpp         # Strongly-typed aliases (Price, Quantity, OrderId)
├── src/
│   ├── OrderBook.cpp     # Core engine implementation (matching, add, cancel)
│   ├── benchmark.cpp     # 1M order performance test suite
│   └── main.cpp          # Functional verification and integration tests
├── CMakeLists.txt        # Build system configuration
└── README.md
Build and RunPrerequisitesC++20 compatible compiler (GCC 10+, Clang 10+, or MSVC 2019+)CMake 3.16 or higherCompilation StepsPowerShell# 1. Generate build configuration
cmake -B build -DCMAKE_BUILD_TYPE=Release

# 2. Build library and test executables
cmake --build build --config Release

# 3. Run functional verification tests
.\build\Release\order_book_test.exe

# 4. Run throughput benchmark
.\build\Release\benchmark.exe
Future Optimization RoadmapTo scale performance beyond 10 Million ops/sec, planned architectural iterations include:Custom Memory Pool Allocator: Replacing std::list heap allocations with a pre-allocated fixed-size arena to eliminate runtime malloc/free calls.Flat Price Array Indexing: Replacing std::map with direct array indexing (PriceLevel levels[MAX_PRICE]) for true $O(1)$ price level lookup.Cache-Friendly Hash Map: Upgrading std::unordered_map to an open-addressing flat hash map (robin_hood / flat_hash_map) to minimize CPU cache misses.Development NotesCore Engine Logic: Algorithmic architecture, modern C++ matching logic, $O(1)$ iterator tracking, and memory management were engineered entirely from scratch.Build System Integration: Cross-platform CMake target configuration and Link-Time Code Generation (LTCG / LTO) flags were refined with AI tooling assistance.