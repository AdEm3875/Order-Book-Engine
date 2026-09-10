#include "OrderBook.hpp"
#include <chrono>
#include <iostream>
#include <random>
#include <vector>

using namespace LimitOrderBook;

int main() {
    constexpr std::size_t NUM_ORDERS = 1'000'000;
    std::vector<Order> test_orders;
    test_orders.reserve(NUM_ORDERS);

    // 1. Pre-generate 1,000,000 orders to exclude random generator overhead
    std::mt19937_64 rng(42);
    std::uniform_int_distribution<Price> price_dist(95, 105);
    std::uniform_int_distribution<Quantity> qty_dist(1, 50);
    std::uniform_int_distribution<int> side_dist(0, 1);

    for (OrderId i = 1; i <= static_cast<OrderId>(NUM_ORDERS); ++i) {
        Side side = (side_dist(rng) == 0) ? Side::Buy : Side::Sell;
        test_orders.emplace_back(i, side, OrderType::Limit, price_dist(rng), qty_dist(rng));
    }

    OrderBook book;
    std::cout << "Starting benchmark for " << NUM_ORDERS << " orders...\n";

    // 2. Measure actual engine execution time
    auto start = std::chrono::high_resolution_clock::now();

    for (const auto& order : test_orders) {
        book.addOrder(order);
    }

    auto end = std::chrono::high_resolution_clock::now();
    std::chrono::duration<double> elapsed = end - start;

    // 3. Calculate Operations Per Second
    double ops_per_sec = NUM_ORDERS / elapsed.count();
    double mops = ops_per_sec / 1'000'000.0;

    std::cout << "----------------------------------------\n";
    std::cout << "Total Time:  " << elapsed.count() << " seconds\n";
    std::cout << "Throughput:  " << mops << " Million Orders/sec (" << static_cast<uint64_t>(ops_per_sec) << " ops/sec)\n";
    std::cout << "----------------------------------------\n";

    return 0;
}