# Cells and frame agreement

An equation describes **one use** of a verb. Its argument declarations determine what constitutes one input cell. The remaining axes index the uses and are called the **frame**. Applying the same pure computation at every frame coordinate is called lifting. The result can have a different rank from either input.

## Extracting cells

For each argument, determine the cell axes and frame axes independently. A scalar has no axes to consume. A record counts as a scalar even if some of its fields are arrays.

| Parameter in a pure equation | Cell for one use | Frame |
| --- | --- | --- |
| `x` | The entire argument | No axes |
| `x∷ℤ` | One integer | All input axes |
| `x∷·` | One element of the supplied kind | All input axes |
| `x∷ℤ[·,3]` | Two trailing positional axes, with final length three | All preceding axes |
| `x∷ℤ[day,site]` | The named axes in the order `day`, `site` | Remaining axes in their original order |

A positional array cell requires positional input axes. A named cell locates each axis by name anywhere in the input. An absent name, too few axes, a repeated selection or a violated form constraint prevents that case from matching. The [equation rules](18-functions.md) determine which cases are available. An explicit [rank modifier](20-operators.md) can establish an additional outer partition.

The [argument checking rules](18-functions.md#when-argument-forms-are-checked) determine when a missing cell axis prevents translation and when the call must inspect the actual input.

For example, named input of shape `[site:5,week:2,day:7]` at the last heading supplies two cells of shape `[day:7,site:5]`. Within the cell at `week:1`, coordinate `(3,4)` comes from `(4,1,3)`. Permuting the consumed axes leaves the order of the unused axes intact.

## Agreement of two frames

A monad uses its one frame. A dyad must find a single frame of uses according to the following rules.

1. A frame with no axes agrees with any frame. Reuse its one cell at every coordinate of the other frame.
2. Two nonempty positional axis lists agree exactly when they have equal ranks and corresponding lengths.
3. Two nonempty named axis lists agree if one list of names is an ordered subsequence of the other and each shared name has equal lengths. Use the longer list. At a coordinate of that list, keep just the named components needed by the shorter list.
4. Any other combination fails. In particular, mixing positional and named nonempty frames does not establish a correspondence.

An axis of length one is present and must match its partner. A length of zero is equally significant. Agreement is checked even when an empty dimension precludes all applications. In a form query a known shared length can refine an unknown length on the other side. The predicted shape describes successful concrete applications.

| Left frame | Right frame | Result for scalar addition |
| --- | --- | --- |
| `[2,3]` | no axes | `[2,3]` |
| `[2,3]` | `[3]` | Failure, different ranks |
| `[a:2,b:5,c:3]` | `[a:2,c:3]` | `[a:2,b:5,c:3]` |
| `[a:2,b:5]` | `[b:5,a:2]` | Failure, different order |
| `[a:2,b:5]` | `[b:1]` | Failure, different shared length |
| `[a:2]` | `[b:2]` | Failure, independent axes |
| `[a:0,b:3]` | `[b:3]` | `[a:0,b:3]` |

For independent axes a program can ask for [all pairs](22-products.md) explicitly. For equal names in a different order the program can first permute the axes.

```hapanta
"Project the common coordinate onto each side" ⊨
    qty ← (2‿2‿3 ⍴ ⍳ 12)@[store,day,item]
    cost ← [1‿2‿3 ⋄ 5‿7‿11]@[store,item]
    bill ← qty × cost
    (∷ bill) ≡ ℤ[store:2,day:2,item:3]
    bill[store: 1,day: 0,item: 2] ≡ 88
    bill[store: 1,day: 1,item: 2] ≡ 121
```

The checker can diagnose the following pair from the two literal shapes alone.

```hapanta reject
⍝ frames do not agree
a ← [1‿2 ⋄ 3‿4]
⎕ std.io.console.Print a + 10‿20
```

## Finding the input coordinates

The subsequence test yields the projection needed by each use. Scan the longer frame once in its stored order. Compare each name to the next unmatched name of the shorter frame. When they agree, check the two lengths and record that position. At the end every short name must have been matched. Distinct names make the recorded positions unique. No search over axis permutations is needed. When both frames have equal rank, success requires identical name order.

For `qty × cost` above, the longer frame is `[store:2,day:2,item:3]`. The shorter one matches positions 0 and 2. At coordinate `(1,1,2)` the two projected coordinates are `(1,1,2)` and `(1,2)`. Their row-major ordinals are 11 and 5. The result at ordinal 11 is therefore `11 × 11`. At coordinate `(1,0,2)` the second ordinal is still 5. The reused value changes when either `store` or `item` changes.

| Result coordinate | `qty` ordinal | `cost` ordinal | Amount |
| --- | ---: | ---: | ---: |
| `(0,0,2)` | 2 | 2 | 6 |
| `(0,1,2)` | 5 | 2 | 15 |
| `(1,0,2)` | 8 | 5 | 88 |
| `(1,1,2)` | 11 | 5 | 121 |

For a query, compare known extents for equality at every shared position. A known extent constrains an unknown one regardless of which side supplies the longer frame. A missing axis has no such constraint.

```hapanta
"Either side can constrain a shared extent" ⊨
    a ← ℤ[store:2,day:·,item:3]
    b ← ℤ[day:7]
    (a + b) ≡ ℤ[store:2,day:7,item:3]
    (b + a) ≡ ℤ[store:2,day:7,item:3]
    (ℤ[day:2,shop:3] + ℤ[shop:·]) ≡ ℤ[day:2,shop:3]
```

## Application and assembly

Visit the agreed frame in [row-major order](13-arrays.md#coordinates-and-traversal). For each coordinate, extract the designated input cells, apply the selected operation, then place the result cell at that coordinate. The observable result and fault order must agree with this model. A compiler can omit materializing an extracted cell.

The output axes are the agreed frame followed by the result cell axes. Together they must have a legal labelling, so an equation cannot introduce a duplicate of an unconsumed axis. All result cells must have the same shape and compatible element forms. The [record widening rule](11-records.md#rows-columns-and-nested-arrays) and a declared alternative result allow variation inside scalar elements. For independently shaped arrays return boxes.

```hapanta
limit∷ℤ Free used∷ℤ[day] ← limit - +/@day used
Daily xs∷ℤ[day] ← xs + 1

"Consume a leading axis and append the returned axis" ⊨
    a ← [1‿3 ⋄ 2‿5 ⋄ 4‿6]@[day,site]
    cap ← (10‿20)@[site]
    (cap Free a) ≡ (3‿6)@[site]
    (10 Free a) ≡ (3‿¯4)@[site]
    (Daily a) ≡ [2‿3‿5 ⋄ 4‿6‿7]@[site,day]
```

Here `Free` gives `site` as the frame for both arrays. The first call subtracts the sums `7` and `14` from the respective limits. `Daily` returns each consumed axis, so the frame appears before `day` in the result. A pointwise primitive applied directly to `a` would preserve its axis order.

An answer can create an axis that conflicts with the frame. Here the body itself is well formed on one scalar. The outer `day` axis survives consumption and the body supplies a second `day` axis, so the answers cannot be assembled. Use distinct names for the two coordinates or consume the original axis in the heading.

```hapanta fault
⍝ repeated axis day
Block x∷ℤ ← [x]@[day]
bad ← Block (⍳ 2)@[day]
```

## Empty frames and empty cells

There are three different counts to consider. A frame of rank zero supplies exactly one use. A frame with a zero extent supplies no uses. A cell of zero volume still participates in one use for each coordinate of its frame. For example, summing the empty rows of a three-by-zero matrix yields three identities. Summing the rows of a zero-by-three matrix yields no numbers.

```hapanta
Total row∷ℤ[·] ← +/ row

"Count uses separately from cell volume" ⊨
    (Total ⍳ 0) ≡ 0
    (Total 3‿0 ⍴ ⍳ 0) ≡ 0‿0‿0
    (∷ Total 0‿3 ⍴ ⍳ 0) ≡ ℤ[0]
```

When there are no uses, the language needs a [result description](19-laws.md). For pure scalar equations, a concrete scalar [result law](19-laws.md#attaching-a-result-law) can supply the element kind directly. Otherwise arguments with frame axes contribute their cell forms. A whole argument with no frame can still contribute its actual value, for example a window length. If the remaining output axes cannot be determined, evaluation fails with an indeterminate shape. Running a speculative body on invented data would give observable failures that the empty frame never reached.

## Four outcomes for a variable cell length

The scalar equation `Points x∷ℤ ← ⍳ x` generates a positional vector. Its length is the input value. The element kind and rank of the answer are determined before any input value is supplied. Consider the following four calls.

| Argument | Frame | Result |
| --- | --- | --- |
| `2‿2` | `[2]` | Two length-two cells form a `2 × 2` integer matrix. |
| `ℤ[2]` | `[2]` | Prediction is `ℤ[2,·]`. Only successful applications are described. |
| `2‿4` | `[2]` | The two lengths conflict when assembling the answer. |
| `⍳ 0` | `[0]` | There is no cell from which to obtain a concrete length. |

A box supplies a different element contract. Each use then produces one scalar box. The length belongs to the payload, so it need not be shared by neighboring cells.

```hapanta
Points x∷ℤ ← ⍳ x
Series x∷ℤ ← ⊂ Points x

"Put variable extents inside an element" ⊨
    (Points 2‿2) ≡ [0‿1 ⋄ 0‿1]
    (Points ℤ[2]) ≡ ℤ[2,·]
    parts ← Series 2‿4
    (⍴ parts) ≡ [2]
    (⊃ parts[0]) ≡ 0‿1
    (⊃ parts[1]) ≡ 0‿1‿2‿3
```

```hapanta fault
⍝ unequal result cells
Points x∷ℤ ← ⍳ x
bad ← Points 2‿4
```

```hapanta fault
⍝ indeterminate result shape for empty frame
Points x∷ℤ ← ⍳ x
bad ← Points ⍳ 0
```
