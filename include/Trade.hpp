#pragma once

#include "Types.hpp"

namespace LimitOrderBook {

struct Trade {
    OrderId  buy_order_id = 0;
    OrderId  sell_order_id = 0;
    Price    price = 0;
    Quantity quantity = 0;
};

} // namespace LimitOrderBook
