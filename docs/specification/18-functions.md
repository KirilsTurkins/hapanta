# Equations and dispatch

An **equation** associates a verb name and argument patterns with a body. A verb can have a monadic case set, a dyadic case set or both. Its **valence** for a call is the number of supplied arguments. Each case set belongs to one defining scope. Importing or aliasing a verb preserves the set. Clients cannot append a case to an imported definition.

## Headings and argument patterns

`F p ← body` gives a monadic equation and `l F r ← body` gives a dyadic one. A sharing arrow changes [visibility](06-modules.md) and a leading `⎕` declares a [request builder](23-requests.md). Each declared parameter has a role in matching and in binding the body.

| Pattern | Matching and binding |
| --- | --- |
| `x` | Accept the whole argument and bind it to `x` |
| `_` | Accept the whole argument and discard it |
| `0`, `true`, `'a'`, `"add"` | Require the specified scalar literal |
| `⟨field: p, other: q⟩` | Require exactly those fields and match each subpattern recursively |
| `x∷T` | Consume the cell specified by `T` and bind the cell to `x` |
| `∷target` | Accept a form as a supplied description |
| `…rest` | In a final residual case, name the otherwise unmatched argument |

A byte string is an array and has no scalar literal pattern. Match contents in a guard when a literal pattern is unavailable. A record pattern names fields statically and can bind a verb in a field using an uppercase name. A one-field record is especially useful for an alternative. The patterns `⟨paid: _⟩` and `⟨paid: _, at: _⟩` are disjoint because each requires its exact set of names.

```hapanta
Status ⟨paid: _⟩ ← "paid"
Status ⟨paid: _, at: time⟩ ← "paid at " , time
Status ⟨open: ⟨due: d⟩⟩ ← "due " , d
Status …_ ← "unknown"

"Match names and nested records independently of field order" ⊨
    (Status ⟨paid: 15⟩) ≡ "paid"
    (Status ⟨at: "noon", paid: 15⟩) ≡ "paid at noon"
    (Status ⟨open: ⟨due: "Friday"⟩⟩) ≡ "due Friday"
    (Status ⟨paid: 15, currency: "EUR"⟩) ≡ "unknown"
```

## GPU placement

A leading `▦` on an equation asks the local compiler to run its pure calculation on a suitable GPU. The same mark before a parenthesized data expression applies only inside those parentheses. A subsequent selector, enclosing operation or caller has its own placement. The mark is part of the selected equation, including when a module exports the verb or another equation receives it as a value.

```hapanta
▦ Invert rgba∷u8[4] ← rgba ⊻∵ 255u8‿255u8‿255u8‿0u8
Negative plane∷u8[row:h,col:w] ← ▦(255u8 - plane)

"GPU placement preserves cells and axes" ⊨
    254u8‿253u8‿252u8‿7u8 ≡ Invert 1u8‿2u8‿3u8‿7u8
    a ← [0u8‿1u8 ⋄ 2u8‿3u8]@[row,col]
    a ≡ Negative Negative a
```

An equation cannot combine `▦` with `⎕`. An expression region must produce data and cannot perform a request. A request equation can call marked pure equations between effects. The operand of `▦` in expression position must be parenthesized. A bare mark cannot decorate a definition, a law or a test.

Placement has no role in overload resolution or agreement. The same argument checks, result laws, labels, order of faults and numerical rules apply. A compiler may fuse operations only when those properties hold. One unannotated verb may use different local implementations for different argument kinds. An exact integer result remains exact even when the device has only fixed-width arithmetic. The implementation may select the CPU for unsupported work or when the cost of data movement and submission could outweigh parallel execution. Different calls to the same equation may choose different processors. An absent, changed or unavailable GPU cannot by itself turn a valid calculation into an application fault. A failed offload discards all partial output before evaluating the CPU implementation. Effects outside the calculation must never be repeated.

## Choosing a case

Resolve the verb through its lexical or qualified name or through a computed verb value. Restrict its equations to the supplied valence. For the selected set the following checks and actions apply.

1. All equations of the name agree on visibility. At a given valence they agree on pure or request behavior and on how much of each argument they consume. A form parameter, a whole argument and an annotated cell are different modes. Cell cases must consume the same number and names of axes on each side.
2. Extract cells and agree the remaining frames for a [lifted call](14-cells.md). The individual element forms can still distinguish cases.
3. Match all argument patterns of a candidate together. A candidate is applicable only when every pattern succeeds, including any repeated length constraints. An ordinary applicable case wins independently of source order.
4. If there is no such case, try the final residual equation, if present. If there is no match, the call fails. Entering a body commits to that equation. A guard or fault in the body never restarts selection.

