# Structural operations

Structural operations rearrange or select whole elements and cells. They preserve element representations, including exact numeric kinds, record schemas and nominal identities, subject to the explicit joining rules below. None of the following operations enters an ordinary box.

## Take and drop

Let `L` be the leading length of a non-scalar array `a`. The left operand `n` of take or drop is a scalar exact integer with magnitude at most `L`. The result retains the trailing axes and all labels. In the following table `k` is a positive count.

| Expression | Retained leading interval | New length |
| --- | --- | --- |
| `k ↑ a` | From 0 up to `k` | `k` |
| `(- k) ↑ a` | From `L - k` up to `L` | `k` |
| `k ↓ a` | From `k` up to `L` | `L - k` |
| `(- k) ↓ a` | From 0 up to `L - k` | `L - k` |

The upper boundary is excluded. Zero take gives the empty prefix and zero drop returns the complete array. Neither operation pads. A count outside the permitted range fails even if the trailing axes have zero volume. A left operand that is an array form selects the [checked assembly](13-arrays.md#checked-assembly) meaning of `↑`.

```hapanta
"Keep whole rows and their labels" ⊨
    m ← [1‿2 ⋄ 3‿4 ⋄ 5‿6]@[row,col]
    (¯2 ↑ m) ≡ 1 ↓ m
    (¯1 ↓ m) ≡ 2 ↑ m
    (∷ 0 ↑ m) ≡ ℤ[row:0,col:2]
    ((1 ↑ m) , 1 ↓ m) ≡ m
```

The shape `2‿0` has two rows. Each row has zero elements. Taking both rows is valid and keeps the shape. Taking three rows fails at the leading axis before any choice about copying elements can matter.

```hapanta fault
⍝ count exceeds leading length
bad ← 3 ↑ 2‿0 ⍴ ⍳ 0
```

## Reversal and rotation

`⌽ a` reverses the order of major cells. The first element of each row stays first within its row. In `n ⌽ a` the count is an exact integer. For a positive length `L`, output cell `i` comes from input cell `(i + n) mod L`, where the remainder is nonnegative. Positive counts move the initial cells to the end. Negative counts move the final cells to the front. Both operations require an array and preserve its shape. An empty leading axis gives the same empty array for every valid count.

```hapanta
"Rotation reduces the count and leaves each row intact" ⊨
    a ← [0‿1 ⋄ 2‿3 ⋄ 4‿5]
    (⌽ a) ≡ [4‿5 ⋄ 2‿3 ⋄ 0‿1]
    (¯1 ⌽ a) ≡ 5 ⌽ a
    (3 ⌽ a) ≡ a
    (¯9 ⌽ 0 ↑ a) ≡ 0 ↑ a
```

## Permutation

`p ⍉ a` requires a concrete positional vector listing every zero-based input axis ordinal exactly once. For positive rank its elements are exact integers. Output axis `i` takes the name, length and coordinate of input axis `p[i]`. This orientation matters for a cycle of three or more axes. The inverse permutation `q` satisfies `q[p[i]] = i`. A scalar has one legal permutation, the empty vector.

Monadic `⍉` reverses axis order. On a matrix it transposes rows and columns. On a vector or scalar it is the identity. Both forms apply equally to empty arrays and array descriptions. A permutation cannot introduce, remove or identify axes. By contrast, [labelling](13-arrays.md#labelling-axes) changes names at fixed positions.

```hapanta
"Read the order as source axes of the result" ⊨
    x ← (2‿3‿4 ⍴ ⍳ 24)@[a,b,c]
    y ← 2‿0‿1 ⍉ x
    (∷ y) ≡ ℤ[c:4,a:2,b:3]
    y[3,1,2] ≡ x[1,2,3]
    (1‿2‿0 ⍉ y) ≡ x
    (⍉ 0 ↑ x) ⍰ ℤ[c:4,b:3,a:0]
    ([] ⍉ 6) ≡ 6
```

In a square matrix, interchanging the axes keeps the extents equal. That does not make the axes interchangeable in a permutation vector. Picking the first axis twice would leave the second coordinate unspecified.

```hapanta fault
⍝ expected distinct existing axes
bad ← 0‿0 ⍉ [1‿2 ⋄ 3‿4]
```

## Concatenation and columns

Dyadic comma on two arrays requires equal positive rank, the same leading label if any, and identical trailing axes. The result has the sum of the leading lengths and all left cells followed by all right cells. Element forms must agree. For nonempty record arrays the [field rule](11-records.md#rows-columns-and-nested-arrays) can merge varying extents. A typed empty array still imposes its element contract. Boxes keep the payload of each input element independent. To append one scalar element to a vector, first make a singleton vector. Two scalar texts have a separate [concatenation](10-encoding.md) rule.

Monadic `⍪` turns a positional vector into a one-column matrix and preserves an existing positional matrix. The dyad applies that interpretation to each input, requires equal heights and matching element forms, and places the right columns after the left columns of each row. Neither case accepts a scalar or named axes.

```hapanta
"Compare extending a vector with adding a column" ⊨
    x ← 1‿2
    y ← 3‿4
    (x , y) ≡ 1‿2‿3‿4
    (x ⍪ y) ≡ [1‿3 ⋄ 2‿4]
    (∷ ⍪ 0 ↑ x) ≡ ℤ[0,1]
    ((x ⍪ y) ⍪ x) ≡ [1‿3‿1 ⋄ 2‿4‿2]
```

## Replication

In `counts ▽ a` the left argument is a vector of nonnegative exact integers. Its axis must match the leading axis of `a` in length and label. For each position `i` append `counts[i]` copies of the corresponding major cell in order. A zero count omits the cell. The new leading length is the checked sum. The other lengths and all labels remain unchanged. A flag mask belongs in [selection](15-selection.md), since flags are distinct from counts.

```hapanta
"Repeat whole records in order" ⊨
    t ← ⟨id: 7⟩‿⟨id: 8⟩‿⟨id: 9⟩
    rows ← (2‿0‿3)@[row] ▽ t@[row]
    rows.id ≡ (7‿7‿9‿9‿9)@[row]
    (∷ 0‿0‿0 ▽ t) ≡ (∷ 0 ↑ t)
```

A form for `counts` can determine the input length while leaving the sum unknown. If the values themselves are supplied, the result length can be predicted without reading the data cells. In both cases the trailing name and length survive unchanged.

```hapanta
"Only concrete counts determine the total" ⊨
    batch ← ℤ[row:2,col:3]
    counts ← (4‿1)@[row]
    (counts ▽ batch) ≡ ℤ[row:5,col:3]
    (ℤ[row:2] ▽ batch) ≡ ℤ[row:·,col:3]
    (0 ↑ batch) ≡ ℤ[row:0,col:3]
```

Two counts for two rows meet the length requirement. Here the labels still prevent the operation. Replication does not form an outer product of distinct axes.

```hapanta fault
⍝ counts must match the leading axis
bad ← (2‿1)@[day] ▽ (7‿8)@[item]
```
