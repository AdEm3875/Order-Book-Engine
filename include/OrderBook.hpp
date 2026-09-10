#pragma once
#include "Trade.hpp"
#include "Order.hpp"
#include "Types.hpp"

#include <list>
#include <vector>
#include <map>
#include <unordered_map>
#include <functional>

namespace LimitOrderBook {
    class OrderBook {
        public:
            OrderBook()=default;
            std::vector<Trade> addOrder(const Order& order);
            bool cancelOrder(OrderId id);
            // Status queries
            [[nodiscard]] bool hasOrder(OrderId id) const;
            [[nodiscard]] std::size_t totalOrders() const;


        private:
            struct OrderLocation{
                Price price;
                Side side;
                std::list<Order>::iterator iterator;
            };
            std::map<Price, std::list<Order>, std::greater<Price>> bids_;
            std::map<Price, std::list<Order>, std::less<Price>> asks_;
            std::unordered_map<OrderId, OrderLocation> order_map_;
            std::vector<Trade> matchOrder(Order& incoming);

    };
};


