#pragma once

#include "Types.hpp"

namespace LimitOrderBook {

struct Trade {
    OrderId buy_order_id;
    OrderId sell_order_id;
    Price price;
    Quantity quantity;
};

}