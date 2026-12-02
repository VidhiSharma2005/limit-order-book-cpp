#ifndef HEAP_ORDER_BOOK_H
#define HEAP_ORDER_BOOK_H

#include "Order.h"
#include "Trade.h"

#include <cstdint>
#include <list>
#include <queue>
#include <unordered_map>
#include <vector>

#include <functional>

class HeapOrderBook
{
private:
    struct PriceLevel
    {
        int64_t price;
        std::list<Order> orders;
        uint64_t generation;
    };

    struct HeapEntry
    {
        int64_t price;
        uint64_t generation;
    };

    struct BidCompare
    {
        bool operator()(const HeapEntry &a, const HeapEntry &b) const
        {
            return a.price < b.price;
        }
    };

    struct AskCompare
    {
        bool operator()(const HeapEntry &a, const HeapEntry &b) const
        {
            return a.price > b.price;
        }
    };

    // BUY: highest price first.
    std::priority_queue<
        HeapEntry,
        std::vector<HeapEntry>,
        BidCompare>
        bidHeap;

    // SELL: lowest price first.
    std::priority_queue<
        HeapEntry,
        std::vector<HeapEntry>,
        AskCompare>
        askHeap;

    // Active price levels.
    std::unordered_map<int64_t, PriceLevel> bids;
    std::unordered_map<int64_t, PriceLevel> asks;

    struct OrderLocation
    {
        OrderSide side;
        int64_t price;
        std::list<Order>::iterator iterator;
    };

    std::unordered_map<int, OrderLocation> orderLookup;

    std::vector<Trade> trades;

    int nextOrderId = 1;
    uint64_t nextGeneration = 1;

    void matchOrder(Order &incomingOrder);

    void cleanStaleLevels(OrderSide side);

    PriceLevel &getOrCreatePriceLevel(
        OrderSide side,
        int64_t price);

public:
    const std::vector<Trade> &getTrades() const;

    int getQuantityAtPrice(OrderSide side, int64_t price) const;

    int addOrder(OrderSide side, int64_t price, int quantity);

    void displayOrderBook() const;
    void displayTrades() const;

    bool hasOrder(int orderId) const;
    bool cancelOrder(int orderId);

    int modifyOrder(int orderId, int64_t newPrice, int newQuantity);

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
