#include "OrderBook.hpp"
#include <algorithm> // for std::min

namespace LimitOrderBook {

// Checks if an order exists in our O(1) hash map lookup
bool OrderBook::hasOrder(OrderId id) const {
    return order_map_.find(id) != order_map_.end();
}

// Returns the total number of active orders resting in the book
std::size_t OrderBook::totalOrders() const {
    return order_map_.size();
}
bool OrderBook::cancelOrder(OrderId id) {
    auto map_it = order_map_.find(id);
    if (map_it == order_map_.end()) {
        return false; // Order not found
    }

    const OrderLocation& loc = map_it->second;

    if (loc.side == Side::Buy) {
        auto price_it = bids_.find(loc.price);
        if (price_it != bids_.end()) {
            auto& order_queue = price_it->second;
            order_queue.erase(loc.iterator); // O(1) removal using iterator

            if (order_queue.empty()) {
                bids_.erase(price_it); // Clean up empty price level
            }
        }
    } else {
        auto price_it = asks_.find(loc.price);
        if (price_it != asks_.end()) {
            auto& order_queue = price_it->second;
            order_queue.erase(loc.iterator); // O(1) removal using iterator

            if (order_queue.empty()) {
                asks_.erase(price_it); // Clean up empty price level
            }
        }
    }

    order_map_.erase(map_it); // Remove from hash map
    return true;
};
std::vector<Trade> OrderBook::matchOrder(Order& incoming) {
    std::vector<Trade> trades;

    if (incoming.side == Side::Buy) {
        while (incoming.remaining_quantity > 0 && !asks_.empty()) {
            auto best_ask_it = asks_.begin();
            Price best_ask_price = best_ask_it->first;

            // Stop if our limit buy price is too low for the cheapest seller
            if (incoming.type == OrderType::Limit && incoming.price < best_ask_price) {
                break;
            }

            auto& order_queue = best_ask_it->second; // Get the list of orders at this price

            while (incoming.remaining_quantity > 0 && !order_queue.empty()) {
                Order& resting = order_queue.front();

                Quantity fill_qty = std::min(incoming.remaining_quantity, resting.remaining_quantity);

                incoming.remaining_quantity -= fill_qty;
                resting.remaining_quantity -= fill_qty;

                Trade trade;
                trade.buy_order_id = incoming.id;
                trade.sell_order_id = resting.id;
                trade.price = best_ask_price;
                trade.quantity = fill_qty;
                trades.push_back(trade);

                if (resting.remaining_quantity == 0) {
                    order_map_.erase(resting.id);
                    order_queue.pop_front();
                }
            }

            if (order_queue.empty()) {
                asks_.erase(best_ask_it);
            }
        }
    }
    if (incoming.side == Side::Sell) {
        while (incoming.remaining_quantity > 0 && !bids_.empty()) {
            auto best_bids_it = bids_.begin();
            Price best_bids_price = best_bids_it->first;

            // Stop if our limit buy price is too low for the cheapest seller
            if (incoming.type == OrderType::Limit && incoming.price > best_bids_price) {
                break;
            }

            auto& order_queue = best_bids_it->second; // Get the list of orders at this price

            while (incoming.remaining_quantity > 0 && !order_queue.empty()) {
                Order& resting = order_queue.front();

                Quantity fill_qty = std::min(incoming.remaining_quantity, resting.remaining_quantity);

                incoming.remaining_quantity -= fill_qty;
                resting.remaining_quantity -= fill_qty;

                Trade trade;
                trade.buy_order_id = resting.id;
                trade.sell_order_id = incoming.id;
                trade.price = best_bids_price;
                trade.quantity = fill_qty;
                trades.push_back(trade);

                if (resting.remaining_quantity == 0) {
                    order_map_.erase(resting.id);
                    order_queue.pop_front();
                }
            }

            if (order_queue.empty()) {
                bids_.erase(best_bids_it);
            }
        }
    }


    return trades;
};
std::vector<Trade> OrderBook::addOrder(const Order& order) {
    Order incoming = order;

    // 1. Execute matching against opposing resting liquidity
    std::vector<Trade> trades = matchOrder(incoming);

    // 2. If a Limit order has unfilled quantity remaining, post it as a resting order
    if (incoming.remaining_quantity > 0 && incoming.type == OrderType::Limit) {
        if (incoming.side == Side::Buy) {
            auto& queue = bids_[incoming.price];
            queue.push_back(incoming);
            
            // Get iterator to the newly inserted order at the back of the list
            auto it = std::prev(queue.end());

            // Save location metadata for O(1) cancel lookup
            order_map_[incoming.id] = OrderLocation{
                incoming.price,
                incoming.side,
                it
            };
        } else { // Side::Sell
            auto& queue = asks_[incoming.price];
            queue.push_back(incoming);

            // Get iterator to the newly inserted order at the back of the list
            auto it = std::prev(queue.end());

            // Save location metadata for O(1) cancel lookup
            order_map_[incoming.id] = OrderLocation{
                incoming.price,
                incoming.side,
                it
            };
        }
    }

    return trades;
}
} // namespace LimitOrderBook