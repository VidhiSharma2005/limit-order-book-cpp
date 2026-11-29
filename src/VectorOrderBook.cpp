#include "VectorOrderBook.h"
#include <algorithm>
#include <iostream>
#include <iterator>

// Find a price level in either the BUY or SELL vector.
std::vector<VectorOrderBook::PriceLevel>::iterator
VectorOrderBook::findPriceLevel(OrderSide side, int64_t price)
{
    auto &levels = (side == OrderSide::BUY) ? bids : asks;

    if (side == OrderSide::BUY)
    {
        // BUY levels are sorted in descending order.
        auto it = std::lower_bound(
            levels.begin(),
            levels.end(),
            price,
            [](const PriceLevel &level, int64_t target)
            {
                return level.price > target;
            });

        if (it != levels.end() && it->price == price)
            return it;

        return levels.end();
    }
    else
    {
        // SELL levels are sorted in ascending order.
        auto it = std::lower_bound(
            levels.begin(),
            levels.end(),
            price,
            [](const PriceLevel &level, int64_t target)
            {
                return level.price < target;
            });

        if (it != levels.end() && it->price == price)
            return it;

        return levels.end();
    }
}

// Const overload: allows lookup from const member functions.
std::vector<VectorOrderBook::PriceLevel>::const_iterator
VectorOrderBook::findPriceLevel(OrderSide side, int64_t price) const
{
    const auto &levels = (side == OrderSide::BUY) ? bids : asks;

    if (side == OrderSide::BUY)
    {
        auto it = std::lower_bound(
            levels.begin(),
            levels.end(),
            price,
            [](const PriceLevel &level, int64_t target)
            {
                return level.price > target;
            });

        if (it != levels.end() && it->price == price)
            return it;

        return levels.end();
    }
    else
    {
        auto it = std::lower_bound(
            levels.begin(),
            levels.end(),
            price,
            [](const PriceLevel &level, int64_t target)
            {
                return level.price < target;
            });

        if (it != levels.end() && it->price == price)
            return it;

        return levels.end();
    }
}

std::vector<VectorOrderBook::PriceLevel>::iterator
VectorOrderBook::getOrCreatePriceLevel(OrderSide side, int64_t price)
{
    auto &levels = (side == OrderSide::BUY) ? bids : asks;

    // Reuse the level if it already exists.
    auto existing = findPriceLevel(side, price);

    if (existing != levels.end())
        return existing;

    // Find the correct sorted insertion position.
    auto position = std::lower_bound(
        levels.begin(),
        levels.end(),
        price,
        [side](const PriceLevel &level, int64_t target)
        {
            if (side == OrderSide::BUY)
                return level.price > target;

            return level.price < target;
        });

    // Insert a new empty price level.
    return levels.insert(position, PriceLevel{price, {}});
}

void VectorOrderBook::matchOrder(Order &incomingOrder)
{
    // Incoming BUY consumes the lowest-priced SELL orders first.
    if (incomingOrder.side == OrderSide::BUY)
    {
        while (incomingOrder.quantity > 0 && !asks.empty())
        {
            // Best ASK is the first element (ascending order).
            auto &bestAsk = asks.front();

            // Stop if the incoming BUY cannot afford this ASK.
            if (incomingOrder.price < bestAsk.price)
                break;

            // FIFO: match against the oldest order at this price.
            Order &restingOrder = bestAsk.orders.front();

            int tradedQuantity = std::min(
                incomingOrder.quantity,
                restingOrder.quantity);

            // Record the trade at the resting order's price.
            trades.push_back({incomingOrder.orderId,
                              restingOrder.orderId,
                              restingOrder.price,
                              tradedQuantity});

            // Update remaining quantities.
            incomingOrder.quantity -= tradedQuantity;
            restingOrder.quantity -= tradedQuantity;

            // Remove a fully executed resting order.
            if (restingOrder.quantity == 0)
            {
                orderLookup.erase(restingOrder.orderId);
                bestAsk.orders.pop_front();
            }

            // Remove the price level if no orders remain.
            if (bestAsk.orders.empty())
                asks.erase(asks.begin());
        }
    }
    else
    {
        // Incoming SELL consumes the highest-priced BUY orders first.
        while (incomingOrder.quantity > 0 && !bids.empty())
        {
            // Best BID is the first element (descending order).
            auto &bestBid = bids.front();

            // Stop if the incoming SELL cannot sell at this BID.
            if (incomingOrder.price > bestBid.price)
                break;

            // FIFO: match against the oldest order at this price.
            Order &restingOrder = bestBid.orders.front();

            int tradedQuantity = std::min(
                incomingOrder.quantity,
                restingOrder.quantity);

            // Record the trade at the resting order's price.
            trades.push_back({restingOrder.orderId,
                              incomingOrder.orderId,
                              restingOrder.price,
                              tradedQuantity});

            // Update remaining quantities.
            incomingOrder.quantity -= tradedQuantity;
            restingOrder.quantity -= tradedQuantity;

            // Remove a fully executed resting order.
            if (restingOrder.quantity == 0)
            {
                orderLookup.erase(restingOrder.orderId);
                bestBid.orders.pop_front();
            }

            // Remove the price level if no orders remain.
            if (bestBid.orders.empty())
                bids.erase(bids.begin());
        }
    }
}

