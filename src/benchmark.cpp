#include "OrderBook.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <iostream>
#include <random>
#include <vector>

using namespace LimitOrderBook;

namespace {

using Clock = std::chrono::steady_clock;

enum class ActionType : std::uint8_t {
    AddLimit,
    Cancel,
    Modify,
    AddMarket
};

struct BenchAction {
    ActionType type;
    Order      order;
    OrderId    target_id;
    Price      new_price;
    Quantity   new_qty;
};

void printThroughputStats(const char* title, std::size_t ops, std::size_t total_trades,
                          double elapsed_sec, std::size_t resting_orders) {
    const double ops_per_sec = static_cast<double>(ops) / elapsed_sec;
    const double mops        = ops_per_sec / 1'000'000.0;
    const double avg_ns      = (elapsed_sec * 1e9) / static_cast<double>(ops);

    std::cout << "=== " << title << " ===\n"
              << std::fixed << std::setprecision(3)
              << "  Operations:     " << ops << "\n"
              << "  Total Time:     " << elapsed_sec << " s\n"
              << "  Throughput:     " << mops << " M ops/sec ("
              << static_cast<std::uint64_t>(ops_per_sec) << " ops/sec)\n"
              << std::setprecision(1)
              << "  Avg Latency:    " << avg_ns << " ns / op\n"
              << "  Trades Matched: " << total_trades << "\n"
              << "  Resting Orders: " << resting_orders << "\n\n";
}

void runPureAddBenchmark(std::size_t num_orders) {
    std::vector<Order> orders;
    orders.reserve(num_orders);

    std::mt19937_64 rng(42);
    std::uniform_int_distribution<Price>    price_dist(95, 105);
    std::uniform_int_distribution<Quantity> qty_dist(1, 50);
    std::uniform_int_distribution<int>      side_dist(0, 1);

    for (OrderId id = 1; id <= static_cast<OrderId>(num_orders); ++id) {
        const Side side = (side_dist(rng) == 0) ? Side::Buy : Side::Sell;
        orders.emplace_back(id, side, OrderType::Limit, price_dist(rng), qty_dist(rng));
    }

    OrderBook book;
    std::vector<Trade> trades_buf;
    trades_buf.reserve(64);
    std::size_t total_trades = 0;

    const auto start = Clock::now();
    for (const auto& order : orders) {
        trades_buf.clear();
        book.addOrder(order, trades_buf);
        total_trades += trades_buf.size();
    }
    const auto end = Clock::now();

    const std::chrono::duration<double> elapsed = end - start;
    printThroughputStats("1. Pure Limit Order Throughput (Zero-Alloc Buffer)",
                         num_orders, total_trades, elapsed.count(), book.totalOrders());
}

void runMixedWorkloadBenchmark(std::size_t num_ops) {
    std::vector<BenchAction> actions;
    actions.reserve(num_ops);

    std::mt19937_64 rng(1337);
    std::uniform_int_distribution<Price>    price_dist(90, 110);
    std::uniform_int_distribution<Quantity> qty_dist(1, 50);
    std::uniform_int_distribution<int>      side_dist(0, 1);
    std::uniform_int_distribution<int>      op_dist(0, 99);

    OrderId next_id = 1;
    for (std::size_t i = 0; i < num_ops; ++i) {
        const int roll = op_dist(rng);
        const Side side = (side_dist(rng) == 0) ? Side::Buy : Side::Sell;

        if (roll < 70 || next_id <= 10) {
            // 70% Limit adds
            actions.push_back(BenchAction{
                ActionType::AddLimit,
                Order(next_id++, side, OrderType::Limit, price_dist(rng), qty_dist(rng)),
                0, 0, 0
            });
        } else if (roll < 88) {
            // 18% Cancels targeting a recent order ID
            std::uniform_int_distribution<OrderId> id_dist(
                (next_id > 5000 ? next_id - 5000 : 1), next_id - 1);
            actions.push_back(BenchAction{
                ActionType::Cancel, Order{}, id_dist(rng), 0, 0
            });
        } else if (roll < 95) {
            // 7% Modifies targeting a recent order ID
            std::uniform_int_distribution<OrderId> id_dist(
                (next_id > 5000 ? next_id - 5000 : 1), next_id - 1);
            actions.push_back(BenchAction{
                ActionType::Modify, Order{}, id_dist(rng), price_dist(rng), qty_dist(rng)
            });
        } else {
            // 5% Market orders
            actions.push_back(BenchAction{
                ActionType::AddMarket,
                Order(next_id++, side, OrderType::Market, 0, qty_dist(rng)),
                0, 0, 0
            });
        }
    }

    OrderBook book;
    std::vector<Trade> trades_buf;
    trades_buf.reserve(64);
    std::size_t total_trades = 0;

    // Sample per-batch latencies (batches of 100 ops avoid clock-resolution quantization)
    constexpr std::size_t BATCH_SIZE = 100;
    std::vector<double> per_op_ns_samples;
    per_op_ns_samples.reserve(num_ops / BATCH_SIZE + 1);

    const auto total_start = Clock::now();
    for (std::size_t i = 0; i < num_ops; i += BATCH_SIZE) {
        const std::size_t batch_end = std::min(i + BATCH_SIZE, num_ops);
        const auto batch_start = Clock::now();

        for (std::size_t j = i; j < batch_end; ++j) {
            const auto& a = actions[j];
            trades_buf.clear();
            switch (a.type) {
                case ActionType::AddLimit:
                case ActionType::AddMarket:
                    book.addOrder(a.order, trades_buf);
                    break;
                case ActionType::Cancel:
                    book.cancelOrder(a.target_id);
                    break;
                case ActionType::Modify:
                    book.modifyOrder(a.target_id, a.new_price, a.new_qty, trades_buf);
                    break;
            }
            total_trades += trades_buf.size();
        }

        const auto batch_stop = Clock::now();
        const auto batch_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            batch_stop - batch_start).count();
        per_op_ns_samples.push_back(static_cast<double>(batch_ns) / static_cast<double>(batch_end - i));
    }
    const auto total_end = Clock::now();

    const std::chrono::duration<double> elapsed = total_end - total_start;
    printThroughputStats("2. Mixed Realistic Workload (70% Limit / 18% Cancel / 7% Modify / 5% Market)",
                         num_ops, total_trades, elapsed.count(), book.totalOrders());

    std::sort(per_op_ns_samples.begin(), per_op_ns_samples.end());
    auto percentile = [&](double p) {
        const std::size_t idx = std::min(
            static_cast<std::size_t>(p * static_cast<double>(per_op_ns_samples.size())),
            per_op_ns_samples.size() - 1);
        return per_op_ns_samples[idx];
    };

    std::cout << std::fixed << std::setprecision(1)
              << "  Batch-Averaged Latency Percentiles (100 ops/sample):\n"
              << "    p50:   " << percentile(0.50) << " ns / op\n"
              << "    p95:   " << percentile(0.95) << " ns / op\n"
              << "    p99:   " << percentile(0.99) << " ns / op\n"
              << "    p99.9: " << percentile(0.999) << " ns / op\n\n";
}

} // namespace

int main() {
    constexpr std::size_t NUM_OPS = 1'000'000;
    std::cout << "LimitOrderBook Benchmark Suite (" << NUM_OPS << " ops per test)\n\n";

    runPureAddBenchmark(NUM_OPS);
    runMixedWorkloadBenchmark(NUM_OPS);
    return 0;
}
