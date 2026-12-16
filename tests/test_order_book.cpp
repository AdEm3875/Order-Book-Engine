#include "OrderBook.hpp"

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace LimitOrderBook;

namespace {

int g_passed = 0;
int g_failed = 0;

#define CHECK(expr)                                                                 \
    do {                                                                            \
        if (!(expr)) {                                                              \
            throw std::runtime_error(std::string("Assertion failed at line ") +     \
                                     std::to_string(__LINE__) + ": " #expr);        \
        }                                                                           \
    } while (false)

void runTest(const char* name, void (*fn)()) {
    try {
        fn();
        ++g_passed;
        std::cout << "  [PASS] " << name << "\n";
    } catch (const std::exception& ex) {
        ++g_failed;
        std::cerr << "  [FAIL] " << name << " -> " << ex.what() << "\n";
    }
}

void testFifoPriceTimePriority() {
    OrderBook book;

    // Two sellers at the same price $100: Order 1 arrives before Order 2
    CHECK(book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 10)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Sell, OrderType::Limit, 100, 15)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(3, Side::Sell, OrderType::Limit, 102, 20)).status == OrderStatus::Resting);

    // Aggressive buy sweeps all of Order 1 and 5 from Order 2
    auto res = book.addOrder(Order(4, Side::Buy, OrderType::Limit, 100, 15));
    CHECK(res.status == OrderStatus::Filled);
    CHECK(res.trades.size() == 2);

    CHECK(res.trades[0].buy_order_id == 4);
    CHECK(res.trades[0].sell_order_id == 1);
    CHECK(res.trades[0].price == 100);
    CHECK(res.trades[0].quantity == 10);

    CHECK(res.trades[1].buy_order_id == 4);
    CHECK(res.trades[1].sell_order_id == 2);
    CHECK(res.trades[1].price == 100);
    CHECK(res.trades[1].quantity == 5);

    CHECK(!book.hasOrder(1));
    CHECK(book.hasOrder(2));
    CHECK(book.getOrder(2)->remaining_quantity == 10);
    CHECK(book.getOrder(2)->filledQuantity() == 5);
    CHECK(book.totalOrders() == 2);
}

void testMultiLevelSweepAndRestingRemainder() {
    OrderBook book;

    CHECK(book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 5)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Sell, OrderType::Limit, 101, 5)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(3, Side::Sell, OrderType::Limit, 105, 10)).status == OrderStatus::Resting);

    // Buy 15 @ $102 sweeps $100 (5) and $101 (5), then rests remaining 5 @ $102
    auto res = book.addOrder(Order(4, Side::Buy, OrderType::Limit, 102, 15));
    CHECK(res.status == OrderStatus::PartiallyFilled);
    CHECK(res.trades.size() == 2);
    CHECK(res.trades[0].price == 100 && res.trades[0].quantity == 5);
    CHECK(res.trades[1].price == 101 && res.trades[1].quantity == 5);

    CHECK(book.hasOrder(4));
    CHECK(book.getOrder(4)->remaining_quantity == 5);
    CHECK(book.bestBid() == 102);
    CHECK(book.bestAsk() == 105);
    CHECK(book.spread() == 3);
}

void testMarketOrders() {
    OrderBook book;

    // Market order on empty book -> canceled, never rests
    auto empty_res = book.addOrder(Order(1, Side::Buy, OrderType::Market, 0, 10));
    CHECK(empty_res.status == OrderStatus::Canceled);
    CHECK(empty_res.trades.empty());
    CHECK(book.totalOrders() == 0);

    // Add resting bids and sweep partially with a Market sell
    CHECK(book.addOrder(Order(2, Side::Buy, OrderType::Limit, 105, 4)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(3, Side::Buy, OrderType::Limit, 100, 6)).status == OrderStatus::Resting);

    auto mkt_res = book.addOrder(Order(4, Side::Sell, OrderType::Market, 0, 15));
    CHECK(mkt_res.status == OrderStatus::PartiallyFilled);
    CHECK(mkt_res.trades.size() == 2);
    CHECK(mkt_res.trades[0].price == 105 && mkt_res.trades[0].quantity == 4);
    CHECK(mkt_res.trades[1].price == 100 && mkt_res.trades[1].quantity == 6);
    CHECK(book.totalOrders() == 0); // Unfilled remainder (5) is discarded
}

