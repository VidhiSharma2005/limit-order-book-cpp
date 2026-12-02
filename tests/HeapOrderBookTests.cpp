#include "OrderBook.h"
#include "HeapOrderBook.h"

#include <gtest/gtest.h>
#include <random>
#include <vector>
#include <string>

template <typename BookA, typename BookB>
void expectEquivalent(
    const BookA &mapBook,
    const BookB &heapBook,
    const std::vector<int64_t> &prices,
    const std::vector<int> &orderIds)
{
    EXPECT_TRUE(mapBook.validate());
    EXPECT_TRUE(heapBook.validate());

    EXPECT_EQ(mapBook.peekNextOrderId(), heapBook.peekNextOrderId());

    for (OrderSide side : {OrderSide::BUY, OrderSide::SELL})
    {
        for (int64_t price : prices)
        {
            EXPECT_EQ(
                mapBook.getQuantityAtPrice(side, price),
                heapBook.getQuantityAtPrice(side, price));
        }
    }

    for (int id : orderIds)
    {
        EXPECT_EQ(mapBook.hasOrder(id), heapBook.hasOrder(id));
    }

    const auto &mapTrades = mapBook.getTrades();
    const auto &heapTrades = heapBook.getTrades();

    ASSERT_EQ(mapTrades.size(), heapTrades.size());

    for (size_t i = 0; i < mapTrades.size(); ++i)
    {
        EXPECT_EQ(mapTrades[i].buyOrderId, heapTrades[i].buyOrderId);
        EXPECT_EQ(mapTrades[i].sellOrderId, heapTrades[i].sellOrderId);
        EXPECT_EQ(mapTrades[i].executionPrice, heapTrades[i].executionPrice);
        EXPECT_EQ(mapTrades[i].quantity, heapTrades[i].quantity);
    }
}

TEST(HeapOrderBookTests, PreservesFIFOAndSupportsPartialFills)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    int sell1Map = mapBook.addOrder(OrderSide::SELL, 100, 5);
    int sell1Heap = heapBook.addOrder(OrderSide::SELL, 100, 5);

    int sell2Map = mapBook.addOrder(OrderSide::SELL, 100, 7);
    int sell2Heap = heapBook.addOrder(OrderSide::SELL, 100, 7);

    int buyMap = mapBook.addOrder(OrderSide::BUY, 100, 8);
    int buyHeap = heapBook.addOrder(OrderSide::BUY, 100, 8);

    EXPECT_EQ(sell1Map, sell1Heap);
    EXPECT_EQ(sell2Map, sell2Heap);
    EXPECT_EQ(buyMap, buyHeap);

    expectEquivalent(
        mapBook, heapBook,
        {100},
        {sell1Map, sell2Map, buyMap});

    const auto &trades = heapBook.getTrades();

    ASSERT_EQ(trades.size(), 2u);

    EXPECT_EQ(trades[0].sellOrderId, sell1Heap);
    EXPECT_EQ(trades[0].quantity, 5);

    EXPECT_EQ(trades[1].sellOrderId, sell2Heap);
    EXPECT_EQ(trades[1].quantity, 3);

    EXPECT_EQ(heapBook.getQuantityAtPrice(OrderSide::SELL, 100), 4);
}

TEST(HeapOrderBookTests, MatchesBestAskPriceFirst)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    int sell102Map = mapBook.addOrder(OrderSide::SELL, 102, 4);
    int sell102Heap = heapBook.addOrder(OrderSide::SELL, 102, 4);

    int sell101Map = mapBook.addOrder(OrderSide::SELL, 101, 3);
    int sell101Heap = heapBook.addOrder(OrderSide::SELL, 101, 3);

    int buyMap = mapBook.addOrder(OrderSide::BUY, 102, 5);
    int buyHeap = heapBook.addOrder(OrderSide::BUY, 102, 5);

    EXPECT_EQ(sell102Map, sell102Heap);
    EXPECT_EQ(sell101Map, sell101Heap);
    EXPECT_EQ(buyMap, buyHeap);

    expectEquivalent(
        mapBook, heapBook,
        {101, 102},
        {sell102Map, sell101Map, buyMap});

    const auto &trades = heapBook.getTrades();

    ASSERT_EQ(trades.size(), 2u);

    EXPECT_EQ(trades[0].sellOrderId, sell101Heap);
    EXPECT_EQ(trades[0].executionPrice, 101);
    EXPECT_EQ(trades[0].quantity, 3);

    EXPECT_EQ(trades[1].sellOrderId, sell102Heap);
    EXPECT_EQ(trades[1].executionPrice, 102);
    EXPECT_EQ(trades[1].quantity, 2);

    EXPECT_EQ(heapBook.getQuantityAtPrice(OrderSide::SELL, 102), 2);
}

TEST(HeapOrderBookTests, MatchesBestBidPriceFirst)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    int buy98Map = mapBook.addOrder(OrderSide::BUY, 98, 4);
    int buy98Heap = heapBook.addOrder(OrderSide::BUY, 98, 4);

    int buy100Map = mapBook.addOrder(OrderSide::BUY, 100, 3);
    int buy100Heap = heapBook.addOrder(OrderSide::BUY, 100, 3);

    int sell98Map = mapBook.addOrder(OrderSide::SELL, 98, 5);
    int sell98Heap = heapBook.addOrder(OrderSide::SELL, 98, 5);

    EXPECT_EQ(buy98Map, buy98Heap);
    EXPECT_EQ(buy100Map, buy100Heap);
    EXPECT_EQ(sell98Map, sell98Heap);

    expectEquivalent(
        mapBook, heapBook,
        {98, 100},
        {buy98Map, buy100Map, sell98Map});

    const auto &trades = heapBook.getTrades();

    ASSERT_EQ(trades.size(), 2u);

    EXPECT_EQ(trades[0].buyOrderId, buy100Heap);
    EXPECT_EQ(trades[0].executionPrice, 100);
    EXPECT_EQ(trades[0].quantity, 3);

    EXPECT_EQ(trades[1].buyOrderId, buy98Heap);
    EXPECT_EQ(trades[1].executionPrice, 98);
    EXPECT_EQ(trades[1].quantity, 2);

    EXPECT_EQ(heapBook.getQuantityAtPrice(OrderSide::BUY, 98), 2);
}

