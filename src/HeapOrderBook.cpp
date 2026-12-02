#include "HeapOrderBook.h"

#include <algorithm>
#include <iostream>
#include <iterator>
#include <unordered_set>
#include <functional>

// Returns the active price level, creating it if necessary.
HeapOrderBook::PriceLevel &HeapOrderBook::getOrCreatePriceLevel(
    OrderSide side,
    int64_t price)
{
    auto &levels = (side == OrderSide::BUY) ? bids : asks;

    auto it = levels.find(price);

    if (it != levels.end())
    {
        return it->second;
    }

    uint64_t generation = nextGeneration++;

    auto [newIt, inserted] = levels.emplace(
        price,
        PriceLevel{price, {}, generation});

    if (inserted)
    {
        HeapEntry entry{price, generation};

        if (side == OrderSide::BUY)
        {
            bidHeap.push(entry);
        }
        else
        {
            askHeap.push(entry);
        }
    }

    return newIt->second;
}

// Removes stale entries from the top of the relevant heap.
void HeapOrderBook::cleanStaleLevels(OrderSide side)
{
    if (side == OrderSide::BUY)
    {
        while (!bidHeap.empty())
        {
            HeapEntry entry = bidHeap.top();

            auto it = bids.find(entry.price);

            if (it != bids.end() &&
                it->second.generation == entry.generation &&
                !it->second.orders.empty())
            {
                break;
            }

            bidHeap.pop();
        }
    }
    else
    {
        while (!askHeap.empty())
        {
            HeapEntry entry = askHeap.top();

            auto it = asks.find(entry.price);

            if (it != asks.end() &&
                it->second.generation == entry.generation &&
                !it->second.orders.empty())
            {
                break;
            }

            askHeap.pop();
        }
    }
}

void HeapOrderBook::matchOrder(Order &incomingOrder)
{
    // An incoming BUY order matches against the best SELL orders.
    if (incomingOrder.side == OrderSide::BUY)
    {
        while (incomingOrder.quantity > 0)
        {
            // Remove invalid entries from the top of the ask heap.
            cleanStaleLevels(OrderSide::SELL);

            if (askHeap.empty())
            {
                break;
            }

            // The lowest SELL price is the best ask.
            int64_t bestAsk = askHeap.top().price;

            // No more asks are available at a price we can accept.
            if (bestAsk > incomingOrder.price)
            {
                break;
            }

            auto levelIt = asks.find(bestAsk);
            auto &orders = levelIt->second.orders;

            // FIFO: match against the oldest resting SELL order.
            Order &restingOrder = orders.front();

            int tradedQuantity = std::min(
                incomingOrder.quantity,
                restingOrder.quantity);

            // Execute at the resting order's price.
            trades.push_back({incomingOrder.orderId,
                              restingOrder.orderId,
                              restingOrder.price,
                              tradedQuantity});

            incomingOrder.quantity -= tradedQuantity;
            restingOrder.quantity -= tradedQuantity;

            // Remove a fully executed resting order.
            if (restingOrder.quantity == 0)
            {
                orderLookup.erase(restingOrder.orderId);
                orders.pop_front();
            }

            // Remove an empty price level from the hash map.
            // Its heap entry becomes stale and will be cleaned later.
            if (orders.empty())
            {
                asks.erase(levelIt);
            }
        }
    }
    // An incoming SELL order matches against the best BUY orders.
    else
    {
        while (incomingOrder.quantity > 0)
        {
            cleanStaleLevels(OrderSide::BUY);

            if (bidHeap.empty())
            {
                break;
            }

            // The highest BUY price is the best bid.
            int64_t bestBid = bidHeap.top().price;

            if (bestBid < incomingOrder.price)
            {
                break;
            }

            auto levelIt = bids.find(bestBid);
            auto &orders = levelIt->second.orders;

            // FIFO: match against the oldest resting BUY order.
            Order &restingOrder = orders.front();

            int tradedQuantity = std::min(
                incomingOrder.quantity,
                restingOrder.quantity);

            trades.push_back({restingOrder.orderId,
                              incomingOrder.orderId,
                              restingOrder.price,
                              tradedQuantity});

            incomingOrder.quantity -= tradedQuantity;
            restingOrder.quantity -= tradedQuantity;

            if (restingOrder.quantity == 0)
            {
                orderLookup.erase(restingOrder.orderId);
                orders.pop_front();
            }

            if (orders.empty())
            {
                bids.erase(levelIt);
            }
        }
    }

    // If the incoming order wasn't completely filled,
    // add its remaining quantity to its own side of the book.
    if (incomingOrder.quantity > 0)
    {
        auto &level = getOrCreatePriceLevel(
            incomingOrder.side,
            incomingOrder.price);

        level.orders.push_back(incomingOrder);

        auto orderIt = std::prev(level.orders.end());

        orderLookup.emplace(
            incomingOrder.orderId,
            OrderLocation{
                incomingOrder.side,
                incomingOrder.price,
                orderIt});
    }
}

