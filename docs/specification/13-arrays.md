# Array construction and shape

An array has an **element form** and a finite ordered list of axes. An axis has an extent and optionally a name. The **rank** is the number of axes. In a concrete array all extents are nonnegative integers. A scalar has rank zero. Arrays can themselves contain scalar records and boxes with further arrays inside.

## Coordinates and traversal

Let the shape be `d₀, …, dᵣ₋₁`. A coordinate supplies one integer `iₖ` per axis such that `0 ≤ iₖ < dₖ`. The empty coordinate designates the single element of a scalar. An axis of length zero admits no coordinate, regardless of the other extents.

The element count is the product of the extents, taking the empty product as one. In **row-major order** the last axis varies fastest. To compute the ordinal of a coordinate, start at zero and, from first axis to last, multiply the ordinal by the next extent and add the corresponding index. Thus the coordinate `(1,0,2)` in a `2 × 3 × 4` array has ordinal `((1 × 3) + 0) × 4 + 2 = 14`. This order describes enumeration. A view can use a different physical layout.

A **major cell** fixes one position on the leading axis. The result retains every trailing axis. A matrix has rows as its major cells. The tally `≢ x` gives their number, with a special result of one for a scalar. The shape `⍴ x` gives a positional vector of extents. Ravel `, x` gives a positional vector of the elements in traversal order. Thus `≢ , x` is the element count and `≢ ⍴ x` is the rank.

```hapanta
"Zero volume and zero rank are different" ⊨
    a ← 2‿3‿4 ⍴ ⍳ 24
    a[1,0,2] ≡ 14
    (≢ a) ≡ 2
    (, a) ≡ ⍳ 24
    (≢ ⍴ 17) ≡ 0
    (≢ 17) ≡ 1
    e ← 3‿0‿4 ⍴ ⍳ 0
    (≢ e) ≡ 3
    (≢ , e) ≡ 0
    (⍴ e[1]) ≡ 0‿4
```

## Strands and stacks

A strand such as `3‿1‿4` collects scalar atoms into a positional vector. A stack `[e₀ ⋄ e₁ ⋄ …]` adds a leading axis to equally shaped results. One item still adds an axis. A stack of two vectors of length three is a matrix of shape `2‿3`. A stack of two empty vectors retains the second axis of length zero.

The elements need a common representation. [Record fields](11-records.md#rows-columns-and-nested-arrays) can have individually varying extents. Boxes keep payloads separate. These exceptions do not relax rectangularity of the outer axes. The untyped empty stack `[]` supplies no sample from which to infer an element kind. A form check or a typed constructor can supply one. Taking zero cells from an existing value preserves its element description.

```hapanta
"Distinguish a scalar, a singleton and one row" ⊨
    [6] ⍰ ℤ[1]
    [[6]] ⍰ ℤ[1,1]
    [7‿8 ⋄ 9‿10] ⍰ ℤ[2,2]
    ([⍳ 0 ⋄ ⍳ 0]) ⍰ ℤ[2,0]
    (∷ [] ∷ i16[0]) ≡ i16[0]
```

## Generation and reshape

`⍳ n` takes a nonnegative integer count and returns the exact integers from zero through `n - 1`. Its result has shape `[n]`, including the case `n = 0`. The dyadic use of `⍳` is [lookup](17-search.md).

In `dims ⍴ x` the left argument is a concrete exact integer scalar or vector. A scalar requests one axis. A vector gives each successive extent, so an empty integer vector requests rank zero. The requested count must equal the element count of `x`. The result has positional axes, with each element at its original ordinal. Exceeding the addressable dimension or element count is a fault. A program that needs copies of one value can request them explicitly through `std.array.Fill`.

```hapanta
"Reshape changes coordinates and preserves order" ⊨
    m ← [3‿5 ⋄ 7‿11]@[row,col]
    (4 ⍴ m) ≡ 3‿5‿7‿11
    ((⍳ 0) ⍴ [12]) ≡ 12
    (2‿2 std.array.Fill 5) ≡ [5‿5 ⋄ 5‿5]
```

```hapanta fault
⍝ exact element count
⎕ std.io.console.Print 2‿3 ⍴ 7
```

## Labelling axes

A non-scalar array has either all positional axes or a distinct name for each axis. A literal suffix `@[row,col]` gives names in the current order. On already named axes it checks those names. Monadic `@ x` produces a positional text vector in axis order, empty on a scalar or positional array.

Dyadic `names @ x` installs an entire new list of names simultaneously. An empty list removes all names. A nonempty list must supply one valid distinct name per axis. No coordinate moves. To change the order of axes use [permutation](16-structure.md#permutation). A space between `@` and a bracketed argument distinguishes a verb application from the suffix.

```hapanta
"Names describe the same coordinates" ⊨
    m ← (2‿3 ⍴ ⍳ 6)@[week,day]
    (@ m) ≡ "week"‿"day"
    n ← "day"‿"week" @ m
    n[day: 1,week: 2] ≡ m[week: 1,day: 2]
    ([] @ n) ≡ [] @ m
    (⍴ n) ≡ 2‿3
```

## Split and mix

`↓ a` on a non-scalar array gives a vector of boxes, one for each major cell. Its axis is the original leading axis. The description of the box payload contains the remaining axes. `↑ b` on a vector of boxes opens each in turn and stacks the results under the vector axis. If the payloads cannot be assembled, evaluation fails. The operations apply to forms as well. A split of an empty array preserves enough information to mix it again. The record cases of `↑` are specified under [rows and columns](11-records.md#rows-columns-and-nested-arrays).

```hapanta
"Splitting retains the trailing shape" ⊨
    m ← (2‿3 ⍴ ⍳ 6)@[batch,item]
    b ← ↓ m
    (⊃ b[1]) ≡ (3‿4‿5)@[item]
    (↑ b) ≡ m
    (↑ ↓ 0 ↑ m) ≡ 0 ↑ m
```

## Checked assembly

In `T ↑ b`, `T` is a non-scalar array form and `b` is a vector of boxes or the empty stack. A scalar form or a non-box data vector is a domain error. With valid operands the result is either `⟨mixed: a⟩` or `⟨mismatch: i⟩`. The latter reports a zero-based boundary or cell position.

1. If the input vector is named, its label must match the first axis of `T`. A mismatch gives zero. Otherwise the result obtains its leading label from `T`.
2. Check any fixed leading length against the box count. If they differ, report the smaller length, the first absent or extra position. Bind a leading extent variable to the count.
3. For each box in order, require data matching the trailing cell form. All cells must have exactly the same shape. One set of length bindings applies across the assembly. Preserve the required element representation, including seal identities and declared alternatives. Report the first failing cell.
4. With zero boxes, resolve every trailing length from the form and the existing length bindings. Any unresolved length gives mismatch zero. Otherwise assemble the empty result with the resolved shape.

```hapanta
"Length constraints span the entire assembly" ⊨
    rows ← (⊂ 1‿2)‿(⊂ 3‿4)
    (ℤ[·,2] ↑ rows) ≡ ⟨mixed: [1‿2 ⋄ 3‿4]⟩
    (ℤ[3,2] ↑ rows) ≡ ⟨mismatch: 2⟩
    (ℤ[·,2] ↑ rows , [⊂ [5]]) ≡ ⟨mismatch: 2⟩
    (∷ (u16[x:n,y:n] ↑ []).mixed) ≡ u16[x:0,y:0]
    (u16[·,·] ↑ []) ≡ ⟨mismatch: 0⟩
```

Here the first axis of the square binds `n` to zero even with no rows. The last query has an independent unknown width, so it has no unique shape to return.