int VectorOrderBook::addOrder(
    OrderSide side,
    int64_t price,
    int quantity)
{
    if (price <= 0 || quantity <= 0)
        return -1;

    // Assign a unique order ID.
    Order incomingOrder(nextOrderId++, side, price, quantity);

    // Attempt to match immediately.
    matchOrder(incomingOrder);

    // Store any unfilled quantity in the book.
    if (incomingOrder.quantity > 0)
    {
        auto level = getOrCreatePriceLevel(side, price);

        level->orders.push_back(incomingOrder);

        auto orderIterator = std::prev(level->orders.end());

        orderLookup.emplace(
            incomingOrder.orderId,
            OrderLocation{
                side,
                price,
                orderIterator});
    }

    return incomingOrder.orderId;
}

const std::vector<Trade> &VectorOrderBook::getTrades() const
{
    return trades;
}

int VectorOrderBook::getQuantityAtPrice(
    OrderSide side,
    int64_t price) const
{
    auto level = findPriceLevel(side, price);

    if (level == (side == OrderSide::BUY ? bids.end() : asks.end()))
        return 0;

    int totalQuantity = 0;

    for (const auto &order : level->orders)
        totalQuantity += order.quantity;

    return totalQuantity;
}

bool VectorOrderBook::hasOrder(int orderId) const
{
    return orderLookup.find(orderId) != orderLookup.end();
}

bool VectorOrderBook::cancelOrder(int orderId)
{
    // Find the order directly using its ID.
    auto lookupIt = orderLookup.find(orderId);

    if (lookupIt == orderLookup.end())
        return false;

    // Copy its location before modifying the lookup map.
    OrderLocation location = lookupIt->second;

    // Find the corresponding price level.
    auto level = findPriceLevel(location.side, location.price);

    if (level == (location.side == OrderSide::BUY ? bids.end() : asks.end()))
        return false;

    // Erase the specific order using its stored list iterator.
    level->orders.erase(location.iterator);

    // Remove the price level if it is now empty.
    if (level->orders.empty())
    {
        if (location.side == OrderSide::BUY)
            bids.erase(level);
        else
            asks.erase(level);
    }

    // Remove the order-ID lookup entry.
    orderLookup.erase(lookupIt);

    return true;
}

void VectorOrderBook::displayOrderBook() const
{
    std::cout << "\n========== ORDER BOOK ==========\n";

    std::cout << "\nASKS (SELL ORDERS)\n";

    for (const auto &level : asks)
    {
        int totalQuantity = 0;

        for (const auto &order : level.orders)
            totalQuantity += order.quantity;

        std::cout << "Price: " << level.price
                  << " | Quantity: " << totalQuantity << '\n';
    }

    std::cout << "\nBIDS (BUY ORDERS)\n";

    for (const auto &level : bids)
    {
        int totalQuantity = 0;

        for (const auto &order : level.orders)
            totalQuantity += order.quantity;

        std::cout << "Price: " << level.price
                  << " | Quantity: " << totalQuantity << '\n';
    }

    std::cout << "\n================================\n";
}

