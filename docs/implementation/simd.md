# SIMD and array optimization

[Architecture](README.md) · [Typed program](compiler.md) · [Floating arithmetic](../specification/08-numbers.md#floating-arithmetic) · [Host inspection](host.md) · [Custom backend](backend.md)

**Choose an independent logical axis, then choose a machine width.** SIMD means that one instruction processes several data lanes. The language tells us which results may advance together. The target tells us how many lanes are useful. A programmer should never have to put `AVX2`, a register type or a fixed lane count in a business equation.

For a numerical change, check the relevant arithmetic rules first. Compare [floating point](#floating-point), [checked machine integers](#checked-machine-integers) and [exact integers](#exact-integers) before [choosing destination instructions](#selecting-instructions-on-the-destination).

## The projection, lane by lane

```hapanta
a∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b
```

Suppose one output row has 19 columns and three terms. The following is one possible native schedule for eight lanes.

```text
Column         0  1  2  3  4  5  6  7     8  9 10 11 12 13 14 15    16 17 18
Group          └─────── pack 0 ─────┘     └─────── pack 1 ─────┘    └─ tail ┘

Within pack 0       lane 0          lane 1                    lane 7
k = 0          a[0] × b[0,0]   a[0] × b[0,1]      …      a[0] × b[0,7]
k = 1          + rounded term  + rounded term      …      + rounded term
k = 2          + rounded term  + rounded term      …      + rounded term
store              out[0]          out[1]                     out[7]
```

For a fixed row, load one left value, repeat it in the lanes, load consecutive values from the right matrix, multiply, and then add to the corresponding accumulators. Each lane owns its answer. There is no horizontal sum that could change the order within a column. The next pack starts at column 8. The scalar tail starts at column 16. The [projection cases](../../compiler/tests/regression/numerics.hap) cover a shared right matrix, empty columns and an empty contraction. The [current backend](../../compiler/x64/matrix.cpp) emits ordered contractions from Hapanta source. A [three-row schedule](../../compiler/x64/panel.hpp) also shares right-hand loads across the rows and uses a masked final vector where the CPU and ABI allow it. The compiler recognizes `x +.× ⍉ x` for a floating matrix. It can reuse this kernel for [symmetric blocks](../../runtime/core/gram.hpp) and skip one of each pair of off-diagonal products.

- With no output columns, perform no loads or stores. With no terms and nonzero output length, fill the required sum identities. A singleton returns its product, including a possible negative zero.
- With a noncontiguous column axis, compare a strided loop, packing a reusable panel and choosing another independent axis. The result order stays logical.
- With few columns and many independent rows it may be better to use a different loop order, a small fixed-width path or a scalar loop. Machine width is a ceiling.
- With a shared right matrix, blocking several output rows together can amortize loads of the same right panel. Increasing `k` tiles must preserve the carry from each prior tile. A new partial sum per tile would change the fold.

Use the [local kernel report](#inspect-a-local-schedule) to identify the actual lane count and row reuse. When comparing schedules, keep the arithmetic and input layout fixed. Cache blocking and register pressure can outweigh the effect of a wider pack.

## A schedule must pass two tests

### Legality

Before changing a loop, establish all of the following.

1. The affected iterations are independent or the schedule preserves their dependence order. Identify carried state explicitly for folds, scans and updates.
2. Numeric semantics, including intermediate precision, overflow and the distinction between an empty and a nonempty fold, remain valid.
3. Data-dependent guards still protect invalid operations. Untaken branches issue no request, report no fault and perform no invalid access.
4. Every lane accesses a valid span. Alignment assertions follow from the base and the view offset. An allocation aligned to 64 bytes does not make a one-element slice 64-byte aligned.
5. The destination cannot overwrite a future input or an older observable value. Read-only arguments may alias each other. A zero-stride broadcast is a read mapping, never a set of independent writable elements.
6. The result order, first reported fault, source location, divergence and effect sequence match the [typed semantics](compiler.md#preserving-what-a-reader-sees). If unsure, retain the conservative compiled path.

### Profitability

For each legal loop order, estimate useful packed operations, contiguous bytes, gather or shuffle cost, live vectors, remainder work, branch behavior, packing cost and reuse across outer axes. Compare the total including dispatch and allocation with a scalar plan. For tiny inputs a single direct scalar call may win. For large streaming maps memory traffic can dominate. A wider vector or extra threads cannot remove the need to read the input.

Prefer an inner loop with unit-stride writes and unit- or zero-stride reads. Consider a runtime stride test when the common case is contiguous and the generic case is expensive. Move the test outside the loop. Never pay an alignment check, a method search or a feature probe per element. A target-specific cost model should be calibrated on representative workloads. Fixed thresholds have no authority without measurements.

## What to do with common APL phrases

| Source operation | Candidate schedule | Constraint that can rule it out |
| --- | --- | --- |
| `x × y + z` | One elementwise loop, intermediate in registers | Evaluate `y + z` first. Preserve checked faults and separate rounding. |
| `+/@item Cost cart` | Fuse field projection, multiplication and reduction | Retaining or exposing the itemized result changes the storage requirement. |
| `+/ xs` on floats | Vectorize independent outputs or use an ordered scalar recurrence | Arbitrary reduction across lanes changes results. |
| `+/₂ xs` | Combine the specified adjacent pairs at each tree level | Carry an odd final element unchanged. Never insert padding as extra arithmetic. |
| `+\ xs` | Ordered carry along the scanned dimension, SIMD across other dimensions | Every prefix is observable. A changed grouping needs separate proof. |
| `xs[xs > 0]` | Predicate masks, counts, prefix offsets and stable writes | Unknown result count, stable order and checked allocation size |
| `xs[indices]` | Gather or scalar load sequence | Validate indices and preserve which invalid index is reported first. |
| `F⌾View root` | Reuse a unique, dead input or transform into new storage | Repeated destinations, live aliases, possible fault after mutation |
| `3 std.array.Windows xs` | Derive the logical offset `start + offset` | A consumer that retains the windows may need actual storage. |
| `⍋ xs` | Stable permutation, specialized by scalar form | Equal keys retain input order. Changing tie order changes subsequent gathers. |
| `⎕ Commit edit` | One native request on the chosen path | No implicit map, retry or speculative execution |

## Optimizing a library without recognizing its name

Consider a three-sample moving sum. The [array library](../../compiler/tests/regression/workspace/arrays/array.hap) builds window indices with an outer sum, gathers from the input, then reshapes the result. A caller wants just one number for each starting position.

```hapanta
Moving xs∷f32[·] ← +/@1 3 std.array.Windows xs
Moving 2f32‿4f32‿6f32‿8f32             ⍝ 12f32‿18f32
Moving f32[10]                         ⍝ f32[8]
```

Assume a matching checked body is available to the build. Follow the operations inside that body, even if a different author publishes it under another name.

| Step | Derived fact |
| --- | --- |
| Bind the width | For an input of length `n`, there are `r = max(0, n − 2)` complete windows. The result cell of `Windows` has shape `[r,3]`. |
| Compose the coordinate maps | The outer sum at `(i,t)` is `i + t`. Listing and reshaping use the same order. The gathered element is `xs[i+t]`. |
| Check each access | For `r > 0`, the largest input index is `(r − 1) + 2 = n − 1`. For `r = 0` no input is visited. |
| Follow the only consumer | The fold removes positional axis 1. Its result at `i` is `(xs[i] + xs[i+1]) + xs[i+2]` with two separate roundings. |
| Select the independent axis | Different starts share read-only samples. Each writes one distinct answer. A pack of starts can load three overlapping contiguous vectors. |

For ten samples, one eight-lane pack reads spans 0–7, 1–8 and 2–9. No load uses index 10. For eleven samples, one additional scalar answer reads positions 8, 9 and 10. A length of two returns an empty `f32` vector. The calculation needs neither a table of indices nor a physical matrix of windows when the intermediate values do not escape. General shape and allocation limits still apply.

An incremental running sum that subtracts the old sample and adds the new one can round differently. That route needs a separate numerical contract. With only the public interface available during optimization, the consumer can still call the locally compiled window producer and reduce its result. The public shape law alone does not establish which elements the producer returns. It cannot authorize this fusion.

The [window matcher](../../compiler/transform/window.cpp) implements this transformation for a particular checked producer structure and a literal width from 1 to 64. The [package tests](../../compiler/tests/app/diagnostics_test.go) rename the producer and separately change its body. Renaming preserves specialization. Changing the gather invalidates it.

## Validating a UTF-8 prefix

A byte map sometimes proves a whole result is valid text at build time. For the other inputs, a [generated AVX2 leaf](../../compiler/x64/value_utf8.cpp) can validate a prefix of a borrowed byte vector. The compiler shares one leaf among the participating value methods. HAC selects it only when the chosen machine supports the instructions. The plan reports `AVX2 UTF-8 prefixes`.

The loop checks 32 starting positions at a time. When the high bits are all zero the whole block is ASCII. Otherwise three masks identify bytes beginning with `11`, `111` and `1111`. Shifting those masks by one, two and three positions and taking their union predicts the positions of all required continuations. The prediction must agree exactly with the positions of bytes starting with `10`.

Three small tables test the high and low halves of a lead byte and the high half of its successor. Their common bits reject illegal leads, overlong encodings, surrogates and values above U+10FFFF. The loop requires 33 available bytes before loading either 32-byte window. If a sequence crosses the block boundary the next check starts at its lead. On any failure the [ordinary decoder](../../runtime/values/utf8.hpp) resumes at the start of the unconfirmed block. This preserves the first failing byte offset and handles the short suffix without padding.

## One grouping calculation for four results

The new glyphs can let a developer ask for several related results without designing a data structure for the target computer.

```hapanta
keys∷text[·] Summarize amounts∷ℤ[·] ⇐
    totals ← keys (+/)⌸ amounts
    ⟨names: ∪ keys, group: ⊐ keys, prior: ⊒ keys, totals: totals⟩

"Bo"‿"Ada"‿"Bo"‿"Cy"‿"Bo" Summarize 7‿10‿¯2‿5‿3
⍝ ⟨names: "Bo"‿"Ada"‿"Cy", group: 0‿1‿0‿2‿0, prior: 0‿0‿1‿0‿2, totals: 8‿10‿5⟩
```

The checked program first establishes equal lengths `n`. A call to `Summarize` returns **one record**. Its `group` and `prior` vectors have length `n`. The length `g` of `names` and `totals` is the same unknown number of distinct keys, with `0 ≤ g ≤ n`. A public positional form may express less than these internal facts. The compiler can reuse the relationship because both outputs derive from the same immutable vector with the same whole-item match and encounter order. Two unrelated vectors with the same form would give no such evidence.

| Arrival | Key | Group | Earlier in that group | New running total |
| ---: | --- | ---: | ---: | ---: |
| 0 | Bo | 0 | 0 | 7 |
| 1 | Ada | 1 | 0 | 10 |
| 2 | Bo | 0 | 1 | 5 |
| 3 | Cy | 2 | 0 | 5 |
| 4 | Bo | 0 | 2 | 8 |

A serial plan walks the keys once. At the first appearance of a key, append the key and allocate its count and accumulator. For each arrival, write its group number and current count, increment that count, then combine the amount with the group's accumulator. The exact integer sum permits this interleaving. The plan never needs a boxed array for each customer. When a caller asks only for totals, it can also omit the two per-arrival vectors and the returned name list.

### Decisions that depend on the machine

- For a related equation on small bounded integer keys a direct table can win if its complete working set fits the local budget. Include the group identifiers, counters, accumulators and initialization cost. A direct table covering every possible text key is impossible.
- For text, compare a compact hash index with a plan that orders references and then renumbers groups by their first input position. Hash equality still requires whole-item match. Vector instructions can compare chunks of candidate data. The physical bucket number is never the public group number.
- Two vector lanes can land on the same customer. An ordinary parallel scatter could lose an update. Resolve duplicates in logical order or use a scalar update for the conflicting lanes. The first implementation can vectorize independent loads and comparisons while keeping the state update serial.
- A parallel version can divide the input into consecutive blocks. Compute per-block counts and first positions for each key. Assign final group numbers by minimum global position. Add the counts from earlier blocks to each block's local prior counts. Carry exact totals across blocks. Reject a partition whose private tables or merge costs exceed the installation's resources.

For an ordered floating fold, a subtotal per block may change rounding. Parallelize across distinct groups or keep the ordered carry. A checked integer fold with a possible fault must respect **group order before offset within a group**. For an arbitrary operand, use the general grouping operation unless its behavior permits a stronger transformation. A fused schedule cannot change the first failure, skip a divergent call or turn an unavailable memory bound into an unchecked write.

The reconstruction laws `(∪ keys)[⊐ keys] ≡ keys` and `(group, prior)` locating each original item make useful independent tests. Compare all short input sequences over three keys through length eight, including the empty input. This gives 9,841 distinct key sequences. Add inputs with highly uneven group sizes, equal-looking floating keys and repeated keys in the same vector pack. Treat the four-result schedule as a design exercise. The [grouped report transformations](optimizations.md#grouped-reports-and-encoders) describe which combinations the compiler recognizes.

## Floating point

The standard profile rounds each `f32` or `f64` primitive to its own type, nearest with ties to even. Preserve signed zero and gradual underflow. Arithmetic status flags are unobservable by ordinary Hapanta code. Keep hardware exceptions masked for these operations. The runtime establishes the required environment for every worker and restores a caller's environment at foreign boundaries. If the required environment is unavailable, choose a conforming implementation or reject that target/profile.

On a local AVX2 target, a contiguous `∑` over binary32 or binary64 values can use [scaled exact terms](optimizations.md#one-final-rounding-for-a-complete-line). The compiler emits a separate routine for a sum and a dot product when both occur. Each invocation verifies the scale and the bound on intermediate values. The general accumulator remains available for each individual line.

Ordinary multiply followed by addition is two operations. A fused multiply-add can give a different answer. For single precision, let the current accumulator be −1, and multiply `1 + 2⁻²³` by `1 − 2⁻²³`. The separately rounded product is 1, so the sum is zero. A fused operation yields −2⁻⁴⁶. The [rounding test](../../compiler/tests/regression/numerics.hap) uses `std.math.number.Fma` to request the fused result explicitly. The Hapanta definition uses a two-term `∑` contraction. The [compiler](../../compiler/transform/rounded.hpp) can select an FMA instruction for any proved equivalent typed expression when the local CPU admits it. Otherwise the [exact accumulator](../../runtime/core/dyadic_sum.hpp) preserves the rounding point. An ordinary multiply followed by addition must keep the intermediate rounding on every target.

Ordered addition, a fixed pair tree and an exact sum have different meanings. The [custom selector](backend.md#machine-pipeline) must preserve those distinctions, signed zero, special values and every required rounding point. Reassociation, contraction and reciprocal substitution need separate proofs. A source location and numeric operation survive until the instruction choice is verified.

The projection fixture covers finite values. The [native differential tests](../../compiler/tests/native/differential.cpp) cover special values, aliases, guard pages, masks and scalar remainders. The [comparison rules](../specification/09-comparison.md) and [numeric conversions](../specification/08-numbers.md) determine NaN ordering, signed zeros and checked integer conversion. Target minimum, maximum or conversion instructions might make a different choice. Use explicit corrections, a library call or a conservative path when the instruction alone cannot meet the contract. These cases still need their own tests.

### Guarded scalar equations

A typed `f32` or `f64` equation can choose a result with an ordered list of guards. The [expression pass](../../compiler/transform/kernel.cpp) follows the lexical definitions of typed helpers. It admits the six comparisons, `¬`, `∧` and `∨` when every expression on every path consists of non-trapping floating operations. It leaves indexing, checked integer arithmetic, dynamic calls and effects in the original equation.

Each lane selects the first matching result. The [emitter](../../compiler/x64/kernel.cpp) uses comparisons and bit selection so an inactive NaN cannot contaminate the chosen value. A comparison involving a NaN is true only for `≠`. On AVX-512, `k1` protects the last partial vector and `k2` holds the current predicate. SSE2 and AVX use full-width lane masks. A form query or empty frame uses a [concrete scalar result law](../specification/19-laws.md#attaching-a-result-law) when available. Otherwise the original equation determines its result or reports a guard without a concrete truth value.

The [float guard tests](../../compiler/tests/app/guards_test.go) compare raw bits at both widths, exercise all tail lengths through 33 cells and check the error against the same source with `--no-opt`.

### When only some cells need a general algorithm

An equation with a matching scalar result law can have a leading guard whose result needs indexing, arbitrary precision or other general operations. The compiler first tries to vectorize the entire equation. If the leading result prevents that, it can still compile the predicate and all remaining paths. The original equation remains available at the same lexical scope. This transformation is limited to pure scalar equations and private map results.

The vector loop writes a particular [quiet NaN](../../common/map_guard.hpp) for each cell taking the leading exit. No operation can consume a temporary marker. After the workers finish, the [caller](../../runtime/core/call.cpp) runs the full equation for each marked position in logical order, checks its law and writes the actual result there. A genuine result with those bits takes the same scalar path once. The replacement value is final even if it is itself a NaN. No bit pattern is reserved in the language. This costs a scan of the output and works best when exceptional cells are rare.

Look for `ordered guard replay` in `explain`. The [Go tests](../../compiler/tests/app/guard_replay_test.go) cover both widths, real marker-shaped NaNs, a matrix, empty inputs, failed indexing and result law violations.

### Rounding and floating representations

The host profile can authorize packed `⌊` and `⌈` with an explicit rounding direction. For typed scalar cells, the [word analysis](../../compiler/transform/float_words.hpp) keeps same-width `u32` or `u64` encodings in the floating registers. It tracks the bits that may be set through bitwise intersection and union. Multiplication by a power of two becomes a left shift only when the possible bits prove the entire checked product fits. Widening, taking the floor of division by an exact positive power of two and packing back becomes a logical right shift. An unsigned input guarantees that this quotient always fits.

The [tests](../../compiler/tests/app/float_fields_test.go) compare both widths by raw bits, including signed zeros and NaN payloads, and require the original failure on an unchecked high bit. These schedules require an AVX2-capable profile with vector execution enabled. Ordinary equations retain the source path under a lower ceiling.

## Checked machine integers

Use an overflow-producing operation, not a promise that overflow cannot happen. For packed `i32` addition, compute the candidate sums and a mask of bad lanes. On a nonzero mask, select the least **logical** coordinate. Factor in the base index, the lane mapping, and the coordinate of the outer cell. The smallest physical lane number is correct only when lanes follow logical order. The [checked x64 emitter](../../compiler/x64/checked.cpp) handles contiguous packs in ascending index order.

If one vector fails, discard the private scratch result. If several tasks fail, choose the earliest source-ordered fault deterministically. Finishing first in wall time confers no priority. A shortcut that aborts other tasks must still allow all earlier positions to establish whether they failed. The first implementation can keep potentially failing work serial until this property is demonstrated.

A fused region can have more than one failure mask. Retain the [original nesting of cells and statements](compiler.md#fault-order-follows-the-cell-boundary). A second-step error in the first pack may need to wait for a first-step error in the last pack. The [application fault tests](../../compiler/tests/app/faults_test.go) compare both orders using identical arithmetic.

Guard the problematic path **before** an operation that is invalid at the target IR level. Integer division by zero and the signed minimum divided by −1 need explicit handling. A blend that discards an already invalid instruction is too late. For a partially active pack use safe replacement operands, genuinely masked operations with the required semantics or scalar cleanup. Never read beyond a valid input merely because unwanted lanes will later be ignored.

## Exact integers

The [orders example](../../compiler/tests/regression/workspace/orders/price.hap) uses `ℤ` throughout. Treating every purchase as a machine integer without a proof would be a semantic bug.

Suppose a checked ingestion step establishes `|qty| ≤ 1,000`, `|cents| ≤ 1,000,000` and at most 10,000 items per order. The absolute product is at most 1,000,000,000. Every partial sum is bounded by 10,000,000,000,000 using the sum of absolute bounds. Products can fit signed 32 bits and must be widened **before** accumulation into signed 64 bits. The mathematical answer remains `ℤ`. The numbers are an illustrative proof, never inferred from the small README fixture.

Without such bounds, first provide a correct native arbitrary-precision path. Later a pure kernel may optimistically compute a checked narrow result into private storage. On representation overflow, repeat a safe region from its original inputs with wider or arbitrary-precision values. The user gets the mathematical result. Replay requires isolation from effects, externally visible mutation, changed fault priority and unrepeatable reads. A checked `i32` call must report its overflow instead of using this recovery rule.

For exact `ℚ`, keep numerator and denominator exact, enforce a nonzero denominator and a canonical sign. Wider temporary values can be required even when the final answer is small. A floating approximation cannot stand in for an exact intermediate.

## Selecting instructions on the destination

The [local build](host.md) observes the effective machine before deciding which instructions to emit. A published HIR file preserves the computation for local compilation. At execution time a small or strided input may still select among loops built for that one machine.

| Eligible feature | Example useful width | Status and choice |
| --- | --- | --- |
| x86-64 SSE and SSE2 | Four `f32` values per packed SSE instruction | Narrow local path. Exercised independently with a test-only feature restriction. |
| x86-64 AVX | Eight `f32` values per 256-bit instruction | The [matrix emitter](../../compiler/x64/matrix.cpp) uses AVX for eligible floating-point contractions. It requires AVX2 for the corresponding 256-bit integer operations. |
| x86-64 AVX2 | Eight `i32` values for many integer operations | The [checked emitter](../../compiler/x64/checked.cpp) combines an integer operation with overflow detection. |
| x86-64 FMA | Scalar and packed forms | Independent feature. Only select for a source operation that permits the single rounding. |
| x86-64 with relevant AVX-512 subsets | Up to sixteen `f32` values per 512-bit instruction | The [matrix emitter](../../compiler/x64/matrix.cpp) checks AVX-512F for wide lanes. Its panel schedule also checks AVX-512VL. Compare narrower paths on the same host. |
| Arm64 Advanced SIMD | Four `f32` values per 128-bit register | The [Apple Silicon backend](../../compiler/arm64/kernel.cpp) emits NEON for supported kernels, including maps and ordered windows. See [macOS coverage](macos.md). |
| Arm64 SVE | Runtime vector length and predicate | Outside the current targets. A scalable schedule would use the active vector length and predicate the final pack. |

There is no general application bundle with a CPU dispatch table for machines elsewhere. Prefer one legal instruction set per local execution domain. Hardware support is checked before entry. Shape, alignment and layout checks stay outside inner loops when possible. A test may restrict the available feature set and rebuild locally. It cannot enable an unsupported instruction.

For x86, account for the operating system's enabled vector state as described in [Intel's architecture manual](https://cdrdv2-public.intel.com/843827/253665-sdm-vol-1-dec-24.pdf). The [Windows probe](../../include/hapanta/detail/probe.hpp) combines per-CPU inspection with [IsProcessorFeaturePresent](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-isprocessorfeaturepresent). On Linux Arm64, [the kernel's SVE interface](https://docs.kernel.org/arch/arm64/sve.html) specifies detection and thread vector length. Keep target decisions out of package identities and source-level overload selection.

## Parallel work and accelerators

Use three independent decisions. First determine which mathematical results can proceed together. Next decide how to group them in registers. Finally decide whether dividing the remaining frame among workers pays for scheduling, synchronization and memory traffic.

The [runtime](../../runtime/platform/work.cpp) can distribute independent pieces of work. For a matrix, disjoint ranges of output rows allow workers to share inputs without competing for an output location. Ordered reductions and the first visible fault must remain correct across task boundaries. A profitable SIMD loop can still be too short to divide among workers.

A [GPU placement mark](gpu.md) makes a supported region a candidate for device execution. Keep the CPU implementation and account for the local adapter, transfers and synchronization. Use the [placement rules](gpu.md#when-does-a-marked-call-use-the-gpu) to interpret which path ran. An ordinary unmarked matrix contraction does not move to a GPU just because it has independent columns.

## Inspect a local schedule

Save the `Project` equation above as `project.hap`. On Windows x64, compile it twice on the same machine.

```powershell
hapanta kernels project.hap --ir -o project.obj
hapanta kernels project.hap --max256 -o project-limited.obj
```

Look for `hapanta_Project` and `matrix.ordered` in the first report. For example, on a machine where the normal build used AVX-512, both reports preserved `ordered k`.

| Local setting | Column lanes | Reuse and tail |
| --- | --- | --- |
| Detected features | 16 | Three rows, masked tail, tile of 80 |
| `--max256` | 8 | Two or three rows, final pack at the row edge, tile of 32 |

The ceiling restricts this build to capabilities already available on the host. A machine without the wider instructions may report the same schedule twice. For an example of checking actual instructions, see the [object disassembly](backend.md#from-one-expression-to-bytes).

Report selected local schedules, generated instructions and measured performance separately. A proposed schedule can be correct and still be slower. Use the [measurement protocol](../../tools/benchmarker/README.md#measurement-protocol) to keep the workload and timing conditions comparable.