int HeapOrderBook::addOrder(
    OrderSide side,
    int64_t price,
    int quantity)
{
    // Reject invalid orders.
    if (price <= 0 || quantity <= 0)
    {
        return -1;
    }

    // Assign a unique order ID.
    int orderId = nextOrderId++;

    // Construct the incoming order.
    Order incomingOrder(
        orderId,
        side,
        price,
        quantity);

    // Match it against the opposite side.
    matchOrder(incomingOrder);

    return orderId;
}

const std::vector<Trade> &HeapOrderBook::getTrades() const
{
    return trades;
}

int HeapOrderBook::getQuantityAtPrice(
    OrderSide side,
    int64_t price) const
{
    const auto &levels = (side == OrderSide::BUY) ? bids : asks;

    auto it = levels.find(price);

    if (it == levels.end())
    {
        return 0;
    }

    int totalQuantity = 0;

    for (const Order &order : it->second.orders)
    {
        totalQuantity += order.quantity;
    }

    return totalQuantity;
}

bool HeapOrderBook::hasOrder(int orderId) const
{
    return orderLookup.find(orderId) != orderLookup.end();
}

void HeapOrderBook::displayOrderBook() const
{
    std::cout << "\n========== HEAP ORDER BOOK ==========\n";

    // Collect and sort BUY prices: highest to lowest.
    std::vector<int64_t> bidPrices;

    for (const auto &[price, level] : bids)
    {
        bidPrices.push_back(price);
    }

    std::sort(
        bidPrices.begin(),
        bidPrices.end(),
        std::greater<int64_t>());

    std::cout << "\n----------- BUY ORDERS --------------\n";

    for (int64_t price : bidPrices)
    {
        const auto &level = bids.at(price);

        std::cout << "Price: " << price << " | ";

        for (const Order &order : level.orders)
        {
            std::cout << "[ID: " << order.orderId
                      << ", Qty: " << order.quantity << "] ";
        }

        std::cout << '\n';
    }

    // Collect and sort SELL prices: lowest to highest.
    std::vector<int64_t> askPrices;

    for (const auto &[price, level] : asks)
    {
        askPrices.push_back(price);
    }

    std::sort(askPrices.begin(), askPrices.end());

    std::cout << "\n----------- SELL ORDERS -------------\n";

    for (int64_t price : askPrices)
    {
        const auto &level = asks.at(price);

        std::cout << "Price: " << price << " | ";

        for (const Order &order : level.orders)
        {
            std::cout << "[ID: " << order.orderId
                      << ", Qty: " << order.quantity << "] ";
        }

        std::cout << '\n';
    }

    std::cout << "=====================================\n";
}

void HeapOrderBook::displayTrades() const
{
    std::cout << "\n========== EXECUTED TRADES ==========\n";

    if (trades.empty())
    {
        std::cout << "No trades executed yet.\n";
        return;
    }

    for (const Trade &trade : trades)
    {
        std::cout << "BUY ID: " << trade.buyOrderId
                  << " | SELL ID: " << trade.sellOrderId
                  << " | Price: " << trade.executionPrice
                  << " | Quantity: " << trade.quantity
                  << '\n';
    }

    std::cout << "=====================================\n";
}

bool HeapOrderBook::cancelOrder(int orderId)
{
    // Find the order directly using its ID.
    auto orderIt = orderLookup.find(orderId);

    if (orderIt == orderLookup.end())
    {
        return false;
    }

    // Retrieve the order's location.
    OrderLocation location = orderIt->second;

    // Select the correct side of the book.
    auto &levels = (location.side == OrderSide::BUY)
                       ? bids
                       : asks;

    // Find the price level containing this order.
    auto levelIt = levels.find(location.price);

    if (levelIt == levels.end())
    {
        return false;
    }

    auto &orders = levelIt->second.orders;

    // Erase the order using its stored list iterator.
    orders.erase(location.iterator);

    // Remove the order from the ID lookup.
    orderLookup.erase(orderIt);

    // If this was the last order at this price,
    // remove the price level from the hash map.
    if (orders.empty())
    {
        levels.erase(levelIt);

        // The corresponding heap entry is now stale.
        // cleanStaleLevels() will remove it when it reaches the top.
    }

    return true;
}

