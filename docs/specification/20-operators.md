# Verb formation and mapping

A modifier takes one or more operands and forms a verb. The new verb supplies a specific evaluation rule and valence. Binding a derived verb to a name preserves the values and lexical environment it needs. Its operand may itself be derived. Use grouping to make the level of derivation explicit, as in `(+/)⌸`.

## Short verbs and binding

Braces enclose one expression. The innermost brace binds `⍵` as its right argument and, when present, `⍺` as its left. Without `⍺` the brace is a monad. A constant body such as `{0}` accepts and ignores one argument. To introduce statements, guards or a recursive name use a local [equation](18-functions.md).

A fixed left operand `a⊸F` gives a monad whose result on `x` is `a F x`. A fixed right operand `F⟜b` gives `x F b`. The difference is visible for subtraction. The fixed value retains its form and axes, so the resulting application must satisfy the ordinary argument constraints of `F`.

```hapanta
Remaining ← 100⊸-
AfterFee ← -⟜7
Half x ← x ÷ 2

"Preserve the side of a fixed argument" ⊨
    (Remaining 35) ≡ 65
    (AfterFee 35) ≡ 28
    (Remaining∘AfterFee 35) ≡ 72
    (9 {⍺ - 2 × ⍵} 4) ≡ 1
    ({Half ⍵} 7) ≡ 7r2
```

## Composition, fork and over

The table describes application to already evaluated arguments. A single argument can be shared by several branches. A failing right subcalculation prevents a later left subcalculation from determining the visible fault.

| Form | Evaluation after obtaining the inputs |
| --- | --- |
| `F∘G x` | Compute `G x`, then apply `F` to that result |
| `⟦F ⋄ G ⋄ H⟧ x` | Compute `H x`, then `F x`, then combine the left and right answers with dyadic `G` |
| `a F⍥G b` | Compute `G b`, then `G a`, then combine with dyadic `F` |
| `F⍨ x` | Apply dyadic `F` to the same value twice |
| `a F⍨ b` | Apply dyadic `F` with `b` on the left and `a` on the right |
| `a ⊣ b` or `a ⊢ b` | Return the left or right whole argument respectively |

The last two primitives evaluate both arguments. Use a guard to skip a computation. Swapping the arguments passed to a verb does not reverse the [evaluation order](05-evaluation-order.md#evaluation-of-operands) of their source expressions. Monadic self-application evaluates the input expression only once.

```hapanta
Span ← ⟦⌈/ ⋄ - ⋄ ⌊/⟧
Square ← ×⍨

"Compose, share and transform the inputs" ⊨
    (Span 4‿1‿9) ≡ 8
    (Square 7) ≡ 49
    (2 -⍨ 7) ≡ 5
    (3‿4 +⍥≢ 1‿2‿3) ≡ 5
    (1‿2 ⊣ 7) ≡ 1‿2
    (1‿2 ⊢ 7) ≡ 7
```

The composition `A∘B` consumes one argument. To transform two arguments before combining them, use `F⍥G` when both need the same transform, or supply an explicit dyadic body. For example, `{(A ⍺) + B ⍵}` applies a different monad to each side.

```hapanta reject
⍝ ∘ expects one argument
A x ← x + 1
B x ← x × 2
bad ← 3 A∘B 4
```

## Each and rank

`F¨` gives its operand one element at a time. This is the rank-zero partition. For a dyad both arguments contribute rank-zero cells and their full shapes become the frames to agree. Each element may itself be a record or box. A box remains closed until the operand opens it.

`F⍤r` gives the operand a cell consisting of the trailing `r` axes of each argument. The rank must be a nonnegative exact integer no greater than the argument rank. Named trailing axes keep their names. A dyadic rank pair `F⍤(l,r)` uses `l` on the left and `r` on the right. With one rank the same number is used on both sides. A parenthesized expression may supply a computed rank.

The remaining axes obey [frame agreement](14-cells.md#agreement-of-two-frames). Inside a use the operand keeps its own rules, including any further cell extraction. The output places the result axes after the agreed frame. A missing required axis, incompatible frames or nonuniform result cells cause failure at the corresponding stage.

```hapanta
Span ← ⟦⌈/ ⋄ - ⋄ ⌊/⟧

"Choose different partitions of the same matrix" ⊨
    points ← [1‿2 ⋄ 3‿5 ⋄ 7‿9]
    (Span⍤1 points) ≡ 1‿2‿2
    (points +⍤(1,1) 10‿20) ≡ [11‿22 ⋄ 13‿25 ⋄ 17‿29]
    (2‿3‿4 ×⍤(0,1) points) ≡ [2‿4 ⋄ 9‿15 ⋄ 28‿36]
    ({≢ ⊃ ⍵}¨ ↓ points) ≡ 2‿2‿2
```

The offset vector has no remaining frame after giving its one axis to `+`. It is reused for every row. The three scalar weights in the next application each retain a frame position. That frame agrees with the row frame on the right. Ordinary pointwise multiplication of the two unpartitioned inputs would fail.

A rank request partitions existing axes. It never pads the argument with leading singleton axes. A vector of length three still has just one axis. A request for rank two therefore fails before the fold starts.

```hapanta fault
⍝ rank exceeds argument rank
bad ← (+/)⍤2 2‿3‿4
```

## Fixed iteration

`F⍣n x` applies the pure monad `F` exactly `n` times. The initial state is `x`. Each step uses the previous answer. The count is a nonnegative exact integer literal or a parenthesized expression that supplies one count for the iteration. Zero gives the original input. The first fault reached in a step terminates the iteration. A negative count is invalid. No automatic inverse, fixed-point test or convergence criterion is implied.

```hapanta
Step x ← 1 + 2 × x
n Advance x ← Step⍣(n) x

"Zero, one and several applications" ⊨
    (Step⍣0 4) ≡ 4
    (Step⍣1 4) ≡ 9
    (3 Advance 4) ≡ 39
    (Step⍣2 1‿2) ≡ 7‿11
```

Iteration carries one answer forward. There is no frame of intermediate answers to assemble. Consequently the steps can change the shape, or even the rank, provided each new answer is an admitted argument for the next step. `Pad` grows a vector one element at a time. `Raise` adds a leading axis of length one at each step.

```hapanta
Pad x ← x , [0]
Raise x ← [x]

"Steps receive the preceding answer" ⊨
    (Pad⍣2 1‿2) ≡ 1‿2‿0‿0
    (⍴ Raise⍣3 7) ≡ 1‿1‿1
    (⍴ Raise⍣0 7) ≡ ⍳ 0
```

The count is checked even when the operand would be total on every reachable argument.

```hapanta fault
⍝ expected a nonnegative length
Step x ← 1 + x
bad ← Step⍣(¯1) 3
```

## Other modifier families

Modifiers determine the domain in which their operands are used. The following chapters define their additional shape and ordering rules.

- [Bitwise application](09-comparison.md) interprets the supported flag primitives on fixed-width integer bits with `∵`.
- [Under](15-selection.md#views-and-captured-selectors) uses `⌾` with a structural view.
- [Key](17-search.md#classification-and-grouped-application) uses `⌸` to apply one monad per class.
- [Folds, scans and windows](21-reduction.md) choose a traversal order and the cells delivered to each use.
- [Products](22-products.md) form all pairs or combine and contract corresponding positions.

A mapping modifier does not implicitly perform requests. Any necessary effects must have their own [performance point](23-requests.md).
