#pragma once
#include "Types.hpp"

namespace LimitOrderBook {

struct Order {
    OrderId id;
    Price price;
    Quantity Iquantity;
    Quantity remaining_quantity;
    Side side;
    OrderType type;
    public:
    Order(OrderId id, Side side, OrderType type, Price price, Quantity quantity)
    : id(id), side(side), type(type), price(price), Iquantity(quantity),remaining_quantity(quantity) {}
};

} 