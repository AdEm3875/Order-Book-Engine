#pragma once

#include "Order.hpp"
#include "Trade.hpp"
#include "Types.hpp"

#include <functional>
#include <list>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace LimitOrderBook {

struct MatchResult {
    OrderStatus        status = OrderStatus::Rejected;
    std::vector<Trade> trades;
};

struct BookSnapshot {
    std::vector<PriceLevelInfo> bids;
    std::vector<PriceLevelInfo> asks;
};

class OrderBook {
public:
    OrderBook() = default;

    OrderStatus addOrder(const Order& order, std::vector<Trade>& trades_out);
    MatchResult addOrder(const Order& order);

    bool cancelOrder(OrderId id);

    // Reducing quantity at the same price updates in place (preserves FIFO priority).
    // Changing price or increasing quantity cancels and re-submits the order.
    OrderStatus modifyOrder(OrderId id, Price new_price, Quantity new_quantity,
                            std::vector<Trade>& trades_out);
    MatchResult modifyOrder(OrderId id, Price new_price, Quantity new_quantity);

    [[nodiscard]] bool hasOrder(OrderId id) const;
    [[nodiscard]] std::optional<Order> getOrder(OrderId id) const;
    [[nodiscard]] std::size_t totalOrders() const noexcept;
    [[nodiscard]] std::size_t bidLevelCount() const noexcept;
    [[nodiscard]] std::size_t askLevelCount() const noexcept;

    [[nodiscard]] std::optional<Price> bestBid() const noexcept;
    [[nodiscard]] std::optional<Price> bestAsk() const noexcept;
    [[nodiscard]] std::optional<Price> spread() const noexcept;
    [[nodiscard]] BookSnapshot getDepth(std::size_t max_levels = 10) const;

    void clear() noexcept;

private:
    struct PriceLevel {
        std::list<Order> orders;
        Quantity         total_quantity = 0;
    };

    using BidMap = std::map<Price, PriceLevel, std::greater<Price>>;
    using AskMap = std::map<Price, PriceLevel, std::less<Price>>;

    struct OrderLocation {
        BidMap::iterator           bid_level_it{};
        AskMap::iterator           ask_level_it{};
        std::list<Order>::iterator order_it{};
        Side                       side = Side::Buy;
    };

    BidMap                                     bids_;
    AskMap                                     asks_;
    std::unordered_map<OrderId, OrderLocation> order_map_;

    template <typename BookMap>
    [[nodiscard]] bool canFullyFillSide(const BookMap& opposite_book, const Order& incoming) const noexcept;

    template <typename BookMap>
    void matchAgainstSide(BookMap& opposite_book, Order& incoming, std::vector<Trade>& trades_out);

    template <typename BookMap>
    void insertRestingOrder(BookMap& same_book, const Order& order);
};

} // namespace LimitOrderBook
