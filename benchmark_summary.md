# Limit Order Book — Benchmark Summary

**Status:** Preliminary performance baseline  
**Language:** C++17  
**Build system:** CMake + Ninja  
**Benchmark framework:** Google Benchmark  
**Latency measurement:** `std::chrono::steady_clock`

## 1. Test Environment

| Component           |                           Configuration |
|---------------------|-----------------------------------------|
| Laptop              |                          Samsung 960QFG |
| Processor           |            13th Gen Intel Core i7-1360P |
| Physical cores      |                                      12 |
| Logical processors  |                                      16 |
| Installed RAM       |                                15.57 GB |
| Operating system    | Windows 11 Home Single Language, 64-bit |
| Compiler            |               GCC 16.2.0 (MSYS2 UCRT64) |
| CMake               |                                   4.4.4 |
| Ninja               |                                  1.13.2 |
| C++ standard        |                                   C++17 |
| Build configuration |                                 Release |

## 2. Implementation Under Test

The current order book uses:

- `std::map` for ordered bid and ask price levels.
- `std::list` for FIFO order queues at each price level.
- `std::unordered_map` for order-ID lookup.

## 3. Benchmark Methodology

The benchmark suite measures insertion, matching, cancellation, and modification.

Workloads use 100, 1,000, and 10,000 resting orders.

### Google Benchmark

- Five repetitions per benchmark configuration.
- Setup and destruction are excluded from timed intervals where explicitly paused.
- Correctness checks are performed outside timed intervals.
- Throughput is reported as processed orders per second.

### Latency Benchmark

- 100 warm-up samples per workload.
- 1,000 measured samples per workload.
- A fresh order book is prepared for each sample.
- Setup and correctness verification are outside the measured interval.
- Reports p50, p95, and p99 latency.
- Uses `std::chrono::steady_clock`.

Adjacent clock-read calibration measured approximately 100 ns. This is a reference measurement and is not subtracted from operation latency.

## 4. Throughput Results

Preliminary Google Benchmark results:

| Operation | Side | 100 orders | 1,000 orders | 10,000 orders |
|-----------|------|------------|--------------|---------------|
| Insertion | BUY  |    2.93M/s |      3.08M/s |       2.77M/s |
| Insertion | SELL |    3.08M/s |      2.99M/s |       2.90M/s |
| Matching  | BUY  |    5.39M/s |      5.13M/s |       5.16M/s |
| Matching  | SELL |    5.18M/s |      5.61M/s |       5.20M/s |

Throughput values are approximate orders processed per second. Matching throughput counts resting orders matched by the incoming order.

## 5. Latency Results

Latency measurements at 10,000 resting orders:

| Operation          | Side | p50 (µs) | p95 (µs) | p99 (µs) |
|--------------------|------|----------|----------|----------|
| Add order          | BUY  |      1.2 |      2.2 |      2.5 |
| Add order          | SELL |      0.4 |      0.8 |      1.0 |
| Single-order match | BUY  |      2.3 |      4.6 |      5.5 |
| Single-order match | SELL |      2.0 |      4.7 |      5.4 |
| Bulk match         | BUY  |  1,578.3 |  2,704.3 |  3,587.7 |
| Bulk match         | SELL |  1,637.8 |  3,008.1 |  4,031.2 |
| Cancellation       | BUY  |      1.4 |      4.4 |      5.2 |
| Cancellation       | SELL |      0.9 |      4.5 |      5.3 |
| Quantity reduction | BUY  |      0.3 |      0.7 |      0.9 |
| Quantity reduction | SELL |      0.3 |      0.7 |      0.9 |
| Price replacement  | BUY  |      2.4 |      6.1 |      7.3 |
| Price replacement  | SELL |      2.0 |      5.4 |      6.2 |

Values are in microseconds. Bulk matching consumes all 10,000 resting orders and generates 10,000 trades. It is not directly comparable to a single-order match.

