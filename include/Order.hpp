#pragma once

#include "Types.hpp"

namespace LimitOrderBook {

struct Order {
    OrderId   id = 0;
    Side      side = Side::Buy;
    OrderType type = OrderType::Limit;
    Price     price = 0;
    Quantity  initial_quantity = 0;
    Quantity  remaining_quantity = 0;

    Order() = default;

    Order(OrderId id, Side side, OrderType type, Price price, Quantity quantity) noexcept
        : id(id)
        , side(side)
        , type(type)
        , price(price)
        , initial_quantity(quantity)
        , remaining_quantity(quantity) {}

    [[nodiscard]] Quantity filledQuantity() const noexcept {
        return initial_quantity - remaining_quantity;
    }

    [[nodiscard]] bool isFilled() const noexcept {
        return remaining_quantity == 0;
    }
};

} // namespace LimitOrderBook
