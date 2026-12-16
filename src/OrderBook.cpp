#include "OrderBook.hpp"

#include <algorithm>
#include <cstdint>
#include <type_traits>

namespace LimitOrderBook {

namespace {

[[nodiscard]] constexpr bool priceCrosses(Side incoming_side, Price incoming_price,
                                          Price resting_price) noexcept {
    return (incoming_side == Side::Buy)
        ? (incoming_price >= resting_price)
        : (incoming_price <= resting_price);
}

} // namespace

bool OrderBook::hasOrder(OrderId id) const {
    return order_map_.find(id) != order_map_.end();
}

std::optional<Order> OrderBook::getOrder(OrderId id) const {
    auto it = order_map_.find(id);
    if (it == order_map_.end()) {
        return std::nullopt;
    }
    return *(it->second.order_it);
}

std::size_t OrderBook::totalOrders() const noexcept {
    return order_map_.size();
}

std::size_t OrderBook::bidLevelCount() const noexcept {
    return bids_.size();
}

std::size_t OrderBook::askLevelCount() const noexcept {
    return asks_.size();
}

std::optional<Price> OrderBook::bestBid() const noexcept {
    if (bids_.empty()) {
        return std::nullopt;
    }
    return bids_.begin()->first;
}

std::optional<Price> OrderBook::bestAsk() const noexcept {
    if (asks_.empty()) {
        return std::nullopt;
    }
    return asks_.begin()->first;
}

std::optional<Price> OrderBook::spread() const noexcept {
    if (bids_.empty() || asks_.empty()) {
        return std::nullopt;
    }
    const Price bid = bids_.begin()->first;
    const Price ask = asks_.begin()->first;
    return (ask >= bid) ? std::optional<Price>(ask - bid) : std::nullopt;
}

BookSnapshot OrderBook::getDepth(std::size_t max_levels) const {
    BookSnapshot snapshot;
    snapshot.bids.reserve(std::min(max_levels, bids_.size()));
    snapshot.asks.reserve(std::min(max_levels, asks_.size()));

    for (auto it = bids_.begin(); it != bids_.end() && snapshot.bids.size() < max_levels; ++it) {
        snapshot.bids.push_back(PriceLevelInfo{
            it->first,
            it->second.total_quantity,
            it->second.orders.size()
        });
    }

    for (auto it = asks_.begin(); it != asks_.end() && snapshot.asks.size() < max_levels; ++it) {
        snapshot.asks.push_back(PriceLevelInfo{
            it->first,
            it->second.total_quantity,
            it->second.orders.size()
        });
    }

    return snapshot;
}

void OrderBook::clear() noexcept {
    bids_.clear();
    asks_.clear();
    order_map_.clear();
}

template <typename BookMap>
bool OrderBook::canFullyFillSide(const BookMap& opposite_book, const Order& incoming) const noexcept {
    std::uint64_t available = 0;

    for (const auto& [level_price, level] : opposite_book) {
        if (!priceCrosses(incoming.side, incoming.price, level_price)) {
            break;
        }
        available += level.total_quantity;
        if (available >= incoming.remaining_quantity) {
            return true;
        }
    }

    return false;
}

template <typename BookMap>
void OrderBook::matchAgainstSide(BookMap& opposite_book, Order& incoming,
                                 std::vector<Trade>& trades_out) {
    while (incoming.remaining_quantity > 0 && !opposite_book.empty()) {
        auto best_it = opposite_book.begin();
        const Price best_price = best_it->first;

        if (incoming.type != OrderType::Market &&
            !priceCrosses(incoming.side, incoming.price, best_price)) {
            break;
        }

        PriceLevel& level = best_it->second;

        while (incoming.remaining_quantity > 0 && !level.orders.empty()) {
            Order& resting = level.orders.front();
            const Quantity fill_qty = std::min(incoming.remaining_quantity, resting.remaining_quantity);

            incoming.remaining_quantity -= fill_qty;
            resting.remaining_quantity  -= fill_qty;
            level.total_quantity        -= fill_qty;

            trades_out.push_back(Trade{
                incoming.side == Side::Buy ? incoming.id : resting.id,
                incoming.side == Side::Buy ? resting.id  : incoming.id,
                best_price,
                fill_qty
            });

            if (resting.isFilled()) {
                order_map_.erase(resting.id);
                level.orders.pop_front();
            }
        }

        if (level.orders.empty()) {
            opposite_book.erase(best_it);
        }
    }
}

template <typename BookMap>
void OrderBook::insertRestingOrder(BookMap& same_book, const Order& order) {
    auto [level_it, _] = same_book.try_emplace(order.price);
    PriceLevel& level = level_it->second;

    level.orders.push_back(order);
    level.total_quantity += order.remaining_quantity;

    OrderLocation loc;
    loc.order_it = std::prev(level.orders.end());
    loc.side     = order.side;
    if constexpr (std::is_same_v<BookMap, BidMap>) {
        loc.bid_level_it = level_it;
    } else {
        loc.ask_level_it = level_it;
    }

    order_map_.emplace(order.id, loc);
}

OrderStatus OrderBook::addOrder(const Order& order, std::vector<Trade>& trades_out) {
    if (order.remaining_quantity == 0 || order.initial_quantity == 0 ||
        order.remaining_quantity > order.initial_quantity) {
        return OrderStatus::Rejected;
    }
    if (order.type != OrderType::Market && order.price == 0) {
        return OrderStatus::Rejected;
    }
    if (hasOrder(order.id)) {
        return OrderStatus::Rejected;
    }

    Order incoming = order;

    if (incoming.type == OrderType::FOK) {
        const bool fillable = (incoming.side == Side::Buy)
            ? canFullyFillSide(asks_, incoming)
            : canFullyFillSide(bids_, incoming);
        if (!fillable) {
            return OrderStatus::Rejected;
        }
    }

    const Quantity starting_qty = incoming.remaining_quantity;
    if (incoming.side == Side::Buy) {
        matchAgainstSide(asks_, incoming, trades_out);
    } else {
        matchAgainstSide(bids_, incoming, trades_out);
    }

    if (incoming.isFilled()) {
        return OrderStatus::Filled;
    }

    const bool had_partial_fill = (incoming.remaining_quantity < starting_qty);

    if (incoming.type == OrderType::Limit) {
        if (incoming.side == Side::Buy) {
            insertRestingOrder(bids_, incoming);
        } else {
            insertRestingOrder(asks_, incoming);
        }
        return had_partial_fill ? OrderStatus::PartiallyFilled : OrderStatus::Resting;
    }

    return had_partial_fill ? OrderStatus::PartiallyFilled : OrderStatus::Canceled;
}

MatchResult OrderBook::addOrder(const Order& order) {
    MatchResult result;
    result.status = addOrder(order, result.trades);
    return result;
}

bool OrderBook::cancelOrder(OrderId id) {
    auto map_it = order_map_.find(id);
    if (map_it == order_map_.end()) {
        return false;
    }

    const OrderLocation& loc = map_it->second;

    if (loc.side == Side::Buy) {
        PriceLevel& level = loc.bid_level_it->second;
        level.total_quantity -= loc.order_it->remaining_quantity;
        level.orders.erase(loc.order_it);
        if (level.orders.empty()) {
            bids_.erase(loc.bid_level_it);
        }
    } else {
        PriceLevel& level = loc.ask_level_it->second;
        level.total_quantity -= loc.order_it->remaining_quantity;
        level.orders.erase(loc.order_it);
        if (level.orders.empty()) {
            asks_.erase(loc.ask_level_it);
        }
    }

    order_map_.erase(map_it);
    return true;
}

OrderStatus OrderBook::modifyOrder(OrderId id, Price new_price, Quantity new_quantity,
                                   std::vector<Trade>& trades_out) {
    if (new_price == 0 || new_quantity == 0) {
        return OrderStatus::Rejected;
    }

    auto map_it = order_map_.find(id);
    if (map_it == order_map_.end()) {
        return OrderStatus::Rejected;
    }

    const OrderLocation& loc = map_it->second;
    Order& existing = *loc.order_it;

    // In-place reduction keeps FIFO queue position
    if (new_price == existing.price && new_quantity <= existing.remaining_quantity) {
        const Quantity delta = existing.remaining_quantity - new_quantity;
        if (delta > 0) {
            existing.remaining_quantity = new_quantity;
            existing.initial_quantity  -= delta;

            if (loc.side == Side::Buy) {
                loc.bid_level_it->second.total_quantity -= delta;
            } else {
                loc.ask_level_it->second.total_quantity -= delta;
            }
        }
        return OrderStatus::Resting;
    }

    // Price change or size increase loses priority and re-enters matching
    const Side side = loc.side;
    cancelOrder(id);

    Order replacement(id, side, OrderType::Limit, new_price, new_quantity);
    return addOrder(replacement, trades_out);
}

MatchResult OrderBook::modifyOrder(OrderId id, Price new_price, Quantity new_quantity) {
    MatchResult result;
    result.status = modifyOrder(id, new_price, new_quantity, result.trades);
    return result;
}

} // namespace LimitOrderBook