## 6. Workload Characteristics

The benchmark workloads include:

- Insertion into an order book with existing resting orders.
- A single incoming order matching one resting order.
- An incoming order consuming all resting orders in a bulk-match workload.
- Cancellation of an order in the middle of a price-level queue.
- Reduction of an existing order's remaining quantity.
- Replacement of an order after a price change.

The workloads exercise different order-book depths and both BUY and SELL sides.

## 7. Measurement Limitations

These results are a preliminary baseline, not final performance claims.

1. Google Benchmark results use five repetitions per configuration.
2. Latency measurements use 1,000 samples per workload; p99 can be sensitive to a small number of slow samples.
3. Measurements can vary with CPU scheduling, background processes, thermal conditions, and system load.
4. Operations with latency close to the approximately 100 ns clock-read interval require particular caution.
5. Bulk matching processes 10,000 orders and creates 10,000 trades, so it represents a different workload from single-order matching.
6. The current workloads do not yet cover a complete matrix of orders concentrated at a few price levels versus orders distributed across many price levels.
7. Results should be rerun under controlled conditions before being used as final resume metrics.

## 8. Next Benchmarking Milestone

Preserve this implementation as the `std::map` baseline.

The next experiment will compare alternative price-level data structures under identical workloads, order distributions, and correctness tests.

No performance improvement should be claimed until the alternative implementation has been measured against this baseline.


**Status:** Performance baseline — Phase 1  
**Language:** C++17  
**Build system:** CMake + Ninja  
**Benchmark framework:** Google Benchmark  
**Latency measurement:** `std::chrono::steady_clock`

## 1. Test Environment

| Component            |                   Configuration |
|----------------------|---------------------------------|
| Laptop               |      HP Pavilion x360 14-ek0xxx |
| Processor            |    12th Gen Intel Core i5-1235U |
| Physical cores       |                              10 |
| Logical processors   |                              12 |
| Installed RAM        |                        15.72 GB |
| Operating system     | Windows 11 Home Single Language |
| Compiler             |       GCC 16.2.0 (MSYS2 UCRT64) |
| CMake                |                           4.5.0 |
| Ninja                |                          1.13.2 |
| Google Benchmark     |                          1.10.0 |
| Google Test          |                          1.18.0 |
| C++ standard         |                           C++17 |
| Build configuration  |                         Release |

## 2. Implementation Under Test

The current order book uses:

- `std::map` for ordered bid and ask price levels.
- `std::list` for FIFO order queues at each price level.
- `std::unordered_map` for order-ID lookup.

The implementation supports:

- Price-time priority matching.
- Partial fills and trade generation.
- Order cancellation.
- Order modification, including quantity reduction and price replacement.
- Order book invariant validation.
- Deterministic event replay.

## 3. Correctness Validation

The current implementation has **43 automated tests**, all passing.

| Validation                      |       Result |
|---------------------------------|--------------|
| Automated test suite            | 43/43 passed |
| Randomized testing              |       Passed |
| Deterministic replay testing    |       Passed |
| Order book invariant validation |       Passed |

Latest test execution:

```text
100% tests passed out of 43

Total Test time (real) = 1.65 sec
```

## 4. Benchmark Methodology

The benchmark suite measures:

- Order insertion.
- Matching.
- Cancellation.
- Quantity reduction.
- Price replacement.

### Google Benchmark

- Distributed workload benchmarks use 10 repetitions.
- Controlled cancellation benchmarks use 10 repetitions and 200 iterations per repetition.
- Setup and destruction are excluded from timed intervals where explicitly paused.
- Correctness checks are performed outside timed intervals.
- Throughput is reported as processed orders or operations per second.
- Controlled cancellation benchmarks use real-time measurement because CPU-time resolution on this Windows environment is too coarse for reliable measurements of these short workloads.

### Latency Benchmark

