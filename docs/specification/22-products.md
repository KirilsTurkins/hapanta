# Products and contraction

An outer product constructs **all pairs**. A contraction visits **corresponding positions** along a shared axis and combines them into one answer. A pointwise operation instead uses [frame agreement](14-cells.md) and keeps its shared axes. These differences determine whether an expression introduces, removes or preserves a dimension.

The dyad [`a ∑ b`](08-numbers.md#single-round-sums-and-products) uses the same contraction axes as `a +.× b`. It forms unrounded products and rounds each complete floating result once. With fixed integers it returns exact integers.

## Outer product

In `a F⌜ b` let `A` and `B` be the complete shapes of the two arguments. Form the pair frame by appending `B` to `A`. For each coordinate of `A` in row-major order, visit every coordinate of `B` in row-major order. Apply the dyad `F` to the two scalar elements. Assemble the answers under the pair frame. If an answer has axes they follow all the pair axes.

A scalar contributes one element and no axes. If either argument has zero volume there are no pairs. In that case the result must be predictable from the two element forms. The frame must be a legal shape even when empty. Named axes on opposite sides have to be distinct. A named and a positional non-scalar array require explicit relabelling before this operation.

```hapanta
"Compare every price with every quantity" ⊨
    price ← (2‿5)@[plan]
    qty ← (1‿3‿4)@[units]
    cost ← price ×⌜ qty
    cost ≡ [2‿6‿8 ⋄ 5‿15‿20]@[plan,units]
    (∷ (0 ↑ price) ×⌜ qty) ≡ ℤ[plan:0,units:3]
    (10 -⌜ 2‿4) ≡ 8‿6
```

```hapanta
x Pair y ← x‿y

"Append a result axis after both pair axes" ⊨
    pairs ← 1‿2 Pair⌜ 4‿8‿9
    (⍴ pairs) ≡ 2‿3‿2
    pairs[1,2] ≡ 2‿9
```

## Contracted axes

The numeric inner product is written `a +.× b`. The dot links two verbs. It is distinct from a decimal point or a data path separator. Each input must have rank at least one. Write the left shape as a prefix `P` followed by one axis `K`. Write the right shape as one axis `K` followed by a suffix `Q`.

1. Require equal contracted lengths. The axes must both be positional or have the same name.
2. Append `Q` to `P`, validating distinct labels and the usual positional or named condition. The append keeps both sets of uncontracted coordinates, even when two extents happen to be equal.
3. For each left prefix coordinate `p` and each right suffix coordinate `q`, pair `a[p,t]` and `b[t,q]` as `t` increases from zero up to the shared length, exclusive.
4. Multiply each pair and add the resulting terms in [strict left-fold order](21-reduction.md#strict-left-fold-and-scan). Put that scalar at the output coordinate formed by joining `p` and `q`.

| Left shape | Right shape | Result shape |
| --- | --- | --- |
| `[3]` | `[3]` | Scalar |
| `[2,3]` | `[3]` | `[2]` |
| `[3]` | `[3,4]` | `[4]` |
| `[day:2,k:3]` | `[k:3,zone:4]` | `[day:2,zone:4]` |
| `[2,3,4]` | `[4,5,6]` | `[2,3,5,6]` |

A length of one supplies one product with no initial addition. A length of zero supplies a zero of the result kind at each surviving coordinate. If the surviving frame has no coordinates the result has no elements. For a form query, a known conflicting length is an error. An unknown contracted length can disappear from the result while the equality obligation remains for actual data.

```hapanta
"Contract a matrix against several columns" ⊨
    a ← [1‿2‿3 ⋄ 4‿5‿6]@[row,k]
    b ← [2‿0 ⋄ 1‿4 ⋄ 0‿3]@[k,col]
    c ← a +.× b
    c ≡ [4‿17 ⋄ 13‿38]@[row,col]
    c[row: 0,col: 1] ≡ +/ [] @ a[row: 0] × b[col: 1]
    (1‿2‿3 +.× 10‿20‿30) ≡ 140
    ((2‿0 ⍴ ⍳ 0) +.× 0‿3 ⍴ ⍳ 0) ≡ [0‿0‿0 ⋄ 0‿0‿0]
```

For the first row and second column the products are `0`, `8` and `9`. The left sum is `17`. The independent computation on the selected row and column checks this one entry. Their common `k` name permits pointwise multiplication before the fold.

## Numerical observations and restrictions

The [numeric rules](08-numbers.md) apply separately to a product and the following sum. For checked integer operands an unrepresentable product is an error even if a later subtraction would cancel it. A representable product can still overflow when added to a partial sum. For floating operands a separately rounded product and addition cannot silently become a fused multiply-add when that changes the result. A tiling strategy may compute several independent entries together while preserving each entry's order.

The Windows x64 profile implements the dotted contraction for `+.×`. The [grammar](03-grammar.md#verb-construction) recognizes other pairs of verbs around a dot, but a general pair does not have an executable contraction in this profile. The two diagnostics below distinguish an unsupported operation from an incompatible contracted shape.

```hapanta reject
⍝ unsupported derived verb
v ← 2‿3 -.× 4‿5
```

```hapanta reject
⍝ contraction axes do not agree
v ← 2‿3 +.× 4‿5‿6
```

Where the desired operation is a single vector pairing with another reduction, its order can be stated explicitly. For example, `-/ a × b` on two compatible vectors computes a strict left subtraction of their corresponding products. This expression also makes the empty-input requirement of subtraction visible.