TEST(HeapOrderBookTests, HandlesCancellationAndRecreatedPriceLevels)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    int oldMapId = mapBook.addOrder(OrderSide::BUY, 100, 5);
    int oldHeapId = heapBook.addOrder(OrderSide::BUY, 100, 5);

    int lowerMapId = mapBook.addOrder(OrderSide::BUY, 99, 2);
    int lowerHeapId = heapBook.addOrder(OrderSide::BUY, 99, 2);

    EXPECT_EQ(oldMapId, oldHeapId);
    EXPECT_EQ(lowerMapId, lowerHeapId);

    EXPECT_TRUE(mapBook.cancelOrder(oldMapId));
    EXPECT_TRUE(heapBook.cancelOrder(oldHeapId));

    // Recreate the same price level after its previous level was removed.
    int newMapId = mapBook.addOrder(OrderSide::BUY, 100, 7);
    int newHeapId = heapBook.addOrder(OrderSide::BUY, 100, 7);

    EXPECT_EQ(newMapId, newHeapId);
    EXPECT_NE(newHeapId, oldHeapId);

    expectEquivalent(
        mapBook, heapBook,
        {99, 100},
        {oldMapId, lowerMapId, newMapId});

    // This incoming SELL forces the heap to clean stale entries
    // before matching against the recreated price level.
    int sellMapId = mapBook.addOrder(OrderSide::SELL, 100, 4);
    int sellHeapId = heapBook.addOrder(OrderSide::SELL, 100, 4);

    EXPECT_EQ(sellMapId, sellHeapId);

    expectEquivalent(
        mapBook, heapBook,
        {99, 100},
        {oldMapId, lowerMapId, newMapId, sellMapId});

    EXPECT_FALSE(heapBook.hasOrder(oldHeapId));
    EXPECT_TRUE(heapBook.hasOrder(newHeapId));

    EXPECT_EQ(heapBook.getQuantityAtPrice(OrderSide::BUY, 100), 3);
}

TEST(HeapOrderBookTests, SupportsCancellationAndModification)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    int mapId = mapBook.addOrder(OrderSide::BUY, 100, 10);
    int heapId = heapBook.addOrder(OrderSide::BUY, 100, 10);

    ASSERT_EQ(mapId, heapId);

    int mapReducedId = mapBook.modifyOrder(mapId, 100, 6);
    int heapReducedId = heapBook.modifyOrder(heapId, 100, 6);

    EXPECT_EQ(mapReducedId, heapReducedId);
    EXPECT_EQ(heapReducedId, heapId);

    int mapReplacedId = mapBook.modifyOrder(mapId, 101, 8);
    int heapReplacedId = heapBook.modifyOrder(heapId, 101, 8);

    EXPECT_EQ(mapReplacedId, heapReplacedId);
    EXPECT_NE(heapReplacedId, heapId);

    EXPECT_EQ(
        mapBook.cancelOrder(mapReplacedId),
        heapBook.cancelOrder(heapReplacedId));

    expectEquivalent(
        mapBook, heapBook,
        {100, 101},
        {mapId, mapReducedId, mapReplacedId});

    EXPECT_TRUE(mapBook.validate());
    EXPECT_TRUE(heapBook.validate());
}

TEST(HeapOrderBookTests, RandomizedOperationsMatchMapImplementation)
{
    OrderBook mapBook;
    HeapOrderBook heapBook;

    std::mt19937 rng(42);

    std::uniform_int_distribution<int> operationDist(0, 2);
    std::uniform_int_distribution<int> sideDist(0, 1);
    std::uniform_int_distribution<int> priceDist(95, 105);
    std::uniform_int_distribution<int> quantityDist(1, 20);

    std::vector<int> knownIds;
    std::vector<int64_t> prices;

    for (int64_t price = 95; price <= 105; ++price)
        prices.push_back(price);

    for (int step = 0; step < 3000; ++step)
    {
        int operation = operationDist(rng);

        if (knownIds.empty() || operation == 0)
        {
            OrderSide side = sideDist(rng) == 0
                                 ? OrderSide::BUY
                                 : OrderSide::SELL;

            int64_t price = priceDist(rng);
            int quantity = quantityDist(rng);

            int mapId = mapBook.addOrder(side, price, quantity);
            int heapId = heapBook.addOrder(side, price, quantity);

            EXPECT_EQ(mapId, heapId);

            if (mapId != -1)
                knownIds.push_back(mapId);
        }
        else
        {
            std::uniform_int_distribution<size_t> idDist(
                0, knownIds.size() - 1);

            int id = knownIds[idDist(rng)];

            if (operation == 1)
            {
                EXPECT_EQ(
                    mapBook.cancelOrder(id),
                    heapBook.cancelOrder(id));
            }
            else
            {
                int64_t newPrice = priceDist(rng);
                int newQuantity = quantityDist(rng);

                EXPECT_EQ(
                    mapBook.modifyOrder(id, newPrice, newQuantity),
                    heapBook.modifyOrder(id, newPrice, newQuantity));
            }
        }

        SCOPED_TRACE("Randomized operation step: " + std::to_string(step));

        expectEquivalent(
            mapBook,
            heapBook,
            prices,
            knownIds);
    }
}
