#ifndef VECTOR_ORDER_BOOK_H
#define VECTOR_ORDER_BOOK_H

#include "Order.h"
#include "Trade.h"

#include <list>
#include <unordered_map>
#include <vector>
#include <cstdint>

class VectorOrderBook
{

private:
    struct PriceLevel
    {
        int64_t price;
        std::list<Order> orders;
    };

    // BUY: descending price order
    std::vector<PriceLevel> bids;

    // SELL: ascending price order
    std::vector<PriceLevel> asks;

    struct OrderLocation
    {
        OrderSide side;
        int64_t price;
        std::list<Order>::iterator iterator;
    };

    // Fast order-ID lookup
    std::unordered_map<int, OrderLocation> orderLookup;

    std::vector<Trade> trades;
    int nextOrderId = 1;

    void matchOrder(Order &incomingOrder);
    std::vector<PriceLevel>::iterator findPriceLevel(
    OrderSide side,
    int64_t price
);

std::vector<PriceLevel>::const_iterator findPriceLevel(
    OrderSide side,
    int64_t price
) const;

std::vector<PriceLevel>::iterator getOrCreatePriceLevel(
    OrderSide side,
    int64_t price
);

public:
    const std::vector<Trade> &getTrades() const;

    int getQuantityAtPrice(
        OrderSide side,
        int64_t price) const;

    int addOrder(
        OrderSide side,
        int64_t price,
        int quantity);

    void displayOrderBook() const;
    void displayTrades() const;

    bool hasOrder(int orderId) const;
    bool cancelOrder(int orderId);

    int modifyOrder(
        int orderId,
        int64_t newPrice,
        int newQuantity);

    bool validate() const;

    int peekNextOrderId() const
    {
        return nextOrderId;
    }

    int previewModifyOrderId(
        int orderId,
        int64_t newPrice,
        int newQuantity) const;
};

#endif