- 100 warm-up samples per workload.
- 1,000 measured samples per workload.
- A fresh order book is prepared for each sample.
- Setup and correctness verification are outside the measured interval.
- Reports p50, p95, and p99 latency.
- Uses `std::chrono::steady_clock`.

Clock-read calibration on the current machine reported:

| Percentile | Clock interval |
|------------|---------------:|
| p50        |           0 ns |
| p95        |         100 ns |
| p99        |         100 ns |

This is a reference measurement and is not subtracted from operation latency. Results close to the timer's resolution should be interpreted cautiously.

## 5. Distributed Workload Benchmark Results

The distributed workload experiment keeps the total number of orders fixed at **10,000** while varying the number of occupied price levels.

| Price levels | Orders per level |
|---:|---:|
| 100 | 100 |
| 1,000 | 10 |
| 10,000 | 1 |

The following values are median throughput in millions of operations per second (M ops/s).

| Operation | Side | 100 levels | 1,000 levels | 10,000 levels |
|---|---|---:|---:|---:|
| Add orders | BUY | 17.26 | 10.90 | 9.08 |
| Add orders | SELL | 14.72 | 10.43 | 7.83 |
| Matching | BUY | 15.89 | 18.11 | 15.81 |
| Matching | SELL | 20.42 | 21.33 | 15.42 |
| Cancellation | BUY | 26.26 | 13.38 | 14.40 |
| Cancellation | SELL | 21.28 | 11.51 | 9.31 |
| Quantity reduction | BUY | 114.58 | 103.44 | 121.92 |
| Quantity reduction | SELL | 133.50 | 109.14 | 98.87 |
| Price replacement | BUY | 5.87 | 5.32 | 5.06 |
| Price replacement | SELL | 7.50 | 5.11 | 4.98 |

### Workload characteristics

- **Add orders:** Inserts 10,000 non-crossing orders.
- **Matching:** One incoming order matches all 10,000 resting orders, generating 10,000 trades.
- **Cancellation:** Cancels all 10,000 resting orders.
- **Quantity reduction:** Reduces each order's remaining quantity from 10 to 5.
- **Price replacement:** Replaces each order at a distant, non-crossing price, creating new order IDs.

### Initial observations

- Insertion throughput decreases as the number of price levels increases.
- Matching throughput remains relatively stable across the tested distributions.
- Quantity reduction has the highest measured throughput among these workloads.
- Price replacement has the lowest throughput, consistent with the additional cancellation and insertion work involved.
- Cancellation throughput varies with side and price-level distribution.

These are observations from the measured workloads, not universal complexity or performance guarantees.

## 6. Latency Results

Latency measurements at 10,000 resting orders:

| Operation | Side | p50 (µs) | p95 (µs) | p99 (µs) |
|---|---|---:|---:|---:|
| Add order | BUY | 0.2 | 0.5 | 0.7 |
| Add order | SELL | 0.1 | 0.2 | 0.2 |
| Single-order match | BUY | 0.5 | 1.0 | 1.3 |
| Single-order match | SELL | 0.4 | 0.9 | 1.4 |
| Bulk match | BUY | 564.1 | 913.4 | 1,029.7 |
| Bulk match | SELL | 628.8 | 1,031.4 | 1,321.3 |
| Cancellation | BUY | 0.3 | 0.7 | 1.2 |
| Cancellation | SELL | 0.4 | 2.9 | 5.3 |
| Quantity reduction | BUY | 0.1 | 0.2 | 0.4 |
| Quantity reduction | SELL | 0.1 | 0.2 | 0.4 |
| Price replacement | BUY | 0.7 | 1.9 | 2.7 |
| Price replacement | SELL | 0.4 | 1.1 | 1.9 |

Values are in microseconds.

Bulk matching consumes all 10,000 resting orders and generates 10,000 trades. It is not directly comparable to a single-order match.

Operations with very small measured latency should be interpreted in light of clock resolution and measurement overhead.

## 7. Controlled Final vs. Non-Final Cancellation

