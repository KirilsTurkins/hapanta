# Folds, scans and windows

An ordered reduction specifies which elements are combined, their grouping, and the order in which an observable error can occur. These choices matter for subtraction, rounding, overflow and user-defined steps. A scan additionally records each intermediate state.

For the exact total of all terms with one final rounding at a floating width, see [`∑ x`](08-numbers.md#single-round-sums-and-products). For example, `∑ ⍉ matrix` sums each original row.

## Choosing an axis

An unqualified fold or scan uses the first axis. The operand must have an axis to traverse. Supply `@name` after the modifier to select a named axis and `@k` with a zero-based ordinal for a positional axis. At each coordinate of the remaining axes, take the elements with that coordinate in increasing order along the selected axis. This ordered sequence will be called a line. Removing the selected axis yields the shape of the collection of lines.

A fold gives one answer per line. A scan writes each intermediate answer at its source coordinate. For a scalar accumulator the scan therefore retains all input axes. Different lines have independent accumulators. The positions of the other axes retain their original order.

```hapanta
"Column totals, row totals and running values" ⊨
    a ← [2‿3‿5 ⋄ 7‿11‿13]
    (+/ a) ≡ 9‿14‿18
    (+/@1 a) ≡ 10‿31
    m ← a@[account,day]
    (+/@day m) ≡ (10‿31)@[account]
    (+\@day m) ≡ [2‿5‿10 ⋄ 7‿18‿31]@[account,day]
```

## Strict left fold and scan

On a nonempty line `x` an unseeded `F/ x` starts with `x[0]`. For each successive position `j`, replace the accumulator `a` with `a F x[j]`. Return the final accumulator. `F\ x` starts with the same first item and emits it followed by each replacement. A singleton uses no dyadic application. In particular, summing one negative floating zero preserves its sign.

In `seed F/ x` the starting accumulator is `seed` and the first step consumes `x[0]`. The seeded scan `seed F\ x` emits the **post-step** states. It has no additional initial entry. A built-in arithmetic seed is a scalar with the required result element kind. A user equation can use a record state while consuming events of a different form. The state returned by one step must be admissible on the left of the next. Scan states must assemble into compatible cells.

```hapanta
s Post amount ← ⟨balance: s.balance + amount, count: s.count + 1⟩

"Seed a ledger with a record and process integer events" ⊨
    opening ← ⟨balance: 100, count: 0⟩
    events ← 7‿¯3‿5
    closing ← opening Post/ events
    trace ← opening Post\ events
    trace.balance ≡ 107‿104‿109
    trace.count ≡ 1‿2‿3
    closing ≡ trace[¯1]
    (opening Post/ ⍳ 0) ≡ opening
```

## Empty lines

A seeded fold on an empty line gives its seed. A scan on an empty axis has no entries. An unseeded fold that needs to supply an answer for an empty line requires a defined identity.

| Operand | Identity |
| --- | --- |
| `+` | Numeric zero in the required element representation |
| `×` | Numeric one in the required element representation |
| `∨` | `false` |
| `∧` | `true` |

No identity is supplied for subtraction, minimum, maximum, exclusive or, or an arbitrary user-defined dyad. A mathematical identity that a caller knows for a user-defined operation must be passed as a seed. An empty axis of uses outside the line is a separate [frame condition](14-cells.md#empty-frames-and-empty-cells).

```hapanta
"Empty arithmetic preserves width" ⊨
    z ← [] ∷ i32[0]
    (+/ z) ≡ 0i32
    (×/ z) ≡ 1i32
    (5i32 -/ z) ≡ 5i32
    (+\ z) ≡ z
    (∧/ 0 ↑ [true]) ≡ true
    (∨/ 0 ↑ [true]) ≡ false
    (+/ [¯0f32]) ≡ ¯0f32
```

```hapanta fault
⍝ empty fold has no identity
⎕ std.io.console.Print ⌊/ ⍳ 0
```

## Pairwise reduction

`F/₂` combines adjacent pairs from the start of each line. If a level has an odd number of items, carry its last item unchanged into the next level. Repeat until one value remains. A pairwise reduction has no seed. It uses the same empty-line identities as the strict fold. Each level observes pairs from left to right before the next level when failures could reveal a difference.

For subtraction on `8‿3‿2‿1‿2`, the first level computes `8 - 3` and `2 - 1` and carries the final `2`. The next level computes `5 - 1` and carries `2` again. The last subtraction gives `2`. A left fold uses the previous answer as soon as the next input arrives and ends at `0`. An ordinary unparenthesized phrase groups from the right and gives `8`.

```hapanta
"Three different orders" ⊨
    x ← 8‿3‿2‿1‿2
    (8 - 3 - 2 - 1 - 2) ≡ 8
    (-/ x) ≡ 0
    (-\ x) ≡ 8‿5‿3‿2‿0
    (-/₂ x) ≡ 2
```

In fixed-width arithmetic a level can overflow even though a different tree would reach a representable value. In floating arithmetic each specified operation rounds in its own representation. Selecting the pair tree is an explicit decision about numerical behavior. See [numbers and arithmetic](08-numbers.md).

## Complete windows

`F⌺w x` takes a pure monad, a positive exact integer width and a positional vector. At each starting position `i` with `i + w ≤ ≢ x` it applies `F` to `x[i…i + w]`. Consecutive windows advance one position. Apply the monad in increasing start order. Include neither padding nor partial windows.

For input length `n` the leading result length is `max(0, n + 1 - w)`. Each answer contributes its own axes after the leading axis, subject to the [assembly rules](14-cells.md#application-and-assembly). If `n < w` no data window is read. A form for a vector of width `w` is available to predict the result. The spelling of `w` follows the same literal or parenthesized expression rule as [fixed iteration](20-operators.md#fixed-iteration).

```hapanta
Total x ← +/ x
w Rolling xs ← Total⌺(w) xs

"All windows are complete" ⊨
    a ← 2‿4‿6‿8
    (Total⌺3 a) ≡ 12‿18
    (3 Rolling a) ≡ Total⍤1 3 std.array.Windows a
    (4 Rolling a) ≡ [20]
    (∷ 5 Rolling a) ≡ ℤ[0]
```

A width of one exposes singleton vectors to the operand. This differs from passing individual scalar elements with `¨`. The library operation `std.array.Windows` can also describe width-zero boundaries. A modifier width of zero is a domain error.
