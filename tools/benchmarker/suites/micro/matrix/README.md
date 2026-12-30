# Matrices and image stencils

[All workloads](../../../README.md#workloads) · [Hapanta](matrix.hap) · [C](matrix.c) · [C++](matrix.cpp) · [Rust](matrix.rs) · [Go](matrix.go) · [Java](Matrix.java)

These are square, row-major inputs. Matrix multiplication uses binary64 elements converted before timing. The two stencils operate on signed 32-bit cells holding intensities from 0 through 255. Each evaluates exactly the interior `(n − 2)²` centers, with no border padding. The transpose also uses signed 32-bit cells.

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`matvec`](#matvec) | Matrix by vector | 128 × 128 | 768 × 768 |
| [`matmul`](#matmul) | Matrix by matrix | 40 × 40 | 128 × 128 |
| [`box_blur`](#box_blur) | Thresholded box blur | 96 × 96 | 512 × 512 |
| [`sobel`](#sobel) | Sobel edge count | 96 × 96 | 512 × 512 |
| [`transpose`](#transpose) | Matrix transpose | 128 × 128 | 512 × 512 |

## `matvec`

The 128×128 and 768×768 matrices have a matching vector of length 128 or 768. Matrix and vector entries are independent integers from 0 through 15. For each row compute `y[i] = sum(A[i,k] * x[k])`. Return `sum(y[i] * y[i])`.

This tests a sequence of row dot products with a shared input vector. A row is contiguous and the vector can be reused across rows. The number of products for the multiplication grows as `n²`. All totals are exact in binary64, even the maximum standard answer of 22,932,357,120,000. The reference computes each row in integer arithmetic.

**Worked example.**

```text
A = [1 2]    x = [2]    y = [ 4]
    [3 4]        [1]        [10]
```

The answer is `4² + 10²`, or **116**.

## `matmul`

Multiply two 40×40 or two 128×128 matrices with independent entries from 0 through 7. Each product cell is `P[i,j] = sum(A[i,k] * B[k,j])`. Return the squared Frobenius norm, the sum of the squares of all product cells.

This case performs `n³` multiply-add pairs and allows reuse of both input matrices. The loop implementations traverse an output row while accumulating scaled rows of the second matrix. Hapanta expresses the product as an inner product. The reference uses a separate integer loop over output cells and then the shared dimension. Even the largest possible result, 644,513,529,856, stays below 2⁵³.

**Worked example.**

```text
A = [1 2]    B = [2 0]    P = [ 4 4]
    [3 4]        [1 2]        [10 8]
```

The four squares contribute `16 + 16 + 100 + 64`, so the answer is **196**.

## `box_blur`

Measure neighborhood addition and thresholding. At each interior center sum all nine cells of its 3×3 patch. Count positions where this sum is at least `9 × 128 = 1152`. Comparing sums gives an exact threshold on the mean without rounding.

Direct neighborhood reads and separable passes of three-element sums are both valid. The timed call includes any intermediate buffers and the final count. There is no requirement to retain the grayscale output image. The reference visits all nine offsets for each center.

**Worked example**  
A 3×3 grid filled with 128 has one eligible center. Its sum is 1,152, so the answer is **1**. Decreasing a single pixel to 127 changes the answer to zero.

## `sobel`

Measure two directional stencils, absolute values and a threshold. The two masks are

```text
Gx                      Gy
-1   0   1              -1  -2  -1
-2   0   2               0   0   0
-1   0   1               1   2   1
```

Multiply corresponding patch and mask positions and sum them to obtain `gx` and `gy`. Count centers satisfying `abs(gx) + abs(gy) >= 384`. Use the sum of magnitudes directly. No square root or intermediate clipping is applied. The reference uses the explicit coefficients, while an implementation can separate smoothing and differencing. Both directions and the final count are timed.

**Worked example**  
A 3×3 grid with three identical rows `[0, 0, 96]` has `gx = 384` and `gy = 0` at its only center. Equality passes, so the answer is **1**.

## `transpose`

Transpose a row-major square matrix of signed 32-bit values drawn from 0 through 127. The value in row `r`, column `c` moves to row `c`, column `r`. Read the result in row-major order with repeating weights 1 through 16 and return the weighted sum.

This measures the cost of changing which dimension is contiguous, including any result storage and the final traversal. An ordinary sum would give the same answer for a matrix and its transpose.

**Worked example**  
The rows `[1, 2]` and `[3, 4]` become `[1, 3]` and `[2, 4]`. The answer is `1 + 6 + 6 + 16`, or **29**.