Ordinary cases must be disjoint. The checker rejects overlapping headings. Neither a more specific spelling, an anticipated result type nor the order of the equations resolves an overlap. The [residual rule](#residual-equations) is the exception to ordinary pattern selection.

```hapanta
regular ← ⟨rate: ℤ⟩
flat ← ⟨amount: ℤ⟩
item ← ⟨qty: ℤ, price: ℤ⟩
fee ← ⟨fee: ℤ⟩

Charge x∷item ← x.qty × x.price
p∷regular Charge x∷item ← p.rate × Charge x
p∷flat Charge x∷item ← p.amount
p∷flat Charge x∷fee ← p.amount + x.fee

"Select the valence and both argument forms" ⊨
    x ← ⟨qty: 4, price: 12⟩
    (Charge x) ≡ 48
    (⟨rate: 2⟩ Charge x) ≡ 96
    (⟨amount: 5⟩ Charge x) ≡ 5
    (⟨amount: 5⟩ Charge ⟨fee: 9⟩) ≡ 14
```

There is no case for a regular rate paired with a fee. The application cannot convert a fee to an item to remedy the omission. Aliases of the same structural record form cannot supply separate cases. [Seals](12-abstraction.md) allow a module to express distinctions based on identity.

## When argument forms are checked

The heading `a∷ℤ[row:m,col:n]` requires an integer cell with axes `row` and `col`. A [result law](19-laws.md#attaching-a-result-law) constrains the return value. Removing the law leaves the input requirement in force.

For a call resolved to one equation with an explicit array parameter, the checker must report a **source error** if it knows the rank is too low, a required axis is missing or lengths conflict. A rectangular literal supplies rank and lengths. An explicit `@[row,item]` supplies labels. Check every guard in the [selected definitions](06-modules.md#initialization-and-selection), including imports, even if every test skips the call.

Put both files in one directory. The [sibling reference](06-modules.md#file-and-module-identity) `here.stats.Totals` selects the shared equation.

`stats.hap`

```hapanta file stats.hap
Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]
Totals a∷ℤ[row:m,col:n] ⇐ +/@col a
```

`report.hap`

```hapanta reject report.hap
⍝ missing axis col
Report flagged ←
    flagged : here.stats.Totals [1‿2 ⋄ 3‿4]@[row,item]
    0‿0

"Only the fallback" ⊨ (Report false) ≡ 0‿0
```

`hapanta check report.hap` rejects the call before testing. Both axes have length two, but `item` cannot supply `col`. Change `item` to `col` and `Report true` returns `(3‿7)@[row]`. The test passes. The law belongs to `Totals`, so `Report false` may return a positional vector.

The [cell rule](14-cells.md#extracting-cells) also admits `[col,row]`. It finds axes by name and leaves any extra axes in the frame.

A file or [request reply](19-laws.md#request-reply-laws) can supply a table with known labels and unknown lengths. In `Totals`, `m` and `n` bind independently. Use `ℤ[row:m,col:m]` to require a square cell.

| Facts at the call | Consequence for this single equation |
| --- | --- |
| Known `[row,item]`, unknown lengths | A missing `col` is a source error. |
| Known `[row,col]`, unknown lengths | `m` and `n` may differ. The answer must keep `row:m`. |
| Labels available only at execution | A missing `col` faults at the call, before the body runs. |
| A fixed or repeated length | Reject a known conflict. Check unresolved equalities on entry. |

A skipped call performs no runtime checks. A [verb value](#passing-behavior) can defer the choice of equation to execution. When several equations are available, [case selection](#choosing-a-case) considers the alternatives. A mismatch with one candidate alone cannot rule out the call.

With both declarations replaced by `Totals a ⇐ +/@col a`, the parameter receives the [whole argument](14-cells.md#extracting-cells). The example now builds. Executing the reduction on `[row,item]` faults because `col` is missing. On `[region,col]` it succeeds and preserves `region`. Nothing requires `row`. With `Totals a ⇐ ≢ a` the two-row `[row,item]` table yields `2` without checking any label. Restoring the argument declaration makes `col` mandatory even for this body.

## Residual equations

Use `…rest` to bind the otherwise unmatched argument, or `…_` to discard it. Supply one residual as the final equation of that valence. For a dyad, put the residual on the right and bind the left with a plain name or `_`. The residual is a fallback for the **pair**. A match on one side of an ordinary heading does not commit the call.

```hapanta
"small" Fee 0 ← 0
"large" Fee 0 ← 3
kind Fee …n ←
    kind ≡ "small" : n
    kind ≡ "large" : 3 + n
    ¯1

"Try a complete case before the fallback" ⊨
    ("small" Fee 0) ≡ 0
    ("large" Fee 0) ≡ 3
    ("small" Fee 2) ≡ 2
    ("other" Fee 0) ≡ ¯1
```

In the third call, the left literal of the first ordinary heading agrees and its right literal fails. In the fourth, both ordinary right literals agree and neither left literal does. Each call reaches the same residual body. It can still test the left argument explicitly.

**Windows x64 profile.** The implementation records a residual marker on the equation. It can parse the marker on either side. During fallback it bypasses ordinary literal and structural matching on both sides. A literal on the opposite side therefore cannot constrain the fallback. Form-parameter requirements and the cell partition still apply. An attempted projection during unpacking can itself fail. The following test exposes the effect of a literal opposite a residual.

```hapanta
0 Pair 0 ← 11
1 Pair …n ← 2 + n

"Selection of a residual is per equation" ⊨
    (0 Pair 0) ≡ 11
    (1 Pair 42) ≡ 44
    (2 Pair 12) ≡ 14
```

The declaration check for final position looks for the marker on the right. Code that relies on several fallback headings or a marker on the left has no portable selection rule.

```hapanta reject
⍝ a residual equation must be last
Handle …_ ← 0
Handle "ping" ← 1
```

## Invalid sets

A generic scalar overlaps an integer scalar. A change from scalar to vector would change a call's partition. The two errors are diagnosed separately.

```hapanta reject
⍝ overlapping equations
Class x∷· ← "any"
Class x∷ℤ ← "integer"
```

```hapanta reject
⍝ inconsistent cell axes
Cost x∷ℤ ← x
Cost xs∷ℤ[item] ← +/@item xs
```

Giving the second operation a different name such as `Total` makes the desired choice explicit. The call `Cost prices` can then retain the item axis while `Total prices` consumes it.

## Passing behavior

A record lets a caller supply additional arguments and a policy as a single value. The uppercase binding gives the policy a verb position in the body. The caller must supply a callable value of a suitable valence. The cell division imposed by a modifier is independent of the policy's own heading.

```hapanta
Order ⟨rows: xs, key: Key⟩ ← xs[⍋ Key¨ xs]

"Supply a view or a calculation as the ordering policy" ⊨
    t ← ⟨id: 5, cost: 2⟩‿⟨id: 3, cost: 6⟩
    a ← Order ⟨rows: t, key: _.id⟩
    b ← Order ⟨rows: t, key: {⍵.cost × 2}⟩
    a.id ≡ 3‿5
    b.id ≡ 5‿3
```

Passing a verb as a value preserves its argument constraints and result laws. In the Windows x64 profile, a simple alias `F ← here.stats.Totals` retains the equation. Calling `F` on the same literal still gives a source error. Reading a verb from a record supplied by the caller can defer selection to execution. The following file uses the same `stats.hap` as [the guarded call](#when-argument-forms-are-checked).

`callback.hap`

```hapanta fault callback.hap
⍝ missing axis col
Apply spec ←
    F ← spec.run
    F spec.table

bad ← [1‿2 ⋄ 3‿4]@[row,item]
⎕ std.io.console.Print Apply ⟨run: here.stats.Totals, table: bad⟩
```

This file passes `check`. At `F spec.table`, the supplied verb requires `col` and the supplied table lacks it. The call faults before the reduction starts.

## Recursive calls

Within a body the declared verb name refers to the entire equation set, including the other cases. A recursive call makes a fresh selection and obtains fresh local bindings. A [result law](19-laws.md#attaching-a-result-law) can describe successful recursive answers. It guarantees neither termination nor that a value-dependent guard can be evaluated during a form query.

```hapanta
Count 0 ← 0
Count …n ← 1 + Count n - 1

"Each recursive call can select a different heading" ⊨
    (Count 0) ≡ 0
    (Count 4) ≡ 4
```

The last definition has a base case only for zero. Its intended input domain is nonnegative exact integers. A production equation that accepts untrusted input must establish that precondition before entering the recurrence.
