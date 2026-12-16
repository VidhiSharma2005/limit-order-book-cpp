#include "OrderBook.h"
#include "VectorOrderBook.h"
#include "HeapOrderBook.h"
#include <benchmark/benchmark.h>
#include <cstdint>
#include <memory>
#include <vector>
#include <algorithm>
#include <numeric>
#include <random>

static constexpr int ORDER_COUNT = 10000;
static constexpr int TOTAL_CANCELLATION_ORDERS = 20000;

static OrderSide getSide(int value)
{
    return value == 0 ? OrderSide::BUY : OrderSide::SELL;
}

static int64_t distributedPrice(
    OrderSide side,
    int index,
    int priceLevelCount)
{
    const int level = index % priceLevelCount;

    return side == OrderSide::BUY
               ? 100000 - level
               : 100000 + level;
}

static int64_t replacementPrice(
    OrderSide side,
    int index,
    int priceLevelCount)
{
    const int level = index % priceLevelCount;

    return side == OrderSide::BUY
               ? 50000 - level
               : 150000 + level;
}

static bool validArguments(
    benchmark::State &state,
    int orderCount,
    int priceLevelCount)
{
    if (orderCount != ORDER_COUNT ||
        priceLevelCount <= 0 ||
        priceLevelCount > orderCount ||
        orderCount % priceLevelCount != 0)
    {
        state.SkipWithError("Invalid benchmark arguments");
        return false;
    }

    return true;
}

static std::vector<int> makeShuffledOrderIndices(int orderCount)
{
    std::vector<int> indices(orderCount);

    std::iota(indices.begin(), indices.end(), 0);

    std::mt19937 rng(42);
    std::shuffle(indices.begin(), indices.end(), rng);

    return indices;
}

static std::vector<int> makeSkewedPriceLevels(
    int orderCount,
    int priceLevelCount)
{
    const int hotLevelCount = std::max(1, priceLevelCount / 10);
    const int targetHotOrders = orderCount * 80 / 100;

    std::vector<int> levels;
    levels.reserve(orderCount);

    // Ensure every price level receives at least one order.
    for (int level = 0; level < priceLevelCount; ++level)
        levels.push_back(level);

    const int additionalHotOrders =
        targetHotOrders - hotLevelCount;

    const int additionalColdOrders =
        orderCount - priceLevelCount - additionalHotOrders;

    // Concentrate 80% of all orders in the hot price levels.
    for (int i = 0; i < additionalHotOrders; ++i)
        levels.push_back(i % hotLevelCount);

    // Distribute the remaining orders across cold price levels.
    for (int i = 0; i < additionalColdOrders; ++i)
        levels.push_back(
            hotLevelCount + (i % (priceLevelCount - hotLevelCount)));

    // Randomize insertion order without changing the distribution.
    std::mt19937 rng(42);
    std::shuffle(levels.begin(), levels.end(), rng);

    return levels;
}

