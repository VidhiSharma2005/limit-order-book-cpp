#include "OrderBook.h"
#include "VectorOrderBook.h"
#include <gtest/gtest.h>
#include <vector>
#include <random>

template <typename BookA, typename BookB>
void expectEquivalent(
    const BookA &mapBook,
    const BookB &vectorBook,
    const std::vector<int64_t> &prices,
    const std::vector<int> &orderIds)
{
    EXPECT_EQ(mapBook.validate(), vectorBook.validate());

    for (OrderSide side : {OrderSide::BUY, OrderSide::SELL})
    {
        for (int64_t price : prices)
        {
            EXPECT_EQ(
                mapBook.getQuantityAtPrice(side, price),
                vectorBook.getQuantityAtPrice(side, price));
        }
    }

    for (int id : orderIds)
    {
        EXPECT_EQ(mapBook.hasOrder(id), vectorBook.hasOrder(id));
    }

    const auto &mapTrades = mapBook.getTrades();
    const auto &vectorTrades = vectorBook.getTrades();

    ASSERT_EQ(mapTrades.size(), vectorTrades.size());

    for (size_t i = 0; i < mapTrades.size(); ++i)
    {
        EXPECT_EQ(mapTrades[i].buyOrderId, vectorTrades[i].buyOrderId);
        EXPECT_EQ(mapTrades[i].sellOrderId, vectorTrades[i].sellOrderId);
        EXPECT_EQ(mapTrades[i].executionPrice, vectorTrades[i].executionPrice);
        EXPECT_EQ(mapTrades[i].quantity, vectorTrades[i].quantity);
    }
}

TEST(VectorOrderBookTests, PreservesFIFOAndSupportsPartialFills)
{
    OrderBook mapBook;
    VectorOrderBook vectorBook;

    int sell1Map = mapBook.addOrder(OrderSide::SELL, 100, 5);
    int sell1Vector = vectorBook.addOrder(OrderSide::SELL, 100, 5);
    EXPECT_EQ(sell1Map, sell1Vector);

    int sell2Map = mapBook.addOrder(OrderSide::SELL, 100, 7);
    int sell2Vector = vectorBook.addOrder(OrderSide::SELL, 100, 7);
    EXPECT_EQ(sell2Map, sell2Vector);

    int buyMap = mapBook.addOrder(OrderSide::BUY, 100, 8);
    int buyVector = vectorBook.addOrder(OrderSide::BUY, 100, 8);
    EXPECT_EQ(buyMap, buyVector);

    expectEquivalent(
        mapBook,
        vectorBook,
        {100},
        {sell1Map, sell2Map, buyMap});

    const auto &trades = vectorBook.getTrades();

    ASSERT_EQ(trades.size(), 2u);

    EXPECT_EQ(trades[0].sellOrderId, sell1Vector);
    EXPECT_EQ(trades[0].quantity, 5);

    EXPECT_EQ(trades[1].sellOrderId, sell2Vector);
    EXPECT_EQ(trades[1].quantity, 3);

    EXPECT_EQ(vectorBook.getQuantityAtPrice(OrderSide::SELL, 100), 4);
}

TEST(VectorOrderBookTests, MatchesBestPriceFirst)
{
    OrderBook mapBook;
    VectorOrderBook vectorBook;

    int sell102Map = mapBook.addOrder(OrderSide::SELL, 102, 4);
    int sell102Vector = vectorBook.addOrder(OrderSide::SELL, 102, 4);

    int sell101Map = mapBook.addOrder(OrderSide::SELL, 101, 3);
    int sell101Vector = vectorBook.addOrder(OrderSide::SELL, 101, 3);

    int buyMap = mapBook.addOrder(OrderSide::BUY, 102, 5);
    int buyVector = vectorBook.addOrder(OrderSide::BUY, 102, 5);

    EXPECT_EQ(sell102Map, sell102Vector);
    EXPECT_EQ(sell101Map, sell101Vector);
    EXPECT_EQ(buyMap, buyVector);

    expectEquivalent(
        mapBook,
        vectorBook,
        {101, 102},
        {sell102Map, sell101Map, buyMap});

    const auto &trades = vectorBook.getTrades();

    ASSERT_EQ(trades.size(), 2u);

    EXPECT_EQ(trades[0].sellOrderId, sell101Vector);
    EXPECT_EQ(trades[0].executionPrice, 101);
    EXPECT_EQ(trades[0].quantity, 3);

    EXPECT_EQ(trades[1].sellOrderId, sell102Vector);
    EXPECT_EQ(trades[1].executionPrice, 102);
    EXPECT_EQ(trades[1].quantity, 2);

    EXPECT_EQ(vectorBook.getQuantityAtPrice(OrderSide::SELL, 102), 2);
}

TEST(VectorOrderBookTests, SupportsCancellationAndModification)
{
    OrderBook mapBook;
    VectorOrderBook vectorBook;

    int mapId = mapBook.addOrder(OrderSide::BUY, 100, 10);
    int vectorId = vectorBook.addOrder(OrderSide::BUY, 100, 10);

    ASSERT_EQ(mapId, vectorId);

    int mapReducedId = mapBook.modifyOrder(mapId, 100, 6);
    int vectorReducedId = vectorBook.modifyOrder(vectorId, 100, 6);

    EXPECT_EQ(mapReducedId, vectorReducedId);
    EXPECT_EQ(mapReducedId, mapId);

    int mapReplacedId = mapBook.modifyOrder(mapId, 101, 8);
    int vectorReplacedId = vectorBook.modifyOrder(vectorId, 101, 8);

    EXPECT_EQ(mapReplacedId, vectorReplacedId);
    EXPECT_NE(mapReplacedId, mapId);

    EXPECT_EQ(mapBook.cancelOrder(mapReplacedId),
              vectorBook.cancelOrder(vectorReplacedId));

    expectEquivalent(
        mapBook,
        vectorBook,
        {100, 101},
        {mapId, mapReducedId, mapReplacedId});

    EXPECT_TRUE(mapBook.validate());
    EXPECT_TRUE(vectorBook.validate());
}

TEST(VectorOrderBookTests, RandomizedOperationsMatchMapImplementation)
{
    OrderBook mapBook;
    VectorOrderBook vectorBook;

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
            int vectorId = vectorBook.addOrder(side, price, quantity);

            EXPECT_EQ(mapId, vectorId);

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
                    vectorBook.cancelOrder(id));
            }
            else
            {
                int64_t newPrice = priceDist(rng);
                int newQuantity = quantityDist(rng);

                EXPECT_EQ(
                    mapBook.modifyOrder(id, newPrice, newQuantity),
                    vectorBook.modifyOrder(id, newPrice, newQuantity));
            }
        }

        SCOPED_TRACE("Randomized operation step: " + std::to_string(step));

        EXPECT_EQ(mapBook.peekNextOrderId(),
                  vectorBook.peekNextOrderId());

        expectEquivalent(
            mapBook,
            vectorBook,
            prices,
            knownIds);
    }
}