void testImmediateOrCancel() {
    OrderBook book;

    CHECK(book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 6)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Sell, OrderType::Limit, 105, 10)).status == OrderStatus::Resting);

    // IOC buy 10 @ $102 fills 6 @ $100 and cancels remaining 4 (does NOT rest)
    auto res = book.addOrder(Order(3, Side::Buy, OrderType::IOC, 102, 10));
    CHECK(res.status == OrderStatus::PartiallyFilled);
    CHECK(res.trades.size() == 1);
    CHECK(res.trades[0].quantity == 6);
    CHECK(!book.hasOrder(3));
    CHECK(book.bestBid() == std::nullopt);
    CHECK(book.bestAsk() == 105);

    // IOC with non-crossing price -> Canceled
    auto no_match = book.addOrder(Order(4, Side::Buy, OrderType::IOC, 99, 5));
    CHECK(no_match.status == OrderStatus::Canceled);
    CHECK(no_match.trades.empty());
    CHECK(!book.hasOrder(4));
}

void testFillOrKill() {
    OrderBook book;

    CHECK(book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 5)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Sell, OrderType::Limit, 101, 5)).status == OrderStatus::Resting);

    // FOK asking for 12 @ $101 only has 10 available -> rejected, book untouched
    auto rejected = book.addOrder(Order(3, Side::Buy, OrderType::FOK, 101, 12));
    CHECK(rejected.status == OrderStatus::Rejected);
    CHECK(rejected.trades.empty());
    CHECK(book.totalOrders() == 2);
    CHECK(book.getOrder(1)->remaining_quantity == 5);
    CHECK(book.getOrder(2)->remaining_quantity == 5);

    // FOK asking for exact available 10 @ $101 -> completely filled across both levels
    auto filled = book.addOrder(Order(4, Side::Buy, OrderType::FOK, 101, 10));
    CHECK(filled.status == OrderStatus::Filled);
    CHECK(filled.trades.size() == 2);
    CHECK(book.totalOrders() == 0);
}

void testCancelOrder() {
    OrderBook book;

    CHECK(book.addOrder(Order(1, Side::Buy, OrderType::Limit, 100, 10)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Buy, OrderType::Limit, 100, 20)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(3, Side::Buy, OrderType::Limit, 95, 30)).status == OrderStatus::Resting);

    // Cancel unknown order
    CHECK(!book.cancelOrder(999));

    // Cancel first order at $100 -> level stays alive with 20 qty
    CHECK(book.cancelOrder(1));
    CHECK(!book.hasOrder(1));
    auto depth1 = book.getDepth();
    CHECK(depth1.bids.size() == 2);
    CHECK(depth1.bids[0].price == 100 && depth1.bids[0].total_quantity == 20 && depth1.bids[0].order_count == 1);

    // Cancel second order at $100 -> $100 level removed, best bid drops to $95
    CHECK(book.cancelOrder(2));
    CHECK(book.bestBid() == 95);
    CHECK(book.bidLevelCount() == 1);
    CHECK(book.totalOrders() == 1);

    // Double cancel fails cleanly
    CHECK(!book.cancelOrder(2));
}

