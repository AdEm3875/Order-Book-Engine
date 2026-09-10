#pragma once

#include <cstdint>

namespace LimitOrderBook {

using Price    = std::uint64_t;
using Quantity = std::uint32_t;
using OrderId  = std::uint64_t;

enum class Side : std::uint8_t {
    Buy,
    Sell
};

enum class OrderType : std::uint8_t {
    Limit,
    Market
};

} // namespace LimitOrderBook