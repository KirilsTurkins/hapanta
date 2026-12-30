# Algorithms

[All workloads](../../../README.md#workloads) · [Hapanta](algorithms.hap) · [C](algorithms.c) · [C++](algorithms.cpp) · [Rust](algorithms.rs) · [Go](algorithms.go) · [Java](Algorithms.java)

These cases cover searches, ordering, counting, dynamic programming and graph updates. Each invocation starts from the original input. Where a case requires sorted runs or a finish-ordered schedule, the generator supplies them before timing.

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`lower_bound`](#lower_bound) | Insertion boundaries | 8,192 keys | 131,072 keys |
| [`sort_keys`](#sort_keys) | Sort a private copy | 8,192 keys | 131,072 keys |
| [`linear_search`](#linear_search) | Linear search | 2,048 keys | 32,768 keys |
| [`merge_sorted`](#merge_sorted) | Merge sorted runs | 4,096 keys per run | 65,536 keys per run |
| [`unique_keys`](#unique_keys) | Distinct keys | 8,192 values | 131,072 values |
| [`inversions`](#inversions) | Inversion count | 256 values | 1,024 values |
| [`kadane`](#kadane) | Maximum subarray | 8,192 changes | 131,072 changes |
| [`sieve`](#sieve) | Sieve of Eratosthenes | Through 4,096 | Through 65,536 |
| [`edit_distance`](#edit_distance) | Edit distance | 48 symbols per word | 192 symbols per word |
| [`knapsack`](#knapsack) | 0/1 knapsack | 32 items | 256 items |
| [`substring`](#substring) | Overlapping matches | 16,384 symbols | 262,144 symbols |
| [`intervals`](#intervals) | Interval scheduling | 128 jobs | 1,024 jobs |
| [`lis`](#lis) | Longest increasing subsequence | 128 values | 512 values |
| [`relax`](#relax) | Bounded route costs | 512 nodes | 8,192 nodes |

## `lower_bound`

Measure repeated lookups in a sorted column. Each probe can take a different path through the keys. Duplicates exercise the left edge of an equal range.

| Size | Sorted keys | Probes |
| --- | ---: | ---: |
| Small | 8,192 | 2,048 |
| Standard | 131,072 | 32,768 |

The controller draws `n` keys in `[0, 2n)` and sorts them before timing. The probes lie in `[0, 2n]`. The first three are zero, `2n` and a key known to be present. The last two guarantee a miss at the upper end and an exact hit.

For every probe `q` find the first zero-based position `i` with `keys[i] >= q`. Use `n` when no key qualifies. Include the searches and the sum of all positions in the timed call. Use a wide sum because the upper bound for the standard input exceeds a signed 32-bit integer. The reference sorts a copy of the probes and merges the two streams.

**Worked example**  
With keys `[1, 3, 3, 7]` and probes `[0, 3, 4, 8]` the positions are `[0, 1, 3, 4]`. The answer is **8**. An arbitrary matching position for probe 3 could incorrectly return 2.

## `sort_keys`

Measure ordering and the cost of retaining an unchanged input for the next invocation. The keys are independent integers from 0 through 1,023, so repetitions are common.

Each call creates its own ordered result using the language's usual sort or grade-and-gather operation. Allocation, copying where needed, ordering and the final reduction all count. There is no payload attached to an equal key, so stable and unstable sorts produce the same key sequence. Library choices such as C `qsort` and C++ `std::sort` are part of this comparison.

The result is the sum of `sorted[i] * (1 + i % 16)` over zero-based positions. The weights cycle every 16 keys and make the result sensitive to order. The controller checks this scalar from a frequency table. A matching sum cannot prove every element is in order.

**Worked example**  
Sorting `[3, 1, 3, 0]` gives `[0, 1, 3, 3]`. The answer is `0×1 + 1×2 + 3×3 + 3×4`, or **23**.

## `linear_search`

Each query asks for the first occurrence of a key in an unsorted array. This measures a sequential search with early exits and full scans for misses. The 128 queries and the keys come from `[0, 2n)`. The first two probes request the final key and the absent value `2n`. The final key may also occur earlier.

Return the sum of the zero-based first positions. A miss contributes `n`. Workers consume the unsorted array directly and build no search index. The reference builds a first-position table once, so it checks the answer independently of scan order.

**Worked example**  
For keys `[3, 0, 3, 7]` and queries `[3, 7, 9]`, the positions are `[0, 3, 4]`. The answer is **7**.

## `merge_sorted`

Two equal-length, nondecreasing arrays contain values from 0 through 1,023. Sorting the input runs happens before timing. Each call creates an ascending sequence of all `2n` values including duplicates, then consumes it with the repeating weights 1 through 16. This includes destination storage and the final reduction.

The scalar merge advances one source at a time. Hapanta derives the destination of each left key from the count of strictly smaller right keys. A right key counts equal left keys as well. This breaks ties consistently and assigns a unique destination even for identical runs.

**Worked example**  
Merging `[1, 3, 3]` with `[2, 3, 5]` gives `[1, 2, 3, 3, 3, 5]`. The weighted sum is `1 + 4 + 9 + 12 + 15 + 30`, or **71**.

## `unique_keys`

Count the distinct integers in an unsorted vector drawn from `[0, 4096)`. The domain stays fixed as the input grows. This makes the standard case revisit many keys and tests membership updates in the presence of duplicates.

Each invocation starts with an empty set. Creating and initializing the membership table or calling the language's distinct operation counts towards the measurement. The result is a cardinality, so output order is immaterial.

**Worked example**  
The two occurrences of 3 in `[1, 3, 3, 5]` contribute once. The result is **3**.

## `inversions`

The input contains keys from 0 through 255. Count all pairs of positions `i < j` with `a[i] > a[j]`. This case uses a quadratic comparison of each key against the suffix to its right. The suffix shrinks by one at every step. Equal keys never count.

There are `n(n − 1)/2` candidate pairs. The standard size therefore compares 523,776 pairs even when the answer is small. The independent reference uses key frequencies to count preceding values above each new key.

**Worked example**  
In `[3, 1, 2, 1]`, the first 3 beats all three later keys, and the 2 beats the final 1. The count is **4**.

## `kadane`

Find the largest sum of a contiguous interval of signed changes drawn from −100 through 100. An empty interval is allowed. All-negative input therefore yields zero. This exercises a data dependency across the entire stream.

A running solution replaces the current suffix sum with `max(0, suffix + x)` and keeps the best suffix seen. An equivalent scan subtracts the smallest prefix so far from each prefix sum, including an initial prefix of zero. Both include the final maximum.

**Worked example**  
For `[−4, 3, −2, 5, −8, 2]`, the best interval is `[3, −2, 5]`. Its sum is **6**.

## `sieve`

Count primes from 2 through the inclusive limit. Every invocation initializes its own candidate flags. For each unmarked prime `p` through the integer square root of the limit, mark multiples starting at `p²`. Smaller multiples already have a smaller prime factor. Count the remaining flags.

This tests repeated writes at changing strides, the construction of the flag array and a final reduction. The bound is the entire input, so choosing another seed only changes the execution order.

**Worked example**  
A limit of 10 leaves 2, 3, 5 and 7. The result is **4**.

## `edit_distance`

Compute the Levenshtein distance between two equal-length sequences over the symbols 0 through 7. A match costs zero. An insertion, deletion or substitution costs one. Swapping adjacent symbols has no special operation.

The empty prefixes cost their lengths. Each matrix cell takes the minimum of the preceding row plus one, the preceding column plus one, and the preceding diagonal plus the mismatch cost. Keep the final cell. The timed work includes row storage and initialization. Hapanta uses a prefix minimum to incorporate the horizontal dependency.

**Worked example**  
Changing `book` to `back` requires two substitutions. The result is **2**.

## `knapsack`

Select items with maximum combined value under a weight limit of 256. Each input position describes one distinct item. Generated weights range from 1 to 32 and values from 1 to 100. A solution may leave capacity unused.

For each item compare skipping it with adding its value to the previous solution for the remaining capacity. Scalar updates run from high capacity to low to avoid reusing one item. The array implementation builds a new row from the old row. Initialization, updates and the final value at capacity 256 count.

**Worked example**  
The boundary example uses larger weights `[100, 150, 160]` and values `[9, 15, 20]`. The first two items fit together and yield **24**. The third cannot be combined with either.

## `substring`

Count every occurrence of `[1, 2, 1, 2]` in a stream of symbols from 0 through 3. Check all `n − 3` legal starts. A successful match does not skip any following start. The generator inserts an overlapping pair at the beginning and a match at the final possible position.

This measures sliding comparisons and the count of positions that satisfy all four tests. Workers can compare shifted slices or advance one symbol at a time.

**Worked example**  
The stream `[1, 2, 1, 2, 1, 2]` contains occurrences starting at positions 0 and 2. The result is **2**.

## `intervals`

Find the maximum number of compatible jobs in a schedule sorted by finish time. A job occupies the half-open interval `[start, finish)`. Generated finishes run from 1 through `n` and durations range from 1 through the smaller of 32 and the finish time.

The timed pass keeps the finish time of the last accepted job. Accept a job if its start is at least that time. The earliest feasible finish leaves as much room as possible for later jobs. Input construction already supplies the finish order.

**Worked example**  
From `[0,2)`, `[1,3)`, `[2,4)` and `[3,5)`, choose the first and third jobs. The shared boundary at time 2 is allowed. The answer is **2**.

## `lis`

Compute the length of the longest strictly increasing subsequence. Selected positions stay in input order and may skip elements. The keys range from 0 through 255, so repeated values are common.

For every position start at length one. Among earlier positions with a strictly smaller key, take the largest known length and add one. Return the largest ending length. This dynamic program reads prefixes of increasing size. Initializing, filling and reducing the length array all count.

**Worked example**  
For `[3, 1, 2, 2, 4]` a longest choice is `[1, 2, 4]`. The second 2 cannot extend the first. The answer is **3**.

## `relax`

Measure six rounds of sparse neighbor reads and minimum reductions. The small graph contains 512 vertices and 2,048 directed edges. The standard graph has 8,192 vertices and 32,768 edges. Each row has four independent destinations and four costs from 1 through 31. Repeated edges and self-loops are valid. Initial vertex costs lie between 0 and 4,095.

During a round, vertex `v` can keep its current cost or pay an outgoing edge weight and the previous cost at that edge's destination. Compute the minimum of all five choices for every vertex using only the preceding round. Include any temporary buffers, all six rounds and the sum of the final costs. This fixed step count bounds how far a cheaper cost can travel. The reference traverses incoming edges and proposes updates to their sources.

**Worked example**  
Let each row repeat the same edge four times. Vertex 0 points to 1 at cost 2, vertex 1 to 2 at cost 3 and vertex 2 to itself at cost 1. Starting from `[20, 12, 1]` the first round gives `[14, 4, 1]`. Round two gives `[6, 4, 1]` and later rounds preserve it. The answer is **11**.