// 1. Distributed insertion
template <typename Book>
static void BM_DistributedAddOrders(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    for (auto _ : state)
    {
        state.PauseTiming();
        auto book = std::make_unique<Book>();
        state.ResumeTiming();

        for (int i = 0; i < orderCount; ++i)
        {
            int id = book->addOrder(
                side,
                distributedPrice(side, i, levels),
                10);

            benchmark::DoNotOptimize(id);
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!book->validate())
        {
            state.SkipWithError("Insertion correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 1B. Shuffled insertion
template <typename Book>
static void BM_ShuffledAddOrders(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    const std::vector<int> insertionOrder =
        makeShuffledOrderIndices(orderCount);

    for (auto _ : state)
    {
        state.PauseTiming();
        auto book = std::make_unique<Book>();
        state.ResumeTiming();

        for (int index : insertionOrder)
        {
            int id = book->addOrder(
                side,
                distributedPrice(side, index, levels),
                10);

            benchmark::DoNotOptimize(id);
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!book->validate())
        {
            state.SkipWithError("Shuffled insertion correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 1C. Skewed price-level insertion
template <typename Book>
static void BM_SkewedAddOrders(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    const std::vector<int> priceLevels =
        makeSkewedPriceLevels(orderCount, levels);

    for (auto _ : state)
    {
        state.PauseTiming();
        auto book = std::make_unique<Book>();
        state.ResumeTiming();

        for (int level : priceLevels)
        {
            int id = book->addOrder(
                side,
                distributedPrice(side, level, levels),
                10);

            benchmark::DoNotOptimize(id);
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!book->validate())
        {
            state.SkipWithError("Skewed insertion correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 1D. Skewed price-level cancellation
template <typename Book>
static void BM_SkewedCancellation(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    const std::vector<int> priceLevels =
        makeSkewedPriceLevels(orderCount, levels);

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        std::vector<int> orderIds;
        orderIds.reserve(orderCount);

        for (int level : priceLevels)
        {
            const int id = book->addOrder(
                side,
                distributedPrice(side, level, levels),
                10);

            orderIds.push_back(id);
        }

        std::mt19937 rng(42);
        std::shuffle(orderIds.begin(), orderIds.end(), rng);

        state.ResumeTiming();

        for (int id : orderIds)
        {
            const bool cancelled = book->cancelOrder(id);
            bool result = cancelled;
            benchmark::DoNotOptimize(result);
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!book->validate())
        {
            state.SkipWithError("Skewed cancellation correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 2. Distributed bulk matching
template <typename Book>
static void BM_DistributedMatching(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide incomingSide = getSide(
        static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    const OrderSide restingSide =
        incomingSide == OrderSide::BUY
            ? OrderSide::SELL
            : OrderSide::BUY;

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();

        for (int i = 0; i < orderCount; ++i)
        {
            int id = book->addOrder(
                restingSide,
                distributedPrice(restingSide, i, levels),
                1);

            benchmark::DoNotOptimize(id);
        }

        state.ResumeTiming();

        const int64_t incomingPrice =
            incomingSide == OrderSide::BUY
                ? 100000 + levels - 1
                : 100000 - levels + 1;

        int incomingId = book->addOrder(
            incomingSide,
            incomingPrice,
            orderCount);

        benchmark::DoNotOptimize(incomingId);
        benchmark::DoNotOptimize(book->getTrades().size());
        benchmark::ClobberMemory();

        state.PauseTiming();

        if (incomingId <= 0 ||
            book->getTrades().size() !=
                static_cast<std::size_t>(orderCount) ||
            !book->validate())
        {
            state.SkipWithError("Matching correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 3. Distributed cancellation
template <typename Book>
static void BM_DistributedCancellation(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    std::vector<int> orderIds;
    orderIds.reserve(orderCount);

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        orderIds.clear();

        for (int i = 0; i < orderCount; ++i)
        {
            orderIds.push_back(book->addOrder(
                side,
                distributedPrice(side, i, levels),
                10));
        }

        state.ResumeTiming();

        bool allSucceeded = true;

        for (int id : orderIds)
        {
            bool cancelled = book->cancelOrder(id);
            benchmark::DoNotOptimize(cancelled);
            allSucceeded = cancelled && allSucceeded;
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!allSucceeded || !book->validate())
        {
            state.SkipWithError("Cancellation correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 3B. Shuffled cancellation
template <typename Book>
static void BM_ShuffledCancellation(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    std::vector<int> orderIds;
    orderIds.reserve(orderCount);

    const std::vector<int> cancellationOrder =
        makeShuffledOrderIndices(orderCount);

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        orderIds.clear();

        for (int i = 0; i < orderCount; ++i)
        {
            orderIds.push_back(book->addOrder(
                side,
                distributedPrice(side, i, levels),
                10));
        }

        state.ResumeTiming();

        bool allSucceeded = true;

        for (int index : cancellationOrder)
        {
            bool cancelled = book->cancelOrder(orderIds[index]);

            benchmark::DoNotOptimize(cancelled);
            allSucceeded = cancelled && allSucceeded;
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!allSucceeded || !book->validate())
        {
            state.SkipWithError("Shuffled cancellation correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 4. Distributed quantity reduction
template <typename Book>
static void BM_DistributedQuantityReduction(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    std::vector<int> orderIds;
    orderIds.reserve(orderCount);

    const int ordersPerLevel = orderCount / levels;

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        orderIds.clear();

        for (int i = 0; i < orderCount; ++i)
        {
            orderIds.push_back(book->addOrder(
                side,
                distributedPrice(side, i, levels),
                10));
        }

        state.ResumeTiming();

        bool allSucceeded = true;

        for (int id : orderIds)
        {
            int result = book->modifyOrder(
                id,
                distributedPrice(side, id - 1, levels),
                5);

            benchmark::DoNotOptimize(result);
            allSucceeded = (result == id) && allSucceeded;
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        bool quantitiesCorrect = true;

        for (int level = 0; level < levels; ++level)
        {
            const int64_t price =
                distributedPrice(side, level, levels);

            if (book->getQuantityAtPrice(side, price) !=
                ordersPerLevel * 5)
            {
                quantitiesCorrect = false;
                break;
            }
        }

        if (!allSucceeded || !quantitiesCorrect || !book->validate())
        {
            state.SkipWithError(
                "Quantity reduction correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 5. Distributed price replacement
template <typename Book>
static void BM_DistributedPriceReplacement(benchmark::State &state)
{
    const int orderCount = static_cast<int>(state.range(0));
    const int levels = static_cast<int>(state.range(1));
    const OrderSide side = getSide(static_cast<int>(state.range(2)));

    if (!validArguments(state, orderCount, levels))
        return;

    std::vector<int> orderIds;
    orderIds.reserve(orderCount);

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        orderIds.clear();

        for (int i = 0; i < orderCount; ++i)
        {
            orderIds.push_back(book->addOrder(
                side,
                distributedPrice(side, i, levels),
                10));
        }

        state.ResumeTiming();

        bool allSucceeded = true;

        for (int i = 0; i < orderCount; ++i)
        {
            int result = book->modifyOrder(
                orderIds[i],
                replacementPrice(side, i, levels),
                10);

            const int expectedId = orderCount + i + 1;

            benchmark::DoNotOptimize(result);
            allSucceeded = (result == expectedId) && allSucceeded;
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!allSucceeded || !book->validate())
        {
            state.SkipWithError(
                "Price replacement correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * orderCount);
}

// 6. Controlled final/non-final cancellation
template <typename Book>
static void BM_ControlledCancellation(benchmark::State &state)
{
    const int levels = static_cast<int>(state.range(0));
    const OrderSide side = getSide(static_cast<int>(state.range(1)));
    const bool cancelFinalOrder = state.range(2) != 0;

    if (levels < 2 || levels > TOTAL_CANCELLATION_ORDERS)
    {
        state.SkipWithError("Invalid controlled cancellation levels");
        return;
    }

    const int batchSize = levels / 2;

    std::vector<int> targetIds;
    targetIds.reserve(batchSize);

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<Book>();
        targetIds.clear();

        bool setupSucceeded = true;

        // Insert all target orders first.
        for (int level = 0; level < batchSize; ++level)
        {
            int id = book->addOrder(
                side,
                distributedPrice(side, level, levels),
                10);

            if (id <= 0)
            {
                setupSucceeded = false;
                break;
            }

            targetIds.push_back(id);
        }

        // Non-final workload: add one survivor per target level.
        if (!cancelFinalOrder && setupSucceeded)
        {
            for (int level = 0; level < batchSize; ++level)
            {
                int id = book->addOrder(
                    side,
                    distributedPrice(side, level, levels),
                    10);

                if (id <= 0)
                {
                    setupSucceeded = false;
                    break;
                }
            }
        }

        // Populate the remaining price levels.
        const int remainingOrders =
            TOTAL_CANCELLATION_ORDERS -
            batchSize * (cancelFinalOrder ? 1 : 2);

        const int remainingLevels = levels - batchSize;

        for (int i = 0; i < remainingOrders && setupSucceeded; ++i)
        {
            const int level = batchSize + (i % remainingLevels);

            int id = book->addOrder(
                side,
                distributedPrice(side, level, levels),
                10);

            if (id <= 0)
                setupSucceeded = false;
        }

        if (!setupSucceeded ||
            static_cast<int>(targetIds.size()) != batchSize ||
            !book->validate())
        {
            state.SkipWithError("Controlled cancellation setup failed");
            book.reset();
            break;
        }

        state.ResumeTiming();

        bool allSucceeded = true;

        for (int id : targetIds)
        {
            bool cancelled = book->cancelOrder(id);
            benchmark::DoNotOptimize(cancelled);
            allSucceeded = cancelled && allSucceeded;
        }

        benchmark::ClobberMemory();

        state.PauseTiming();

        if (!allSucceeded || !book->validate())
        {
            state.SkipWithError(
                "Controlled cancellation correctness check failed");
            book.reset();
            break;
        }

        book.reset();
        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations() * batchSize);
}

static void BM_HeapStaleLevelCleanup(benchmark::State &state)
{
    const int staleLevels = static_cast<int>(state.range(0));
    const bool staleBids = state.range(1) == 1;

    const OrderSide staleSide =
        staleBids ? OrderSide::BUY : OrderSide::SELL;

    const OrderSide incomingSide =
        staleBids ? OrderSide::SELL : OrderSide::BUY;

    // Keep stale levels ahead of the active level in heap priority.
    const int64_t staleBasePrice = staleBids ? 30000 : 10000;
    const int64_t activePrice = staleBids ? 10000 : 30000;
    const int64_t incomingPrice = staleBids ? 10001 : 29999;

    for (auto _ : state)
    {
        state.PauseTiming();

        auto book = std::make_unique<HeapOrderBook>();

        std::vector<int> staleOrderIds;
        staleOrderIds.reserve(staleLevels);

        bool setupSucceeded = true;

        // Create stale price levels.
        for (int level = 0; level < staleLevels; ++level)
        {
            const int64_t price = staleBids
                                      ? staleBasePrice - level
                                      : staleBasePrice + level;

            int id = book->addOrder(staleSide, price, 1);

            if (id <= 0)
            {
                setupSucceeded = false;
                break;
            }

            staleOrderIds.push_back(id);
        }

        // Add one valid level behind all stale entries.
        int activeOrderId = book->addOrder(
            staleSide,
            activePrice,
            1);

        if (activeOrderId <= 0)
            setupSucceeded = false;

        // Remove stale levels from the hash map.
        // Their heap entries remain until lazy cleanup.
        for (int id : staleOrderIds)
        {
            if (!book->cancelOrder(id))
            {
                setupSucceeded = false;
                break;
            }
        }

        if (!setupSucceeded)
        {
            state.ResumeTiming();
            state.SkipWithError("Stale cleanup benchmark setup failed");
            book.reset();
            break;
        }

        state.ResumeTiming();

        // Trigger cleanup without executing a trade.
        int incomingOrderId = book->addOrder(
            incomingSide,
            incomingPrice,
            1);

        benchmark::DoNotOptimize(incomingOrderId);

        state.PauseTiming();

        // Exclude destruction from the measured operation.
        book.reset();

        state.ResumeTiming();
    }

    state.SetItemsProcessed(state.iterations());
}

// Register identical workloads for both implementations.
#define REGISTER_BOOK_BENCHMARKS(BookType)                        \
    BENCHMARK_TEMPLATE(BM_DistributedAddOrders, BookType)         \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_ShuffledAddOrders, BookType)            \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_SkewedAddOrders, BookType)              \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1});                                 \
    BENCHMARK_TEMPLATE(BM_SkewedCancellation, BookType)           \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1});                                 \
    BENCHMARK_TEMPLATE(BM_DistributedMatching, BookType)          \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_DistributedCancellation, BookType)      \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_ShuffledCancellation, BookType)         \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_DistributedQuantityReduction, BookType) \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_DistributedPriceReplacement, BookType)  \
        ->Args({10000, 100, 0})                                   \
        ->Args({10000, 1000, 0})                                  \
        ->Args({10000, 10000, 0})                                 \
        ->Args({10000, 100, 1})                                   \
        ->Args({10000, 1000, 1})                                  \
        ->Args({10000, 10000, 1});                                \
    BENCHMARK_TEMPLATE(BM_ControlledCancellation, BookType)       \
        ->Args({100, 0, 0})                                       \
        ->Args({1000, 0, 0})                                      \
        ->Args({10000, 0, 0})                                     \
        ->Args({100, 1, 0})                                       \
        ->Args({1000, 1, 0})                                      \
        ->Args({10000, 1, 0})                                     \
        ->Args({100, 0, 1})                                       \
        ->Args({1000, 0, 1})                                      \
        ->Args({10000, 0, 1})                                     \
        ->Args({100, 1, 1})                                       \
        ->Args({1000, 1, 1})                                      \
        ->Args({10000, 1, 1})                                     \
        ->Iterations(200)                                         \
        ->UseRealTime()

REGISTER_BOOK_BENCHMARKS(OrderBook);
REGISTER_BOOK_BENCHMARKS(VectorOrderBook);
REGISTER_BOOK_BENCHMARKS(HeapOrderBook);
BENCHMARK(BM_HeapStaleLevelCleanup)
    ->Args({0, 0})
    ->Args({100, 0})
    ->Args({1000, 0})
    ->Args({10000, 0})
    ->Args({0, 1})
    ->Args({100, 1})
    ->Args({1000, 1})
    ->Args({10000, 1})
    ->Iterations(20)
    ->UseRealTime();

#undef REGISTER_BOOK_BENCHMARKS
