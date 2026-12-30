# Scientific computing

[Library](../../README.md) · [Guides](../README.md) · [std.math](../../modules.md#math) · [Math packages](../../packages.md#math)

The `std.math` operations here are pure. Use positional arrays and finite binary64 values unless a section specifies another domain. Supply exact integers for sizes, iteration limits and indices. A tagged failure such as `singular`, `invalid` or `unconverged` carries no partial answer. Check the tag before selecting a result field. Type and shape requirements for records still apply.

[Scientific file formats](../data/engineering.md#wire-profiles) · [Graphs from sparse matrices](graphs.md#exchange-matrices-and-lists) · [Automatic differentiation](autodiff.md) · [Fitting models](../ml/models.md)

## Exact arithmetic and rounding

Give `std.math.decimal` a fixed number of decimal places (`scale` from 0 to 10000). Give `std.math.precision` a binary significand width (`bits` from 2 to 65536). Both contexts take `floor`, `ceiling`, `towardZero` or `nearestEven`. Pass an integer or rational to `Quantize`. For `Calculate`, supply `left`, `right` and one of `+ - × ÷`. Each call rounds once after the exact operation. Chain through `rounded.value`. This exact value equals `coefficient × quantum`. The signed `error` is the rounded value minus the exact result. Binary exponents follow the magnitude of the input, with unit quantum for zero.

```hapanta
"Compare a rounded third with the full uncertainty interval" ⊨
    cents ← ⟨scale: 2, mode: "nearestEven"⟩
    ⟨rounded: r⟩ ↞ cents std.math.decimal.Calculate ⟨left: 1, op: "÷", right: 3⟩
    r.error = ¯1r300
    ⟨interval: a⟩ ↞ std.math.interval.Bounds ⟨center: 1r3, radius: 1r100⟩
    (a std.math.interval.Error r.value).bound = 1r75
```

`std.math.interval` uses closed exact endpoints `low` and `high`. Apply `op std.math.interval.Calculate ⟨left: a, right: b⟩` to propagate bounds. Division rejects any interval containing zero. `Error` takes the largest absolute deviation from the estimate. Reusing the same uncertain quantity in several operands can widen the enclosure.

`std.math.numbertheory.GCD` and `LCM` accept signed integer pairs. Trial division for `Divisors`, Euler's `Totient` and `Mobius` accepts positive integers through 10¹².

## Matrices and tensors

```hapanta
"Recover the minimum-norm solution for a wide matrix" ⊨
    a ← [1f64‿0f64‿1f64 ⋄ 0f64‿1f64‿1f64]
    ⟨inverse: p⟩ ↞ std.math.linalg.Pseudoinverse a
    x ← p ∑ 3f64‿3f64
    ∧/ (∣ x - 1f64‿1f64‿2f64) < 0.000000001f64
```

`std.math.linalg.Trace`, `Determinant`, `Inverse` and `a Power n` operate on nonempty square matrices. The latter three reuse field arithmetic, so exact integer inputs yield rational results. Negative powers require an inverse. `QR` returns full `q` and `r` for real floating matrices. `Cholesky` requires a symmetric positive definite floating matrix and returns `lower`.

`Eigen` handles real symmetric matrices and orders eigenpairs by increasing eigenvalue. `SVD` returns `u`, `s`, `vt` and `rank`. Its one-sided Jacobi iteration uses up to 64 sweeps. `Rank`, `Pseudoinverse` and `Condition` use a numerical cutoff of the largest singular value times the larger extent times binary64 epsilon. `Condition` reports `singular` for deficient rank. `Exponential` uses scaling and squaring. These operations accept binary64 or exactly representable inputs. `"two" Norm a` gives the spectral norm of a matrix or Euclidean length of a vector. Other choices are `"one"`, `"infinity"` and `"frobenius"`.

Use the built-in `a ∑ b` to contract adjacent axes. For more general contractions supply `Einsum` with `left`, `right`, `leftAxes`, `rightAxes` and `output`. Integer labels identify axes. Shared labels require equal extents, repeated labels pick diagonals and omitted labels are summed.

```hapanta
"Reduce the shared dimension and choose the output order" ⊨
    spec ← ⟨left: [1‿2 ⋄ 3‿4], right: 5‿6, leftAxes: 0‿1, rightAxes: [1], output: [0]⟩
    (std.math.linalg.Einsum spec).tensor ≡ 17‿39
```

For a tensor product, give `std.ml.tensor.Contract` empty `leftAxes` and `rightAxes` (`⍳ 0`). Paired axes contract instead. `std.ml.tensor.HOSVD` takes a finite `input` and one target rank per mode. It computes a thin SVD of each mode unfolding, keeps the requested leading columns, then projects onto those bases. The `decomposition` contains a `core` of shape `ranks` and boxed `factors` in axis order. Truncation can lose information. Use 2 to 8 axes, at most 512 entries per axis and 262144 cells overall.

## Sparse storage

`std.math.sparse.FromEntries` builds canonical coordinate storage (COO). `"csr" Compress m` and `"csc" Compress m` return pointers, indices, values, shape, fill and limit. `Expand` checks offsets and coordinates. `Transpose` and `Add` retain explicit zeros. `Cholesky` uses dense row work vectors and stores only nonzero factors, charging fill-in to the matrix limit. `"cg" Iterate spec` expects a symmetric positive definite matrix. `"jacobi" Iterate spec` requires a nonzero diagonal. Both use a zero initial guess, an absolute residual tolerance and an iteration limit. Supply `matrix`, `rhs`, `limit` and `tolerance`. These three numerical algorithms require square matrices with binary64 zero fill.

## Functions and calculus

* `std.math.complex` uses `⟨re, im⟩` and polar `⟨radius, angle⟩` with angles in radians. Complex logarithms and powers use the principal branch. `Divide` reports zero divisors.
* `std.math.special` supplies positive `LogGamma` and `Beta`, real `Gamma` away from poles, `Erf` and integer-order `BesselJ` for absolute order up to 256 and absolute argument up to 12. Overflow and underflow remain possible. `std.math.combinatorics` counts exact factorials and binomials.
* Polynomial coefficients are in ascending order. `std.math.polynomial.Interpolate` constructs a single power series through distinct knots. `Roots` iterates up to 200 times and returns complex points. Repeated and badly scaled roots may not converge.
* For ordered sample vectors `x` and `y`, use `table std.math.interpolate.Linear t` or `Spline` for natural cubic interpolation. `Cubic` takes additional `slopes` at the knots. Queries outside the sample interval return `outside`.
* `std.math.integrate.Trapezoid` uses sampled `x` and `y`. `Simpson` takes a callback `f`, endpoints `a`, `b` and an even panel count `steps`. `Adaptive` replaces the panel count with `tolerance` and `depth` from 0 through 30. Subdivision can take exponential work in depth.
* `std.math.differentiate` uses centered differences at `x` with a positive `step`. Supply `f` as a scalar function for `Derivative`, a vector function for `Jacobian`, or a scalar field for `Hessian`. Choose the step for the scale of the data. The Hessian uses one mixed difference per unordered pair, mirrors that value exactly and rejects a squared step that underflows to zero or overflows.
* `std.math.optimize.Root` bisects a continuous sign-changing bracket. `Minimize` searches a unimodal interval. Both accept `f`, `a`, `b`, `limit` and `tolerance`. The limit counts interval reductions. Golden-section minimization reuses one interior value after each reduction. A zero budget succeeds only if the initial width already meets the tolerance. `Descent` uses a vector `x`, objective `f`, `gradient`, initial `step`, `limit` and `tolerance`.

```hapanta
"Integrate a decay equation with fixed Runge-Kutta steps" ⊨
    t Decay y ← (0f64 × t) - y
    problem ← ⟨a: 0f64, b: 1f64, steps: 32, y: 1f64, f: Decay⟩
    ⟨solution: path⟩ ↞ "rk4" std.math.ode.Solve problem
    (∣ path.values[¯1] - ⋆ ¯1f64) < 0.00000001f64
```

`"euler"` selects forward Euler. Both solvers take a time and state callback and return all sample times and values, including the initial point.

### Expressions, sequences and boundary problems

`std.math.symbolic` works on polynomial trees with exact `constant` leaves, named `variable` leaves and `op` nodes with `left` and `right` children. Supported operators are `+ - ×`. `Simplify` folds constants, zeros and identities. `Differentiate` uses the product rule. A missing variable in `Evaluate` returns `missing` with its name.

```hapanta
"Evaluate the slope of a polynomial" ⊨
    x ← ⟨variable: "x"⟩
    square ← ⟨op: "×", left: x, right: x⟩
    ⟨tree: slope⟩ ↞ "x" std.math.symbolic.Differentiate square
    (⟨x: 1r4⟩ std.math.symbolic.Evaluate slope).value = 1r2
```

`std.math.sequence.Recurrence` passes `step` the latest window in chronological order. The `seed` counts toward `count`. `Series` sums `term` from index zero with compensated addition until the first magnitude within `tolerance` or the term `limit`. A small term alone gives no guarantee on the remaining tail.

Both boundary solvers use a one-dimensional domain. `std.math.pde.Heat` keeps the ends of `initial` fixed and advances `steps` explicit centered differences. Keep `diffusivity × dt / dx²` at most 0.5. `std.math.finiteelement.Poisson` solves `−(k u′)′ = f` on strictly increasing `nodes`. Give one positive `conductivity` and one constant `source` per element and the two boundary values in `ends`. The linear basis yields a tridiagonal system.

### Optimization and constraints

`std.math.linearprogram.Maximize` solves `max c·x` with `Ax ≤ b` and `x ≥ 0` using exact two-phase simplex. Supply `a`, `b`, `c` and a pivot `limit` up to 100000. Rows plus variables may total 512. Check for `infeasible`, `unbounded` and `limit` before reading `maximum.x` and `maximum.value`.

`std.math.constraint.Solve` searches up to 256 boxed integer `domains` in order. The `accept` callback must allow the empty prefix and every prefix of a desired solution. Rejecting a prefix prunes its entire subtree. The search counts each attempted extension against `limit` and returns the first solution.

For continuous problems, `std.math.optimize.Projected` minimizes `f` with a supplied `gradient`, starting point `x`, box vectors `lower` and `upper` and initial `step`. `LeastSquares` takes `x`, a vector `residual` and its `jacobian` with at least as many rows as unknowns. It uses damped Gauss–Newton steps with a QR solve. Both use `tolerance` and an iteration `limit` and can converge to a local solution.

## Statistics and simulation

`std.math.stats.StandardDeviation` takes `items` and a degrees-of-freedom `correction`. `Mode` returns all ties. `Correlation` uses observations in rows. `Moments` returns population skewness and excess kurtosis. Use the existing `Quantile` for percentiles of exact samples, for example `95r100` for the 95th. `Outliers` returns indices outside the 1.5 IQR fences. `Regression` expects `design` and `y`. Include an intercept column if needed. `PolynomialRegression` builds its own intercept from `x`, `y` and `degree`. `MeanTest` and `Confidence` use a known positive population `sigma` with `items` and respectively `nullMean` or `level`.

`std.math.distribution` accepts the following records for `PDF`, `CDF` and `Quantile`. Discrete probabilities use the mass at a point. Quantiles use binary64 probabilities. The implementation evaluates a finite Poisson table through the mean plus 14 standard deviations and 50 extra bins. Very small discrete tails can round away. For the normal law the lower tail uses a continued fraction beyond two standard deviations.

| kind | Fields |
| --- | --- |
| normal | mean, sd |
| uniform | a, b |
| exponential | rate |
| poisson | rate in (0, 10000] |
| binomial | integer n in [0, 10000], p in [0, 1] |

```hapanta
"Continue a repeatable stream after a simulated observation" ⊨
    state ← std.math.random.Seed ⟨version: 1, seed: 445⟩
    law ← ⟨kind: "binomial", n: 8, p: 0.25f64⟩
    batch ← state std.math.distribution.Sample ⟨law: law, count: 10⟩
    batch.next ≡ (state std.math.random.Take 10).next
```

`std.math.random.Choice`, `Shuffle`, `Sample` and `Weighted` all return `next`. `Sample` takes `items` and `count` without replacement. `Weighted` takes `items` and exact integer `weights` with a positive total below 2147483647. Rejection may consume additional draws. For time series, `Lag` and `Lead` accept `count` and `fill`, `Resample` averages fixed buckets and `EMA` starts at the first observation.

### Inference and resampling

Choose a `std.math.stats` operation according to what was measured.

| Question | Inputs and interpretation |
| --- | --- |
| How does evidence change a finite prior? | `Bayes` normalizes nonnegative `prior` and `likelihood` weights in log space. Zero joint mass returns `impossible`. |
| Do group means differ? | `ANOVA` uses one group label in `groups` per observation in `items`. The one-way F test allows unequal group sizes and requires positive within-group variation. |
| Do counts fit a fixed distribution? | `ChiSquare` uses integer `observed` counts and positive `expected` counts with matching totals. It uses one fewer degree of freedom than cells. |
| How do two samples rank? | `MannWhitney` reports U for `a` against `b` and a two-sided normal approximation with tie-adjusted variance and no continuity correction. |
| How should a family of p-values be adjusted? | Apply `"holm"`, `"bonferroni"` or `"bh"` as the left argument of `Adjust`. Benjamini–Hochberg targets false discovery rate. All three preserve input order. |
| What fraction survives to each time? | `KaplanMeier` takes `time` and an `event` flag per subject. Censored subjects remain at risk for events at their censoring time. |
| Where is sample mass concentrated? | `Density` evaluates Gaussian kernels centered on `items` at each `grid` point with a positive `bandwidth`. |

Supply an explicit random state on the left. `Bootstrap` samples `items` with replacement and returns `count` scalar `statistic` replicates. `Permutation` randomly reassigns the pooled `a` and `b` samples and compares absolute mean differences, adding one to both the exceedance count and the number of draws. Continue with `next`.

`std.math.montecarlo.Simulate` passes each `trial` a vector of `dimensions` open-unit draws. `Integrate` maps these points to a box specified by `lower` and `upper`, then scales scalar `f` values by volume. With at least two trials and at most 4194304 total draws, `estimate` includes the mean, sample variance, estimated standard error and `next` state.

### Forecasts and changes

`std.math.timeseries.ARIMA` makes conditional forecasts from `items` using supplied `ar` and `ma` coefficients in increasing lag order, plus `intercept`. Use an empty vector for an absent term. Choose `difference` 0 or 1 and `season` 0 or a positive seasonal differencing lag. Presample values and future innovations are zero. `forecast.values` restores differences for the requested `horizon`. Estimate model coefficients separately.

`Kalman` filters scalar observations given initial `mean` and `variance`, transition and observation multipliers and process and measurement variances (`process` and `noise`). `ChangePoint` finds one split minimizing the sum of within-segment squared deviations. Each segment needs `minimum` samples. A gain at or below `penalty` returns `unchanged`.

## Signal processing

`std.math.fft.Forward` and `Inverse` transform equal-shaped `re` and `im` arrays over all axes. Even lengths split recursively. An axis of length `n` shares one table of `n` complex roots across its lines. A child of half the length uses every second root. Odd factors use direct Fourier sums. For `n = 2ᵏ m` with odd `m`, the work per line is proportional to `n (k + m)`. The inverse divides by total cell count. `Real` packs the nonnegative bins of a real vector. `Restore` uses the stored length to recover odd and even signals.

```hapanta
"Locate an alternating signal at the Nyquist frequency" ⊨
    spec ← ⟨rate: 8f64, window: "rectangular"⟩
    ⟨spectrum: s⟩ ↞ spec std.math.signal.Spectrum 1f64‿¯1f64‿1f64‿¯1f64
    s.frequency[(⍒ s.density)[0]] = 4f64
```

`std.math.signal` provides full convolution, cross-correlation, nonnegative-lag autocorrelation, strict local peak detection and centered moving averages. `Filter` accepts numerator `b` and denominator `a` with zero initial conditions. Use `[1f64]` as the FIR denominator. `Resample` uses a tapered sinc with positive integer `up`, `down` and a `radius` of at least two. `Window` and `Spectrum` support `"hann"`, `"hamming"`, `"blackman"` and `"rectangular"`. `Spectrum` returns one-sided power density per frequency unit.

`levels std.math.wavelet.Forward xs` requires a nonempty length divisible by two to the power `levels`. `Inverse` reconstructs the Haar coefficients. `Denoise` takes `levels` and a nonnegative soft `threshold`. Zero threshold or zero levels returns the input unchanged after validation. Equal resampling rates and smoothing radius zero likewise preserve each sample exactly.

## Geometry and measurement

Use `std.math.geometry.Cross` for a 3D vector product, `Normalize` for vector direction and `Plane` for three noncollinear points. `plane Intersect line` expects `origin` and `direction`. `Transform` applies `matrix` and `offset` to a point.

`"km" std.math.units.Quantity 2f64` yields a canonical SI quantity. `q std.math.units.Convert "m"` reads it in another unit. Addition requires equal dimensions. Multiplication and division combine dimension exponents. Celsius and Fahrenheit offsets apply when converting readings. Arithmetic uses absolute temperatures. The accepted symbols are `1 m km cm mm in ft mi kg g lb s ms min h day A K degC degF mol cd Hz N Pa J Wh V W L m/s km/h mph`.

### Rotations, partitions and contact

`std.math.quaternion` uses scalar-first binary64 quaternions. `AxisAngle` takes radians. `Multiply` composes rotations with the right operand applied first. `Slerp` follows the short arc between `a` and `b` for `t` in [0, 1]. `q Transform ⟨point: v, offset: d⟩` rotates before translating.

Use exact point rows with `std.math.geometry`. `Hull` omits repeated points and collinear edge interiors. `polygon Contains point` distinguishes `boundary` from the even–odd `location` flag. `subject Clip window` clips against the convex hull of the window. Use it for single polygon results without holes. `Voronoi` intersects each cell with the rectangle from `lower` to `upper` and returns boxed polygons in input order for up to 256 distinct sites. `Delaunay` enumerates empty circumcircles for up to 48 distinct sites and returns counterclockwise index triples. Cocircular ties favor the latest input vertex.

`Bounds` gives the axis-aligned box of a point matrix. `a Overlap b` counts touching as contact. `box Ray ⟨origin: o, direction: d⟩` returns the nonnegative parameter interval along the ray or `miss`. For curves use `std.graphics.vector.Bezier` for pixel coordinates and `std.math.interpolate.Spline` per coordinate for natural cubic interpolation. `std.graphics.mesh.Simplify` clusters indexed vertices in an origin-aligned grid of width `cell`. It retains the first representative, drops collapsed faces and compacts indices. Clustering can change topology.

## Checking numerical contracts

Run the [identities](../../../../library/tests/cases/math/scientific-identities.hap) and [workflows](../../../../library/tests/cases/math/scientific-workflows.hap) with `hapanta test`. Repeat with `--no-opt`. The [Go reference calculations](../../../../compiler/tests/app/scientific_test.go) also run the examples in this guide in both modes. The [timing fixture](../../../../library/tests/benchmarks/scientific_cost.hap) requires timer and stdout access. It prints median nanoseconds after discarding a warmup. Compare the same input sizes on the same host. <!-- checkout -->

The identities below explain what the tests check. Floating-point comparisons use tolerances specific to the data. A solver stopping test alone gives no global accuracy guarantee.

| Calculation | Invariant and limits |
| --- | --- |
| Exact products and counts | The `j`th binomial step multiplies by `(n − m + j)/j`. It takes the preceding binomial coefficient to the next integer, so flooring an exact quotient loses nothing. Each divisor pairs with its complement exactly once. Summing Euler’s totient over all divisors counts the `n` residues grouped by their gcd with `n`. See [DLMF binomial coefficients](https://dlmf.nist.gov/26.3) and [arithmetic functions](https://dlmf.nist.gov/27.2). |
| Rounding and intervals | For nearest-even rounding the absolute error is at most half the original quantum. A carry halves the coefficient and doubles the quantum, preserving the value. On nonnegative intervals multiplication increases in either operand. For a strictly positive divisor, division decreases in the divisor. Mixed signs require comparing all four endpoint pairs. |
| Elementary functions | Quadrant reduction chooses one sine or cosine polynomial and its sign. Compare both widths, both zero signs and large inputs. The principal complex square root follows the sign of the imaginary part on the negative real axis. The [gamma recurrence](https://dlmf.nist.gov/5.5) gives Γ(1) = Γ(2) = 1. The [Bessel series](https://dlmf.nist.gov/10.2) leaves just the constant for order zero at the origin. |
| Dense and sparse systems | Reconstruct the matrix from its factors, check the residual against the original right side and compare compressed products with dense ones. Exact zero fill allows skipping implicit terms for exact operands. Floating products preserve reduction order. See [LAPACK least squares](https://netlib.org/lapack/lug/node27.html). |
| Geometry and units | Divide by the largest absolute component before taking a length. This keeps the largest scaled magnitude at one even if the original length exceeds binary64 range. A quaternion and its negative rotate points identically. Check [shortest-arc interpolation](https://docs.scipy.org/doc/scipy/reference/generated/scipy.spatial.transform.Slerp.html) at both ends, composition and a fixed axis. Multiplication adds SI dimension exponents. |
| Calculus and evolution | [Simpson weights](https://dlmf.nist.gov/3.5) integrate cubics exactly in real arithmetic, including reversed intervals. Compare the [centered differences](https://dlmf.nist.gov/3.4) of a quadratic with its exact Hessian. Interpolation returns the supplied ordinate at a knot. The explicit heat stencil has weights `r, 1 − 2r, r`. For `0 ≤ r ≤ 1/2` they form a convex combination, bounding interior values by the previous extrema up to rounding. Linear finite elements reproduce the affine solution for zero forcing and constant conductivity. |
| Optimization and search | [Golden-section search](https://docs.scipy.org/doc/scipy/reference/generated/scipy.optimize.golden.html) preserves one interior point because the long fraction squared equals the short fraction. In the exact simplex, a feasible origin with nonpositive objective coefficients is optimal since every variable is nonnegative. Prefix rejection is sound only when the callback also excludes all descendants. |
| Samples and inference | Sort exact samples once for [linear quantiles](https://numpy.org/doc/stable/reference/generated/numpy.quantile.html). For a discrete quantile, search for the first cumulative mass at least as large as the probability. Fair-coin enumeration checks this independently. Adjusted probabilities restore the original ordering after a monotone scan. Compare the [multiple-testing conventions](https://docs.scipy.org/doc/scipy/reference/generated/scipy.stats.false_discovery_control.html), [ANOVA table](https://www.itl.nist.gov/div898/handbook/prc/section4/prc433.htm) and [chi-square statistic](https://www.itl.nist.gov/div898/handbook/eda/section3/eda35f.htm). |
| Signals | The [forward transform](https://numpy.org/doc/stable/reference/routines.fft.html) uses a negative phase. Its squared magnitudes sum to the input energy times the transform length. A direct Fourier sum checks the phase separately. At lag `k ≥ 0` the autocorrelation has exactly `n − k` overlapping pairs. A [soft threshold](https://pywavelets.readthedocs.io/en/latest/ref/thresholding-functions.html) shrinks detail magnitudes toward zero. |
