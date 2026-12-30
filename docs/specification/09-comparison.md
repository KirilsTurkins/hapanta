# Comparison, flags and bits

Hapanta distinguishes a question about corresponding elements from a question about two complete values. This distinction matters for rank, record structure, floating-point edge cases and the keys used by search operations.

## Element relations

`a = b` and `a ≠ b` produce one flag per pair of agreed elements. `<`, `≤`, `>` and `≥` perform ordered comparisons. Shape agreement precedes traversal. A scalar can therefore compare against an array. A pair of incompatible nonempty frames is an error even if every pair of individual elements would be comparable.

Numbers use their [common numeric domain](08-numbers.md#numeric-domains-and-promotion). Flags order `false` before `true`. Characters order by scalar value. Text uses lexicographic sequence order. A shorter equal prefix comes first. The comparison performs no normalization, locale-specific collation or case folding. A record has no implicit field ordering for relational comparisons. Supply a comparable projected field when ordering records.

```hapanta
"Compare positions or compare containers" ⊨
    (2‿3‿2 = 2) ≡ true‿false‿true
    (2‿3‿2 ≠ 2) ≡ false‿true‿false
    (2 = 2r1)
    2 ≢ 2r1
    [2] ≢ 2
    "app" < "apple"
    'A' < 'a'
```

The monad `≠ xs` has the separate [first occurrence](17-search.md) meaning. The monad `≢ x` counts major cells. Neither monad compares a value with an implicit argument.

## Equality inside a record

For two record cells, element equality compares the records structurally. It does not recursively lift the equality verb into their fields. In particular the numeric promotion used to compare two scalar numbers does not change the stored kind of a record field. A scalar record can extend across an array of records in an element comparison. An order relation on those records is undefined and faults.

```hapanta
"Project a field for numeric equality across kinds" ⊨
    left ← ⟨amount: 2⟩
    right ← ⟨amount: 2r1⟩
    left.amount = right.amount
    left ≠ right
    left ≠ ⟨other: 2⟩
    rows ← [left ⋄ ⟨amount: 3⟩]
    (left = rows) ≡ true‿false
    (left.amount < rows.amount) ≡ false‿true
```

```hapanta fault
⍝ unordered element form
bad ← ⟨amount: 2⟩ < ⟨amount: 3⟩
```

## Whole-value match

`a ≡ b` returns a single flag for comparable values. `a ≢ b` negates it. Match requires the same element kind, the same status as form or data, and equal ordered shapes including axis names. It then compares the relevant contents. No frame lifting, axis permutation, numeric promotion or scalar extension is applied.

- Arrays match at corresponding positions. An empty array retains information about its element form and trailing dimensions.
- Records have the same field names and matching corresponding values. Construction order is irrelevant. A box compares its payload as one nested value.
- Forms compare descriptions. A form with an unknown extent and a form with a known extent can admit the same particular value without matching each other. Use `⍰` to ask about admission.
- Ordinary verb, request and resource values have no general structural equality. A [revision token](25-concurrency.md) has an explicit identity comparison. A sealed form can be compared by its nominal identity without opening an instance.

```hapanta
"Shape participates in match" ⊨
    labels ← (3‿5)@[day]
    labels ≢ 3‿5
    labels ≢ (3‿5)@[route]
    labels ⍰ ℤ[day]
    (∷labels) ≢ ℤ[day]
    ⟨left: 3, right: [4]⟩ ≡ ⟨right: [4], left: 3⟩
    (0 ↑ [9i32]) ≢ 0 ↑ [9u32]
```

## Floating comparisons

Numeric equality treats the two signs of zero as equal. An ordered relation involving a NaN is false. Equality to a NaN is false, including when both operands are the same NaN. Elementwise inequality is true in that case.

Whole-value match distinguishes signed zeros and treats all NaNs of the same width as matching. The [binary representation](10-encoding.md#binary-fields) retains payload information that match deliberately ignores. Stable grade and key classification consequently answer different questions about the two signed zeros.

```hapanta
"Floating equality and match" ⊨
    nan ← 0f64 ÷ 0f64
    0f64 = ¯0f64
    0f64 ≢ ¯0f64
    nan ≠ nan
    nan ≡ nan
    ¬ nan ≤ 0f64
    (0f64 ⌊ ¯0f64) ≡ ¯0f64
    (0f64 ⌈ ¯0f64) ≡ 0f64
```

## Boolean verbs

`¬` complements each flag. `∧` requires both flags to be true. `∨` requires at least one. `⊻` requires exactly one. All four operations take flag cells and return flag cells. Dyads evaluate both operands under the [ordinary expression rules](05-evaluation-order.md).

| Left | Right | And | Or | Exclusive or |
| --- | --- | --- | --- | --- |
| false | false | false | false | false |
| false | true | false | true | true |
| true | false | false | true | true |
| true | true | true | true | false |

The fold `∧/` asks whether every flag is true and `∨/` asks whether any is true. On a typed empty flag vector the answers are respectively true and false. An elementwise expression produces a mask of the agreed shape. Reducing the mask to one flag changes its role from a selector to a possible guard.

A flag operand cannot suppress evaluation of the other operand. A false left input already determines the mathematical result of conjunction, but it does not prevent this fault. Use a [guard](05-evaluation-order.md#completion-of-an-equation) to avoid a call on an invalid divisor.

```hapanta fault
⍝ division by zero
safe ← (5 < 3) ∧ (0 = 5 ÷ 0)
```

## Fixed-width bit operations

The postfix modifier `∵` applies the corresponding Boolean function independently to the bits of a fixed integer. `¬∵` complements a word. `∧∵`, `∨∵` and `⊻∵` take two words of exactly the same kind. The result retains width and signedness. The signed interpretation uses two's complement. The sign bit participates like every other bit.

```hapanta
"Mask and toggle a byte" ⊨
    word ← 12u8
    mask ← 10u8
    (word ∧∵ mask) ≡ 8u8
    (word ∨∵ mask) ≡ 14u8
    (word ⊻∵ mask) ≡ 6u8
    (¬∵ 0u8) ≡ 255u8
    (¬∵ 0i8) ≡ ¯1i8
    (word ⊻∵ word ⊻∵ mask) ≡ mask
```

In the first operation the low nibbles are 1100 and 1010. Only bit three is set on both sides, producing 1000. Applying the same toggle twice restores the original bits. Exact integers have no implicit bit width. There is no implicit reinterpretation of a floating number, flag array or differently signed word.
