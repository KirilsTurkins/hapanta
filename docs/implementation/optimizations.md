# How Hapanta optimizes array programs

[Implementation](README.md) · [Native backend](backend.md) · [Benchmark protocol](../../tools/benchmarker/README.md#measurement-protocol)

Start with the [batch report](#inspect-a-real-decision) to compare the same program before and after optimization. To investigate a different expression, choose the result the caller needs and follow its inputs back to the source.

| What changes in the generated program? | Where to look |
| --- | --- |
| A calculation uses a different representation | [Algorithm selection](#changing-the-algorithm), [guards and numerical functions](#guards-and-numerical-functions), [rank and matrix products](#rank-products-and-shared-inputs) |
| The compiler selects narrower arithmetic | [Loop bounds](#proving-bounds-before-the-loop), [checked conversions](#widths-from-checked-numeric-conversion), [paired statistics](#paired-statistics) |
| Several observations share one loop | [Reusing a source array](#several-observations-of-a-shared-array), [grouped reports](#grouped-reports-and-encoders), [typed equations](#composing-typed-equations) |
| An intermediate array disappears | [Allocation and indexing](#eliminate-large-intermediates), [filters and windows](#filters-windows-and-paths) |
| A function call or iteration disappears | [Calls and repeated work](#calls-and-repeated-work), [repeat counts](#repeat-a-calculation), [temporary values and tail calls](value-methods.md) |
| A byte scanner reads several symbols at once | [Transition rows](#byte-scanners-and-the-host-cache), [stable intervals](#stable-intervals) and [symbol blocks](#blocks-of-input-symbols) |
| A different machine selects different instructions | [Arithmetic order](#preserve-order-while-using-simd), [destination features](#the-destination-changes-the-plan) |

## Inspect a real decision

Run these commands from the checkout root with a Release build. The [example program](../../compiler/tests/regression/telemetry/batches.hap) reads an integer count and elapsed time for each batch. It keeps rows with at least two items and positive elapsed time.

```powershell
$h = (Get-Command hapanta).Source
& $h explain compiler\tests\regression\telemetry\batches.hap --ir-before --ir
& $h explain compiler\tests\regression\telemetry\batches.hap --no-opt --ir
@("1 3 2 4 5","0 1.5 0 2.5 3") | & $h run compiler\tests\regression\telemetry\batches.hap
```

With `--ir-before --ir` the first listing shows the input to the whole-program passes. Local lowering decisions such as a known cell kernel are already present. The later listing shows what survived rewriting. A separate `--no-opt` run also disables optional decisions made during lowering. For this program, search for `Report` and compare the mask operations in the two listings.

After checking that both columns have the same length, the report computes the mask and three totals.

```hapanta
keep ← (items ≥ 2i32) ∧ seconds > 0f32
⟨batches: ≢ ⍸ keep, items: +/ items[keep], seconds: +/ seconds[keep]⟩
```

The qualifying rows have zero-based indices 1, 3 and 4. The answer is `⟨batches: 3, items: 12, seconds: 7⟩`.

| Look for in the optimized IR | What it does |
| --- | --- |
| `hp_bitmap_build_f32` and `hp_bitmap_build_i32` | Two generated comparison loops produce one bit per row in each mask. Each call processes up to 64 rows. |
| `hp_bitmap_and` | Check agreement and combine corresponding words. |
| `hp_bitmap_count` | Count selected rows directly. No array of positions is needed. |
| Two calls to `hp_bitmap_sum` | Visit selected rows in order. The integer column keeps checked arithmetic. The floating column keeps its specified left fold. |
| `hp_retire` | Release a handle after its final use. The combined mask stays available until both sums have run. |

If a user also prints `keep`, the private representation cannot escape. The [bitmap pass](../../compiler/transform/bitmaps.cpp) keeps the entire connected expression in the ordinary flag representation. When a selection has only one consumer, the [selection pass](../../compiler/transform/selection.cpp) can instead combine its comparison with a count, stable filter, bounded take, index search, ordered sum or pair tree. In `+/ x[x > t]` an overflow index counts the selected values. Tests check that distinction in [the application](../../compiler/tests/app/faults_test.go) and [generated cases](../../compiler/tests/app/masks_test.go).

### Reading other plans

A `loop` block shows verified operations before instruction selection. A `range` or `repeat` starts a loop, `check` can return control to the source equation and `publish` names a result slot. The generator can combine or remove instructions when assigning registers.

An instruction starting with `hp_try_` followed by `return-if` marks a conditional optimization. Success returns a complete answer. A declined attempt continues into the original body.

## Changing the algorithm

The compiler can choose a different representation for an entire result. Its proof has two parts. The compiler checks the equation and every use of its intermediate values. The generated program checks facts that depend on the input. If a necessary fact is missing, the program can resume the original compiled calculation with its source locations intact. [Hardware Adaptive Compilation](host.md#hardware-adaptive-compilation-hac) selects machine code for the eligible paths.

| What the caller observes | What the compiler can calculate | Where the proof ends |
| --- | --- | --- |
| Sum of a checked `i32` polynomial of degree at most two | For `f(x) = a x² + b x + c`, combine `a Σx² + b Σx + c n`. AVX2 can pack small values in pairs for the square sums. For linear observations, two independent accumulators share loads with a bitwise OR. A negative lane sends the complete group back through signed magnitude checks. | Bound every original intermediate by magnitude and prove every partial sum fits. An inconclusive bound runs the original checked path. [Emitter](../../compiler/x64/moments.cpp) · [Tests](../../compiler/tests/app/moments_test.go) |
| Final cost of a unit insertion, deletion and equality-based substitution recurrence | Store the signs of adjacent differences as two bit vectors. One word update advances up to 64 columns. Carry and shift bits connect adjacent words. Use the shorter axis for the bit vectors. | The [analysis](../../compiler/transform/frontier.cpp) must prove the boundary, costs and final projection. Equality masks preserve full symbols. A weighted recurrence or a request for the entire table needs a different calculation. [Emitter](../../compiler/x64/frontier.cpp) · [Tests](../../compiler/tests/app/frontier_test.go) |
| Number of true cells after repeated Boolean rotations and XOR | Compose the shifts as a polynomial modulo two. For each set bit of the power, square by doubling shifts and cancel equal terms. Subtract the smallest shift from all offsets because a rotation preserves the count. | A [literal iteration count](../../compiler/transform/cyclic_count.cpp), an affine Boolean body and a count as the only consumer are essential. [Native loop](../../compiler/x64/cyclic_count.cpp) · [Wraparound tests](../../compiler/tests/app/cyclic_count_test.go) |
| Sum of a full modular walk | Write the addresses as `(a i + b) mod n` for `0 ≤ i < n`. Let `g = gcd(a,n)`. Every address congruent to `b` modulo `g` occurs exactly `g` times. If `g = 1` the result needs one contiguous read. | The [compiler](../../compiler/transform/modular_sum.cpp) proves the affine expression uses exact integers. The [runtime](../../runtime/array/modular_sum.cpp) checks the extent, source and all prefix bounds. A partial orbit or uncertain overflow keeps the original walk. [Tests](../../compiler/tests/app/modular_sum_test.go) |
| Trace and final bytes of a fold over indexed updates | Carry one private word array through the loop. Each branch sees the version it requested. Undoing edits to a common prefix implements rollback even when indices coincide. | The [analysis](../../compiler/transform/edits/fold.cpp) proves each observed branch and byte representation. The [generated loop](../../compiler/x64/ordered_edits.cpp) checks indices and unresolved ranges. [Tests](../../compiler/tests/app/ordered_edits_test.go) |
| Joined output of a per-byte text function | Evaluate a total byte map over its finite domain at compile time. Append the selected strings directly into the result. | Preserve unsupported operations and partial functions. [Analysis](../../compiler/transform/text_maps.cpp) · [Tests](../../compiler/tests/app/text_maps_test.go) |
| Joined projection over delimited text | Combine splitting, field selection, byte mapping and concatenation in a single output buffer. | [Check](../../runtime/array/text_rows.cpp) encoding, lengths and space before publishing output. Any failed row guard abandons private output. The original equations handle general Unicode and errors. [Emitter](../../compiler/x64/text_rows.cpp) · [Tests](../../compiler/tests/app/text_rows_test.go) |

These are proof conditions on operations and data dependencies. Renaming a function or selecting a different package does not change the mathematics. A change to a cost, a field use or an observable error can invalidate the proof.

## Guards and numerical functions

### Branches in a checked expression

For `+/ (x × x) - 3i32 × x` the [checked arithmetic pass](../../compiler/transform/checked.cpp) follows the square and the scaled value through the subtraction. It counts every use of a producer, including both operands in `p + p`. The longest sequence in which only the last value can escape becomes one kernel. The scalar answer can then use the polynomial identity above. An escaping array, another input needing a new shape check or a break in the sequence limits the rewrite.

If the width proof is insufficient, the checked kernel keeps a source location per operation. A failure at the last element of the first statement takes precedence over a failure at element zero of a later statement. The [branch tests](../../compiler/tests/app/branch_maps_test.go) check that order across multiple tiles and compare diagnostics with `--no-opt`.

### A floating result chosen by a guard

The [floating map](simd.md#guarded-scalar-equations) can follow private helper equations through ordered guards. For example, [`std.math.Hypot`](../../library/packages/math/functions/polar.hap) scales both magnitudes by the same power of two. This keeps the larger square in range. An error term for the addition and two explicit fused multiply-adds recover the rounding errors of the sum of squares. A third fused operation measures the residual of the square root. When the result would be subnormal, adding the scaled minimum normal temporarily sets the spacing to the final output grid before the correction. This avoids rounding a normal intermediate and then rounding again at the coarser spacing.

The source uses `std.math.number.Fma` for one-rounding products. A target with FMA can lower the whole expression to a single map. Other targets can use the scalar definitions. The [reference test](../../compiler/tests/app/hypot_test.go) squares exact input values at 256-bit precision and checks the final conversion at each output width. A passing sample does not prove correct rounding for the entire domain.

### Trigonometry over the full floating range

The [binary32](../../library/packages/math/functions/trig32.hap) and [binary64](../../library/packages/math/functions/trig64.hap) equations share [large-angle reduction](../../library/packages/math/functions/reduction.hap). Both reduce angles to a neighborhood of zero before evaluating the sine and cosine series. For `|x| ≤ 256` at binary32 or `|x| ≤ 262144` at binary64, choose the nearby integer `k = ⌊0.5 + x × (2/π)⌋`. A fused subtraction of `k` times the leading floating part of π/2 gives a residual smaller than one. The input and product are multiples of a representable spacing on this interval, so this first subtraction loses no low bits. The next two parts of π/2 and the errors of multiplication and subtraction give the low component of the angle. Both polynomials keep a separate leading term. The tangent also corrects the quotient using both low terms and switches to negative cotangent in odd quadrants.

For larger finite angles, rounding `x × (2/π)` to the input width could erase the quadrant itself. The leading guard enters [scalar replay](simd.md#when-only-some-cells-need-a-general-algorithm). The original equation decodes the significand and exponent, expresses the argument as an integer in units of `2⁻¹⁵³⁶`, divides by a fixed-point quarter turn and retains the signed remainder. Two successive projections onto the significand width supply high and low components for the same polynomials. The [test](../../compiler/tests/app/trig_test.go) derives π by the arithmetic-geometric mean and independently evaluates the series on an entire turn. It samples every finite exponent field and both sides of the short-range threshold.

For `y Atan2 x` the smaller magnitude divided by the larger is at most one. After a possible shift by π/4, the ratio for the odd series is at most `√2 − 1` in magnitude. The sign bits determine the quadrant even for negative zero. [Independent tests](../../compiler/tests/app/angles_test.go) use the half-angle identity and high-precision division. The measured accuracy target for both widths is one representable step for finite nonzero results. This is a sample-based check.

### Stable exponential and logarithm near zero

The [exponential implementation](../../library/packages/math/functions/exponential.hap) writes `x = k ln(2) + z + δ` using two non-overlapping parts of ln(2) and explicit fused operations. For `Expm1` the small series begins at the quadratic term. Keeping the linear part separate retains information when the result is near zero. The expression assembles the scale from a biased integer exponent with [word operations](simd.md#rounding-and-floating-representations). At the last exponent it halves that scale and doubles the final result.

For `Log1p`, a finite input greater than −1 has a positive, normal rounded sum `s = 1+x`. Decode its exponent and center the mantissa `m` around one. For a zero adjusted exponent use `x` directly in place of `m−1`. Elsewhere carry the lost part of `1+x` as a small correction. The quotient `z = (m−1)/(m+1)` has magnitude below 0.172. The odd series for twice the inverse hyperbolic tangent then converges rapidly. Both the quotient and the final sum retain their rounding residuals.

The [Go tests](../../compiler/tests/app/elementary_test.go) use 224-bit arithmetic. They reconstruct the exponential by repeated doubling from `x/4096` and compute the logarithm by a series to convergence with a separately evaluated ln(2). The tests exercise range boundaries, signed zeros, infinities, NaNs, subnormals and values adjacent to −1.

### A circular calculation

`Next b ← (1 ⌽ b) ⊻ ¯1 ⌽ b` reads the two neighbors of each Boolean cell. Applying it twice leaves only shifts by two in each direction. The two paths back to the original cell cancel under XOR. After 24 steps, the two nonzero bits of 24 give shifts by ±16 combined with shifts by ±8. The four offsets are −24, −8, 8 and 24. For `≢ ⍸ Next⍣24 b` the compiler can count with offsets 0, 16, 32 and 48 in one traversal. A [small extension](../../runtime/array/cyclic_count.cpp) covers windows crossing the seam, including rings shorter than the window.

The [AVX2 emitter](../../compiler/x64/cyclic_count.cpp) also checks for shared inputs between output vectors. In this example the vector starting 16 cells later reads offsets 16, 32, 48 and 64. Both results use the XOR of the masks at 16, 32 and 48. Sharing that value reduces eight comparisons to five for two vectors. A batch covers each output cell once. The emitter limits code growth and keeps the ordinary vector and scalar loops for shorter runs. [Independent tests](../../compiler/tests/app/cyclic_count_test.go) check uneven shifts, Boolean inputs, nonzero comparison values and lengths on either side of the batch boundary.

The immediate input can be Boolean or a comparison with an `i32` constant. For the latter the loop can read the original integers and count the combined masks directly. Changing the expression to return the positions of the true cells makes the common rotation visible. Changing XOR to OR breaks cancellation. Both changes keep the ordinary compiled program.

## Rank, products and shared inputs

### Order and rank

The [order analysis](../../compiler/transform/order.cpp) follows the indices and the direction of each comparison. In `+/ Count¨ ⍳ ≢ x` with `Count i ← ≢ ⍸ x[i] > (1 + i) ↓ x`, every pair of unequal positions contributes at most once. Processing right endpoints in order reduces the problem to counting earlier keys above each arriving key. A Fenwick tree answers and updates these strict ranks in logarithmic time. Sparse keys can use [order-preserving ranks](../../runtime/array/order.cpp) that keep ties equal. On AVX2, when the span fits in one byte and the total fits a word, two prefix vectors per update suffice. One accounts for greater high digits and one for greater low digits sharing the same high digit.

A different recurrence appends one plus the best length among strictly smaller earlier keys, then returns only the maximum length. Keep the smallest ending key for each achievable length. Each new value replaces the first ending key at least as large, or extends the list. The [native loop](../../compiler/x64/order.cpp) uses binary search for wide keys. When the span fits 256 values the strictly ordered list is a set of bits. Subtracting a single bit, intersecting with the old word and inserting the bit clears the first successor. A borrow continues to the next word. An equal key replaces itself, leaving the length unchanged.

For repeated first-position queries an AVX2 scan can reject 32 keys at a time and inspect the first matching block in order. It retains the full scan for a miss. For insertion positions on a dense sorted column, cumulative counts give the location of the first equal key. The fast path checks order, handles both out-of-range ends and builds its scratch table within the call. Distinct counts on keys in one aligned range can mark one byte per key and reduce the coverage table. The [tests](../../compiler/tests/app/order_test.go) compare these answers with direct Go calculations and unoptimized Hapanta.

For a small unlabelled integer vector, the [word method](../../runtime/values/integers.hpp) can keep the selected values in temporary storage through a predicate, Boolean mask and sort. When `data[⍋ data]` grades the very same vector it selects from, equal keys return indistinguishable integers. The method sorts the selected values directly and avoids a permutation array. Grading keys to select from a different vector still requires the original stable ordering. Labelled arrays, integers outside the compact range and vectors longer than 64 keep the general path.

A single-use `(⌽ flags) ⍳ false` can search the original vector from the right and return the distance from that end. The same rule works for bytes. For `⍸ keys = name` or `⍸ keys ≠ name`, the [search](../../runtime/values/text.cpp) can collect exact integer positions directly from short text or integer vectors. The optimizer keeps a reversal or mask when another operation reads it. `fused searches=` in `explain` counts these combinations.

A shared mask such as `blank ← bytes ≤ 32u8` sometimes feeds only searches. The [grouping pass](../../compiler/x64/value_groups.cpp) can validate the original positional byte vector at the comparison, then search it from either end. The [search code](../../runtime/values/bytes.cpp) stops when it finds the first byte satisfying the requested Boolean result. Each reverse position counts from the end. A missing `.found` still takes the checked path. A mask that escapes to a record, a recovery entry or any other operation remains available. `byte edge searches=` counts these uses. [Go tests](../../compiler/tests/app/byte_edges_test.go) cover both operand orders and all six comparisons.

For `u32 ⍸ (xs = 8u8) ∨ xs = 10u8`, ignoring bit 1 turns both accepted bytes into 8. The [byte class analysis](../../compiler/x64/value_bytes.cpp) evaluates all 256 inputs using the same [sets](../../compiler/ir/byte_set.hpp) as the loop optimizer. It tries a circular interval, then looks for bits that never affect membership. It checks the resulting formula for every input before emitting it. This also covers literal alphabets, nested Boolean tests, case pairs and intervals that cross zero.

The [machine loop](../../compiler/x64/byte_matches.cpp) can apply the mask and one equality or unsigned interval test to 32 bytes on AVX2, 16 on SSE2 or one byte at a time. The same loop can return a block of up to 64 bits for a position vector or Boolean reduction, or write a dense flag array directly. Both outputs preserve the original element order. The compiler shares each predicate kernel across callers with the same output format. A scalar call tests the same predicate inline. If the compiler cannot determine the input rank, a tag check selects the scalar path or the array kernel.

For sets such as `xs ∊ b"-/x:"` that need more than one interval, the compiler stores a 256-bit truth table. On AVX2, the low four bits select a column in each of two tables. The top bit enables one of the tables. The other three bits select a bit in the resulting column. Each shuffle table repeats in both 128-bit lanes. Short inputs and targets without AVX2 use the same membership test one byte at a time. `byte bitmap` in the kernel report identifies this path.

The optimizer only removes private intermediate masks on the same input. A second reader of an intermediate vector, a change of input or an intervening effect keeps the needed steps. Named axes, higher ranks and incompatible types reach the original operations. `fused byte classes=` counts the combinations. [Position tests](../../compiler/tests/app/byte_classes_test.go) and [flag tests](../../compiler/tests/app/byte_filters_test.go) check every byte value and lengths on both sides of vector boundaries.

For a byte vector `x`, `x[(x ≥ 65u8) ∧ x ≤ 90u8]` needs only the matching bytes. The [temporary entry](../../runtime/values/bytes.cpp) consumes each mask in order and copies a full accepted block in one operation. It can select a separate byte payload of the same length. The same rule covers a private vector of integer or proved `u32` positions used only for selection. A following `text ⊥` validates the selected bytes together. `direct byte selections=` counts the combinations.

A count such as `≢ ⍸ (x ∊ b"-/x:") ∨ x > 192u8` adds the populations of the masks. `direct byte counts=` counts these cases. A narrower or unknown position type retains the conversion that can report an out-of-range index. If the positions themselves are needed, each mask contributes up to 64 indices to a single result. The [scratch allocator](../../runtime/values/space.hpp) retains space proportional to the emitted prefix. An exhausted region, mismatched lengths or invalid text sends control back to the original checked operations. [Compaction tests](../../compiler/tests/app/byte_compaction_test.go) cover dense, sparse and empty outputs and matching failure locations.

A named predicate such as `Outside x∷u8 ← (x < 48u8) ∨ x > 57u8` can feed `∨/ Outside digits` directly. The compiler matches the lexical equation to its verified 256-entry table after kernel deduplication. It can use the same test for `∧/` or `⍸` and for a negated predicate. The [runtime guard](../../runtime/values/bytes.cpp) checks the selected kernel, the single-rule binding and a nonempty positional byte vector before using it. Other inputs retain the original call and its diagnostics. An intermediate mask with another reader stays available. `fused byte predicates=` counts the named predicates within the byte class total.

When two positional vectors of the same length supply the arguments of `a Pair¨ b`, the [temporary method](../../runtime/values/arrays.cpp) can visit each pair in order. The ordinary cell mapper remains responsible for scalar extension, empty prototypes, named axes and unsupported results. The [HTTP field reader](../../library/packages/web/http/headers/parser.hap) uses this to pair boxed byte spans after one ordered scan verifies the field section.

### Squared norm of a matrix product

Suppose a caller computes `y ← a +.× b` and returns `+/ , y × y`. Each product cell contributes exactly once and has no later reader. The [tail analysis](../../compiler/transform/product_norm.cpp) also accepts raveling the product before squaring it, summing both axes in turn and an immediate conversion of the scalar to `ℤ`. All preceding instructions still run. A column sum alone, an intervening operation or a different multiplier prevents the rewrite.

On a local target with AVX2, the [entry](../../runtime/array/product_norm.cpp) checks for positional binary64 matrices with compatible inner dimensions. It pads incomplete tiles with zeros and allocates two private panels. The [emitted code](../../compiler/x64/product_norm.cpp) checks every input by converting to a signed integer and back, rejecting a failed comparison or an absolute value above 32,767. For the tile schedule, let `d` be the padded inner dimension and `A` and `B` the largest input magnitudes. Proceed only if `d × A × B ≤ 32767`. This bounds every product and partial dot regardless of its signs. With at most `2^23` output positions, even the sum of all squared bounds fits exactly in the 53-bit binary64 significand. Squaring removes any sign of zero.

A pair of rows of the right argument lines up with a pair of adjacent values broadcast from the left. The kernel forms four rows by sixteen columns at a time, with an eight-column tail. It squares each finished tile and adds to 64-bit totals. Neither the product matrix nor its square needs separate storage. Packing, validation and arithmetic happen on each call. If a check fails, the original floating-point instructions handle the result and any diagnostics. [Application tests](../../compiler/tests/app/product_norm_test.go) cover padding, wide totals, mixed signs, nonfinite and fractional inputs, axis names and form queries.

#### When the contraction dimension is short

For `X` of shape `m × k` and `Y` of shape `k × n`, expand the square and sum over the two free indices first.

```text
sumᵢⱼ (sumₚ Xᵢₚ Yₚⱼ)²  =  sumₚᵩ (sumᵢ Xᵢₚ Xᵢᵩ)(sumⱼ Yₚⱼ Yᵩⱼ)
```

The right side pairs entries of the symmetric Gram matrices `XᵀX` and `YYᵀ`. Only `k(k+1)/2` pairs are needed. The kernel adds a diagonal product once and an off-diagonal product twice. It holds each pair in registers. For a `2049 × 3` by `3 × 4097` product, the direct expansion would visit 8,394,753 output positions and use 25,184,259 scalar multiplications just to form their values. The six Gram pairs take 37,056 scalar multiplications inside the dot products including zero padding, plus six final multiplications. Both input panels still have to be checked and packed.

The [shape test](../../common/product_norm.hpp) requires both free dimensions to have at least sixteen elements and `6(k+1)(m+n) ≤ mn`. The margin covers the transpose of the left operand, signed widening and horizontal reductions. The two packed panels together may contain up to `2²²` words. With at least 32 KiB of local L1 data cache the generated loop processes 32 words at a time and handles a final sixteen separately. Otherwise it uses one vector at a time.

Each pair of signed 16-bit products fits a signed 32-bit lane because the magnitude check excludes −32,768. The kernel widens these lanes before accumulation. Using the padded free dimensions and actual maxima, it checks `mn(kAB)² < 2⁵³` with overflow detection. This bounds the sum of absolute values of every expanded term, including negative cross terms. It proves exactness for every original partial dot, square and sum, as well as the reordered calculation. [Go tests](../../compiler/tests/app/gram_test.go) compare the result with a direct triple loop and check cancellation, partial vectors and fallback to ordinary evaluation.

### Several observations of a shared array

For two `i32` columns `x` and `y`, the expression `(n × ⊥ +/ x × y) - (⊥ +/ x) × ⊥ +/ y` asks for three sums. A single traversal can accumulate all three, then perform the exact scalar arithmetic. The same [analysis](../../compiler/transform/statistics.cpp) handles counts, masked sums, fixed probes, adjacent differences and rectangular windows expressed through helper equations. A transpose can change which dimension the next drop affects without moving the data. A count is insensitive to the resulting order. A checked sum requires a separate proof.

The [plan verifier](../../compiler/ir/statistics.cpp) computes a sufficient bound for each input magnitude. When a later crop discards cells of an earlier checked map, the corner reads must still cover the whole original input. The [runtime](../../runtime/array/statistics.cpp) checks the extents needed for that coverage. The [AVX2 loop](../../compiler/x64/statistics.cpp) accumulates a bitwise OR of absolute magnitudes, which bounds every magnitude seen. It also checks the largest possible source prefix against the length and the observed summand bits. Only the valid suffix of an overlapping last vector contributes to the result. If the bound fails, the original compiled body determines which operation faults, if any. [Go tests](../../compiler/tests/app/statistics_test.go) cover partial vectors, rectangular inputs, discarded borders and prefix overflow.

In a rectangular window, several rows can come from the same argument and record field. The local compiler can encode the projection once and retain each row offset. The runtime validates that source and reuses its pointer, shape and bounds for the adjacent rows. After a successful bound check, the AVX2 emitter can fold a single-use plane load into an arithmetic or comparison instruction. A second consumer, including a direct contribution to a total, keeps the value in a register. The checked loop retains all reads needed to detect overflow. [Window tests](../../compiler/tests/app/statistics_test.go) compare both compilation routes against direct sums over every 3 × 3 neighborhood.

For [pairs of columns](../../compiler/ir/plane_pairs.hpp), the compiler can check a tighter bound while accumulating products. If the bitwise ORs of the columns are `a` and `b` and both fit in 15 unsigned bits, `a × b` bounds each product and the bitwise OR of `a` and `b` bounds either input. Their sum bounds all three observations, including the case where a whole column is zero. AVX2 can then use a paired multiply-add with zero upper halves. For counts over sums of two squares, it packs two absolute coordinates into one word pair instead. For masked sums the sign check only inspects selected values. The [pair tests](../../compiler/tests/app/plane_pairs_test.go) cover signed data, partial groups and rejection at the arithmetic limits.

### Versioned state in a fold

Suppose a step reads a pair of indices and a quantity from a byte row. It subtracts the quantity from one entry, adds it to another, then either keeps the result or restores an earlier version. A read after the subtraction must see the debit, including when both indices name the same entry. The compiler follows the [original equations](../../compiler/transform/equations.hpp), including calls to local helpers and the field types of nested records. Each branch carries a sequence of edits relative to the start of the row. A transition can reverse edits up to the shared prefix, then apply the remaining edits in order.

An array of `k` initial bytes has total at most `255 k`. If every reachable version consists of matched debit and credit pairs, the compiler [proves](../../compiler/ir/ordered_edits.cpp) the total remains constant and each debit has a sufficient balance or a checked subtraction. For `k ≤ 257` this also bounds every credit by 65535. Other allowed updates check the word range while running. This lets a little-endian word array serve directly as the interleaved low and high byte output. A periodic encode and decode can disappear only when all affected values fit and the resulting state and emitted bytes agree on both branches.

The [runtime](../../runtime/array/ordered_edits.cpp) checks the source, header and complete row extent before entering the loop. It publishes the private buffer only on success. A truncated row, an invalid index or an out-of-range word can trigger the ordinary compiled calculation, including cases where a guard skips the invalid access. The [Go tests](../../compiler/tests/app/ordered_edits_test.go) exercise those paths and a step that captures the initial array instead of reading the evolving state.

### Following a loop across equations

For a fold like `seed Step/ ⍳ count`, the [loop analysis](../../compiler/transform/loops/analyze.cpp) follows the captured values and the actual rule that receives the state and index. It can keep several scalar record fields in registers, combine calls to pure helpers in the body and preserve each early return. A swap of two fields reads both old values before either update. The same analysis handles a chain of indexed reads under `⍣`, a sum over selected elements and mapped sums with tail calls.

The [object code](../../compiler/x64/loops/emit.cpp) checks scalar forms, extents and arithmetic before making its answer visible. A subscript equal to a loop counter needs at most one length check at loop entry. An indirect subscript still needs a check on each access. An out-of-range value, a negative subscript or an exact integer too large for a signed machine word returns control to the source equation. That equation handles legal negative indexing, larger integers and the original fault location. The [Go tests](../../compiler/tests/app/native_loops_test.go) exercise both compiled paths.

A particular recurrence permits a stronger transformation. Suppose `x F y` returns `x` when `y = 0` and otherwise calls `y F (y ∣ x)`. For `+/ (⊥ a) F¨ ⊥ b` with two nonnegative `i32` vectors, [the proof](../../compiler/transform/loops/sequences.cpp) identifies independent greatest common divisors. Each pair can lose its common power of two, reduce its odd factors using absolute differences, then restore that power of two. The [AVX2 implementation](../../compiler/x64/loops/algorithms.hpp) holds completed lanes steady while the others converge. It accumulates into 64-bit lanes, uses division for the remainder of the vector and defers signed inputs to the original equation.

## Loop bounds and arithmetic widths

### Proving bounds before the loop

The [range analysis](../../compiler/x64/loops/facts.hpp) follows inclusive integer bounds through the verified loop. For a table with a header of `h` bytes and records of width `w`, the count `⌊(length - h) ÷ w` guarantees that a field inside each complete record is in range. The emitter can use one base register and a fixed displacement for each field. A branch can tighten an immutable value's range while that branch is active. Mutable values keep their checks unless a separate proof applies. An unknown bound always retains the corresponding check.

The [scheduler](../../compiler/x64/loops/schedule.hpp) can discard a dead operation only if its checks are accounted for. It can branch on the flags of a comparison directly and preserve just the live registers around a byte operation. The [range tests](../../compiler/tests/app/range_proofs_test.go) compare complete answers and failing programs with ordinary execution.

For an indirect access the [subscript proof](../../compiler/x64/loops/subscripts.hpp) follows the conditions on both arms of a branch. If the code establishes `0 ≤ j < count`, all fields of row `j` fit. A guard for the first byte alone says nothing about a partial last row. The emitter can fold a stride of two, four or eight bytes into the address. It can read `low + 256 × high` as a single unsigned little-endian word when both bytes are adjacent, immutable and in bounds. Two such pairs can in turn form a four-byte load. [Tests](../../compiler/tests/app/subscripts_test.go) cover external IDs, incomplete records and the full unsigned range.

### Bounds for complete rows

The [affine proof](../../compiler/x64/loops/linear.hpp) connects a subscripting expression to its input length and to the capacity of a private result. Suppose a file has a two-byte header followed by seven-byte rows. For `n = ⌊ (length − 2) ÷ 7` and `0 ≤ i < n`, the last byte `7 × (i + 1) + 1` has index at most `length − 1`. Adding one more byte requires a check. This works even if the file ends in the middle of the next row.

For each immutable integer `x`, the compiler can track `a·r + lo ≤ d·x ≤ a·r + hi` with positive `a` and `d`. The root `r` denotes one value or one input extent. Division by `k > 0` increases the denominator to `d·k` and subtracts `d·(k − 1)` from the lower numerator. When comparing two bounds, equal coefficients of the same root cancel. The integer difference `x − y < 1` then proves `x ≤ y`.

The proof uses the allocator’s exact length formula only for unconditional allocations. It drops a relation if a coefficient exceeds the compiler’s safe range. Source arithmetic that can fail keeps its own checks. The plan reports `affine bounds=` for successful checks or accesses. [Application tests](../../compiler/tests/app/affine_test.go) cover every remaining byte count and errors on shorter views of larger allocations.

### Widths from checked numeric conversion

The [numeric packer](../../runtime/core/packing.cpp) must prove that every source value fits before publishing an `i32` array. For signed 64-bit input, map a nonnegative `x` to `2x` and a negative `x` to `2|x|−1` using unsigned shifts. All the codes fit in 32 bits exactly when all the inputs fit in signed 32 bits. Bit zero of their bitwise OR says whether any value was negative. For unsigned input, the OR of the original values must fit in 31 bits. If the combined check fails, the ordinary ordered conversion finds the first mismatch.

A successful conversion of nonnegative cells gives the [allocation](../../runtime/core/value.hpp) a width `b` from 1 through 31. Every value lies in `0…2ᵇ−1`. For example, 150 and 220 each need eight bits. Both give the same conservative bound 255. The storage may use [smaller cells](runtime.md#compact-integer-columns). The width establishes a range independently of the physical representation. Each consumer still evaluates its own algorithm over the current inputs.

An immutable slice may borrow the owner's bound. Mutable access, including appending or extending a destination, clears it. A new owner never inherits a recycled buffer's width. Signed data and columns whose producers give no proof keep the full checked path. [Storage tests](../../runtime/tests/layout.cpp) cover every width and ownership changes. [Go tests](../../compiler/tests/app/domains_test.go) compare successful conversions, failed conversions and subsequent edits in compiled applications.

#### Sums and compact indices

A [checked polynomial reduction](../../compiler/x64/moments.cpp) indexes its existing table of legal lengths with this width. The table covers intermediate expressions as well as every prefix sum. On a match, a linear reduction can add four independent groups of full words and a quadratic reduction can multiply pairs without testing their magnitudes again. A wider type or a longer array can still use the ordinary magnitude check.

For `+/ x` or `+/ 7i32 - 3i32 × x` a positive bound can authorize the [compact sum](../../compiler/x64/compact_sum.hpp) on an AVX2 host. The [runtime](../../runtime/core/reduction.hpp) supplies the physical width and the start of the requested slice. Each logical cell contributes once. Eight unsigned bytes sum to at most 2,040, so `VPSADBW` against zero gives four exact group sums per 32-byte read. A word column uses `VPMOVZXWD` to preserve the entire unsigned range, including 65,535. The scalar tail stops at the selected extent. Both paths use the existing polynomial coefficients and the same proof of all checked operations. An unsuccessful compact attempt returns to the owner before any wider reads. The plan reports `direct compact u8/u16` for eligible code. The [suffix tests](../../compiler/tests/app/compact_sums_test.go) compare every offset in a 128-byte group with independently computed sums.

For a [sum of indexed values](../../compiler/x64/loops/widths.hpp), let the table have `m` values and the index column have `n` entries. If every index fits below `m` and `n` times the table's upper bound fits in `i32`, every source prefix is legal, even if all the indices are equal. A permutation still has to write its output and pass the coverage check. Encoding values one greater to distinguish unwritten cells adds at most `n` to the sum, so an unsigned word holds that intermediate. HAC uses independent loads for a table that fits in local L2 and four AVX2 gathers per group for a larger one when available. [Tests](../../compiler/tests/app/width_gather_test.go) use small and million-entry tables with repeated probes and incomplete groups.

A [newly built dense index](../../compiler/x64/loops/indirect.hpp) can use two bytes per entry when this makes its active data fit in L1. This plan reads a four-byte view of the input columns. The compiler reserves the full workspace so that either path can run. Before writing the narrower entries the program proves that every destination and query is in bounds, the biased values fit in 16 bits and the sum fits even for repeated queries. It checks every destination after placement, including ones no query visits. [Application tests](../../compiler/tests/app/build_index_test.go) cover full and partial groups, changing widths, negative prices and duplicate destinations.

For a [maximum of group totals](../../compiler/x64/loops/distribution.hpp), a bound on the sum of all nonnegative amounts also bounds every partial sum within a group. The compiler can assign alternate updates to opposite halves of a 64-bit counter. This allows two additions to proceed independently even if every key is equal. Adding the two halves recovers the group total, which dominates either half. [Tests](../../compiler/tests/app/split_group_test.go) include skewed inputs and the signed overflow boundary. The [loop verifier](../../compiler/ir/loop.cpp) requires exclusive, single-use workspace for both rewrites.

#### Threshold comparisons

A set of [threshold counts](../../compiler/x64/thresholds.hpp) over the same column can share one saturating pack. For a cut `t` strictly above −32768 and at most 32767, clamping `x` to the signed 16-bit range preserves `x ≥ t`. A cluster of larger cuts may fit after a common change of coordinates. For nonnegative inputs and a nonnegative origin `c`, `x ≥ t` is equivalent to `c − x < c − t + 1`. The compiler checks the range of every transformed cut. Sixteen unsigned lanes per count admit up to 65,535 full groups before widening. The remaining elements use the original 32-bit tests. [Boundary cases](../../compiler/tests/app/thresholds_test.go) include the largest admitted group count, signed extremes and cuts too far apart to pack.

The [interval proof](../../compiler/ir/bands.hpp) works backward from a comparison to the inputs that make it true. For example, `max(2d, −1 − 2d) < 128` requires both `2d ≤ 127` and `−1 − 2d ≤ 127`. Solving these inequalities over the integers gives `−64 ≤ d ≤ 63`. A count of the opposite condition uses the complement. The analysis handles affine terms, absolute values, minima, maxima and intersections over one column, two columns with opposite coefficients, or a difference from the preceding reading. The width check still has to prove every original checked operation.

When both endpoints lie strictly inside the signed word range, saturation cannot change membership. Translate the lower endpoint to −32768 with a wrapping word addition. The translated interval starts at the smallest signed word, so one comparison tests membership. The first difference uses the explicit initial value. Later groups read their actual predecessor within the input. [Go tests](../../compiler/tests/app/band_counts_test.go) compare slice boundaries, reversed inputs, signed values, remaining lanes and arithmetic faults with the original equations.

#### Paired statistics

For [paired observations](../../compiler/x64/statistics.cpp), two nonnegative widths can justify packed products and sums of squares before the first load. The product of two bounds of at least one also bounds either factor. The final length check therefore covers both marginal sums. A selected sum only needs the selected data column's width. A count over checked arithmetic needs a proof for all its source operations, including any border that the result later drops.

When the two column sums and the sum of products are all needed, a further [schedule](../../compiler/x64/statistics.cpp) accepts widths of at most seven bits. The compiler packs both columns in the same lane order. Pairwise products accumulate into 32-bit lanes. Within 4,096 rows each marginal has at most 256 additions per 16-bit lane, so its largest partial value is 32,512. The emitter widens each marginal before starting the next block. Remaining rows follow the usual 32-bit path. Widths, lengths and ordering are checked by the [paired reduction tests](../../compiler/tests/app/plane_pairs_test.go).

The [compact path](../../compiler/x64/compact_statistics.hpp) can instead read the original bytes or words of two eligible columns directly. A product of two seven-bit values is at most 16,129. Even two products sum to at most 32,258, so the signed saturating multiply-add is exact. The same loads feed unsigned byte sums. A selected sum uses the identity `x < t` exactly when saturated byte subtraction `x − (t − 1)` gives zero for `1 ≤ t ≤ 255`. Both plans check that the largest possible prefix fits in `i32`. For two 15-bit columns, interleaving corresponding words makes a paired multiply-add compute `x² + y²` exactly. Its comparison counts use the mask after the comparison so that a padded zero can never count as a match.

The [runtime](../../runtime/array/statistics.cpp) checks both layouts, lengths and range proofs before entering the loop. It falls back to full words if either column fails. Only the previously unseen cells of an overlapping last load contribute. The final scalar expression still runs, including both products in `n × (Σ xy) − (Σ x) × (Σ y)`. [Application tests](../../compiler/tests/app/narrow_planes_test.go) check all tail lengths, slices, negative values, saturation limits and overflow.

### Cancellations in sums

A [polynomial proof](../../compiler/x64/moments.cpp) can turn `+/ 7i32 + (x × x) - x × x` into `7 × n` for a column of length `n`. Equality of two modular polynomials implies equality of their signed values only after proving both operands are representable. Each intermediate still needs its own bound. If one input is 50,000, evaluating the square must fail even though it cancels. The [sum tests](../../compiler/tests/app/moments_test.go) compare this diagnostic at the original position. For a certified linear sum, four independent accumulators read contiguous 32-bit cells. Eight adjacent vectors share a biased address with short displacements. When the input exceeds the smallest visible L2 cache, the compiler can issue prefetch hints one sixteenth of L1 data capacity ahead, capped at 4 KiB and rounded down to whole groups. The final groups and all smaller inputs omit the hints. Every address stays inside the column. Every word contributes exactly once.

## Grouped reports and encoders

### Writing decimal fields as bytes

For `⊤ "id=" , (⍕ r.id) , "/" , ⍕ r.count` the [format analysis](../../compiler/transform/loops/printing.cpp) maps the literal UTF-8 bytes and exact integer fields into one destination. The same [emitter](../../compiler/x64/loops/spans.hpp) writes counters and numerical rows consumed by another algorithm. The highest occupied bit selects a decimal threshold. A comparison fixes the length, then each division by 100 produces a pair of digits written directly at its final position.

The magnitude of the minimum signed integer fits an unsigned word. For magnitudes up to `2⁶³`, the multiplier `⌈2⁷⁰ ÷ 100⌉` has an excess of 76 after multiplication by 100. Since `76 × 2⁶³ < 2⁷⁰`, shifting the product right by 70 gives the exact quotient. Only the returned prefix is exposed. Wider integers, other display forms and failed arithmetic guards keep ordinary formatting. [Tests](../../compiler/tests/app/printing_test.go) cover decimal and binary boundaries on both sides of zero.

### Equal-width buckets

For `i ← ⍳ n` a common way to group positions is `⌊ (k × i) ÷ n`. The [loop emitter](../../compiler/x64/loops/emit.cpp) can compute one multiplier for the whole loop, even if a filter later selects a sparse set of positions. For `0 < k < 4096`, let `S = 2⁵²` and `M = ⌈ (k × S) ÷ n`. The native trip limit gives `i < n ≤ 2²⁶`, so `0 ≤ i × (M × n - k × S) < n² ≤ S`. Thus `⌊ (i × M) ÷ S` is the same integer bucket. The product stays below `k × S + n` and fits an unsigned word. The loop entry skips the division for an empty range. A different denominator or larger bucket count keeps its ordinary quotient. [Tests](../../compiler/tests/app/buckets_test.go) cover both cases.

### Stable groups across a report

A report can request `⍸ key = id` for each `id` in a small consecutive range. When the [key column](../../compiler/transform/loops/columns.cpp) stays fixed across those requests, the compiler counts the keys, computes cumulative endpoints and visits the column in reverse to fill a single array of positions. Reading a group's portion in forward order recovers the original event sequence. The positions still refer to the full input, which matters when a row number serves as a timestamp. The work grows with the input length plus the number of groups.

A widened byte column selected at a constant stride can keep its byte representation until a consumer asks for an element. Selections by a proven set of positions can compose directly. A qualifying [report](../../compiler/transform/loops/tables.cpp) uses the proven display map and text joins to retain integer fields until output. The [report tests](../../compiler/tests/app/table_loops_test.go) cover partial final rows, empty groups, ignored keys, negative totals and multibyte separators.

### One pass over independent queues

Consider grouping events by owner and selecting the positions of all new requests within each group. A recursive service step removes the smaller of the remaining budget and the unserved quantity at the head. Some steps record deliveries and a weighted waiting time. Others cancel quantities without recording a delivery.

The [queue analysis](../../compiler/transform/loops/queues.cpp) records both stable selections. It [follows each branch](../../compiler/transform/loops/service.cpp) with symbolic values and checks the [state equations](../../compiler/transform/loops/consumption.cpp) for entry, termination, complete consumption and a split at the head. The event codes, input stride, grouping key and initial supply come from the program. A different counter increment or a changed age formula prevents this rewrite.

After exhaustive service either the free supply or the pending demand is zero. Their signed difference therefore determines both quantities. The [generated loop](../../compiler/x64/loops/queues.hpp) updates the appropriate owner directly on each event. Requests served immediately have age zero. An unserved request keeps its original position as its address, so traversing the links also gives the arrival times. Each queued position leaves the sequence at most once. Storage for the links is private to the call.

When the signed balance covers even a new request of the current size, the queue is empty on both sides of the event. An immediate delivery advances both cursors, increments the delivery count and adds its quantity to the shipped total. Only the balance is needed before the next event. The loop can therefore combine those four updates in one word per owner. The low 32 bits hold units and the high 32 bits hold the count. At most 2²² events of at most 255 units cannot carry between the two fields. The final projection restores the cursors and totals, including any intervening queued work.

The dispatch schedule adapts between blocks. When most owners have a backlog, the next block uses the normal linked queue. Otherwise it tries the combined update, checking each event against its own current balance. Neither path needs a second pass over the events.

The loop checks the size bound, event codes and positive request sizes. A zero-sized request could affect the next delivery count and requires the original program. [Independent tests](../../compiler/tests/app/queues_test.go) check all nine state values, wide waiting times, partial records and changes to individual rules.

### Fusing typed reports

Suppose `Rows key` selects a group by equality, applies a second mask, computes counts and sums, then assigns signed contributions to a dense set of bins. Mapping `Rows` over a constant index range would revisit every input for every key. The [group analysis](../../compiler/transform/loops/grouped.cpp) proves that all observations use the same outer equality and that a secondary mask refers to the same selection it filters. A row outside the mapped range contributes to no group. A row inside the range contributes to exactly one. A zero seed for every inner bin fixes its position even if no input selects it.

The [field reader](../../compiler/transform/loops/fields.cpp) can project an existing record of typed columns or decode fixed-width byte fields inside that same pass. It checks the source stride and each constant offset through local helper calls. A bad digit still reaches the original subtraction or conversion, including on an otherwise discarded row. An overflowing sum, an unexpected group or a failed consistency check also restores the checked path.

Two adjacent digits can share one load. The [decimal analysis](../../compiler/x64/loops/decimal.hpp) follows the subtraction of a common byte offset, the checked conversions and the positional weights in the actual equation. The generated code checks that every adjusted byte lies in 0 through 9. A multiply combines tens and units, and a second multiply can combine two adjacent pairs. A failed check transfers control to the source calculation, which determines the exact diagnostic. Other uses of any intermediate value stay live.

The [report consumer](../../compiler/transform/loops/render.cpp) proves the field additions of the final summary. Asking only for the first index under ascending or descending grade becomes a linear extremum with strict comparisons, so the first tie wins. The delimiters and fields come from the source expression. [Go cases](../../compiler/tests/app/groups_test.go) exercise both column layouts, empty groups, trailing partial input, ties and errors.

### Combining counts and sums in a single update

When a report decodes decimal fields and uses a one-digit category, the [group analysis](../../compiler/transform/loops/joint.cpp) evaluates all ten possible categories against every mask and sign change. It can merge a final run of categories that always have the same effect. One bucket per outer key, category class and inner key is enough to reconstruct every requested column. The inner bins form a partition, so summing those bins also recovers the scalar total.

For a nonnegative amount `x`, add `x × 2ᵏ + 1` to its bucket. The [width proof](../../compiler/ir/digit_groups.hpp) chooses `k` using the largest possible field value or product. There must be fewer than `2ᵏ` complete rows. The low bits then hold the count without carry and the high bits hold the amount sum. Even if every row lands in a single bucket the entire value must fit in a signed word. Only after the input pass do the original masks select totals and change signs.

The [AVX2 reader](../../compiler/x64/loops/joint.hpp) validates both grouping keys and all referenced digits before using an index. It reads two complete records per pass where possible and positions the last loads relative to each record's end. If a digit or key falls outside the proven domain, a separate native loop evaluates the original arithmetic from the first record. A byte above the digit range can still be valid in that arithmetic. [Boundary tests](../../compiler/tests/app/joint_test.go) cover partial input, a late failed guard and the exact row count at which packing must stop.

### Returning arrays from a native loop

A mapped scalar function or selected column can return its complete vector. A single record can carry scalar and vector results with different lengths. The compiler snapshots the lengths, finishes all the checks and then publishes the outputs together. The [runtime](../../runtime/array/loop.cpp) validates each length against private storage and creates ordinary, independently owned language values. Indices obtained with `⍸` are exact integers even when the loop stored smaller offsets. [Vector comparisons](../../compiler/tests/app/vector_result_test.go) include an empty selection and a fault in the final mapped cell.

### Fusing columns and encoding digits

The [column pass](../../compiler/transform/loops/fusion.cpp) combines maps with the same length if each writes its own output once per row. Reads from another output must use the same ordinal. In particular, reading a *different* row of a column still being constructed needs a separate pass. Independent checks can move before the combined loop. A value can pass directly to the next expression when a store and reload leave its bits intact.

If `at ← ⍸ mask` is the only index source, the loop can run inside the selection itself. Each true cell supplies both the original index and the next output position. This preserves order, shares repeated reads and removes private columns whose last consumer has disappeared. Returning `at` keeps its buffer. The [Go tests](../../compiler/tests/app/fusion_test.go) cover indirect indexing, sparse results, nested outputs and errors in later rows.

The expression `, ⍉ 2‿(≢ x) ⍴ low , high` tells the [encoder](../../compiler/transform/loops/packed_words.cpp) that the final vector alternates the low and high digits of each number. For a checked `u8` conversion it can fill that vector directly. The equations determine the digit order, divisors and radices. A different extent, negative quotient or unrepresentable result sends the computation through its original operations. [Tests](../../compiler/tests/app/packed_words_test.go) compare two and three digits, decimal fields and arbitrary-precision inputs.

## Calls and repeated work

### Functions supplied by a library caller

Suppose a factory accepts a record containing a function, and a closure built by the factory uses that function on every row. The [binding proof](../../compiler/transform/loops/bindings.cpp) follows the constructor, captures and call arguments. It may substitute the function if **every** use is visible and every caller supplies the same definition. A second implementation, an escaping factory or recursion the analysis cannot follow leaves normal dispatch in place. The factory can still return a closure as its public interface.

The [version analysis](../../compiler/transform/loops/versions.cpp) gives each vector in a fold its own private buffer. An update creates an ordered list of pending writes. A later read sees the newest matching entry, even when two computed indices turn out to be equal. At a guard, the selected arm contributes its offsets and values. Returning the previous version abandons the edits. Only the end of the step can commit the resulting list. A failed check discards the whole private computation.

For a small guard tree the [path analysis](../../compiler/transform/loops/trace.cpp) can instead follow each exit separately. It shares the instructions leading to a decision. A read of an earlier version reverses writes to the common prefix, then applies the requested suffix. Saving the previous cell before each speculative write works even for replacements and repeated indices. Once a path commits a version there is no need to save old cells for its final writes. The compiler abandons the proof at 63 tree nodes, 14 undecided guards along a path or 32,000 steps of analysis. The version merger remains available.

The [counter proof](../../compiler/transform/loops/simplify.cpp) can replace an output cursor with the loop index when it starts at zero and every path advances it exactly once. A skipped append or a read after the increment prevents the rewrite. A checked row number can also establish the bounds of every field in a full row. [Go tests](../../compiler/tests/app/reversible_test.go) revisit several versions of the same cell, skip output on some paths and compare a late failing index with the source diagnostic.

A group of transfers can also leave a range of cells unchanged. The [conservation analysis](../../compiler/transform/loops/conservation.cpp) names the entry value `x` and represents updates as linear combinations of immutable observations. For example, `x + a + b - a - b` reduces to `x`. For a nonnegative initial cell and byte quantities, it can also prove that `x + a + b` covers `a` and that the remainder covers `b`. A payment with insufficient funds elsewhere still follows its original rejection path.

The rewrite needs equal final values on every reachable arm, bounded intermediate arithmetic and no observable use of the temporary value. A guard checks that other indices stay outside the protected range. If indices coincide, the ordinary code replays on the original input. The [independent simulation](../../compiler/tests/app/conservation_test.go) checks successful steps, an overlapping update that forces a rollback, an unbalanced exit and invalid indices.

[Virtual columns](../../compiler/transform/loops/expressions.cpp) can read widened fields and exact arithmetic through indexed views. The compiler checks shapes and divisors before consuming a column. After a successful call, the [result builder](../../runtime/array/loop.cpp) assembles nested records from the selected typed columns. The [application test](../../compiler/tests/app/private_versions_test.go) checks the returned arrays against an independent calculation and verifies that two supplied functions prevent substitution.

A scalar method with an immutable record argument, distinct projected names, only integer scalars and fixed-width vectors, and no private buffers can use `direct column arguments`. The [method descriptor](../../compiler/x64/methods.cpp) lists fields in key order. The [call path](../../runtime/array/columns.hpp) walks a small record once, validates each required form and passes borrowed data and extents directly to the loop. For repeated applications of the same method to the same live record, one thread-local view can supply the validated arguments. A [weak owner and edit revision](../../runtime/core/value.hpp) invalidate it on release, address reuse or changes. A different method or a failed projection discards the previous view before changing any ports. Every call runs the generated loop and checks its bounds. [Native tests](../../runtime/tests/layout.cpp) check call counts, owner release, partial failures and in-place field changes. Large records keep indexed lookup. Missing fields, wrong widths or invalid bounds return to ordinary evaluation, including a branch which never needed the field. The [application tests](../../compiler/tests/app/native_columns_test.go) change the supplied records between invocations.

When an immediate result is requested, the [call entry](../../runtime/core/call.cpp) can enter that loop directly. The [closure](../../runtime/core/value.hpp) carries a direct descriptor only for a single unconstrained monadic equation that owns a verified column method. Extending this equation or deriving a new verb creates a distinct closure without the entry. The runtime checks the receiver, exact method descriptor, argument revision, call depth and debugger state. An overloaded verb or a different method goes through normal dispatch. When both input handles are already in the frame, the [compiled caller](../../compiler/x64/application.cpp) retains the recovery path. The hot entry can transfer control straight to the column loop. A failed bound returns to the caller, which enters the original equation once using those same inputs. A value forwarded only in a register uses ordinary dispatch. The [repeated-call tests](../../compiler/tests/app/native_columns_test.go) apply different verbs to the same record and check exact and typed results as well as a declined bound.

### Composing calls across library boundaries

A library can return a record of typed columns, another library can reduce those columns and a third can encode the result. The [composition pass](../../compiler/transform/loops/compose.cpp) first proves each function separately. It then follows the actual lexical bindings, verifies every parameter and connects straight-line calls to pure single-rule functions. The application still calls the same public APIs. A changed implementation, an escaping binding, an effect or an unsupported operation can prevent composition.

Each [stage](../../compiler/transform/loops/stages.cpp) receives the exact logical length of its argument. A discarded suffix in an allocation cannot become a readable element. The [transfer rules](../../compiler/transform/loops/handoffs.cpp) bound storage from the original argument sizes and constant widths. They collect byte literals, array prefixes and padding so that asking for a length needs no copy. A consumer that needs contiguous bytes receives a single assembled vector. A supported table printer writes the rows directly into byte storage. If a checked conversion or a guard declines the private result, evaluation resumes with the source equation.

For example, consider taking selected events, computing several columns and folding them in order. A [streamed fold](../../compiler/transform/loops/pipeline.cpp) uses each selected row as soon as the producer has computed it. Each read of a produced column must use the current row. When a previous loop also writes exactly one byte tag per event on every path, the [decision analysis](../../compiler/transform/loops/filter_pass.cpp) can evaluate the tag predicate at compile time for each exit. The compiler can then put the consumer on just the accepting exits. It retains any tag vector used elsewhere.

The [composition tests](../../compiler/tests/app/composition_test.go) check sparse prefixes, failed conversions and effects before a failing index. The [streaming tests](../../compiler/tests/app/pipeline_test.go) change one column to reverse order, forcing a separate pass. Inspect `hapanta explain program.hap --ir` for `composed`, `streamed fold` and `forwarded decisions`.

### Counting bytes and packets

For a sum of counts such as `(≢ ⍸ x < 32u8) + 2 × ≢ ⍸ x ∊ special`, the [compiler](../../compiler/transform/loops/observations.cpp) can evaluate the predicates on all 256 input bytes. Each table entry then gives the contribution of one byte. When many rows of that table are constant, [AVX2 shuffles](../../compiler/x64/loops/aggregates.hpp) can select contributions by nibble. A denser map uses the original table directly.

An exact sum of fixed-width positional numbers can sum matching digit groups before multiplying by their place weights. A packed subtraction and a largest-digit check cover underflow and bad digits. The proof checks the base, width and maximum total before choosing this plan. A separate run calculation counts one packet plus the quotient of the remaining run length by the packet capacity. [Tests](../../compiler/tests/app/byte_observations_test.go) cover digit widths, malformed inputs and runs that end inside a vector.

### Ordered prefixes and indexed reads

The [scan emitter](../../compiler/x64/loops/scans.hpp) computes inclusive sums inside each half of a vector and carries the low half's total across the boundary. A test of every prefix can count matches directly. A maximum rise can track the smallest prefix so far, starting with zero. A bound on the sum of absolute input values covers both intermediate prefixes and their differences. Inputs outside the proof use the original checked arithmetic.

The [index analysis](../../compiler/transform/loops/indexed.cpp) can build a dense prefix table over bounded, sorted keys. A half-open interval then needs two table reads. Dense product identifiers can also index a replacement table. For a full replacement, writing as many items as there are destinations and checking coverage proves uniqueness. Zero represents an unwritten slot, so an input colliding with that representation requires the original update. For byte-sized nonnegative values below 255, the compiler can store a permuted output in one byte per cell. The packed weighted sum checks every cell for coverage. It bounds adjacent products and accumulates the final sum in 64 bits before checking the source result type.

The [indirect read emitter](../../compiler/x64/loops/indirect.hpp) uses the destination's L2 capacity to choose between two AVX2 schedules. On a small table, an unsigned maximum checks a whole group of indices. Independent reads can then sum only the selected words, zero-extended into 64 bits. There are at most `2³¹ − 1` probes, so even the sum of maximal unsigned words fits. If the total fits a nonnegative `i32`, every selected word and every prefix fits too. A larger total triggers a signed, ordered pass with the validated indices. A complete replacement table stores each word plus one modulo `2³²`. Coverage excludes zero, so subtracting the number of probes from the wide total removes the bias exactly. For larger tables, gather instructions clamp indices before reading memory, then reject the whole candidate if any key needed clamping.

The [bucket emitter](../../compiler/x64/loops/distribution.hpp) can count an ordered run once at its end. It checks monotonicity at each change and writes the ordered output into a fresh buffer, including the last partial pack. For a maximum of grouped sums, each bucket uses the same unsigned argument. Checking bits 31 through 63 of every completed bucket also detects a negative contribution. A failed proof returns to the source, preserving the handling of signed values and overflowing prefixes. [Boundary cases](../../compiler/tests/app/indexed_bounds_test.go) cover the zero marker, late invalid probes and totals beyond a whole unsigned word. A dense prefix table shares the eight-element scan used for a direct prefix count.

Periodic weights on the ravel of a transpose depend on `(column × height + row)` modulo their period. If the period divides the height, the weight is constant along each original row. Eligible row widths can use contiguous loads. A sort or a merge of bounded integer keys can build the ordered output from frequencies before applying the weights. [Indexed examples](../../compiler/tests/app/indexed_test.go) test duplicate keys, collisions, irregular dimensions and signed overflow.

### Applying an index mapping many times

For `Next i∷i32 ← links[i]`, the count in `Next⍣(n) seed` determines how much preparation can pay off. The [loop builder](../../compiler/transform/loops/build.cpp) recognizes repeated reads through a single immutable column. The [power emitter](../../compiler/x64/loops/powers.hpp) selects a schedule using the traversal length, column size and local L1 data cache.

* A direct walk checks every subscript it uses. A zero count returns the seed untouched.
* If the map sends every index into the column, one unsigned maximum proves the bounds of all subsequent reads after checking the seed. An existing conversion width below the logical length provides the same proof without another scan. A slice uses its own length, even when it borrows a larger allocation. An invalid entry in an unrelated component sends execution back to the checked walk.
* When a table of 16-bit indices fits in L1, an AVX2 pass can validate the original indices and pack them together. For longer walks the compiler can build a table of `Next Next i` for all starts. One original step handles an odd count. The private table belongs to this invocation.
* A closed map small enough for L1 supports several independent walks in registers. After `t` steps, a walk from label `j` holds `fᵗ(j)`. When the main path lands on `j` with at least `t` hops left, it can take that value and consume exactly `t` hops. The registers are local to the call. A path that meets no tracked label still follows every requested edge. Neither a permutation nor a single cycle is required.
* On a very long walk the code checks for a repeated value at progressively wider intervals. Once it finds a period, dividing the remaining count by the period gives exactly the number of steps still needed as the remainder.

[Power tests](../../compiler/tests/app/powers_test.go) cover arbitrary seeds, disconnected components, paths leading into a cycle, repeated successors, scalar execution and invalid indices.

### Conditional folds

A [verified progression](runtime.md#compact-integer-columns) can change the number of operations in a [conditional fold](../../compiler/x64/loops/conditional.hpp). Suppose `x[i] ≥ state` updates the state to `y[i]` and increments a counter. For `x[i] = a + i` and `y[i] = b + i` the first accepted position is `f = max(0, state − a)`. Every next acceptance is exactly `d = max(1, b − a)` positions later. Strict `>` adds one to both differences. If `f ≥ n`, both outputs are unchanged. Otherwise divide `n − 1 − f` by `d`. The quotient plus one gives the counter increase and the remainder is the distance from the last accepted position to the final row.

When only the tested column has unit step, a rejected row leaves the state unchanged. The next possible acceptance is exactly `state − a` for `≥` and `state + 1 − a` for `>`. The compiler can jump straight there. For example, with `x[i] = 3 + i`, a replacement of 100 at index 5 skips indices 6 through 96. A later replacement may move backwards. Recomputing a position only on rejection guarantees progress. The difference is evaluated in 64 bits and the new range is checked before either column is read again. The plan reports `seek to next candidate`.

When only the replacement column has unit step, the loop still examines every row. For each block of sixteen comparisons a private cursor points to the first input and a second register holds the first replacement. An accepted row adds its displacement to that replacement. The block advances the two registers by 64 bytes and 16 values respectively. The caller’s inputs stay unchanged. Any tail starts at the first unread row and uses ordinary indexed loads. The plan reports `direct block cursors`. All three paths require the checked traversal bounds, initial state and counter, an immutable input and at least sixteen rows. [Application tests](../../compiler/tests/app/progressions_test.go) compare both outputs with direct iteration on full columns, subranges, signed endpoints and irregular inputs.

The plan reports `shared extent checks=` when a range entry already tests an earlier condition on the same immutable length. An unsigned upper bound also excludes negative lengths. A check for a positive length stays separate because zero is valid for a range. Only literal values, direct input loads and copies may intervene. The loop emitter also loads initial values directly into their assigned registers when possible.

For a fused conditional fold, the [scheduler](../../compiler/x64/loops/schedule.hpp) can discard slots that would have held the separate row index, comparison or update results. It chooses the fused body only when the input columns and mutable state fit its register convention. A slot shared with a surviving variable stays live, including an output of a previous fold. The scheduler renumbers the remaining slots before deciding which registers to preserve and which values to spill. `reclaimed loop slots=` counts the eliminated slots.

Consider a fold that compares a value in one column with a running limit. On acceptance it takes the new limit from a second column and increments a counter. The [matcher](../../compiler/x64/loops/gates.hpp) checks the direction of the comparison and both state transitions. The two independent assignments may occur in either order, so renaming the counter to sort before the limit keeps the same plan. If no intervening write or back edge could have changed the initial values, the compiler uses their proven intervals to check the initial limit and maximum counter increase. The remaining checks run once on entry. Every decision still sees the preceding limit. For ordinary columns with 16 through 255 rows the loop goes straight to groups of sixteen comparisons. From 256 rows on, the first 16 decisions also measure how often the state changes. When fewer than six change it, sixteen consecutive comparisons occupy the straight path. The emitter places the less frequent updates on both sides of this block so the [branch layout pass](backend.md#fitting-local-branches-together) can use short jumps in either direction. Otherwise replacements stay beside their comparisons. Both layouts resume at the next unprocessed row. [Tests](../../compiler/tests/app/conditional_fold_test.go) distinguish strict from inclusive comparisons at both signed bounds.

The [counter tests](../../compiler/tests/app/count_projection_test.go) cover very large seeds and short columns. When a column is short, the original equation decides whether a missing value was needed.

## Filters, windows and paths

### Indexing and restoring run blocks

For a fixed byte block, adjacent inequality locates the last element of each run except the last. The [codec analysis](../../compiler/transform/loops/frames.cpp) verifies the missing final endpoint, the differences that produce lengths, the source of each symbol and the threshold for choosing a verbatim copy. Widths and thresholds come from the equations. On eligible targets the [emitter](../../compiler/x64/loops/runs.hpp) compares shifted vectors, counts the boundary bits with POPCNT and visits the set bits to write length and symbol pairs. The last vector stays inside the block. The scalar path observes the same threshold.

An exclusive prefix of encoded sizes can become a running write position. The [directory proof](../../compiler/transform/loops/directory.cpp) checks the prefix, count, byte order, offsets including the terminal entry, and the inverse reads. The [recovery pass](../../compiler/transform/loops/recovery.cpp) checks that the program reads the finished directory in reverse entry order. The [generated program](../../compiler/transform/loops/streams.cpp) reconstructs each entry in private storage, checks its end position and compares its bytes with the input before publishing the archive. A changed validation rule retains the original calls.

[Codec tests](../../compiler/tests/app/run_frames_test.go) use a different block length, prefix and cutoff. They check the binary directory and payload independently, exercise both sides of the cutoff and compare diagnostics on truncated data.

### Stable filtering of delimited bytes

The [key analysis](../../compiler/transform/loops/line_keys.cpp) checks how a program derives row starts from successive delimiters and which rows it retains. Looking up the distinct keys in the original sequence asks for the first row per key. A membership table visited in source order gives those same rows without constructing the intermediate list. When remapping selected leading bytes to consecutive integers, the remaining contribution must stay within its radix. A failed bound replays the original equations.

For a positive width scan, the exclusive offsets of two input positions delimit exactly the concatenation of the expansions between them. The [expansion proof](../../compiler/transform/loops/expansion.cpp) checks each pointwise substitution on all 256 bytes. A double-width item can carry a separate leading byte. The compiler can apply the table only to the slices that appear in the final output, even when the program expresses the operation over the entire input. Fields copied from the original buffer remain unchanged.

The [template analysis](../../compiler/transform/loops/templates.cpp) follows the actual boxed concatenation, field order and summary counts. Native [byte operations](../../compiler/x64/loops/spans.hpp) check both endpoints and the largest possible write. [Go tests](../../compiler/tests/app/line_transforms_test.go) cover repeated identifiers, independent leading classes, empty fields and an altered lookup order.

### Proving a returned byte prefix is complete

When an output contains escaped text, the program often needs far fewer bytes than the worst-case capacity. The [coverage proof](../../compiler/ir/coverage.cpp) starts at the published length and follows the cursor backwards. Zero certifies an empty prefix. A literal write, decimal conversion, byte copy, fill or expansion beginning at a certified position extends that prefix through the returned position. The initial value of a cursor and **every** assignment must qualify, including both branches of a selection and the loop back edge.

The analysis rejects reads from the private output, unproved offsets and operations that might use the buffer as scratch. It cannot certify an arbitrary length just because that length fits in the allocation. For a certified output of at least 64 KiB capacity the [runtime](../../runtime/array/loop.cpp) can allocate space without clearing every byte. Only the checked prefix is copied into the final value. A failed producer discards the whole private allocation. The [IR tests](../../compiler/tests/invariants.cpp) cover gaps, aliases and a wrong cursor assignment.

### From tiled windows to a single output buffer

A [slice](../../compiler/transform/loops/views.cpp) can retain its original storage, an offset and a logical length. An eight-byte window used for finding a delimiter needs at most eight positions. A checked radix decode can consume the selected digits directly. Nonconforming bounds, arithmetic that outgrows a machine word and inputs outside the proved digit range resume ordinary evaluation.

The [tile analysis](../../compiler/transform/loops/tiles.cpp) follows a rank map over a rectangular grid and the axis permutation that interleaves rows of tiles. For a sum of all four distinct cells of a 2×2 block, the sum of block values equals the sum over complete row and column pairs. The [generated loop](../../compiler/x64/loops/tiles.hpp) computes this total, derives the exact ceiling of the mean and revisits the covered cells to write a mask. Comparing a block with the ceiling preserves equality at the mean. The final row pitch and tile coordinates place the mask directly in the requested layout.

The largest reachable source and destination addresses must fit their respective buffers. Unpaired bottom and right borders contribute to neither pass. The AVX2 path sums adjacent unsigned bytes into words and packs the comparisons in logical order. [Independent pixel tests](../../compiler/tests/app/tiles_test.go) cover odd sizes, all-black and all-white tiles, a different output intensity and a changed stencil for which the transformation must decline.

### When an entire row can disappear

The [recurrence analysis](../../compiler/transform/loops/reductions.cpp) checks the initial state, the indices read and written in each step, the operators, and the final observation. These details determine which changes to storage or iteration order preserve the result.

- A zero row updated with the maximum of itself and a shifted copy plus a score needs only one private row. The [x64 emitter](../../compiler/x64/loops/series.hpp) walks backwards, reading both inputs of a tile before it writes. This prevents a score from contributing twice. A bound on the sum of positive scores can allow sixteen unsigned 16-bit cells per AVX2 register for an `i32` source.
- In a [minimum-cost update](../../compiler/x64/loops/min_plus.hpp), a neighbor can point to any position. Two private rows preserve simultaneous updates for any positive number of neighbors. With nonnegative weights each vertex stays between zero and the maximum initial cost. The compiler checks every index and uses this one bound for all rounds and the final sum. On a four-neighbor graph, a row that fits the local L1 data cache can use four independent reads and a balanced minimum. Larger rows can use AVX2 gathers. A pass with no changes proves a fixed point. Signed data and other degrees can use checked updates and a final sum in source order.
- When a fold only counts the survivors after clearing multiples from each prime's square, all even positions after two can disappear. An odd multiple advances by the prime in the compressed index space. The candidate must prove the original starting flags and every cleared progression.
- For an integer observation of a binary64 dot product, at most 2²¹ integral pairs with magnitudes below 2¹⁶ give an absolute sum of products strictly below 2⁵³. All partial sums are exact. The native loop tests these bounds while accumulating. A zero result goes through the original expression because the conversion to `ℤ` observes negative zero.

[Go comparisons](../../compiler/tests/app/series_reductions_test.go) cover short rows, negative scores and costs, degree changes, overflow, invalid edges and floating-point conversion. An inconclusive proof leaves the original checked expression available.

### Ordered shortest paths

In a breadth-first search, the order of the input edges can decide which of several shortest paths is returned. The [layer proof](../../compiler/transform/loops/layers.cpp) follows the initial frontier, visited set, stable unique candidates, first parent lookup, exclusion and parent trace. It accepts a fixed positive degree through 64. A change to the order of discovery invalidates this proof.

The [generated search](../../compiler/transform/loops/paths.cpp) builds an incoming edge index and alternates complete forward and reverse layers. At the first intersection the two depths sum to the shortest distance. It selects the first intersecting vertex in **forward** discovery order, even after a reverse step. It traces the forward parents, then picks the first outgoing edge that decreases reverse distance at each remaining step. This recovers the same path on a directed graph with ties. A reverse parent alone could choose a different suffix.

The [batch proof](../../compiler/transform/loops/routes.cpp) can share the index across queries. Each search has its own generation number. A cache hit still compares the whole key and copies the original response bytes. Invalid edges, unsupported layouts and responses exceeding private capacity return to the source equations. [Go tests](../../compiler/tests/app/ordered_paths_test.go) compare both forms with an independent forward search and change the degree, field order, cache and edge order.

## Eliminate large intermediates

| Phrase | Work that survives | Cases that need another plan |
| --- | --- | --- |
| `¯32 ↑ ⍳ n` | Validate the extent and construct only the requested suffix. A [virtual extent](../../compiler/transform/ranges.cpp) can also serve shape, length, indexing and constant fill. | An observer that needs the complete range. |
| `x[1 + 2 × ⍳ n]` | Prove the [index bounds](../../runtime/array/selection.cpp) from the starting position, step and length. Copy cells directly, including negative positions. | Nonlinear indices or a use that also needs all the generated positions. |
| `+/ (5 + c × ⍳ n) ⋆ 4` | Evaluate at most five exact terms and reconstruct the sum. | A floating coefficient, unrelated range, independently sized segments, unsupported consumer or degree above 16. |
| `+/ x × ⌽ y` with integer vectors | Walk the second input backwards. For `x × ⌽ x`, double each of the first half's products and add the middle square once for odd lengths. | A checked or floating product must preserve its own arithmetic order. A separately used reversal remains visible. |
| `+/ x × y` with repeated exact values | Merge the [run boundaries](../../runtime/array/runs.cpp) and multiply each contribution by its count. Zero-length runs require no arithmetic. | A use that exposes the intermediate or depends on a different arithmetic order. Dense counts can use ordinary storage. |
| `+/ x ÷ d` with integer data | Reduce the integer numerator and divide once by the scalar denominator. For nonempty data preserve the failure of division by zero at the original operation. | Element-wise divisors or a separately observed quotient. |
| `+/ x ×⌜ y` | With exact integers sum one side and distribute in linear work. With floats traverse a [virtual table](../../compiler/transform/outer.cpp) and accumulate each output in order. | An observed table must be materialized. Checked arithmetic cannot assume distributivity across overflow checks. |
| `∨/ x =⌜ y` | Use a membership structure. Ordered predicates can use extrema. Equality and inequality also support parity. | A seeded or unrecognized reducer. Numeric equality and value identity have different NaN and signed-zero behavior. |
| `n ↑ ⍒ scores` | [Select the winners](../../runtime/array/partial.cpp) using a bounded heap or leading radix digits. Use input position as the final tie breaker. | A second consumer that needs the complete permutation. |
| `p ← ⍋ x` followed by `a[p]`, `b[p]`, `⍋ p` | Share native positions and compute the inverse permutation in one traversal. A length or total of a whole grade alone needs no sort. | Printing or passing on the positions requires ordinary integer values. |
| `(⍋ ⍒ scores)[0‿¯1]` | [Count preceding keys](../../compiler/transform/ordering.cpp) for the first and last scores. Keep input order for ties. | More than eight requested positions, an unknown index count or an exposed grade can require a full ordering. |
| `keys (⌊/)⌸ values` | [Visit keys](../../runtime/array/aggregate.cpp) in encounter order and update a running minimum for each group. Repeated consumers share the needed labels, rows or occurrence counts. | Unsupported group functions keep the original callable. |

### Why five samples suffice

An [index generator](../../compiler/transform/ranges.cpp) can stay virtual through `i32 ⍕ ⍳ n` when every other use also accepts a checked extent. The program still checks `n` at the original `⍳`. It returns the first unrepresentable position, `2³¹`, for a longer range. Otherwise the [conversion](../../runtime/array/generators.cpp) produces the usual `packed` alternative with a short vector or an [integer progression](runtime.md#compact-integer-columns). The largest valid range contains every signed nonnegative 32-bit value. The [layout checks](../../runtime/tests/layout.cpp) verify the last term, exact sum and sum of squares without expanding that range.

The exact polynomial proof also covers `∑ x` and `x ∑ y`. For a dot product each side must depend on the very same one-dimensional range, with all uses accounted for. The coefficient pass multiplies the two polynomials and sums the resulting cubic or lower degree. An independent generator, escaping term, floating input or higher product degree prevents this replacement. [Application checks](../../compiler/tests/app/index_progressions_test.go) cover storage, arithmetic and diagnostic order.

The [difference pass](../../compiler/transform/series.cpp) proves a degree bound for each exact expression over the same `⍳`. Addition takes the larger degree, multiplication adds degrees and a prefix sum raises the bound by one. The compiler rejects the rewrite if any required use escapes. A separate [low-degree path](../../compiler/transform/ranges.cpp) can use closed formulas directly.

For a polynomial `p` of degree `d` over zero-based integer positions, the [runtime](../../runtime/array/series.cpp) builds successive forward differences. Write `C(n,k)` for a binomial coefficient. The first `n` terms sum to `Σ Δᵏp(0) C(n,k+1)` for `k` from zero through `d`. This follows by summing [Newton's forward-difference formula](https://mathworld.wolfram.com/NewtonsForwardDifferenceFormula.html) using the [binomial recurrence](https://dlmf.nist.gov/26.3). Inputs shorter than the sample count need only their actual terms. All operations remain exact.

Exact rational coefficients also work. Dividing by a scalar leaves the degree unchanged. Reversing gives `p(n−1−i)` and a contiguous slice starting at `lo` gives `p(lo+i)`. The compiler tracks the logical length separately from the sample count. Combining two arrays requires proof that both came from the same frame. The [segment cases](../../compiler/tests/regression/segments.hap) include a zero divisor after an empty take. With no terms to evaluate, that expression produces an empty rational vector.

Try `& $h explain compiler\tests\regression\differences.hap --tests --ir`. It includes a fourth power with a dynamic coefficient, a prefix sum, a case with two different generators, a result that escapes and a degree-17 fallback. The [independent driver](../../compiler/tests/app/series_test.go) checks small instances against direct enumeration. It inspects the plan before running a billion-element case.

### When a rank needs no sort

For `scores ← 8i32‿12i32‿8i32‿3i32`, descending order is `1‿0‿2‿3`. To rank position 2, count earlier scores **at least** 8 and later scores **greater than** 8. The earlier tie counts. The zero-based answer is 2. A [pair of generated counters](../../runtime/array/grade.cpp) does the work without storing a permutation. NaNs come last in both directions. The [reference cases](../../compiler/tests/app/ranks_test.go) also cover signed zeros, infinities and repeated indices.

When several columns need the same sort, a [shared permutation](../../compiler/tests/regression/ordering.hap) keeps the positions in native memory. A subsequent `3 ↑ names[p]` can read just three names. The full index range still has to be valid against the column, even for a take of zero. A short column uses the ordinary selector so the same invalid index is reported.

If all the reads take prefixes or suffixes, the compiler can pass up to two distinct count hints to the [partial grade](../../runtime/array/partial.cpp). The runtime keeps the largest prefix and largest suffix. For a narrow integer interval it can scatter both sets from one histogram. For a large request it uses the full stable sort.

### Indexing a table

A matrix row is contiguous. A read such as `table[row: 4‿2‿4]` normalizes three positions and copies the corresponding blocks in that order. Each position can select thousands of cells. [Block gathering](../../runtime/array/layout.cpp) keeps the positions per axis. Scattered updates still use individual positions to check for duplicate destinations.

For `table[⌽ ⍳ n]` a unit step can become a reversed slice. For `table[¯2 + ⍳ 4]` the four raw positions are `¯2‿¯1‿0‿1`, so they wrap from the last row to the first. A [fixed-step gather](../../compiler/tests/regression/strides.hap) handles that boundary explicitly. When a progression leaves the valid interval, the runtime computes the first failing position with exact arithmetic, then applies the ordinary signed conversion and index checks.

A following `↑` can bound a [single-use selection](../../compiler/transform/ordering.cpp). For `¯3 ↑ table[indices]` the [reader](../../runtime/array/selection.cpp) still validates **all** integer positions in source order, including ones before the requested suffix. A flag mask can be read from either end. A selection on an inner axis retains its full result because `↑` acts on the leading axis. The original take checks the count, and the verifier prevents another operation from observing a shortened intermediate.

```hapanta
rows ← [1‿2 ⋄ 3‿4 ⋄ 5‿6]
positions ← ¯1 + 0 × ⍳ 1000000000
⎕ std.io.console.Print +/ +/ ¯3 ↑ rows[positions]
```

The result is `33`. All positions are `¯1`, so each requested row contributes `5+6`. The [test driver](../../compiler/tests/app/series_test.go) verifies the compiled plan before running this example. The optimized program needs two sample positions and three result rows. Running this particular program with optimizations disabled would require materializing a billion positions.

### Fields and repeated labels

[Reading a scalar field](../../runtime/core/fields.cpp) from each record constructs the column in its final element type. Adjacent copies of the same immutable record can share a field lookup. For `records ← counts ▽ rows` used only through its fields, [the compiler](../../compiler/transform/runs.cpp) can retain counts until it knows the requested column. The runtime projects a suitable field from `rows` and expands only that field. Nested values still use ordinary assembly.

For `Status¨ counts ▽ labels`, repeated text inputs can carry their counts into [equation dispatch](../../runtime/core/call.cpp). A rule that returns a literal may fill a whole run with one result. Computed and residual rules run once per logical item. A zero count skips the lookup altogether. The [examples](../../compiler/tests/regression/field_columns.hap) and [diagnostic tests](../../compiler/tests/app/weights_test.go) include a failure following an empty run.

## Composing typed equations

### One final rounding for a complete line

The [`∑` primitive](../specification/08-numbers.md#single-round-sums-and-products) admits a different algorithm from an ordered fold. Every finite binary32 number is an integer multiple of `2⁻¹⁴⁹`. A product therefore has quantum `2⁻²⁹⁸`. The binary64 exponents are −1074 and −2148. The [accumulator](../../runtime/core/dyadic_sum.hpp) inserts significands at their exact bit positions. Positive and negative terms have separate banks with enough additional carry bits for a full machine count of terms. A product uses the full high and low words. Subtract the banks, locate the leading bit, then use the discarded bits to implement ties to even. This handles cancellation across the normal range and gradual underflow with one rounding decision.

The [array operation](../../runtime/array/single_round.cpp) applies this rule to each independent line or contracted coordinate, including borrowed slices. Ordinary `+/` and `+.×` keep their intermediate roundings. The [Go reference](../../compiler/tests/app/rounded_lines_test.go) uses rational arithmetic and checks the final bits at both widths. General exact accumulation costs more than a native floating sum. Choose it when the arithmetic calls for it.

For a contiguous line with at least 64 cells the AVX2 backend can first try a [power-of-two scale](../../runtime/array/exact_line.hpp). For example, the values `−0.375` and `0.625` can be counted in eighths. The first eight cells and up to three trailing cells suggest a scale for each operand. The [generated loop](../../compiler/x64/exact_line.cpp) converts binary32 inputs exactly to binary64 where necessary, scales the values, checks integrality in every lane and records the largest magnitudes as it accumulates. Four operands fit a vector. Each compiled program shares one such loop for each valence it uses.

Let `n` be the number of terms and `A` and `B` the largest absolute scaled values, with `B = 1` for a sum. If `nAB ≤ 2⁵³` then every product and every possible partial sum is an exactly representable integer. Integer division checks the bound without rounding it. The shifts are nonnegative and total at most 1022, so the inverse scale is normal and exact for a nonzero integer result. Only the final conversion to binary32 can require rounding. An unexpected fraction, a nonfinite value, a failed bound or a zero total sends the line to the exact accumulator. This preserves the sign rule for zeros. [Application checks](../../compiler/tests/app/scaled_lines_test.go) place exceptional terms beyond the sample in every lane and compare final bits with a rational reference.

For a typed scalar expression such as `x‿1f32 ∑ y‿c` the whole accumulator can disappear. The [proof](../../compiler/transform/rounded.hpp) requires two terms and a matching unit coefficient. A source helper can take a literal record with three fields. Resolve the actual equation, evaluate only predicates determined by the scalar forms, and verify that each field contributes exactly once. A matching name alone grants no optimization. On an eligible local machine the [kernel](../../compiler/transform/kernel.cpp) emits a fused multiply-add, including across nested helpers. Raw object exports admit the same closed expression. A mixed-width coefficient, an unknown guard or a missing field leaves the expression unproved.

The [`std.math.number.Fma` definition](../../library/packages/math/numbers/number.hap) uses this rule. The call stays in Hapanta for other targets. On form queries and empty arrays the scalar law or source still determines whether the two strands can be built. The [application and object tests](../../compiler/tests/app/rounded_maps_test.go) cover field permutations, guard selection, signed zeros, aliases and rejected variants.

### Scalar helpers inside fixed-width loops

A library author can give a scalar decision its own name. The [lowerer](../../compiler/transform/recurrence.cpp) can substitute a known pure helper into a fixed-width map, fold or scan when its parameter forms agree exactly with the caller. A guard inside a helper chooses the helper's answer. It must leave the caller running. The compiler tracks which earlier guards succeeded and masks out later results. It declines this substitution when extra arithmetic could raise an error on an unselected arm. Result laws, ambiguous overloads and dynamic captures retain their usual calls.

In [grapheme segmentation](../../library/packages/text/unicode/cluster.hap) the `Advance` scan uses `Picture` and `Link` to track independent parts of the prefix. After composition the [state analysis](../../compiler/x64/state_table.hpp) can test all 256 × 256 combinations of prior state and input byte. Eight transition rows suffice for this equation. The generated loop keeps both the actual state and its next row number, so each output byte is the one the original scan would produce. `Divide` can itself use the scalar `Hard` helper in a fixed-width map. The [helper tests](../../compiler/tests/app/word_helpers_test.go) cover early returns and checked arithmetic, and the [Unicode tests](../../compiler/tests/app/unicode_test.go) check the text functions.

### Stopping at the first pattern match

When the only consumer of `pattern ⍷ data` is a lookup for `true`, the [selection pass](../../compiler/transform/selection.cpp) can lower both operations to `hp_pattern_first`. The [scanner](../../runtime/array/pattern.hpp) validates the element forms, labels and nonempty pattern at the original search site. It stops at the first complete window. A short byte pattern uses a bounded search for its first byte, followed by a comparison inside the input. Longer patterns use the same prefix table as the overlap-preserving scan. A lookup for `false` or an observable mask keeps the original operations.

The [URI parser](../../library/packages/network/uri/uri.hap) can return a rooted path unchanged if its first slash is the only leading slash and the ordinary path validator accepts every byte, including each percent escape. It tries this on at most 2,048 input bytes. A second leading slash, scheme, query, fragment, invalid byte, longer input or partial escape goes through component parsing with the usual error positions. The [URI tests](../../compiler/tests/app/uri_test.go) exercise both sides of the limit.

### Joining boxed byte vectors

A reducer such as `a Between b ← ⊂ (⊃ a) , b"::" , ⊃ b` inserts one separator between adjacent pieces. The [proof](../../compiler/transform/joins.hpp) follows both opened operands through the joins and the final box. Reversing them, adding a guard or calling another verb prevents the rewrite. The two calling conventions use the same [checked sizing and copy pass](../../runtime/array/joins.hpp) for positional byte vectors. Empty pieces still contribute their separator. For unsupported shapes the original reduction decides the result or fault.

### Following bindings and projecting fields

A byte equation can call another proven scalar byte equation through a lexical binding. The [byte domain analysis](../../compiler/transform/byte_domain.hpp) follows that exact binding and composes its mapping for the inputs reached by the caller. A name match alone supplies no evidence. The compiler retains the ordinary call for an unknown capture, an unsupported overload or an input whose evaluation might fault. The [byte map tests](../../compiler/tests/app/byte_maps_test.go) compare the specialized, scalar and reference executions.

The [record projection pass](../../compiler/transform/numeric_buffers.cpp) also follows bindings. When a form or path probe is used only through specific fields, it can read those fields directly, even on separate branches. Path validation stays at the original inspection so an invalid path still faults before a later guard or explicit failure. [Record access tests](../../compiler/tests/app/record_access_test.go) check the order.

The [temporary matrix operations](../../runtime/values/matrix.cpp) let a fixed-width byte transform reshape complete rows, select columns and fold without publishing each intermediate array. They check the shape and element kind before using the same byte kernels as the ordinary entry.

Some fast paths are ordinary Hapanta equations. The [JSON column reader](../../library/packages/formats/json/columns.hap) and [writer](../../library/packages/formats/json/writer.hap) handle small flat objects directly when the input satisfies their shape, syntax and resource limits. The [form binder](../../library/packages/web/forms/form.hap) can gather matching values from a short vector of name and value pairs. It keeps repeated text values in input order and uses the [shared scalar conversions](../../library/packages/formats/scalars/scalar.hap) for exact integer and flag fields. When those checks are insufficient, the general equations retain responsibility for validation and diagnostics.

### Byte scanners and the host cache

A long sequence of guards can still define a small state machine. For an ordered fold or scan with a single `u8` state and `u8` input, the [recurrence analysis](../../compiler/transform/recurrence.cpp) can inspect up to 640 instructions and produce up to 512 scalar steps. Record transitions retain their 512-step limit. Other scalar recurrences keep a limit of 192 steps. The [XML scanner](../../library/packages/formats/xml/scan.hap) uses these guards to distinguish quoted attributes, comments, CDATA and processing instructions.

The backend checks every state and input pair, including combinations never observed in the application. An arithmetic fault in any pair disqualifies the table. Equal transition rows share storage. Each row uses 512 bytes, with a byte for the actual result and one for the following row per input. The table budget is one quarter of the host L1 data cache, clamped to 16 through 64 rows. A 48 KiB L1 therefore allows 24 rows. Transition sets that exceed the budget or fail the proof retain the ordered register loop and its arithmetic checks. The [byte state tests](../../compiler/tests/app/byte_states_test.go) check the planned loops on the host as well as their output prefixes.

### Stable intervals

A transition row can send a whole interval of input bytes to one result whose next row is the same. By induction, every prefix within that interval has this result, even if the entering state has a different number. The [AVX2 emitter](../../compiler/x64/recurrence.cpp) can therefore check 32 input bytes together. On success a scan writes 32 copies of the result and a fold only updates the state. On a mixed block it computes eight or nine ordered transitions before testing again. Below 32 bytes, a final chunk can still use the block table. The remaining bytes run one at a time.

The analysis allows intervals that wrap through 255. It selects at most two rows, each with a nonconstant transition covering at least 48 input values. Two intervals that differ by a single bit can share the check. For example, `A` through `Z` and `a` through `z` differ in bit 5. The compiler checks both original inputs for every accepted byte, then clears the differing bit in the loaded vector before testing the interval. Any miss resumes the ordered loop at the original position. `AVX2 stable intervals=` counts the emitted alternatives. Scalar builds omit the vector check. [Independent Go comparisons](../../compiler/tests/app/byte_states_test.go) verify every output byte and final state around the block boundaries.

### Blocks of input symbols

The [transition table](../../compiler/x64/state_pairs.hpp) groups two input bytes under the same symbol only when every state row emits exactly the same byte for both. Equal successor rows alone would lose scan prefixes. The compiler numbers the symbols and treats a block as a base-*n* number, where *n* is the alphabet size. It tries four, three and then two inputs. The block number must fit in one byte.

| Distinct symbols | Largest candidate | Example | `hapanta explain` detail |
| --- | --- | --- | --- |
| 2–4 | Four inputs | 4⁴ = 256 entries | `quadruple byte classes=` |
| 5–6 | Three inputs | 5³ = 125 entries | `triple byte classes=` |
| 7–16 | Two inputs | 7² = 49 entries | `paired byte classes=` |

The [planner](../../compiler/x64/state_pairs.hpp) skips alphabets outside this range. Even a block that fits in one byte can exceed the cache budget. The planner counts the existing table, symbol maps, seed table and block rows against one quarter of L1 data cache, bounded to 8–32 KiB. If a candidate is too large it tries the next shorter block. A scan can therefore select a shorter block than a fold over the same inputs.

The current state selects the row. Each input position has its own 256-byte table of place values. Adding these values selects one precomputed transition in the row. A fold stores the last state and its successor row. A scan stores all prefix states in order, followed by the successor row. A triple writes exactly three bytes. Checked operations that might fail anywhere keep their original evaluation order and failure sites.

The [emitter](../../compiler/x64/recurrence.cpp) processes nine bytes at a time for triples and eight for pairs or quadruples. It uses individual transitions on the tail. [Go comparisons](../../compiler/tests/app/byte_states_test.go) cover every symbol block at each supported width, both input rows, stationary seeds and partial chunks. [Table tests](../../compiler/tests/transition_blocks.cpp) decode every entry across changes in cache budget and state count.

## Repeat a calculation

The verb before `⍣`, its input type and the way its output is used determine the plan. The following examples illustrate three plans covered by the [iteration tests](../../compiler/tests/app/iterate_test.go).

```hapanta
Advance x∷f32 ← 0.25f32 + x
Raise x∷i32 ← x + 1i32

⎕ std.io.console.Print Advance⍣64 1f32‿3f32
⎕ std.io.console.Print Raise⍣64 ¯2i32‿3i32
⎕ std.io.console.Print +/ {⍵ + 3}⍣31 ⍳ 8192
```

* For `Advance`, adding a quarter 64 times can give a different answer from adding 16 once. The [x64 loop](../../compiler/x64/iterate.cpp) loads independent groups of cells, applies the graph to each group 64 times and writes each final result once. Every step still rounds. On a suitable AVX-512 host, up to eight registers hold successive groups. Spare registers can hold invariant coefficients. The generated plan says `register iteration`.
* For `Raise`, the sequence is monotone. If the total displacement fits in `i32`, one checked packed addition can establish success. Failure requires more information. With `2147483645i32‿2147483646i32` and three increments, both final additions overflow. Cell 1 fails on step 2, before cell 0 fails on step 3. The [failure path](../../runtime/core/advance.cpp) computes the number of safe steps per original cell, then reports the first cell at the earliest failing step. Wider displacements can still have legal results.
* For the exact range, the compiler first calculates `31 × 3`. Adding 93 to each item leaves a polynomial of degree one, so two samples suffice for the sum. The answer is `34312192`. More generally, repeated integer updates of the form `p × x` plus `q` compose by doubling. Two steps have scale `p × p` and offset `(p × q) + q`. The number of compositions grows logarithmically in the count. The cost of the large-integer arithmetic still depends on the number of digits. A fixed input can remain small even when computing the scale alone would be infeasible.

A pure step can sometimes reach its final result much earlier. The [scheduler](../../compiler/schedule/plan.cpp) can apply a constant clamp just once or reduce repeated sign flips to a single parity test. The proof has to cover the full expression. For example, `∣ ⍵ ⌊ 2f32` maps −5 to 5 on the first step, then to 2 on the next. Collapsing those two steps would be wrong.

For other pure floating updates of at least 512 steps, the [application runtime](../../runtime/core/iterate.cpp) splits each worker's input into tiles of at most 2 KiB. It compares all the bytes of a tile before and after a batch of steps. A match proves that repeating that interval leaves the same state, so only the remainder needs evaluation. This also handles cycles. The comparison distinguishes both signs of zero and preserves NaN encodings. The intervals grow to limit overhead on sequences that keep changing. A raw object caller gets the static count optimizations and the register loop. Adaptive cycle detection belongs to the application runtime.

For example, start at 0 in single precision and request 1,024 iterations. Halving the previous value and adding one eventually rounds to exactly 2. Another step then returns 2, so the remaining steps can be skipped. Adding a quarter instead changes the value at every step and ends at 256.

[Iteration analysis](../../compiler/semantics/iteration.cpp) requires a known monadic equation or a direct or aliased lambda. A scalar equation can lift a constant result over all cells. An anonymous verb receives its entire argument, so `{9}` produces one scalar and `{⍵ - ⍵}` keeps the argument's shape. The compiler checks that distinction before specializing. The affine proof accepts up to 32 instructions with signed 32-bit intermediate coefficients. This limit only affects optimization. Captured operands, overloaded equations, result laws, nonlinear exact updates and multi-operation checked maps retain normal invocation. [Independent tests](../../compiler/tests/app/iterate_test.go) cover these boundaries, partial vectors, large step counts and the original source locations.

## Preserve order while using SIMD

### Rows, columns and windows

In `+/@1 ×⍨ a - b`, each row needs the ordered sum of its squared differences. The [row emitter](../../compiler/x64/rows.cpp) loads a tile of consecutive columns from each input row, subtracts corresponding vectors and transposes the differences in registers. One lane now holds one row's running sum. Each instruction advances every lane by one column.

On the test processor a full tile is 16 × 16 for `f32` or 8 × 8 for `f64`. A short opening part of the first tile handles a column count that is not a multiple of the vector width. Every full load stays within its own row. Smaller groups use up to four independent scalar accumulators. The same mechanism covers a single input, two matrices, a named coefficient vector shared across rows and a matrix times a single column. [Reference tests](../../compiler/tests/app/cross_test.go) round each operation independently.

For a leading-axis fold the [axis emitter](../../compiler/x64/axis.cpp) can keep several column sums in registers or stream one row at a time. A [named projection](../../runtime/core/project.cpp) can reuse a scalar or contiguous span without expanding a lower-rank array. A changed axis name, an empty extent and a length mismatch retain their distinct meanings.

Very short rows can make the call for each row more expensive than the arithmetic. For `b + x × s` with `x[row,col]`, `s[row]` and `b[col]`, a [small buffer](../../runtime/core/project_tile.hpp) can align several rows' worth of factors with the contiguous cells of `x`. An alternative pointwise kernel processes them together. The runtime checks for at least 32 spans, each at most 64 bytes, and contiguous varying dimensions. Each worker uses at most 2 KiB per projected operand. A one-element row sum can use the same path. Longer reductions retain their accumulation order. [Shape checks](../../compiler/tests/app/combinations_test.go) preserve the original pair of operands and source position even when the kernel changes their register order.

For `(+/)⌺3 x` the full-width path reuses five input packs to produce four packs of overlapping windows. A dynamic width still permits adjacent windows in independent lanes. Floating windows cost work proportional to the width because subtracting an expired value would change rounding. Other reducers allow different algorithms.

- Minimum and maximum keep a queue of unexpired candidates. NaNs expire with their input positions. Opposite zeros retain the appropriate sign.
- Exact sums remove the expired term and add the next. Boolean reductions track the count or parity of true entries.
- Checked `i32` sums prove that **every prefix** of the window fits. When a magnitude bound is inconclusive, ordered extrema of prefix sums track the range. On a failure the [window routine](../../runtime/array/window.cpp) replays the first offending window for the source diagnostic.

### Two orders of addition

`+/ x` keeps one ordered chain per output. `+/₂ x` defines an adjacent-pair tree. For five terms the second answer is `((a+b)+(c+d))+e`. An odd tail advances unchanged and a singleton keeps its sign, including negative zero.

The [tree emitter](../../compiler/x64/tree.hpp) uses a register shuffle network for suitable producers on AVX-512F with VL. The [scheduler](../../runtime/core/tree.hpp) can divide large floating trees into power-of-two subtrees and apply the same odd-tail rule to their roots. It can change the number of workers without changing the tree. A filtered pairwise sum uses a bounded staging buffer and carries completed subtrees forward as matching values arrive. Ordinary multiplication and addition remain separate. The [single-round sum and product](../specification/08-numbers.md#single-round-sums-and-products) has a separate contract.

### Checked arithmetic and failures

Consider the following [program](../../compiler/tests/regression/pipe_order.hap).

```hapanta
"sum" Work x∷i32[·] ←
    shifted ← x + 1i32
    scaled ← shifted × 2i32
    +/ scaled
```

An overflow in the last element of `shifted` must precede an overflow in the first element of `scaled`. Computing each entire row of the pipeline and returning at the first fault would get that wrong. The [chain pass](../../compiler/transform/checked.cpp) records both operation order and source sites. The [runtime](../../runtime/core/chain.cpp) treats a later operation's fault as provisional while an earlier operation could still fail. A sum needs only a bounded block of mapped values. A scan can write its own destination. The [fault suite](../../compiler/tests/app/pipe_test.go) compares error text and indices with the unoptimized program.

The [packed integer emitter](../../compiler/x64/checked_pack.hpp) validates 16 lanes together on a suitable host. Multiplication forms signed 64-bit products for even and odd lanes. A range check precedes committing the low halves. Addition, subtraction and negation use sign tests. Absolute value checks the one unrepresentable result. The [prefix emitter](../../compiler/x64/checked_block.hpp) can prove a whole sum block safe from simple bounds. It also checks intermediate prefixes directly when cancellation makes the bound too conservative. A failed pack is replayed to locate the first offending source cell.

### Matrix products

The [matrix emitter](../../compiler/x64/matrix.cpp) assigns lanes to independent output columns. The wide path shares up to five packs of right-hand values among three output rows. Short final blocks use masking or a narrower vector that ends within the row. The [runtime](../../runtime/core/panels.hpp) can pack bands of the right matrix for reuse across row blocks. It considers the dimensions, the local L2 size and available workers. For `a +.× ⍉ b` it can pack the needed transpose as it goes. For a self-product, [Gram scheduling](../../runtime/core/gram.hpp) can reflect completed off-diagonal blocks across the diagonal.

On an SSE2 or AVX target a [separate routine](../../compiler/x64/narrow.cpp) uses three rows of three packs or two rows of four packs. This covers any height of at least two without leaving a single row. Four rows use two pairs. For rows just over three packs, using a pair can cover every column in one traversal of the contracted dimension. The right edge can repeat some complete cells with the same operands in the same order. No pack crosses a row boundary. A matrix-vector product or a row shorter than a pack goes directly through the smaller routine.

The larger register set has a cost. Windows requires the caller's XMM6 through XMM15 values to survive a call. The [x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) permits the upper halves of the corresponding YMM registers to change. Hapanta saves and restores just the eight 128-bit registers it uses in that range and emits [unwind information](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170) for each save.

An integer matrix product has a separate proof. For inner length `k > 0` and maximum absolute input values `A` and `B`, the [guard](../../runtime/array/bounded.cpp) requires `A × B ≤ ⌊2147483647 ÷ k⌋`. This protects every product and prefix. For `ℤ`, both inputs must additionally fit the packed representation. When the test is inconclusive, the program uses its normal checked or exact path, preserving the original overflow site or a result wider than a machine word. On AVX2 the same panel schedule also shares integer loads across rows. The unguarded machine routine is private.

## Arithmetic and allocation

- If a floating expression needs stack slots, the [scheduler](../../compiler/schedule/plan.cpp) tries evaluating the inputs with higher register demand first. It runs the allocator on both orders and switches only when the alternative needs fewer slots. The operations on each value, the order of the two operands and the number of roundings stay fixed. A `saved-spills` entry in `--verbose` reports the difference in slot count. [Allocation tests](../../compiler/tests/invariants.cpp) track the last live value at every register and spill location.
- The [arithmetic pass](../../compiler/transform/arithmetic.cpp) simplifies a floating division by a constant power of two only when its reciprocal is representable as a normal value. It preserves the language's NaNs and signed zeros in minimum and maximum. The [timed and checked cases](../../compiler/tests/kernels.hap) include both positive and negative scales. General division retains the hardware divide.
- [Exact products](../../runtime/core/magnitude.cpp) use 64-bit limbs for intermediate work, a short schoolbook path and [Karatsuba multiplication](https://gmplib.org/manual/Karatsuba-Multiplication.html) for sufficiently large comparable operands. The [exact arithmetic implementation](../../runtime/core/exact.cpp) uses normalized long division and a separate one-word path for integers. For rationals it cancels shared factors before multiplying large operands. Exact dot products use [separate positive and negative accumulators](../../runtime/core/accumulator.hpp), with a wide fallback.
- [Factorial and choose](../../runtime/core/combinatorics.cpp) use products balanced by operand count. Large dense binomial coefficients can subtract the [prime valuations of factorials](https://en.wikipedia.org/wiki/Legendre%27s_formula) and multiply the resulting prime powers. The odd-number table is bounded at 4 MiB. Sparse requests use a shorter falling product.
- [Equation dispatch](../../runtime/core/call.cpp) indexes suitable text literal patterns. An element-wise call can reuse the result of a matching literal body. [Inlining](../../compiler/semantics/inline.cpp) of small exact equations can expose a whole polynomial in a caller. Captures used by the body, overloads, effects and unsupported form obligations prevent this specialization.
- [Storage planning](../../compiler/transform/storage.cpp) marks the final use of each local handle. A two-input map can reuse the left or right input without changing the order of subtraction or division. Three-input maps can use any full-sized final input. A named projection can reuse its full frame. The [IR verifier](../../compiler/ir/verify.cpp) checks the handle transfer. The runtime checks the actual shape and rejects writes to shared payloads. [Storage tests](../../compiler/tests/regression/storage.hap) keep copies alive through records, aliases and closures.

## The destination changes the plan

The local [probe](../../include/hapanta/detail/probe.hpp) supplies the common instruction set of the allowed processors, operating system support, affinity, visible cores and cache hints. The compiler emits an object with the necessary capabilities and a local receipt. The [COFF writer](../../compiler/object/coff.cpp) supports 64-byte alignment for vector data. The [Windows x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170) determines which registers generated code may overwrite. See the [object interface](../guides/embedding.md) for raw callers.

For a small arithmetic map such as `×⍨ x + y`, the [store schedule](../../compiler/x64/stream.cpp) can hold 16 results of 64 bytes each in separate registers before writing the first one. This requires AVX-512F and VL, two input streams, no spills and at least 2 KiB per buffer. For mixed offsets with any pointer unaligned at 32 bytes, the minimum rises to 4 KiB. It budgets a third of the smallest reported L1 data cache per stream, capped at 32 KiB. Larger arrays retain the ordinary loop and its narrower option for mixed alignments.

A fresh, sufficiently large output can use [streaming stores](../../compiler/x64/stream.cpp). A short prefix aligns the destination, groups of four packs write complete cache lines, and a [store fence](https://www.felixcloutier.com/x86/sfence) precedes publication. In-place maps keep ordinary stores. Whole-job size provides a cache hint for parallel work. The machine code still checks the local span before using any wide accesses. A worker cannot extend its read or write bounds using that hint.

The compiler's thresholds are heuristics measured on one processor. Test other processors with the same source, inputs and timing policy. To isolate one factor at a time, compare `--max256`, `--sse2`, `--scalar`, `--no-opt` or `--keep-temporaries`, and run a separate process with `$env:HAPANTA_WORKERS = "1"`. When [comparing saved runs](../../tools/benchmarker/README.md#compare-saved-runs), keep the workload and measurement settings fixed.
