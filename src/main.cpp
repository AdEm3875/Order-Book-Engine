#include "OrderBook.hpp"
#include <iostream>

using namespace LimitOrderBook;

void printTrades(const std::vector<Trade>& trades) {
    for (const auto& t : trades) {
        std::cout << "  [EXECUTION] Buy Order #" << t.buy_order_id
                  << " <-> Sell Order #" << t.sell_order_id
                  << " | Price: $" << t.price
                  << " | Quantity: " << t.quantity << "\n";
    }
}

int main() {
    OrderBook book;

    std::cout << "=== 1. Adding Resting Sell Orders (Asks) ===\n";
    book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 10)); // Order 1: Sell 10 @ $100
    book.addOrder(Order(2, Side::Sell, OrderType::Limit, 105, 15)); // Order 2: Sell 15 @ $105
    std::cout << "Total resting orders in book: " << book.totalOrders() << "\n\n";

    std::cout << "=== 2. Incoming Buy Order (Partial Fill) ===\n";
    // Order 3: Buy 4 @ $100 -> Fills 4 against Order 1 (6 remaining on Order 1)
    auto trades1 = book.addOrder(Order(3, Side::Buy, OrderType::Limit, 100, 4));
    printTrades(trades1);
    std::cout << "Total resting orders in book: " << book.totalOrders() << "\n\n";

    std::cout << "=== 3. Incoming Large Buy Order (Sweeping Prices) ===\n";
    // Order 4: Buy 20 @ $105 -> Sweeps remaining 6 from Order 1 ($100), then 14 from Order 2 ($105)
    auto trades2 = book.addOrder(Order(4, Side::Buy, OrderType::Limit, 105, 20));
    printTrades(trades2);
    std::cout << "Total resting orders in book: " << book.totalOrders() << "\n\n";

    std::cout << "=== 4. Testing Order Cancellation ===\n";
    book.addOrder(Order(5, Side::Buy, OrderType::Limit, 90, 50)); // Order 5: Buy 50 @ $90
    std::cout << "Order 5 exists before cancel? " << (book.hasOrder(5) ? "Yes" : "No") << "\n";
    
    bool canceled = book.cancelOrder(5);
    std::cout << "Cancellation status: " << (canceled ? "Success" : "Failed") << "\n";
    std::cout << "Order 5 exists after cancel? " << (book.hasOrder(5) ? "Yes" : "No") << "\n";
    std::cout << "Total resting orders in book: " << book.totalOrders() << "\n";

    return 0;
}