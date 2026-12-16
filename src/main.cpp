#include "OrderBook.hpp"

#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace LimitOrderBook;

namespace {

void printTrades(const std::vector<Trade>& trades) {
    for (const auto& t : trades) {
        std::cout << "  [TRADE] Buy #" << t.buy_order_id
                  << " <-> Sell #" << t.sell_order_id
                  << " | Price: $" << t.price
                  << " | Qty: " << t.quantity << "\n";
    }
}

void printBook(const OrderBook& book, std::size_t depth = 10) {
    const BookSnapshot snap = book.getDepth(depth);

    std::cout << "\n================ ORDER BOOK ================\n";
    std::cout << "  ASKS (Sellers)\n";
    if (snap.asks.empty()) {
        std::cout << "    (empty)\n";
    } else {
        // Print highest ask at top, best (lowest) ask near the spread
        for (auto it = snap.asks.rbegin(); it != snap.asks.rend(); ++it) {
            std::cout << "    $" << std::setw(6) << it->price
                      << " | Qty: " << std::setw(6) << it->total_quantity
                      << " | Orders: " << it->order_count << "\n";
        }
    }

    std::cout << "  ------------------------------------------\n";
    if (auto sp = book.spread()) {
        std::cout << "    Spread: $" << *sp
                  << "  (Bid $" << *book.bestBid()
                  << " / Ask $" << *book.bestAsk() << ")\n";
    } else {
        std::cout << "    Spread: N/A\n";
    }
    std::cout << "  ------------------------------------------\n";

    std::cout << "  BIDS (Buyers)\n";
    if (snap.bids.empty()) {
        std::cout << "    (empty)\n";
    } else {
        for (const auto& level : snap.bids) {
            std::cout << "    $" << std::setw(6) << level.price
                      << " | Qty: " << std::setw(6) << level.total_quantity
                      << " | Orders: " << level.order_count << "\n";
        }
    }
    std::cout << "============================================\n";
    std::cout << "  Active orders: " << book.totalOrders() << "\n\n";
}

void runDemo() {
    OrderBook book;

    std::cout << "=== 1. Seeding Resting Liquidity ===\n";
    book.addOrder(Order(1, Side::Sell, OrderType::Limit, 100, 10));
    book.addOrder(Order(2, Side::Sell, OrderType::Limit, 102, 15));
    book.addOrder(Order(3, Side::Sell, OrderType::Limit, 105, 20));
    book.addOrder(Order(4, Side::Buy,  OrderType::Limit,  98, 12));
    book.addOrder(Order(5, Side::Buy,  OrderType::Limit,  95, 25));
    printBook(book);

    std::cout << "=== 2. Incoming Buy Limit (Sweeps $100 and part of $102) ===\n";
    auto res1 = book.addOrder(Order(6, Side::Buy, OrderType::Limit, 102, 18));
    std::cout << "  Order #6 status: " << toString(res1.status) << "\n";
    printTrades(res1.trades);

    std::cout << "=== 3. Fill-Or-Kill (FOK) Order Rejection ===\n";
    auto res2 = book.addOrder(Order(7, Side::Buy, OrderType::FOK, 102, 20));
    std::cout << "  Order #7 (FOK Buy 20 @ $102) status: " << toString(res2.status)
              << " (insufficient liquidity at <= $102)\n\n";

    std::cout << "=== 4. Immediate-Or-Cancel (IOC) Order ===\n";
    auto res3 = book.addOrder(Order(8, Side::Buy, OrderType::IOC, 102, 15));
    std::cout << "  Order #8 (IOC Buy 15 @ $102) status: " << toString(res3.status) << "\n";
    printTrades(res3.trades);

    std::cout << "=== 5. Modifying & Canceling Resting Orders ===\n";
    auto mod = book.modifyOrder(4, 98, 8); // Reduces qty in-place, keeps FIFO priority
    std::cout << "  Modify Order #4 -> $98 x 8: " << toString(mod.status) << "\n";
    std::cout << "  Cancel Order #5: " << (book.cancelOrder(5) ? "SUCCESS" : "FAILED") << "\n";

    printBook(book);
}

std::string toLower(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

void printHelp() {
    std::cout << "\nCommands:\n"
              << "  buy  limit  <price> <qty>      Place a GTC Limit buy order\n"
              << "  sell limit  <price> <qty>      Place a GTC Limit sell order\n"
              << "  buy  market <qty>              Place a Market buy order\n"
              << "  sell market <qty>              Place a Market sell order\n"
              << "  buy  ioc    <price> <qty>      Place an Immediate-Or-Cancel buy\n"
              << "  sell ioc    <price> <qty>      Place an Immediate-Or-Cancel sell\n"
              << "  buy  fok    <price> <qty>      Place a Fill-Or-Kill buy\n"
              << "  sell fok    <price> <qty>      Place a Fill-Or-Kill sell\n"
              << "  modify <id> <price> <qty>      Amend a resting order\n"
              << "  cancel <id>                    Cancel a resting order\n"
              << "  book                           Display the L2 order book\n"
              << "  demo                           Run the guided demo\n"
              << "  clear                          Reset the order book\n"
              << "  help                           Show this command list\n"
              << "  quit                           Exit\n\n";
}

void runInteractiveCli() {
    OrderBook book;
    OrderId next_id = 1;

    std::cout << "Limit Order Book Interactive CLI (type 'help' for commands, 'demo' for walkthrough)\n";

    std::string line;
    while (true) {
        std::cout << "lob> ";
        if (!std::getline(std::cin, line)) {
            break;
        }

        std::istringstream iss(line);
        std::string cmd;
        if (!(iss >> cmd)) {
            continue;
        }
        cmd = toLower(cmd);

        if (cmd == "quit" || cmd == "exit") {
            break;
        } else if (cmd == "help") {
            printHelp();
        } else if (cmd == "book") {
            printBook(book);
        } else if (cmd == "demo") {
            runDemo();
        } else if (cmd == "clear") {
            book.clear();
            std::cout << "Order book cleared.\n";
        } else if (cmd == "cancel") {
            OrderId id = 0;
            if (!(iss >> id)) {
                std::cout << "Usage: cancel <id>\n";
                continue;
            }
            std::cout << (book.cancelOrder(id) ? "Canceled order #" : "Order not found: #") << id << "\n";
        } else if (cmd == "modify") {
            OrderId id = 0;
            Price price = 0;
            Quantity qty = 0;
            if (!(iss >> id >> price >> qty)) {
                std::cout << "Usage: modify <id> <price> <qty>\n";
                continue;
            }
            auto res = book.modifyOrder(id, price, qty);
            std::cout << "Modify #" << id << " -> " << toString(res.status) << "\n";
            printTrades(res.trades);
        } else if (cmd == "buy" || cmd == "sell") {
            std::string type_str;
            if (!(iss >> type_str)) {
                std::cout << "Usage: " << cmd << " <limit|market|ioc|fok> ...\n";
                continue;
            }
            type_str = toLower(type_str);
            const Side side = (cmd == "buy") ? Side::Buy : Side::Sell;

            OrderType type = OrderType::Limit;
            Price price = 0;
            Quantity qty = 0;

            if (type_str == "market") {
                type = OrderType::Market;
                if (!(iss >> qty)) {
                    std::cout << "Usage: " << cmd << " market <qty>\n";
                    continue;
                }
            } else {
                if (type_str == "limit") {
                    type = OrderType::Limit;
                } else if (type_str == "ioc") {
                    type = OrderType::IOC;
                } else if (type_str == "fok") {
                    type = OrderType::FOK;
                } else {
                    std::cout << "Unknown order type: " << type_str << "\n";
                    continue;
                }
                if (!(iss >> price >> qty)) {
                    std::cout << "Usage: " << cmd << " " << type_str << " <price> <qty>\n";
                    continue;
                }
            }

            const OrderId id = next_id++;
            auto res = book.addOrder(Order(id, side, type, price, qty));
            std::cout << "Order #" << id << " (" << toString(side) << " " << toString(type)
                      << ") -> " << toString(res.status) << "\n";
            printTrades(res.trades);
        } else {
            std::cout << "Unknown command '" << cmd << "'. Type 'help' for usage.\n";
        }
    }
}

} // namespace

int main(int argc, char* argv[]) {
    if (argc > 1 && std::string(argv[1]) == "--interactive") {
        runInteractiveCli();
        return 0;
    }

    runDemo();
    std::cout << "Tip: run with --interactive to use the live command prompt.\n";
    return 0;
}
