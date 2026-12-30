# Records and alternatives

A record is a scalar mapping a finite set of distinct names to values. A field may contain another record, an array of any rank or a callable value. A record form specifies the **complete** set of names and a form for each field. An alternative admits values described by any of its choices.

## Names and construction

A literal field has the spelling `name: expression`. Parenthesizing the name position, as in `(key): price`, evaluates `key` to obtain one nonempty text. A period separates components of a path and cannot occur within a name. A NUL character is also forbidden. Spaces and uppercase initials are legal in computed names. They do not change the syntactic role of the following expression.

The constructor visits fields in source order, evaluating each computed name before its value. Repeating a static name is a source error. Repeating a name discovered during evaluation is a fault. Once constructed, the record has no observable insertion order. Its identity depends on names and contents. The zero-field record `⟨⟩` is the unique value of `unit`.

`r.size` requires an existing field. `r.(k)` imposes the same requirement using a computed name. Both operations are available on a record form. The latter spelling retrieves one name even when it contains spaces. It does not interpret a path.

```hapanta
"Enumerate fields, read a form and attach a method" ⊨
    k ← "price per kg"
    offer ← ⟨(k): 7, kg: 5, cost: {⍵ × 7}⟩
    (⍙ offer) ≡ "cost"‿"kg"‿"price per kg"
    Cost ← offer.cost
    (Cost offer.kg) ≡ offer.kg × offer.(k)
    (⟨(k): ℤ⟩).(k) ≡ ℤ
    (⍙ ⟨⟩) ≡ 0 ↑ [""]
```

```hapanta fault
⍝ duplicate field total
k ← "total"
⎕ std.io.console.Print ⟨total: 8, (k): 9⟩
```

## Enumeration and optional access

`⍙ r` returns a positional vector of names in ascending text order. For an array of records it uses the element form, even when the frame is empty. On a field view it gives the successive path components in traversal order. A view containing an index has no simple field path and gives an empty vector.

For `p ⍙ r`, `p` must be a nonempty dotted text path with valid components or a direct field view. Malformed components and indexed views are errors. Starting with `r`, visit each component once. A missing field or a component requiring traversal through a non-record produces `⟨exists: false, value: ⟨⟩⟩`. Reaching the end produces `⟨exists: true, value: v⟩`, where `v` is the reached value. Testing `exists` distinguishes a missing field from a present empty value.

```hapanta
"Optional access preserves unit and empty data" ⊨
    item ← ⟨ack: ⟨⟩, body: ⟨raw: b""⟩⟩
    path ← _.body.raw
    (⍙ path) ≡ "body"‿"raw"
    (path ⍙ item) ≡ "body.raw" ⍙ item
    (path ⍙ item).value ≡ b""
    ("ack" ⍙ item).exists
    ¬ ("ack.user" ⍙ item).exists
    ¬ ("body.raw.length" ⍙ item).exists
```

## Combining fields

The following operations apply to scalar data records. They preserve the source values. All choices of retained fields use the original names.

| Operation | Rule |
| --- | --- |
| `r ∪ s` | Use every field in either record. Where names coincide, use the entire field value from `s`. |
| `r ∩ names` | Keep fields whose names occur in the right operand. |
| `r ∖ names` | Keep fields whose names do not occur in the right operand. |

The filter accepts one text or a vector of texts, including an empty selection. Repeated and unknown names have no further effect. A right-hand replacement can change the form of a field. To preserve other fields inside a nested record use [structural update](15-selection.md).

```hapanta
"Right bias replaces a whole nested value" ⊨
    a ← ⟨id: 4, extra: ⟨cost: 20⟩⟩
    b ← ⟨extra: ⟨paid: true⟩⟩
    (a ∪ b).extra ≡ b.extra
    (a ∩ "id"‿"none"‿"id") ≡ ⟨id: 4⟩
    (a ∖ ⍙ a) ≡ ⟨⟩
    a.extra.cost ≡ 20
```

## Rows, columns and nested arrays

Given an array of records with frame `F`, a field selection takes the field at every position in that frame. Scalar fields produce arrays of frame `F`. If every selected field has the same array shape `S`, the resulting axes are `F` followed by `S`. Those axes must form a legal shape. A [box](12-abstraction.md) can keep `S` entirely inside one scalar.

Monadic `↑` on a nonempty record of arrays requires exactly the same non-scalar shape, including axis names and order, in every field. It builds one record at every coordinate. On an array of records it projects all fields to produce a record of columns. These conversions also operate on forms. They are inverse when the record elements have scalar fields. For nested arrays, projection exposes additional axes and can lose the boundary between the frame and field shape.

```hapanta
"An empty table still has columns" ⊨
    c ← ⟨id: (7‿9)@[row], tax: (2‿3)@[row]⟩
    t ← ↑ c
    t[row: 1] ≡ ⟨id: 9, tax: 3⟩
    (↑ t) ≡ c
    (∷ (0 ↑ t).tax) ≡ ℤ[row:0]
    (⍙ 0 ↑ t) ≡ "id"‿"tax"
```

When records with the same names stack, corresponding field forms must have matching kinds, ranks and axis labels. Differing lengths at corresponding positions widen to unknown lengths. This comparison recurses through record fields. It preserves every equal length. Selecting one record recovers the actual lengths. Projecting across unequal lengths cannot form a rectangular column, so the program must keep the rows separate or box the results.

```hapanta
Sample n ← ⟨n: n, run: 2‿n ⍴ ⍳ 2 × n⟩

"A varying inner length leaves the row count intact" ⊨
    t ← Sample¨ 1‿3
    row ← ⟨n: ℤ, run: ℤ[2,·]⟩
    (∷ t) ≡ row[2]
    (⍴ t[1].run) ≡ 2‿3
    runs ← {⊂ ⍵.run}¨ t
    (⊃ runs[0]) ≡ t[0].run
```

## Alternative forms

With record forms or existing alternatives on both sides, `A ∪ B` describes a choice. Nested choices flatten into one list, keeping the left choices before the right ones. The alternatives are tried in declaration order with the [length bindings](07-type-system.md#dimensions-and-constraints) of the surrounding check. Membership requires one successful choice. It does not add fields, coerce a payload or turn a failing check into an error record. A **tag** is an ordinary field name distinguishing a case, typically in a one-field record. Disjoint tags allow [equations](18-functions.md) to select behavior by case.

```hapanta
reply ← ⟨found: ℤ⟩ ∪ ⟨missing: unit⟩

"Give unlike tags a shared element form" ⊨
    a ← ⟨found: 17⟩
    b ← ⟨missing: ⟨⟩⟩
    a ⍰ reply
    ¬ ⟨found: 17, missing: ⟨⟩⟩ ⍰ reply
    ⟨mixed: batch⟩ ↞ reply[·] ↑ (⊂ a)‿(⊂ b)
    batch ⍰ reply[2]
    batch[1] ≡ b
    (⍰ batch).choices[0].pattern ≡ ⟨found: ℤ⟩
```

The declared element form supplies information that stacking the two records alone cannot infer. [Checked assembly](13-arrays.md#checked-assembly) also reports the position of a value that violates the declaration. [Tag propagation](26-error-handling.md#tag-propagation) describes how an equation can return early on a different case.