An additional experiment compares cancellation of:

- **Non-final order:** Cancelling an order while another order remains at the same price level.
- **Final order:** Cancelling the last order at a price level, causing that price-level entry to be removed from the map.

### Experimental design

- Total resting orders: 20,000.
- Occupied price levels: 100, 1,000, and 10,000.
- Target price levels: half of all occupied levels.
- Target cancellations per iteration: 50, 500, and 5,000, respectively.
- Total order population and occupied price-level count are held constant between the two workloads.
- Setup, cleanup, and correctness validation are excluded from the timed interval.
- 10 repetitions and 200 iterations per repetition.
- Real-time measurement is used.

### Median results

| Side | Price levels | Non-final batch (ns) | Final batch (ns) | Non-final CV | Final CV |
|---|---:|---:|---:|---:|---:|
| BUY | 100 | 6,512 | 6,489 | 14.25% | 6.92% |
| BUY | 1,000 | 46,711 | 54,102 | 8.22% | 8.66% |
| BUY | 10,000 | 460,259 | 438,847 | 5.58% | 7.63% |
| SELL | 100 | 7,841 | 6,569 | 5.63% | 10.50% |
| SELL | 1,000 | 54,856 | 45,149 | 3.81% | 4.14% |
| SELL | 10,000 | 535,930 | 397,928 | 3.13% | 2.46% |

CV represents coefficient of variation across repetitions.

### Interpretation

At 10,000 price levels:

- BUY final cancellation batches were approximately 4.6% faster.
- SELL final cancellation batches were approximately 25.7% faster.

The results show a measurable difference between the two tested workloads. However, the queue-length distributions are not identical: non-final target levels contain an additional surviving order, while the remaining orders are distributed differently to preserve total population and occupied levels.

Consequently, the observed differences cannot be attributed solely to the cost of removing an empty price-level node from `std::map`.

These findings are specific to the tested implementation, hardware, and workload.

## 8. Measurement Limitations

These results establish a performance baseline, not universal performance claims.

1. Google Benchmark results are subject to CPU scheduling, background processes, thermal conditions, and system load.
2. Latency measurements use 1,000 samples per workload; p99 can be sensitive to a small number of slow samples.
3. Operations close to the clock's measurement resolution require particular caution.
4. CPU-time measurements for very short controlled cancellation batches are quantized on this Windows environment. Real-time measurements are used for their comparison.
5. Bulk matching processes 10,000 orders and generates 10,000 trades, so it is a different workload from single-order matching.
6. The controlled cancellation experiment preserves total population and occupied levels but does not preserve identical queue-length distributions.
7. Results from the earlier Samsung laptop are not combined with the current HP laptop results because the hardware and measurement environment differ.
8. Benchmark results should be rerun under controlled conditions before being used as final resume metrics.

## 9. Next Benchmarking Milestone

Preserve this implementation as the **`std::map` baseline**.

The next experiment will compare alternative price-level data structures under identical:

- Order distributions.
- Workload sizes.
- Matching and cancellation semantics.
- Correctness tests.
- Benchmark configurations.

No performance improvement should be claimed until the alternative implementation has been measured against this baseline.

## 10. Reproducibility

Build:

```powershell
cmake --build build
```

Run correctness tests:

```powershell
ctest --test-dir build --output-on-failure
```

Run distributed benchmarks:

```powershell
.\build\order_book_benchmarks.exe `
  --benchmark_filter="BM_Distributed.*" `
  --benchmark_min_time=1s `
  --benchmark_repetitions=10 `
  --benchmark_report_aggregates_only=true
```

Run controlled cancellation benchmarks:

```powershell
.\build\order_book_benchmarks.exe `
  --benchmark_filter="BM_Batch(NonFinal|Final)Cancellation.*" `
  --benchmark_repetitions=10 `
  --benchmark_report_aggregates_only=true
```

Run latency benchmarks:

```powershell
.\build\order_book_latency.exe
```
