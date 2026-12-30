# Join batches and analyze incomplete series

[Library](../../README.md) · [Guides](../README.md) · [std.array](../../modules.md#array) · [Core packages](../../packages.md#core)

Use these pure operations for ordered fragments, exact totals and missing observations. The caller chooses how to handle gaps, segment starts and boundaries.

See the [array contracts](../../catalog/arrays.md#selection-shape-and-axes). <!-- checkout -->

## Report sensor totals without losing missing readings

A missing reading contributes zero to this report. Keep the validity flags so a measured zero and a gap remain distinguishable. Reflecting the boundary uses the next reading as the left neighbor of the first.

```hapanta
"Reassemble a sensor stream and restart the total after maintenance" ⊨
    first ← (250u8‿10u8)@[sample]
    second ← (99u8‿0u8‿7u8)@[sample]
    data ← std.array.Concat (⊂ first)‿(⊂ second)
    seen ← (true‿true‿false‿true‿true)@[sample]
    readings ← std.array.mask.WithMask ⟨items: data, valid: seen⟩
    seen ≡ std.array.mask.Valid readings
    x ← readings std.array.mask.Coalesce 0u8
    reset ← (false‿false‿false‿true‿false)@[sample]
    (260‿10‿0‿7)@[sample] ≡ 2 std.array.RollingSum x
    (250‿260‿260‿0‿7)@[sample] ≡ reset std.array.SegmentedSum x
    grid ← std.array.Neighborhoods ⟨items: x, radius: 1, mode: "reflect"⟩
    10u8‿250u8‿10u8 ≡ grid[0]
```

An unavailable sample and a defective batch require different handling. A flag vector labelled `channel` cannot be paired with the `sample` axis. The constructor rejects the mismatch.

## Reconcile balances across billing periods

This ledger uses exact fractions. It excludes unposted adjustments from running totals, keeps a separate count of posted entries and clamps the ends of the balance series when displaying adjacent balances.

```hapanta
"Carry exact balances across an empty batch" ⊨
    amounts ← 1r3‿2r3
    later ← ¯1r2‿7r5
    rows ← std.array.Concat (⊂ amounts)‿(⊂ 0 ↑ amounts)‿(⊂ later)
    ledger ← std.array.mask.WithMask ⟨items: rows, valid: true‿true‿true‿false⟩
    3 = ≢ ⍸ std.array.mask.Valid ledger
    posted ← ledger std.array.mask.Coalesce 0r1
    balance ← true‿false‿true‿false std.array.SegmentedSum posted
    1r3‿1r1‿¯1r2‿¯1r2 ≡ balance
    1r1‿1r6‿¯1r2 ≡ 2 std.array.RollingSum posted
    0 = ≢ 5 std.array.RollingSum posted
    neighbors ← std.array.Neighborhoods ⟨items: balance, radius: 1, mode: "clamp"⟩
    1r3‿1r3‿1r1 ≡ neighbors[0]
```

A width greater than the period length gives no complete totals. A zero width is a contract error. Use `std.array.Windows` for empty boundary rows or the window operator to compute another statistic per complete window.

See the [window operator specification](../../../specification/21-reduction.md#complete-windows). <!-- checkout -->

## Check the invariants and cost

These arguments count scalar operations. Arithmetic on large integers and rational numerators or denominators can take more time and space per operation.

| Operation | Argument | Cost |
| --- | --- | --- |
| Join fragments | Each comma combines adjacent sequences in their original order and adds leading extents. Induction over the balanced reduction gives the same sequence and extent sum at the root. Typed empty fragments still impose their element contract. | For `p` fragments and `N` cells a materializing reduction can copy up to `N` cells per level over `ceil(log₂ p)` levels. Include the cost of reading `p` boxes. |
| Rolling total | The first complete window supplies the initial sum. Moving one position removes the first cell and adds the next incoming cell. Every shared cell therefore occurs once in the new total. Exact arithmetic makes the difference scan valid. | Linear work, at most linear temporary storage. No matrix of overlapping windows. |
| Segmented total | Let `P(i)` be the sum of cells before `i`. If a run starts at `s`, subtracting `P(s)` from `P(i+1)` includes precisely the cells from `s` to `i`. The run lengths sum to the vector length. | Linear work and storage. A single run needs only an inclusive scan. |
| Centered neighborhoods | Pad both ends by the radius `r`. The padded length is `n+2r`, so complete windows of width `2r+1` give `n` rows. The center of row `i` is item `i`. For reflection with `n>1` fold offsets modulo `2(n−1)` at the last item. | The boundary calculation handles only `2r` outside positions. Budget for `n(2r+1)` output cells. Empty input retains its width. |
| Mask and restore | Flattening preserves coordinate order. The `j`th true flag selects the `j`th packed value. Writing these values through the same flags into a filled vector restores all observed cells. Reshaping and reattaching labels invert the original flattening. | With `N` cells and `k` observations, packing keeps the flags and `k` items. Restoration produces `N` cells. Both take linear work at most. Reading the flags is a direct projection. |

Bound the total fragment size and output extents before accepting external counts. The operations materialize results in memory and provide no streaming or automatic truncation. Use values produced by `WithMask` when calling `Valid` or `Coalesce`. A missing payload cannot be recovered from the packed value.

## Reproduce the review

Run `hapanta test library/tests/cases/core/array_laws.hap` and repeat with `--no-opt`. The [Go model](../../../../compiler/tests/app/array_laws_test.go) checks independent row construction, all validity patterns through six cells and explicit boundary walks in both modes. The [series and failure tests](../../../../compiler/tests/app/workflow_vectors_test.go) enumerate window sums directly and exercise invalid calls after launch. <!-- checkout -->

Run `hapanta run library/tests/benchmarks/array_cost.hap --grant timer --grant stdout` to measure fixed inputs. The first repetition warms each path. The fixture prints the median nanoseconds of the next seven. Compare on the same host and compiler configuration. Only this fixture needs timer and output access.

The [array package](../../../../library/packages/core/arrays) owns both modules. There are no additional data assets, host bindings or platform-specific algorithms. Public names and argument counts are unchanged. Recheck axis agreement, numeric widening, missing-value policy and endpoint rules before changing editions. Reverting to an earlier build requires no data migration. <!-- checkout -->

## Design references

The review compared [array concatenation](https://data-apis.org/array-api/latest/API_specification/generated/array_api.concat.html), [prefix sums](https://www.cs.cmu.edu/~guyb/papers/Ble93.pdf), [sliding windows](https://numpy.org/doc/stable/reference/generated/numpy.lib.stride_tricks.sliding_window_view.html), [padding modes](https://numpy.org/doc/stable/reference/generated/numpy.pad.html) and [Arrow validity](https://arrow.apache.org/docs/format/Columnar.html#validity-bitmaps). Hapanta widens fixed integers to exact integers, uses true for observed cells and keeps only those cells in the packed vector.
