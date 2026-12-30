# Prediction and result laws

A **prediction** answers what a successful application can return, given descriptions in place of some data. A **law** attaches a declared result contract to a particular equation. A prediction can be computed without a law. A law can give information that cannot be inferred by following the body, especially for recursion, dynamic calls and alternatives.

## A query and an observation

Consider `F ∷x` and `∷F x`. In the first expression, the right-to-left parse describes `x` before applying `F`. A pure data parameter receives a description and the call can predict an answer. In the second expression `F` computes the actual answer before `∷` observes its form. Any fault reached by that computation still occurs.

A successful prediction must cover the successful answers for all inputs represented by the query. It does not assert that every application succeeds. For example, the form of a checked fixed-width sum can be known even when some pairs would overflow. Known lengths and unframed inputs can supply actual data during a query. An explicit [form parameter](07-type-system.md#element-slots-and-compound-forms) receives a description as its ordinary argument.

```hapanta
Positive xs∷ℤ[day] ← xs[xs > 0]
Dimensions a∷ℤ[row:m,col:n] ← m‿n

"Length can be lost, preserved or read as data" ⊨
    x ← (3‿¯2‿4)@[day]
    (Positive ∷ x) ≡ ℤ[day:·]
    (∷ Positive x) ≡ ℤ[day:2]
    (Dimensions ℤ[row:0,col:12]) ≡ 0‿12
```

`Positive` needs element values to count the retained entries. `Dimensions` needs only the supplied lengths. The zero row count does not hide the known column count.

## Information preserved by a query

Compute the same input partition and frame agreement as for concrete arguments. Known contradictory labels or lengths remain contradictions, even if a separate axis has length zero. Apply the operation's form rule to the resulting cells. A query may retain a length variable when the relationship is known. An independent unknown length asserts no such relationship.

| Operation | Information available without element values |
| --- | --- |
| Arithmetic on like scalars | Result kind, subject to the numeric rules |
| A fixed permutation | Reordered labels and extents |
| Mask selection | Surviving axes and element form, generally an unknown selected length |
| Class and occurrence numbers | One integer per input on the original axis |
| Unique values | Input element form and label, generally an unknown length |
| Replication by unknown counts | Original trailing axes, generally an unknown leading length |
| A width-three valid window over length four | Two window positions |
| Zero repetitions of a verb | The original argument |

If a guard follows from the supplied data its chosen branch can determine the answer. A data-dependent condition may require a result law or an alternative covering every reachable answer. A request performance cannot be used to discover a result form. Where concrete storage is required, an unknown result extent can be an error, particularly in an [empty frame](14-cells.md#empty-frames-and-empty-cells).

## Attaching a result law

A declaration `F T ⊨ U` describes one monadic use. A dyadic law uses `L F R ⊨ U`. The left side must name an equation in the same scope. The law and equation can appear in either order. The input expressions must correspond to the declared cell forms, including labels and variable names. Repeat the declared spelling when an alias is involved. A law for a larger application frame cannot stand in for the law of one cell.

A form parameter such as `∷target` occupies a `·` position in the law. Each extent variable used in the answer must be bound by an input. An independent length can be left unknown. There is at most one law per matching equation. A law inherits visibility and cannot introduce another dispatch case.

```hapanta
Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]
Totals a∷ℤ[row:m,col:n] ← +/@col a

Triangle ℤ ⊨ ℤ
Triangle n∷ℤ ←
    n ≤ 0 : 0
    n + Triangle n - 1

"Constrain returned axes and describe a recursive result" ⊨
    a ← [2‿4‿6 ⋄ 1‿3‿5]@[row,col]
    (Totals a) ≡ (12‿9)@[row]
    (Totals ∷ a) ≡ ℤ[row:2]
    (Triangle ℤ) ≡ ℤ
    (Triangle ℤ[batch:·]) ≡ ℤ[batch:·]
    (Triangle ⍳ 0) ≡ ⍳ 0
    (Triangle 0‿3‿5) ≡ 0‿6‿15
    (∷ Triangle (0‿3‿5)@[batch]) ≡ ℤ[batch:3]
```

The first law relates an exact output length to the input row count while allowing any column count. Removing the annotation on `a` alone is a source error because the law would have no matching heading. The recursive law constrains each successful return. Lifting contributes the `batch` axis.

When both the declared arguments and the result are scalar cells, a concrete result law supplies the prediction for a pure equation. This covers numeric, flag, text and character results. In `Triangle ℤ`, no value for `n` is needed. The compiler and runtime still check overloads and agree the input frames. With no cells to evaluate, the result has that agreed shape and the declared element kind. With concrete cells, every executed branch must satisfy the law.

A data-dependent guard can still block a query if the result needs information beyond a scalar law. For example, a vector of unknown length may need a concrete input to determine its storage.

## Verification obligations

The [argument check](18-functions.md#when-argument-forms-are-checked) precedes the body. The result check uses the extent bindings of that application. In `Totals`, `m` comes from the actual `row` axis. The result must be an integer vector with that label and length, even when the caller supplied a verb value or read the input at execution.

A known contradiction between the declared and supplied result kinds, ranks, labels or lengths is a source error. When a result is known only at execution, check it on return, before its caller can use it. A mismatch faults at that boundary. The obligation covers early returns through guards and [tag propagation](26-error-handling.md#tag-propagation).

The first example invents a length variable. The second returns the wrong element kind.

```hapanta reject
⍝ unbound result extent
Keep ℤ[row:n] ⊨ ℤ[row:m]
Keep xs∷ℤ[row:n] ← xs
```

```hapanta reject
⍝ result violates law
Double ℤ ⊨ text
Double x∷ℤ ← x + x
```

Here the result passes through a record field. The reference compiler accepts the source and checks the value on return. The input binds `m` to two. The returned vector has three rows, so the call faults.

```hapanta fault
⍝ result violates law
Pass spec ← spec.value
Keep ℤ[row:m] ⊨ ℤ[row:m]
Keep xs∷ℤ[row:m] ← Pass ⟨value: (1‿2‿3)@[row]⟩
⎕ std.io.console.Print Keep (1‿2)@[row]
```

## Alternatives in a lifted answer

A scalar result law may name an alternative of scalar records. A successful body supplies one actual record per use. The common element description of a batch is known in advance. Different positions can therefore return different tags. An empty batch retains that same set of choices.

```hapanta
answer ← ⟨byte: u8⟩ ∪ ⟨bad: ℤ⟩
Read ℤ ⊨ answer
Read x∷ℤ ←
    (x < 0) ∨ x > 255 : ⟨bad: x⟩
    ⟨byte: (u8 ⍕ x).packed⟩

"One call produces mixed tags" ⊨
    a ← Read 0‿300‿17
    a ⍰ answer[3]
    a[0] ≡ ⟨byte: 0u8⟩
    a[1] ≡ ⟨bad: 300⟩
    (∷ Read ⍳ 0) ≡ answer[0]
```

## Request reply laws

A request law begins with `⎕` and describes a successful **reply**. The matching equation must also build requests. A whole, unannotated request argument can correspond to `·`. An annotated argument uses its declared form. The law itself performs no work. Saving the request, passing it to a caller or importing its builder preserves the obligation. Each performance must return concrete data matching the law before the caller can use the reply.

```hapanta
⎕ Shift i32[day:n] ⊨ i32[day:n]
⎕ Shift x∷i32[day:n] ← x + 1i32

"Check the saved request when it runs" ⊨
    pending ← Shift (1i32‿4i32)@[day]
    result ← ⎕ pending
    result ≡ (2i32‿5i32)@[day]
```

A reply with the same length and an axis named `week` would fail. A reply that returned a description in place of the array would also fail. See [requests and capabilities](23-requests.md) for the distinction between constructing and performing the operation.

A reply law can make labels available to the [argument checker](18-functions.md#when-argument-forms-are-checked) even when neither length is known. In this example the declared reply lacks `col`. The checker must reject `Totals table` without performing `Fetch`.

```hapanta reject
⍝ missing axis col
⎕ Fetch · ⊨ ℤ[row:·,item:·]
⎕ Fetch source ← source.table
Totals a∷ℤ[row:m,col:n] ← +/@col a
table ← ⎕ Fetch ⟨table: [1‿2 ⋄ 3‿4]@[row,item]⟩
⎕ std.io.console.Print Totals table
```

Change only the reply law. Now `Totals` can accept the promised table. The actual field is checked when `Fetch` returns. Its `item` axis violates the promise, so the request faults before `Totals` receives the table.

```hapanta fault
⍝ result violates law
⎕ Fetch · ⊨ ℤ[row:·,col:·]
⎕ Fetch source ← source.table
Totals a∷ℤ[row:m,col:n] ← +/@col a
table ← ⎕ Fetch ⟨table: [1‿2 ⋄ 3‿4]@[row,item]⟩
⎕ std.io.console.Print Totals table
```