int HeapOrderBook::modifyOrder(
    int orderId,
    int64_t newPrice,
    int newQuantity)
{
    // Reject invalid modifications.
    if (newPrice <= 0 || newQuantity <= 0)
    {
        return -1;
    }

    // Find the existing order.
    auto orderIt = orderLookup.find(orderId);

    if (orderIt == orderLookup.end())
    {
        return -1;
    }

    // Retrieve its location.
    OrderLocation location = orderIt->second;

    auto &levels = (location.side == OrderSide::BUY)
                       ? bids
                       : asks;

    auto levelIt = levels.find(location.price);

    if (levelIt == levels.end())
    {
        return -1;
    }

    // Access the actual order through its stored list iterator.
    Order &order = *location.iterator;

    // Same price and same quantity: nothing changes.
    if (newPrice == order.price &&
        newQuantity == order.quantity)
    {
        return orderId;
    }

    // Same price with reduced quantity:
    // preserve the order's existing time priority.
    if (newPrice == order.price &&
        newQuantity < order.quantity)
    {
        order.quantity = newQuantity;
        return orderId;
    }

    // Price change or quantity increase:
    // cancel the old order and submit a new one.
    OrderSide side = location.side;

    cancelOrder(orderId);

    return addOrder(side, newPrice, newQuantity);
}

int HeapOrderBook::previewModifyOrderId(
    int orderId,
    int64_t newPrice,
    int newQuantity) const
{
    if (newPrice <= 0 || newQuantity <= 0)
    {
        return -1;
    }

    auto it = orderLookup.find(orderId);

    if (it == orderLookup.end())
    {
        return -1;
    }

    const Order &order = *it->second.iterator;

    // Same price and reduced (or unchanged) quantity:
    // the existing order ID is retained.
    if (newPrice == order.price &&
        newQuantity <= order.quantity)
    {
        return orderId;
    }

    // Otherwise, modification creates a new order.
    return nextOrderId;
}

bool HeapOrderBook::validate() const
{
    // Count how many times each price/generation pair
    // appears in the bid heap.
    std::unordered_map<
        int64_t,
        std::unordered_map<uint64_t, int>>
        bidEntryCounts;

    // Copying a priority_queue lets us inspect every entry
    // without modifying the actual heap.
    auto bidCopy = bidHeap;

    while (!bidCopy.empty())
    {
        HeapEntry entry = bidCopy.top();
        bidCopy.pop();

        bidEntryCounts[entry.price][entry.generation]++;
    }

    // Do the same for the ask heap.
    std::unordered_map<
        int64_t,
        std::unordered_map<uint64_t, int>>
        askEntryCounts;

    auto askCopy = askHeap;

    while (!askCopy.empty())
    {
        HeapEntry entry = askCopy.top();
        askCopy.pop();

        askEntryCounts[entry.price][entry.generation]++;
    }

    std::unordered_set<int> encounteredOrderIds;

    int totalOrders = 0;

    // Validate all active price levels and their orders.
    auto validateLevels = [&](
                              const auto &levels,
                              OrderSide expectedSide,
                              const auto &heapEntryCounts) -> bool
    {
        for (const auto &[price, level] : levels)
        {
            // The level must agree with its map key.
            if (level.price != price)
            {
                return false;
            }

            // Active price levels cannot be empty.
            if (level.orders.empty())
            {
                return false;
            }

            // Every active price level must have exactly
            // one corresponding current heap entry.
            auto priceIt = heapEntryCounts.find(price);

            if (priceIt == heapEntryCounts.end())
            {
                return false;
            }

            auto generationIt =
                priceIt->second.find(level.generation);

            if (generationIt == priceIt->second.end() ||
                generationIt->second != 1)
            {
                return false;
            }

            // Validate every order at this price.
            for (auto orderIt = level.orders.begin();
                 orderIt != level.orders.end();
                 ++orderIt)
            {
                const Order &order = *orderIt;

                if (order.orderId <= 0 ||
                    order.quantity <= 0 ||
                    order.price != price ||
                    order.side != expectedSide)
                {
                    return false;
                }

                // An order ID must occur only once.
                if (!encounteredOrderIds.insert(
                                            order.orderId)
                         .second)
                {
                    return false;
                }

                // Every resting order must exist in orderLookup.
                auto lookupIt =
                    orderLookup.find(order.orderId);

                if (lookupIt == orderLookup.end())
                {
                    return false;
                }

                const OrderLocation &location =
                    lookupIt->second;

                // The lookup must point to this exact order.
                if (location.side != expectedSide ||
                    location.price != price ||
                    location.iterator != orderIt)
                {
                    return false;
                }

                ++totalOrders;
            }
        }

        return true;
    };

    if (!validateLevels(
            bids,
            OrderSide::BUY,
            bidEntryCounts))
    {
        return false;
    }

    if (!validateLevels(
            asks,
            OrderSide::SELL,
            askEntryCounts))
    {
        return false;
    }

    // Every lookup entry must correspond to exactly one
    // active resting order.
    if (totalOrders != static_cast<int>(orderLookup.size()))
    {
        return false;
    }

    return true;
}
