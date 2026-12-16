#pragma once

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace LimitOrderBook {

using Price    = std::uint64_t;
using Quantity = std::uint32_t;
using OrderId  = std::uint64_t;

enum class Side : std::uint8_t {
    Buy,
    Sell
};

enum class OrderType : std::uint8_t {
    Limit,   // GTC: matches up to limit price, remainder rests
    Market,  // Executes at best available prices, remainder canceled
    IOC,     // Matches up to limit price, remainder canceled
    FOK      // Fills completely at limit price or rejected
};

enum class OrderStatus : std::uint8_t {
    Filled,
    PartiallyFilled,
    Resting,
    Canceled,
    Rejected
};

struct PriceLevelInfo {
    Price       price = 0;
    Quantity    total_quantity = 0;
    std::size_t order_count = 0;
};

constexpr std::string_view toString(Side side) noexcept {
    return side == Side::Buy ? "BUY" : "SELL";
}

constexpr std::string_view toString(OrderType type) noexcept {
    switch (type) {
        case OrderType::Limit:  return "LIMIT";
        case OrderType::Market: return "MARKET";
        case OrderType::IOC:    return "IOC";
        case OrderType::FOK:    return "FOK";
    }
    return "UNKNOWN";
}

constexpr std::string_view toString(OrderStatus status) noexcept {
    switch (status) {
        case OrderStatus::Filled:          return "FILLED";
        case OrderStatus::PartiallyFilled: return "PARTIALLY_FILLED";
        case OrderStatus::Resting:         return "RESTING";
        case OrderStatus::Canceled:        return "CANCELED";
        case OrderStatus::Rejected:        return "REJECTED";
    }
    return "UNKNOWN";
}

} // namespace LimitOrderBook
