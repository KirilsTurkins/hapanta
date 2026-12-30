# Array processing

[All workloads](../../../README.md#workloads) · [Hapanta](array.hap) · [C](array.c) · [C++](array.cpp) · [Rust](array.rs) · [Go](array.go) · [Java](Array.java)

These cases combine columns, filter or group records, query ordered data and update a periodic grid. The controller builds the original columns. Any derived index, prefix table or intermediate generation used to compute the answer belongs to the timed call.

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`filter_sum`](#filter_sum) | Masked sum | 32,768 rows | 524,288 rows |
| [`prefix`](#prefix) | Positive prefixes | 16,384 steps | 262,144 steps |
| [`group_total`](#group_total) | Top group revenue | 8,192 sales | 131,072 sales |
| [`join_prices`](#join_prices) | Build and probe a price index | 8,192 sales | 131,072 sales |
| [`ranges`](#ranges) | Time-range revenue | 4,096 rows | 65,536 rows |
| [`rule90`](#rule90) | Rule 90 evolution | 4,096 cells | 65,536 cells |

## `filter_sum`

Measure how effectively a predicate can feed a reduction. Two equal-length columns contain independent signed 32-bit values in `[0, 255]`. There are 32,768 rows in the small input and 524,288 in the standard one.

Return the sum of `values[i]` at positions where `keys[i] < 64`. Each row has a one-in-four chance of passing. Predicate evaluation, selection and addition all count. A compiler can eliminate a temporary mask or array of selected values because only the scalar sum is observable. The reference uses an explicit branch and a wide accumulator.

**Worked example**  
With `values = [7, 9, 10, 5]` and `keys = [0, 64, 63, 255]` only the first and third rows contribute. The answer is **17**. A key of exactly 64 fails.

## `prefix`

Measure a dependent running total and a count over its intermediate states. The generator draws signed changes uniformly from −3 through 3. Begin with a zero balance each time.

For every change, first add it to the balance, then count the position if the balance is strictly positive. Both operations are timed. A fused loop and an inclusive scan followed by a count implement the same contract. No caller reuses the prefix vector. The maximum absolute balance is 786,432.

**Worked example**  
Changes `[-2, 3, -1, 2, 0, -3]` give balances `[-2, 1, 0, 2, 2, -1]`. Three positions are positive, so the answer is **3**. The unchanged positive balance counts again.

## `group_total`

Measure an in-memory group-by and a reduction over group totals. Each sale contributes one value to each of two columns. The first is a uniformly drawn customer segment ID from 0 through 255. The second is an independent nonnegative amount from 0 through 8,191. Rows arrive in their original random order.

Accumulate the amounts for each segment, then return the largest total. Creating or zeroing the group table, grouping, addition and the final maximum are timed. Empty segments contribute zero. A 32-bit total is sufficient even if all standard input rows map to the same segment. The reference uses a map and updates a running maximum while reading rows.

**Worked example**  
The IDs `[2, 1, 2, 1]` and amounts `[5, 8, 7, 1]` give segment 1 a total of 9 and segment 2 a total of 12. The answer is **12**.

## `join_prices`

Measure a dense equijoin between a product table and a list of sold product IDs.

| Size | Product rows | Sales |
| --- | ---: | ---: |
| Small | 1,024 | 8,192 |
| Standard | 16,384 | 131,072 |

Product IDs form a shuffled permutation from zero through the number of products minus one. The second column contains prices from 1 through 1,000. Every sale is a uniformly drawn valid product ID, with repetition allowed. Each sale therefore matches one row.

Build a price table indexed by product ID, then sum the matched price for every sale. The timed call includes constructing the table from shuffled rows. The controller checks the result with a map. The largest possible total is 131,072,000.

**Worked example**  
Product IDs `[2, 0, 1]` and prices `[30, 10, 20]` yield a dense price table `[10, 20, 30]`. Sales `[1, 2, 1, 0]` contribute `20 + 30 + 20 + 10`. The answer is **80**.

## `ranges`

Measure prefix construction and repeated interval queries on a sorted column. The small input has 4,096 sale rows and 512 queries. The standard input has 65,536 rows and 8,192 queries. Integer times are drawn from `[0, 3n)` and sorted in advance. Equal times are valid. Amounts range from 1 through 16. The query starts include zero and `3n` alongside random starts in the time domain.

During the call build `prefix[i]` as the sum of amounts strictly before index `i`. For each query `q` find the first times at least `q` and `q + 128`. Subtract the corresponding prefixes for the half-open interval `[q, q + 128)` and add that amount to a wide total. A sale in two overlapping queries contributes twice. The reference visits matching rows without a prefix table.

**Worked example**  
Times `[0, 4, 4, 128, 132]` and amounts `[1, 2, 3, 4, 5]` produce totals `[6, 9, 0]` for starts `[0, 4, 133]`. The answer is **15**. The first query excludes 128 and the second excludes 132.

## `rule90`

Measure repeated neighborhood updates on a circular row of cells. The input is a row of independent zeroes and ones. The endpoints touch. The state resets to the supplied row on every invocation.

Compute 24 synchronous generations. At index `i` the new bit is the XOR of the old left and right neighbors, using indices modulo the row length. Each generation must read the previous generation consistently. Working storage, all 24 steps and the final population count are included. Implementations may use a Boolean representation or integer cells and alternate buffers.

For an independent check, after a power-of-two number of steps the middle XOR terms cancel in pairs. Combining 16 and 8 steps reduces the reference to the XOR of the four original cells at offsets −24, −8, 8 and 24. Only the reference uses this shortcut.

**Worked example**  
With seven cells and only index zero set, the population after 24 steps occupies indices 1, 3, 4 and 6. The answer is **4**.
