# Hapanta language benchmarks

[PDF edition](report.pdf) · [Raw samples](samples.csv) · [Complete run](run.json)

**116 inputs · 18 rounds per input · 12528 timed batches**

Intel64 Family 6 Model 141 Stepping 1, GenuineIntel · windows/amd64 · CPU 1 · avx2

Measured with Hapanta 1  windows-x64 COFF from 2026-12-30T08:36:51.9948768Z to 2026-12-30T09:00:14.6614206Z.

[Micro](#micro) · [Macro](#macro) · [Giga](#giga) · [Workloads](#workloads) · [Timing variation](#timing-variation) · [Measurement protocol](#measurement-protocol) · [Run configuration](#run-configuration)

![Runtime, memory and compile time](overview.svg)

Each input contributes its ratio to the lowest median. Micro counts once, Macro twice and Giga ten times. Shorter bars are better.

Select a case to inspect its quartiles and memory use. **1.00x** marks the fastest median. A value of 2.00x took twice as long. **busy** in a table or an asterisk in a chart marks host CPU usage above 80%.

## Micro

[Runtime](charts/micro.svg) · [Memory](charts/micro-memory.svg)

| Case / input | Hapanta | C | C++ | Rust | Go | Java |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [lower_bound/small](charts/lower_bound.svg) | **1.00x** | 3.24x | 7.94x | 1.55x | 7.57x | 7.81x |
| [lower_bound/standard](charts/lower_bound.svg) | **1.00x** | 3.89x | 6.82x | 1.83x | 6.41x | 6.48x |
| [sort_keys/small](charts/sort_keys.svg) | **1.00x** | 67.51x | 43.34x | 10.90x | 50.32x | 45.47x |
| [sort_keys/standard](charts/sort_keys.svg) | **1.00x** | 61.57x | 41.70x | 7.96x | 42.59x | 40.05x |
| [linear_search/small](charts/linear_search.svg) | **1.00x** | 10.00x | 1.53x | 6.76x | 7.01x | 4.27x |
| [linear_search/standard](charts/linear_search.svg) | **1.00x** | 10.09x | 1.49x | 7.01x | 7.29x | 4.58x |
| [merge_sorted/small](charts/merge_sorted.svg) | **1.00x** | 3.01x | 1.82x | 2.77x | 5.15x | 3.22x |
| [merge_sorted/standard](charts/merge_sorted.svg) | **1.00x** | 2.31x | 1.52x | 3.17x | 5.70x | 3.09x |
| [unique_keys/small](charts/unique_keys.svg) | **1.00x** | 1.22x | 1.32x | 1.16x | 1.82x | 1.35x |
| [unique_keys/standard](charts/unique_keys.svg) | **1.00x** | 1.52x | 1.78x | 1.40x | 1.51x | 1.26x |
| [inversions/small](charts/inversions.svg) | **1.00x** | 2.77x | 3.02x | 2.64x | 22.00x | 12.16x |
| [inversions/standard](charts/inversions.svg) | **1.00x** | 11.13x | 13.92x | 8.36x | 124.39x | 68.80x |
| [kadane/small](charts/kadane.svg) | **1.00x** | 2.71x | 2.61x | 2.71x | 2.68x | 2.66x |
| [kadane/standard](charts/kadane.svg) | **1.00x** | 2.68x | 2.60x | 2.63x | 2.66x | 2.43x |
| [sieve/small](charts/sieve.svg) | **1.00x** | 2.99x | 2.13x | 6.42x | 4.66x | 4.26x |
| [sieve/standard](charts/sieve.svg) | **1.00x** | 4.61x | 3.60x | 9.42x | 6.12x | 6.57x |
| [edit_distance/small](charts/edit_distance.svg) | **1.00x** | 6.85x | 14.43x | 4.52x | 8.55x | 5.70x |
| [edit_distance/standard](charts/edit_distance.svg) | **1.00x** | 38.00x | 75.26x | 23.56x | 48.43x | 34.20x |
| [knapsack/small](charts/knapsack.svg) | **1.00x** | 5.24x | 5.22x | 8.61x | 8.51x | 9.56x |
| [knapsack/standard](charts/knapsack.svg) | **1.00x** | 9.04x | 9.41x | 15.00x | 14.75x | 16.31x |
| [substring/small](charts/substring.svg) | **1.00x** | 1.19x | 1.16x | 4.86x | 10.67x | 11.19x |
| [substring/standard](charts/substring.svg) | **1.00x** | 1.21x | 1.19x | 5.14x | 26.31x | 17.70x |
| [intervals/small](charts/intervals.svg) | **1.00x** | 1.47x | 1.62x | 1.01x | 2.38x | 1.09x |
| [intervals/standard](charts/intervals.svg) | **1.00x** | 2.37x | 2.32x | 1.13x | 1.52x | 1.11x |
| [lis/small](charts/lis.svg) | **1.00x** | 9.80x | 10.64x | 2.12x | 9.60x | 6.35x |
| [lis/standard](charts/lis.svg) | **1.00x** | 139.42x | 103.39x | 9.40x | 90.62x | 47.41x |
| [relax/small](charts/relax.svg) | **1.00x** | 1.24x | 1.35x | 1.73x | 2.16x | 1.57x |
| [relax/standard](charts/relax.svg) | **1.00x** | 1.63x | 1.69x | 1.94x | 2.01x | 1.54x |
| [quadratic/small](charts/quadratic.svg) | **1.00x** | 14.33x | 15.75x | 2.07x | 16.56x | 8.09x |
| [quadratic/standard](charts/quadratic.svg) | **1.00x** | 6.71x | 7.62x | 1.18x | 7.55x | 3.48x |
| [dot/small](charts/dot.svg) | **1.00x** | 1.88x | 1.94x | 1.84x | 1.93x | 1.90x |
| [dot/standard](charts/dot.svg) | **1.00x** | 1.53x | 1.66x | 1.59x | 1.64x | 1.59x |
| [circle/small](charts/circle.svg) | **1.00x** | 2.15x | 2.21x | 3.55x | 16.24x | 12.61x |
| [circle/standard](charts/circle.svg) | **1.00x** | 2.09x | 2.06x | 3.01x | 11.98x | 9.45x |
| [covariance/small](charts/covariance.svg) | **1.00x** | 3.37x | 3.37x | 2.19x | 22.79x | 12.97x |
| [covariance/standard](charts/covariance.svg) | **1.00x** | 5.72x | 5.75x | 5.61x | 27.12x | 21.84x |
| [gcd/small](charts/gcd.svg) | **1.00x** | 3.27x | 3.38x | 4.01x | 5.44x | 6.24x |
| [gcd/standard](charts/gcd.svg) | **1.00x** | 6.04x | 5.99x | 5.88x | 6.05x | 5.86x |
| [filter_sum/small](charts/filter_sum.svg) | **1.00x** | 80.15x | 77.50x | 3.67x | 22.39x | 29.75x |
| [filter_sum/standard](charts/filter_sum.svg) | **1.00x** | 86.22x | 79.98x | 5.95x | 23.16x | 61.73x |
| [prefix/small](charts/prefix.svg) | **1.00x** | 2.47x | 3.03x | 2.04x | 3.54x | 2.69x |
| [prefix/standard](charts/prefix.svg) | **1.00x** | 2.33x | 3.00x | 2.01x | 3.35x | 2.68x |
| [group_total/small](charts/group_total.svg) | **1.00x** | 1.16x | 1.09x | 1.31x | 1.75x | 1.10x |
| [group_total/standard](charts/group_total.svg) | **1.00x** | 1.28x | 1.22x | 1.36x | 1.83x | 1.17x |
| [join_prices/small](charts/join_prices.svg) | **1.00x** | 1.13x | 1.13x | 1.58x | 2.29x | 1.19x |
| [join_prices/standard](charts/join_prices.svg) | **1.00x** | 1.49x | 1.63x | 2.02x | 2.44x | 1.69x |
| [ranges/small](charts/ranges.svg) | **1.00x** | 3.01x | 5.72x | 2.28x | 5.27x | 4.83x |
| [ranges/standard](charts/ranges.svg) | **1.00x** | 1.88x | 3.48x | 1.47x | 4.29x | 3.80x |
| [rule90/small](charts/rule90.svg) | **1.00x** | 7.64x | 7.35x | 6.01x | 69.67x | 35.95x |
| [rule90/standard](charts/rule90.svg) | **1.00x** | 31.00x | 36.22x | 28.76x | 492.02x | 155.07x |
| [matvec/small](charts/matvec.svg) | **1.00x** | 1.85x | 1.78x | 1.79x | 2.22x | 1.70x |
| [matvec/standard](charts/matvec.svg) | **1.00x** | 3.11x | 3.12x | 3.15x | 3.23x | 3.03x |
| [matmul/small](charts/matmul.svg) | **1.00x** | 10.36x | 4.59x | 3.56x | 11.00x | 11.05x |
| [matmul/standard](charts/matmul.svg) | **1.00x** | 29.41x | 8.74x | 9.49x | 24.26x | 26.73x |
| [box_blur/small](charts/box_blur.svg) | **1.00x** | 7.07x | 6.48x | 2.49x | 11.77x | 7.78x |
| [box_blur/standard](charts/box_blur.svg) | **1.00x** | 6.85x | 6.36x | 1.32x | 11.58x | 7.76x |
| [sobel/small](charts/sobel.svg) | **1.00x** | 9.16x | 10.13x | 2.77x | 14.19x | 9.46x |
| [sobel/standard](charts/sobel.svg) | **1.00x** | 8.86x | 9.83x | 1.60x | 14.08x | 9.10x |
| [transpose/small](charts/transpose.svg) | **1.00x** | 18.85x | 19.26x | 17.17x | 28.47x | 24.91x |
| [transpose/standard](charts/transpose.svg) | **1.00x** | 40.08x | 38.89x | 39.66x | 36.45x | 33.47x |
| [stream/small](charts/stream.svg) | **1.00x** | 2.82x | 2.77x | 2.66x | 28.72x | 19.30x |
| [stream/standard](charts/stream.svg) | **1.00x** | 6.63x | 6.09x | 6.20x | 19.63x | 16.59x |
| [gather/small](charts/gather.svg) | **1.00x** | 1.38x | 1.24x | 1.57x | 2.32x | 1.42x |
| [gather/standard](charts/gather.svg) | **1.00x** | 1.12x | 1.08x | 1.13x | 1.50x | 1.19x |
| [walk/small](charts/walk.svg) | **1.00x** | 1.70x | 1.76x | 1.44x | 1.80x | 1.42x |
| [walk/standard](charts/walk.svg) | **1.00x** | 3.71x | 3.65x | 3.24x | 3.71x | 3.20x |
| [scatter/small](charts/scatter.svg) | **1.00x** | 2.91x | 2.78x | 2.52x | 4.14x | 3.39x |
| [scatter/standard](charts/scatter.svg) | **1.00x** | 2.93x | 2.40x | 2.89x | 2.56x | 2.11x |
| [stride/small](charts/stride.svg) | **1.00x** | 70.69x | 69.42x | 73.64x | 119.96x | 71.26x |
| [stride/standard](charts/stride.svg) | **1.00x** | 161.32x | 160.39x | 172.58x | 242.40x | 169.30x |
| [decimal/small](charts/decimal.svg) | **1.00x** | 8.09x | 16.24x | 7.22x | 24.16x | 13.31x |
| [decimal/standard](charts/decimal.svg) | **1.00x** | 8.33x | 16.56x | 7.51x | 26.81x | 13.20x |
| [json_escape/small](charts/json_escape.svg) | **1.00x** | 54.29x | 67.70x | 16.84x | 34.00x | 69.96x |
| [json_escape/standard](charts/json_escape.svg) | **1.00x** | 65.33x | 93.47x | 57.96x | 40.91x | 105.96x |
| [runs/small](charts/runs.svg) | **1.00x** | 3.44x | 2.48x | 3.37x | 4.62x | 1.37x |
| [runs/standard](charts/runs.svg) | **1.00x** | 3.02x | 2.33x | 2.92x | 4.40x | 1.51x |
| [delta/small](charts/delta.svg) | **1.00x** | 13.58x | 13.96x | 1.80x | 15.87x | 9.14x |
| [delta/standard](charts/delta.svg) | **1.00x** | 14.20x | 14.94x | 1.90x | 16.79x | 22.42x |
| [utf8_size/small](charts/utf8_size.svg) | **1.00x** | 1.79x | 1.90x | 1.27x | 18.82x | 16.35x |
| [utf8_size/standard](charts/utf8_size.svg) | **1.00x** | 2.01x | 1.90x | 1.24x | 21.34x | 24.74x |

## Macro

[Runtime](charts/macro.svg) · [Memory](charts/macro-memory.svg)

| Case / input | Hapanta | C | C++ | Rust | Go | Java |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [sales_report/small](charts/sales_report.svg) | **1.00x** | 1.45x | 9.93x | 1.97x | 6.32x | 2.20x |
| [sales_report/standard](charts/sales_report.svg) | **1.00x** | 1.63x | 12.72x | 2.70x | 7.58x | 2.88x |
| [refund_audit/small](charts/refund_audit.svg) | **1.00x** | 1.46x | 9.54x | 2.18x | 7.14x | 2.47x |
| [refund_audit/standard](charts/refund_audit.svg) | **1.00x** | 2.52x | 14.43x | 3.55x | 9.71x | 4.18x |
| [archive_runs/small](charts/archive_runs.svg) | **1.00x** | 2.31x | 2.32x | 2.55x | 5.43x | 3.37x |
| [archive_runs/standard](charts/archive_runs.svg) | **1.00x** | 1.53x | 1.63x | 1.63x | 3.03x | 2.06x |
| [archive_mixed/small](charts/archive_mixed.svg) | **1.00x** | 2.56x | 2.75x | 2.71x | 5.41x | 4.19x |
| [archive_mixed/standard](charts/archive_mixed.svg) | **1.00x** | 2.33x | 2.48x | 2.62x | 4.66x | 3.74x |
| [fulfillment/small](charts/fulfillment.svg) | **1.00x** | 2.10x | 2.35x | 1.50x | 7.23x | 1.88x |
| [fulfillment/standard](charts/fulfillment.svg) | **1.00x** | 2.59x | 2.73x | 2.41x | 7.20x | 3.24x |
| [backorders/small](charts/backorders.svg) | **1.00x** | 2.37x | 5.66x | 1.66x | 4.08x | 2.21x |
| [backorders/standard](charts/backorders.svg) | **1.00x** | 1.36x | 3.40x | 1.42x | 2.09x | 1.67x |
| [ledger/small](charts/ledger.svg) | **1.00x** | 6.35x | 4.12x | 2.54x | 6.46x | 6.52x |
| [ledger/standard](charts/ledger.svg) | **1.00x** | 6.41x | 4.44x | 2.76x | 6.81x | 6.39x |
| [ledger_hot/small](charts/ledger_hot.svg) | **1.00x** | 9.85x | 5.87x | 2.95x | 10.98x | 18.18x |
| [ledger_hot/standard](charts/ledger_hot.svg) | **1.00x** | 11.06x | 6.09x | 3.31x | 12.14x | 19.80x |
| [transit/small](charts/transit.svg) | **1.00x** | 3.10x | 3.43x | 2.48x | 3.90x | 3.12x |
| [transit/standard](charts/transit.svg) | **1.00x** | 9.41x | 9.82x | 8.69x | 10.42x | 9.17x |
| [closures/small](charts/closures.svg) | **1.00x** | 3.30x | 3.76x | 2.99x | 3.89x | 3.29x |
| [closures/standard](charts/closures.svg) | **1.00x** | 8.43x | 9.14x | 8.09x | 9.64x | 8.31x |
| [photo/small](charts/photo.svg) | **1.00x** | 1.44x | 2.73x | 3.43x | 7.34x | 2.80x |
| [photo/standard](charts/photo.svg) | **1.00x** | 1.91x | 4.18x | 4.41x | 10.51x | 3.52x |
| [scans/small](charts/scans.svg) | **1.00x** | 1.47x | 2.87x | 3.28x | 5.82x | 2.75x |
| [scans/standard](charts/scans.svg) | **1.00x** | 1.95x | 4.06x | 4.10x | 7.16x | 3.62x |
| [event_log/small](charts/event_log.svg) | **1.00x** | 5.51x | 3.06x | 3.32x | 4.19x | 4.73x |
| [event_log/standard](charts/event_log.svg) | **1.00x** | 3.20x | 2.18x | 2.17x | 2.02x | 2.79x |
| [incident_log/small](charts/incident_log.svg) | **1.00x** | 5.52x | 3.02x | 2.87x | 3.85x | 3.80x |
| [incident_log/standard](charts/incident_log.svg) | **1.00x** | 3.86x | 2.62x | 2.29x | 2.67x | 3.03x |
| [checkout/small](charts/checkout.svg) | **1.00x** | 1.87x | 2.06x | 1.21x | 3.58x | 1.99x |
| [checkout/standard](charts/checkout.svg) | **1.00x** | 2.01x | 2.42x | 1.15x | 4.31x | 3.07x |
| [chargebacks/small](charts/chargebacks.svg) | **1.00x** | 1.90x | 2.23x | 1.18x | 3.67x | 2.08x |
| [chargebacks/standard](charts/chargebacks.svg) | **1.00x** | 1.64x | 2.07x | 1.20x | 3.47x | 2.86x |

## Giga

[Runtime](charts/giga.svg) · [Memory](charts/giga-memory.svg)

| Case / input | Hapanta | C | C++ | Rust | Go | Java |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| [tickets/small](charts/tickets.svg) | 1.41x | 1.05x | 1.24x | **1.00x** | 1.37x | 2.02x |
| [tickets/standard](charts/tickets.svg) | 1.34x | 1.00x | 1.10x | **1.00x** | 1.54x | 1.48x |
| [live_desk/small](charts/live_desk.svg) | 1.31x | **1.00x** | 1.07x | 1.03x | 1.59x | 1.53x |
| [live_desk/standard](charts/live_desk.svg) | 1.30x | 1.01x | 1.05x | **1.00x** | 1.29x | 1.44x |

### HTTP service

Throughput in requests per second equals the request count divided by median replay time. P50, P95 and P99 describe individual completions in microseconds, including expected errors. Live desk starts a ticket and a watch request together. The later reply ends the pair, so overlapping time counts once. Operation and format rows show median latency. Compare languages within a row because the request mix varies between rows.

![Tickets](charts/http.svg)

![Tickets / Operations](charts/http-operations.svg)

![Tickets / Formats](charts/http-formats.svg)

![Live desk](charts/live-http.svg)

![Live desk / Operations](charts/live-http-operations.svg)

![Live desk / Formats](charts/live-http-formats.svg)

![Concurrent clients](charts/live-controllers.svg)

[HTTP replay](http-dataset.json)

## Workloads

| Case | Input sizes | Measured work |
| --- | --- | --- |
| [Insertion boundaries](charts/lower_bound.svg) (`lower_bound`) | small 8192 keys / 2048 queries, standard 131072 keys / 32768 queries | Find the first key at least as large as each probe in a sorted vector with ties. Sum the zero-based insertion positions, allowing the past-end position. |
| [Sort a private copy](charts/sort_keys.svg) (`sort_keys`) | small 8192 keys, standard 131072 keys | Order duplicate integer keys ascending without changing the source. Include space for the result and a position-weighted sum of the ordered keys. |
| [Linear search](charts/linear_search.svg) (`linear_search`) | small 2048 keys / 128 queries, standard 32768 keys / 128 queries | Scan unsorted keys for the first occurrence of each of 128 probes. Add zero-based positions, using the array length for a miss. |
| [Merge sorted runs](charts/merge_sorted.svg) (`merge_sorted`) | small 4096 keys per run, standard 65536 keys per run | Merge two ascending runs into one ordered sequence. Reduce it with cyclic weights from 1 to 16. Include the output storage. |
| [Distinct keys](charts/unique_keys.svg) (`unique_keys`) | small 8192 values, standard 131072 values | Count the distinct integers in an unsorted input over a domain of 4096 values. Build any membership index inside the call. |
| [Inversion count](charts/inversions.svg) (`inversions`) | small 256 values, standard 1024 values | Compare pairs of positions i &lt; j and count those with the left value strictly larger. Equal values contribute zero. |
| [Maximum subarray](charts/kadane.svg) (`kadane`) | small 8192 changes, standard 131072 changes | Return the largest sum over a contiguous interval of signed changes, allowing an empty interval of value zero. |
| [Sieve of Eratosthenes](charts/sieve.svg) (`sieve`) | small 2 through 4096, standard 2 through 65536 | Construct a fresh sieve and count primes up to and including the supplied limit. Start crossing off multiples at the square of each prime. |
| [Edit distance](charts/edit_distance.svg) (`edit_distance`) | small 48 symbols per word, standard 192 symbols per word | Compute exact Levenshtein distance between two words. Insertions, deletions and substitutions cost one. Matching symbols cost zero. |
| [0/1 knapsack](charts/knapsack.svg) (`knapsack`) | small 32 items, standard 256 items | Maximize value under a capacity of 256. Each item may be selected at most once. Include initialization and every state update. |
| [Overlapping matches](charts/substring.svg) (`substring`) | small 16384 symbols, standard 262144 symbols | Count occurrences of a four-symbol pattern in a stream over a four-symbol alphabet. Starts may overlap and the final legal start counts. |
| [Interval scheduling](charts/intervals.svg) (`intervals`) | small 128 jobs, standard 1024 jobs | Choose the largest number of nonoverlapping jobs from a finish-ordered schedule. A job may start at the preceding finish time. |
| [Longest increasing subsequence](charts/lis.svg) (`lis`) | small 128 values, standard 512 values | Compute lengths of strictly increasing subsequences ending at each position, then return the maximum. Repeated keys cannot extend a run. |
| [Bounded route costs](charts/relax.svg) (`relax`) | small 512 nodes / 2048 edges, standard 8192 nodes / 32768 edges | Perform six synchronous minimum-cost updates on four outgoing edges per node. A vertex can retain its current cost. Sum the final costs. |
| [Integer polynomial](charts/quadratic.svg) (`quadratic`) | small 32768 values, standard 524288 values | Evaluate (3x + 5)x + 7 on each signed 32-bit value and sum the results. All intermediate products and the sum fit the same width. |
| [Binary64 dot product](charts/dot.svg) (`dot`) | small 32768 pairs, standard 524288 pairs | Multiply corresponding binary64 elements and sum their products. Integer-valued operands keep every partial sum exactly representable. |
| [Integer disk test](charts/circle.svg) (`circle`) | small 32768 points, standard 524288 points | Count lattice samples in or on a quarter disk of radius 10000. Both coordinates are supplied in advance. No random draws occur in the kernel. |
| [Covariance numerator](charts/covariance.svg) (`covariance`) | small 16384 pairs, standard 262144 pairs | Compute n times the sum of products minus the product of the sums for correlated integer observations. Use wide final arithmetic. |
| [Greatest common divisors](charts/gcd.svg) (`gcd`) | small 2048 pairs, standard 32768 pairs | Apply the Euclidean algorithm to corresponding positive integers. Add the final greatest common divisors. |
| [Masked sum](charts/filter_sum.svg) (`filter_sum`) | small 32768 rows, standard 524288 rows | Sum the first column where the second is below 64. Approximately one quarter of rows pass. Only the sum needs to survive. |
| [Positive prefixes](charts/prefix.svg) (`prefix`) | small 16384 steps, standard 262144 steps | Scan signed changes from a zero balance. Count the strictly positive inclusive prefixes. A zero balance does not count. |
| [Top group revenue](charts/group_total.svg) (`group_total`) | small 8192 sales, standard 131072 sales | Group sales into 256 customer segments, add the amount in each segment and report the largest segment total. Grouping is timed. |
| [Build and probe a price index](charts/join_prices.svg) (`join_prices`) | small 1024 prices / 8192 sales, standard 16384 prices / 131072 sales | Build a dense lookup from shuffled product IDs and prices, then sum the matched prices for all sales. Each foreign key has exactly one match. |
| [Time-range revenue](charts/ranges.svg) (`ranges`) | small 4096 keys / 512 queries, standard 65536 keys / 8192 queries | Build a prefix index over time-ordered sales. Sum the revenue in every half-open interval of width 128, counting overlaps for each query. |
| [Rule 90 evolution](charts/rule90.svg) (`rule90`) | small 4096 cells, standard 65536 cells | Evolve a periodic row of binary cells for 24 synchronous steps. Each new bit is the XOR of its two old neighbors. Return the final population. |
| [Matrix by vector](charts/matvec.svg) (`matvec`) | small 128 x 128, standard 768 x 768 | Apply a row-major binary64 matrix to one vector. Return the sum of squares of all row results, including the final reduction. |
| [Matrix by matrix](charts/matmul.svg) (`matmul`) | small 40 x 40, standard 128 x 128 | Multiply two dense square binary64 matrices. Return the squared Frobenius norm of the product. Every output cell contributes. |
| [Thresholded box blur](charts/box_blur.svg) (`box_blur`) | small 96 x 96, standard 512 x 512 | Count interior pixels whose full 3 by 3 neighborhood has mean at least 128. Compare exact sums with 1152, without rounding or padding. |
| [Sobel edge count](charts/sobel.svg) (`sobel`) | small 96 x 96, standard 512 x 512 | Apply the two 3 by 3 Sobel stencils to grayscale pixels. Count interior positions with absolute horizontal plus vertical response at least 384. |
| [Matrix transpose](charts/transpose.svg) (`transpose`) | small 128 x 128, standard 512 x 512 | Transpose a square integer matrix and take a position-weighted sum in row-major order. Include writing the result and consuming its elements. |
| [Sequential read](charts/stream.svg) (`stream`) | small 65536 words, standard 4194304 words | Read contiguous 32-bit values and return their sum. The two sizes exercise very different working sets without explicit cache flushing. |
| [Indexed read](charts/gather.svg) (`gather`) | small 32768 lookups, standard 1048576 lookups | Read one 32-bit value for every index, in query order. Random indices can repeat or skip addresses. Return the sum of the selected words. |
| [Dependent graph walk](charts/walk.svg) (`walk`) | small 1024 nodes / 773 hops, standard 16384 nodes / 12293 hops | Start at node zero in a shuffled directed cycle. Follow the given successor relation for floor(3n/4) + 5 hops and return the final node. |
| [Permuted write](charts/scatter.svg) (`scatter`) | small 32768 words, standard 1048576 words | Place each word into a distinct shuffled destination, then reduce the output with cyclic weights from 1 to 16. Include the new array. |
| [Strided traversal](charts/stride.svg) (`stride`) | small 65536 words, standard 1048576 words | Visit each input word exactly once in a cyclic stride of 257 and add the values. Address generation is part of each call. |
| [Fixed-width decimal decode](charts/decimal.svg) (`decimal`) | small 1024 records, standard 16384 records | Decode eight ASCII digits per record, including leading zeroes, and sum the unsigned values in a wide accumulator. Every record is valid. |
| [JSON string sizing](charts/json_escape.svg) (`json_escape`) | small 16384 bytes, standard 262144 bytes | Count bytes for a quoted JSON string under a fixed ASCII escape policy. Include both quotes, two-byte escapes and six-byte control escapes. |
| [Run-length packet budget](charts/runs.svg) (`runs`) | small 16384 symbols, standard 262144 symbols | Compute the exact encoded size of two-byte run packets. Split runs after 255 symbols and include the final partial packet. |
| [Delta varint budget](charts/delta.svg) (`delta`) | small 16384 samples, standard 262144 samples | Predict from the previous sample, starting at zero. ZigZag-encode signed deltas and total their unsigned base-128 byte lengths. |
| [UTF-8 sizing](charts/utf8_size.svg) (`utf8_size`) | small 16384 code points, standard 262144 code points | Compute the byte length of a sequence of valid Unicode scalar values under UTF-8. Include all four encoding widths. No terminator is required. |
| [Retail reporting / Regular trading](charts/sales_report.svg) (`sales_report`) | small 8192 orders, standard 131072 orders | Read invoices spread across 31 days and 16 stores, with a 9% return probability before cancellations. Reconcile each day with the monthly sales, refunds and leading store. |
| [Retail reporting / Concentrated returns](charts/refund_audit.svg) (`refund_audit`) | small 8192 orders, standard 131072 orders | Concentrate extra returns in three stores over four days. Recompute daily rankings and reconcile the month, including stores with negative net sales. |
| [Block archiver / Repeated symbols](charts/archive_runs.svg) (`archive_runs`) | small 16 files / 16 KiB, standard 256 files / 256 KiB | Compress runs of repeated symbols in 128-byte blocks, write an index and verify each restored file in reverse directory order. |
| [Block archiver / Mixed entropy](charts/archive_mixed.svg) (`archive_mixed`) | small 16 files / 16 KiB, standard 256 files / 256 KiB | Alternate random bytes and repeated symbols. Choose raw or compressed storage for each block, seal the archive, then restore and verify every file. |
| [Warehouse fulfillment / Steady supply](charts/fulfillment.svg) (`fulfillment`) | small 4096 events, standard 32768 events | Run 16 inventory queues with 47% restocks, 43% purchases and 10% cancellations. Ship in FIFO order and report wait times, outstanding orders and replenishment needs. |
| [Warehouse fulfillment / Backlog surge](charts/backorders.svg) (`backorders`) | small 4096 events, standard 32768 events | Reduce restocks to 21% and concentrate demand on four products. Apply partial deliveries and cancellations to each queue, then report backlogs and reorder quantities. |
| [Ledger recovery / Distributed accounts](charts/ledger.svg) (`ledger`) | small 2048 transactions, standard 16384 transactions | Replay three-transfer transactions across 64 accounts. Commit or roll back each batch, recover every 256 batches and publish the audit log and final balances. |
| [Ledger recovery / Contended accounts](charts/ledger_hot.svg) (`ledger_hot`) | small 2048 transactions, standard 16384 transactions | Debit just six accounts and increase transfer amounts. Reject overdrafts atomically, restore the periodic checkpoints and publish the complete decision log and balances. |
| [Transit planner / Open network](charts/transit.svg) (`transit`) | small 128 stations / 256 requests, standard 1024 stations / 2048 requests | Load a network with all stations open and answer two requests per station on average. Every fourth trip repeats the last. Cache and serialize each shortest route. |
| [Transit planner / Station closures](charts/closures.svg) (`closures`) | small 128 stations / 256 requests, standard 1024 stations / 2048 requests | Route around a station closure per request. Include unavailable destinations, cache routes by closure and serialize unreachable trips alongside successful journeys. |
| [Thumbnail service / Photographs](charts/photo.svg) (`photo`) | small 16 images / 64 x 64 each, standard 16 images / 256 x 256 each | Load 16 PGM images with noisy gradients. Downsample each image, apply its own threshold and encode the previews as a four-by-four PGM contact sheet. |
| [Thumbnail service / Document scans](charts/scans.svg) (`scans`) | small 16 images / 64 x 64 each, standard 16 images / 256 x 256 each | Reduce bright pages with dark lines shifted across frames. Compute each preview's threshold from its resampled pixels, then assemble and encode the PGM contact sheet. |
| [Event gateway / Routine traffic](charts/event_log.svg) (`event_log`) | small 2048 events, standard 32768 events | Parse routine traffic dominated by debug and information messages. Keep unique warnings and errors, redact digits, escape text and publish JSON Lines with counters. |
| [Event gateway / Incident traffic](charts/incident_log.svg) (`incident_log`) | small 2048 events, standard 32768 events | Warnings and errors make up seven of eight new events on average. Suppress retries by severity and ID, then redact and encode the larger JSON Lines response. |
| [Marketplace / Checkout traffic](charts/checkout.svg) (`checkout`) | small 512 requests, standard 4096 requests | Settle purchases through escrow with a 22% refund probability when eligible. Skip duplicate requests, close the books and verify the backup of receipts, accounts and sales. |
| [Marketplace / Return surge](charts/chargebacks.svg) (`chargebacks`) | small 512 requests, standard 4096 requests | Raise the refund probability to 45% when eligible. Unwind escrow postings in reverse order, reject duplicate refunds, close the books and verify the backup. |
| [Support desk / HTTP, JWT and H2](charts/tickets.svg) (`tickets`) | small 64 HTTP requests, standard 512 HTTP requests | Authenticate six users and replay a two-tenant ticket queue over HTTP. Check JWTs, enforce access, update tickets and audit events in H2, roll back conflicts and report queue totals. |
| [Support desk / Concurrent watches](charts/live_desk.svg) (`live_desk`) | small 64 pairs (128 requests), standard 512 pairs (1024 requests) | Pair every ticket request with a second HTTP request. Agents manage connection-scoped watches and match notifications while the ticket controller authenticates users and performs H2 transactions. |

## Timing variation

Spread is the interquartile range divided by the median. The two fastest languages had overlapping quartiles on 11 of 116 inputs.

| Language | Median spread | P90 spread | Widest spread | Input |
| --- | ---: | ---: | ---: | --- |
| Hapanta | 11.60% | 23.19% | 44.64% | [stride/standard](charts/stride.svg) |
| C | 10.27% | 21.42% | 39.39% | [intervals/small](charts/intervals.svg) |
| C++ | 9.95% | 20.05% | 38.60% | [relax/standard](charts/relax.svg) |
| Rust | 11.03% | 21.32% | 52.78% | [covariance/small](charts/covariance.svg) |
| Go | 9.97% | 25.32% | 40.62% | [live_desk/small](charts/live_desk.svg) |
| Java | 11.66% | 22.38% | 133.04% | [tickets/small](charts/tickets.svg) |

## Measurement protocol

One resident process per language and input. Each six-round block balances position and predecessor. Warm-up and response checks stay outside timed intervals. The target batch is 20 ms. Minimum warm-up is 200 ms for native workers and 2000 ms for Java.

## Run configuration

![Build resources](charts/resources.svg)

| Language | Toolchain | Flags |
| --- | --- | --- |
| Hapanta | Hapanta 1  windows-x64 COFF | --max256 --grant timer HAPANTA_WORKERS=1 |
| C | usage: cl [ option... ] filename... [ /link linkoption... ] | /nologo /O2 /DNDEBUG /fp:precise /utf-8 /arch:AVX2 /std:c17 /TC |
| C++ | usage: cl [ option... ] filename... [ /link linkoption... ] | /nologo /O2 /DNDEBUG /fp:precise /utf-8 /arch:AVX2 /std:c++20 /EHsc /TP |
| Rust | rustc 1.91.1 (ed61e7d7e 2025-11-07) | --edition=2021 -C opt-level=3 -C strip=symbols -C target-cpu=x86-64-v3 |
| Go | go version go1.27.5 windows/amd64 | -trimpath -buildvcs=false -ldflags=-s -w GOAMD64=v3 GOMAXPROCS=1 CGO_ENABLED=0 |
| Java | openjdk version "25.0.3" 2026-04-21 LTS / javac 25.0.3 | -encoding UTF-8 -proc:none -g:none -d classes / -Xms16m -Xmx1g -Xbatch -XX:+UseSerialGC -XX:ActiveProcessorCount=1 -XX:UseAVX=2 |

### Repeat this selection

```sh
cmake -P cmake/RunComparison.cmake -- -case all -size both -cpu 1 -isa avx2 -seed 517 -rounds 18 -target-ms 20 -warmup-ms 200 -java-warmup-ms 2000 -out build/benchmarker/repeat
```

## Reuse

© 2026 Kirils Turkins. Original Hapanta reports and charts use [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/). The original Hapanta raw datasets are dedicated under [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/). See the [benchmark notice](BENCHMARK-NOTICE.txt) for attribution and scope.