void VectorOrderBook::displayTrades() const
{
    std::cout << "\n========== TRADE HISTORY ==========\n";

    if (trades.empty())
    {
        std::cout << "No trades executed yet.\n";
        return;
    }

    for (const auto &trade : trades)
    {
        std::cout << "Buy Order: " << trade.buyOrderId
                  << " | Sell Order: " << trade.sellOrderId
                  << " | Price: " << trade.executionPrice
                  << " | Quantity: " << trade.quantity << '\n';
    }

    std::cout << "===================================\n";
}

int VectorOrderBook::modifyOrder(
    int orderId,
    int64_t newPrice,
    int newQuantity)
{
    if (newPrice <= 0 || newQuantity <= 0)
        return -1;

    auto lookupIt = orderLookup.find(orderId);

    if (lookupIt == orderLookup.end())
        return -1;

    OrderLocation location = lookupIt->second;
    Order &existingOrder = *location.iterator;

    // No change: preserve the original order and its priority.
    if (newPrice == existingOrder.price &&
        newQuantity == existingOrder.quantity)
    {
        return orderId;
    }

    // Quantity reduction at the same price preserves priority.
    if (newPrice == existingOrder.price &&
        newQuantity < existingOrder.quantity)
    {
        existingOrder.quantity = newQuantity;
        return orderId;
    }

    // Price change or quantity increase loses time priority.
    OrderSide side = location.side;

    if (!cancelOrder(orderId))
        return -1;

    return addOrder(side, newPrice, newQuantity);
}

int VectorOrderBook::previewModifyOrderId(
    int orderId,
    int64_t newPrice,
    int newQuantity) const
{
    if (newPrice <= 0 || newQuantity <= 0)
        return -1;

    auto lookup = orderLookup.find(orderId);

    if (lookup == orderLookup.end())
        return -1;

    const Order &existingOrder = *lookup->second.iterator;

    // Same price and quantity not increased:
    // original order ID is retained.
    if (newPrice == existingOrder.price &&
        newQuantity <= existingOrder.quantity)
    {
        return orderId;
    }

    // Replacement order will receive the next ID.
    return nextOrderId;
}

bool VectorOrderBook::validate() const
{
    std::size_t restingOrderCount = 0;

    // Validate BUY price levels.
    for (std::size_t i = 0; i < bids.size(); ++i)
    {
        const auto &level = bids[i];

        // BUY levels must be strictly descending.
        if (i > 0 && bids[i - 1].price <= level.price)
            return false;

        if (level.orders.empty())
            return false;

        for (auto it = level.orders.begin();
             it != level.orders.end(); ++it)
        {
            const Order &order = *it;
            ++restingOrderCount;

            if (order.side != OrderSide::BUY ||
                order.price != level.price ||
                order.quantity <= 0)
            {
                return false;
            }

            auto lookupIt = orderLookup.find(order.orderId);

            if (lookupIt == orderLookup.end())
                return false;

            const OrderLocation &location = lookupIt->second;

            if (location.side != OrderSide::BUY ||
                location.price != level.price ||
                location.iterator != it)
            {
                return false;
            }
        }
    }

    // Validate SELL price levels.
    for (std::size_t i = 0; i < asks.size(); ++i)
    {
        const auto &level = asks[i];

        // SELL levels must be strictly ascending.
        if (i > 0 && asks[i - 1].price >= level.price)
            return false;

        if (level.orders.empty())
            return false;

        for (auto it = level.orders.begin();
             it != level.orders.end(); ++it)
        {
            const Order &order = *it;
            ++restingOrderCount;

            if (order.side != OrderSide::SELL ||
                order.price != level.price ||
                order.quantity <= 0)
            {
                return false;
            }

            auto lookupIt = orderLookup.find(order.orderId);

            if (lookupIt == orderLookup.end())
                return false;

            const OrderLocation &location = lookupIt->second;

            if (location.side != OrderSide::SELL ||
                location.price != level.price ||
                location.iterator != it)
            {
                return false;
            }
        }
    }

    // Every resting order must have exactly one lookup entry.
    if (restingOrderCount != orderLookup.size())
        return false;

    return true;
}