void testModifyOrderPriorityRules() {
    OrderBook book;

    // Queue at $100: [Order 1: 10] -> [Order 2: 10]
    CHECK(book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 10)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(2, Side::Sell, OrderType::Limit, 100, 10)).status == OrderStatus::Resting);

    // Reducing quantity at the same price preserves FIFO priority (Order 1 stays first)
    auto reduce_res = book.modifyOrder(1, 100, 6);
    CHECK(reduce_res.status == OrderStatus::Resting);
    CHECK(book.getDepth().asks[0].total_quantity == 16);

    auto buy1 = book.addOrder(Order(10, Side::Buy, OrderType::Limit, 100, 6));
    CHECK(buy1.trades.size() == 1);
    CHECK(buy1.trades[0].sell_order_id == 1); // Order 1 filled first!

    // Increasing quantity at the same price loses FIFO priority
    CHECK(book.addOrder(Order(3, Side::Sell, OrderType::Limit, 100, 5)).status == OrderStatus::Resting);
    // Queue is now [Order 2: 10] -> [Order 3: 5]
    auto inc_res = book.modifyOrder(2, 100, 15);
    CHECK(inc_res.status == OrderStatus::Resting);
    // Queue is now [Order 3: 5] -> [Order 2: 15]

    auto buy2 = book.addOrder(Order(11, Side::Buy, OrderType::Limit, 100, 5));
    CHECK(buy2.trades.size() == 1);
    CHECK(buy2.trades[0].sell_order_id == 3); // Order 3 filled ahead of increased Order 2!

    // Amending price across the spread triggers immediate matching
    CHECK(book.addOrder(Order(20, Side::Buy, OrderType::Limit, 98, 4)).status == OrderStatus::Resting);
    auto cross_res = book.modifyOrder(20, 100, 4);
    CHECK(cross_res.status == OrderStatus::Filled);
    CHECK(cross_res.trades.size() == 1);
    CHECK(cross_res.trades[0].sell_order_id == 2);
    CHECK(cross_res.trades[0].price == 100);
    CHECK(cross_res.trades[0].quantity == 4);
}

void testValidationAndDepthSnapshot() {
    OrderBook book;

    // Invalid inputs rejected
    CHECK(book.addOrder(Order(1, Side::Buy, OrderType::Limit, 100, 0)).status == OrderStatus::Rejected);
    CHECK(book.addOrder(Order(2, Side::Buy, OrderType::Limit, 0, 10)).status == OrderStatus::Rejected);
    CHECK(book.addOrder(Order(3, Side::Buy, OrderType::IOC, 0, 10)).status == OrderStatus::Rejected);
    CHECK(book.addOrder(Order(4, Side::Buy, OrderType::FOK, 0, 10)).status == OrderStatus::Rejected);

    // Duplicate active ID rejected without corrupting existing order
    CHECK(book.addOrder(Order(10, Side::Buy, OrderType::Limit, 100, 25)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(10, Side::Sell, OrderType::Limit, 105, 50)).status == OrderStatus::Rejected);
    CHECK(book.totalOrders() == 1);
    CHECK(book.getOrder(10)->side == Side::Buy);
    CHECK(book.getOrder(10)->remaining_quantity == 25);

    // Level 2 depth ordering and truncation
    CHECK(book.addOrder(Order(11, Side::Buy, OrderType::Limit, 100, 15)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(12, Side::Buy, OrderType::Limit, 99, 10)).status == OrderStatus::Resting);
    CHECK(book.addOrder(Order(13, Side::Buy, OrderType::Limit, 98, 5)).status == OrderStatus::Resting);

    auto top2 = book.getDepth(2);
    CHECK(top2.bids.size() == 2);
    CHECK(top2.bids[0].price == 100 && top2.bids[0].total_quantity == 40 && top2.bids[0].order_count == 2);
    CHECK(top2.bids[1].price == 99  && top2.bids[1].total_quantity == 10 && top2.bids[1].order_count == 1);

    book.clear();
    CHECK(book.totalOrders() == 0);
    CHECK(book.bestBid() == std::nullopt);
    CHECK(book.bestAsk() == std::nullopt);
}

} // namespace

int main() {
    std::cout << "Running LimitOrderBook unit tests...\n";

    runTest("FIFO price-time priority", testFifoPriceTimePriority);
    runTest("Multi-level sweep & resting remainder", testMultiLevelSweepAndRestingRemainder);
    runTest("Market orders", testMarketOrders);
    runTest("Immediate-Or-Cancel (IOC)", testImmediateOrCancel);
    runTest("Fill-Or-Kill (FOK)", testFillOrKill);
    runTest("O(1) order cancellation", testCancelOrder);
    runTest("Order modification priority rules", testModifyOrderPriorityRules);
    runTest("Validation, duplicate IDs & L2 depth", testValidationAndDepthSnapshot);

    std::cout << "\nResults: " << g_passed << " passed, " << g_failed << " failed.\n";
    return (g_failed == 0) ? EXIT_SUCCESS : EXIT_FAILURE;
}
