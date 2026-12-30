# Arithmetic and reductions

[All workloads](../../../README.md#workloads) · [Hapanta](arithmetic.hap) · [C](arithmetic.c) · [C++](arithmetic.cpp) · [Rust](arithmetic.rs) · [Go](arithmetic.go) · [Java](Arithmetic.java)

These cases use bounded integer data so all six workers can return the same exact integer. The dot product uses binary64 arithmetic. The remaining cases keep integer arithmetic, with wider accumulators where necessary.

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`quadratic`](#quadratic) | Integer polynomial | 32,768 values | 524,288 values |
| [`dot`](#dot) | Binary64 dot product | 32,768 pairs | 524,288 pairs |
| [`circle`](#circle) | Integer disk test | 32,768 points | 524,288 points |
| [`covariance`](#covariance) | Covariance numerator | 16,384 pairs | 262,144 pairs |
| [`gcd`](#gcd) | Greatest common divisors | 2,048 pairs | 32,768 pairs |

## `quadratic`

This case tests whether a compiler can combine a chain of integer operations with a reduction. The values `x` are signed 32-bit integers drawn uniformly from 0 through 15. Evaluate `(3x + 5)x + 7` for every position and sum the results. An implementation can fuse those operations or create temporary arrays inside the timed interval.

The largest term is 757. Even the maximum possible standard sum, 396,886,016, fits a signed 32-bit accumulator. This range avoids a workload where one implementation would wrap while another would reject overflow. The reference expands the polynomial and uses 64-bit arithmetic.

**Worked example**  
For `[0, 1, 2, 3]` the terms are `[7, 15, 29, 49]`. Their sum is **100**.

## `dot`

Measure two contiguous reads, one product per pair and a floating-point reduction. Both columns contain independent integers from 0 through 255 converted to double precision before timing. The timed function computes `sum(x[i] * y[i])` in binary64 and converts the exact total to the common integer result.

Every possible partial sum is nonnegative and at most 34,091,827,200, well below the binary64 consecutive-integer limit of 2⁵³. The integer reference therefore requires exact equality. This workload says little about cancellation, rounding of fractional data, infinities or NaNs.

**Worked example**  
For `x = [1, 2, 3]` and `y = [4, 5, 6]` the answer is `1×4 + 2×5 + 3×6`, or **32**.

## `circle`

Measure independent two-column arithmetic and a threshold count. The controller supplies pairs of integer coordinates in the square from 0 through 10,000 on each axis. The first pair is always `(6000, 8000)` to exercise equality. The others are uniform samples of the lattice.

In each call count the samples satisfying `x² + y² <= 100000000`. The two products, addition, comparison and count all contribute to the time. The largest possible sum is 200,000,000. The reference compares `x²` against `100000000 - y²` in wide arithmetic. The task measures point classification. It does not generate random numbers or approximate π inside the call.

**Worked example**  
The points `(6000, 8000)`, `(10000, 1)`, `(0, 0)` and `(0, 10000)` give two boundary hits and one interior hit. The answer is **3**.

## `covariance`

Measure several related reductions over paired observations. Generate `n` values `x` from 0 through 31 and set `y = 3x + noise` with independent noise from 0 through 7.

Compute the unnormalized quantity

```text
n * sum(x[i] * y[i]) - sum(x[i]) * sum(y[i])
```

The call includes all three sums and both final multiplications. The sums fit signed 32-bit integers. The final products need wider arithmetic. No floating-point division or rounding enters this result. Dividing it by `n²` would give population covariance. The independent reference first sums `x` and then accumulates `(n * x[i] - sum(x)) * y[i]`.

**Worked example**  
With `x = [1, 2, 3]` and `y = [4, 6, 9]` the sums are 6, 19 and 43. The answer is `3×43 - 6×19`, or **15**.

## `gcd`

Compute the greatest common divisor for every pair of positive integers from 1 through 65,535 and sum the results. Each Euclidean step replaces `(x, y)` with `(y, x mod y)` until the second member is zero.

Different pairs require different numbers of remainder operations. This tests variable-length integer loops and the final accumulation. Even if every pair has the largest possible divisor, the standard sum fits a signed 32-bit integer.

**Worked example**  
The pairs `(8, 12)` and `(9, 6)` have divisors 4 and 3. Their sum is **7**.
