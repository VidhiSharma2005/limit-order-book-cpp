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

The current implementation has **47 automated tests**, all passing.

| Validation                      |       Result |
|---------------------------------|--------------|
| Automated test suite            | 47/47 passed |
| Randomized testing              |       Passed |
| Deterministic replay testing    |       Passed |
| Order book invariant validation |       Passed |

Latest test execution:

```text
100% tests passed out of 47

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


## 9. Benchmarking Conclusions

The `std::map` implementation remains the primary order book implementation.

A separate sorted-vector implementation was developed and benchmarked against it. Differential correctness tests passed, and shuffled workloads exposed the vector's cost of maintaining sorted price levels through element shifting.

The experiment demonstrates that price-level distribution has a significant impact on performance. The map implementation is retained as the primary implementation because it scales more consistently as the number of distinct price levels increases.

The vector implementation remains available on the experimental branch for further investigation.


## 10. Alternative Price-Level Structure: std::vector vs. std::map

A second implementation, `VectorOrderBook`, was developed to investigate whether a sorted vector of price levels could outperform the existing `std::map` implementation.

### Data structures

Both implementations use:
- `std::list<Order>` for FIFO order queues within each price level.
- `std::unordered_map` for order-ID lookup.

They differ in their price-level containers:

| Property | Map implementation | Vector implementation |
|---|---|---|
| Price-level container | `std::map` | Sorted `std::vector` |
| Price-level lookup | O(log P) | O(log P) |
| Price-level insertion | O(log P) | O(P) |
| Price-level removal | O(log P) | O(P) |
| Best-price access | O(1) via begin() | O(1) via front() |
| Order removal within a level | O(1) with stored iterator | O(1) with stored iterator |

P represents the number of distinct price levels.

The vector implementation uses binary search to locate price levels. However, inserting or removing a price level can require shifting subsequent vector elements.

### Correctness validation

The vector implementation was tested against the map implementation.

- Dedicated tests cover FIFO matching, partial fills, best-price priority, cancellation, and modification.
- A randomized differential test executes 3,000 operations against both implementations.
- Return values, order IDs, book quantities, order lookup, generated trades, and invariants are compared.

The vector implementation passed its dedicated tests and the randomized differential comparison against the map implementation. The complete test suite passed 47/47 tests.

### Shuffled insertion workload

The insertion workload contains 10,000 orders distributed across 100, 1,000, or 10,000 price levels.

Insertion order is shuffled using a deterministic random seed to avoid giving the sorted vector an advantage from already sorted price-level insertion.

Median time per benchmark run:

| Price levels | Side | Map (ns) | Vector (ns) | Vector / Map |
|---:|---|---:|---:|---:|
| 100 | BUY | 1,486,487 | 1,247,271 | 0.84x |
| 100 | SELL | 2,487,216 | 1,184,723 | 0.48x |
| 1,000 | BUY | 1,644,065 | 2,589,209 | 1.57x |
| 1,000 | SELL | 1,721,702 | 2,523,817 | 1.47x |
| 10,000 | BUY | 2,754,443 | 121,813,000 | 44.2x |
| 10,000 | SELL | 2,600,570 | 128,358,450 | 49.3x |

At low price-level counts, the vector implementation is competitive and sometimes faster. At 10,000 distinct levels, its insertion cost increases substantially because maintaining sorted order requires shifting vector elements.

### Shuffled cancellation workload

The cancellation workload uses the same 10,000-order population. Cancellation order is shuffled deterministically rather than following insertion order.

Median time per benchmark run:

| Price levels | Side | Map (ns) | Vector (ns) | Vector / Map |
|---:|---|---:|---:|---:|
| 100 | BUY | 1,126,529 | 1,129,663 | 1.00x |
| 100 | SELL | 1,145,654 | 1,073,376 | 0.94x |
| 1,000 | BUY | 1,660,136 | 2,516,342 | 1.52x |
| 1,000 | SELL | 1,514,539 | 2,562,273 | 1.69x |
| 10,000 | BUY | 2,834,573 | 127,825,300 | 45.1x |
| 10,000 | SELL | 2,500,298 | 128,965,300 | 51.6x |

The vector implementation is competitive at 100 levels but becomes substantially slower as the number of distinct price levels increases.

### Interpretation

The experiment demonstrates a workload-dependent trade-off:

- A sorted vector provides compact storage and efficient best-price access.
- Binary search provides logarithmic price-level lookup.
- Insertion and removal of price levels require shifting elements.
- These shifts become expensive when the book contains many distinct price levels.
- The map implementation provides more consistent performance as price-level count increases.

The results support retaining `std::map` as the primary implementation for workloads with potentially large numbers of distinct price levels.

The vector implementation is retained as an experimental alternative.

### Measurement limitations

1. Results are from the HP Pavilion x360 test environment and should not be combined with the earlier Samsung laptop measurements.
2. Each benchmark uses 10 repetitions.
3. Some low-depth benchmark configurations show relatively high variation across repetitions.
4. The shuffled cancellation workload shuffles cancellation order, but the initial book is still constructed in ordered insertion order.
5. The results are specific to the tested workloads, implementation, compiler, and hardware.
6. These measurements do not establish that one container is universally faster than the other.

### Conclusion

The comparison highlights the importance of choosing data structures based on workload characteristics rather than lookup complexity alone.

Although both implementations use binary search or tree-based lookup for price levels, the vector's element-shifting cost makes it significantly less suitable for books with many distinct price levels.

## Heap-based price-level experiment

### Design

A third implementation, `HeapOrderBook`, was added to compare priority-queue-based price discovery against the existing map and sorted-vector implementations.

Its data structures are:

- `std::unordered_map<int64_t, PriceLevel>` for active price-level storage.
- A max-heap for BUY levels, exposing the highest bid.
- A min-heap for SELL levels, exposing the lowest ask.
- `std::list<Order>` within each price level to preserve FIFO priority.
- `std::unordered_map<int, OrderLocation>` for direct order-ID lookup.

The implementation uses lazy deletion. Cancelling the final order at a price removes the level from the hash map but leaves its heap entry behind. Stale entries are discarded when matching next examines the heap's best level. Generation numbers prevent an old heap entry from being mistaken for a newly recreated level at the same price.

### Shuffled insertion

Median wall-clock time for 10,000 orders, in nanoseconds:

| Price levels | Side | Map | Vector | Heap |
|---:|---|---:|---:|---:|
| 100 | BUY | 1,109,546 | 1,149,637 | 774,881 |
| 100 | SELL | 1,128,987 | 1,153,934 | 797,602 |
| 1,000 | BUY | 1,485,224 | 2,669,965 | 918,145 |
| 1,000 | SELL | 1,491,425 | 2,691,439 | 936,400 |
| 10,000 | BUY | 2,499,095 | 128,484,608 | 1,526,084 |
| 10,000 | SELL | 2,497,387 | 129,026,808 | 4,181,140 |

The heap performs well in most insertion workloads, particularly at high price-level counts. However, the 10,000-level SELL result is slower than the map result and has high variation (26.18% coefficient of variation). It should not be presented as a universal heap advantage.

### Shuffled cancellation

Median wall-clock time for 10,000 orders, in nanoseconds:

| Price levels | Side | Map | Vector | Heap |
|---:|---|---:|---:|---:|
| 100 | BUY | 1,334,806 | 1,387,138 | 884,239 |
| 100 | SELL | 1,410,968 | 1,393,341 | 918,361 |
| 1,000 | BUY | 1,837,216 | 3,140,200 | 1,005,522 |
| 1,000 | SELL | 1,969,516 | 3,225,666 | 1,994,766 |
| 10,000 | BUY | 3,165,865 | 142,679,162 | 1,598,015 |
| 10,000 | SELL | 3,253,316 | 142,903,642 | 3,143,138 |

The heap is competitive in most cancellation cases. At 10,000 BUY levels, it is approximately twice as fast as the map in this workload.

This benchmark measures cancellation itself. It does not include the later lazy cleanup of stale heap entries, which occurs when matching examines the heap.

### Distributed matching

Median wall-clock time, in nanoseconds:

| Price levels | Side | Map | Vector | Heap |
|---:|---|---:|---:|---:|
| 100 | BUY | 720,527 | 735,312 | 871,356 |
| 1,000 | BUY | 695,319 | 4,391,936 | 849,223 |
| 10,000 | BUY | 956,719 | 289,977,375 | 1,538,089 |
| 100 | SELL | 714,136 | 740,408 | 1,741,481 |
| 1,000 | SELL | 698,981 | 4,519,731 | 1,618,671 |
| 10,000 | SELL | 961,138 | 277,360,825 | 2,894,102 |

The map implementation is fastest in all six tested matching configurations.

The heap's matching overhead is consistent with the additional work required to inspect and pop priority-queue entries and validate them against the active-level hash map. The vector implementation degrades sharply at higher level counts when removing price levels requires shifting elements.

### Controlled cancellation: final versus non-final orders

This workload distinguishes cancellation of an order that leaves other orders at its price level from cancellation of the final order at that level.

Median wall-clock time for 10,000 price levels, in nanoseconds:

| Side | Cancellation type | Map | Vector | Heap |
|---|---|---:|---:|---:|
| BUY | Non-final | 1,112,469 | 526,267 | 283,525 |
| BUY | Final | 506,010 | 227,728,799 | 385,459 |
| SELL | Non-final | 1,302,147 | 378,257 | 295,935 |
| SELL | Final | 495,636 | 243,959,156 | 398,134 |

The vector implementation is particularly expensive when final-order cancellation removes a price level, because subsequent elements must be shifted. The heap avoids that vector-shifting cost, although it retains stale entries for later cleanup.

### Lazy cleanup cost

A dedicated benchmark measures the end-to-end `addOrder()` operation that triggers cleanup of stale heap entries. Setup and destruction are excluded from the timed region. The incoming order does not cross the remaining active price level.

Median wall-clock time:

| Stale entries | Stale asks, triggered by BUY | Stale bids, triggered by SELL |
|---:|---:|---:|
| 0 | 617 ns | 563 ns |
| 100 | 3,200 ns | 2,810 ns |
| 1,000 | 31,150 ns | 29,010 ns |
| 10,000 | 373,900 ns | 338,407 ns |

Cleanup cost increases substantially with the number of stale entries. Both heap directions show similar scaling.

This benchmark measures the caller operation (`addOrder()`), not an isolated invocation of the internal cleanup function. The 1,000-entry stale-ask case had high variability (63.17% coefficient of variation), so small differences between bid and ask timings should not be overinterpreted.

### Overall interpretation

The three implementations exhibit different workload trade-offs:

- **Map:** Most consistent matching performance and strong behavior as price-level count grows.
- **Sorted vector:** Competitive for some shallow books, but expensive when insertion or final-level removal shifts many elements.
- **Heap:** Strong insertion and cancellation results in several workloads, but matching and lazy cleanup introduce additional costs.

The heap experiment demonstrates that fast best-price access alone does not guarantee faster matching. The cost of maintaining the heap, removing exhausted levels, and cleaning stale entries must also be considered.

The original map implementation remains the primary implementation. The vector and heap implementations are retained as experimental alternatives.

### Additional measurement limitations

1. All three-way comparisons were run on the HP Pavilion x360 with an Intel i5-1235U (10 cores / 12 logical processors), 15.72 GB RAM, and Windows 11.
2. Each comparison used 10 benchmark repetitions. Results are medians of wall-clock time.
3. The benchmark results are specific to the tested workloads, compiler, build configuration, and hardware.
4. Some configurations exhibit high run-to-run variation. Results with high coefficients of variation should be treated cautiously.
5. The cancellation benchmark does not include subsequent lazy cleanup. The dedicated cleanup benchmark measures that separate cost.
6. These measurements do not establish a universally fastest data structure.


## 11. Reproducibility

Build all configured targets:

```powershell
cmake -S . -B build -DBUILD_BENCHMARKS=ON
cmake --build build
```

Run correctness tests:

```powershell
ctest --test-dir build --output-on-failure
```

Run distributed workloads:

```powershell
.\build\order_book_comparison_benchmarks.exe `
  --benchmark_filter="BM_Distributed.*" `
  --benchmark_repetitions=10 `
  --benchmark_report_aggregates_only=true
```

Run shuffled insertion and cancellation:

```powershell
.\build\order_book_comparison_benchmarks.exe `
  --benchmark_filter="BM_Shuffled(AddOrders|Cancellation).*" `
  --benchmark_repetitions=10 `
  --benchmark_report_aggregates_only=true
```

Run controlled cancellation and stale heap cleanup:

```powershell
.\build\order_book_comparison_benchmarks.exe `
  --benchmark_filter="BM_ControlledCancellation.*|BM_HeapStaleLevelCleanup.*" `
  --benchmark_repetitions=10 `
  --benchmark_report_aggregates_only=true
```

Run latency benchmarks:

```powershell
.\build\order_book_latency.exe
```
