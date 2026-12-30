# Search, ordering and groups

Three questions have different result types. Does the vector contain a value? Where is its first occurrence? At which boundary could it be inserted in order? Membership, lookup and insertion search answer those questions respectively. The last question requires an ordering. The first two only require [whole-item match](09-comparison.md).

## Membership and first occurrence

A key collection is a vector. Search compares like element forms and does not widen numeric keys to make them match. Records and boxes can serve as structural keys. Verbs, requests and opaque handles are outside the key domain. Whole-item match places all NaNs of the same width in a single class and distinguishes the two signs of floating zero.

- `queries ∊ keys` returns a flag at each query position. The result is true when at least one key matches.
- `keys ⍳ queries` returns `⟨found: i⟩` for the least matching zero-based position and `⟨absent: ⟨⟩⟩` otherwise.

The query may be a scalar. Its shape and labels carry the answers. In both operations an empty key vector supplies no matches. A lookup result therefore needs no out-of-range sentinel.

```hapanta
"Keep the query frame and prefer the first duplicate" ⊨
    keys ← "c"‿"a"‿"c"
    q ← ("a"‿"x"‿"c")@[query]
    (q ∊ keys) ≡ (true‿false‿true)@[query]
    answer ← keys ⍳ q
    answer[0] ≡ ⟨found: 1⟩
    answer[1] ≡ ⟨absent: ⟨⟩⟩
    answer[2] ≡ ⟨found: 0⟩
    (@ answer) ≡ ["query"]
```

A mismatch of key forms is a fault. In the following expression both sides can represent zero, but the query has form `u8` and each key has form `ℤ`. To ask a membership question about bytes, use `0u8 ∊ 0u8‿1u8`. To search the exact integers, convert the query explicitly.

```hapanta fault
⍝ different key forms
bad ← 0u8 ∊ 0‿1
```

## Stable set operations

The following operations require compatible vectors. Dyads require equal axis names, with two positional axes considered equal. The left label survives. The output length generally depends on values.

| Expression | Visit order and retention |
| --- | --- |
| `∪ x` | Keep the first occurrence of each item of `x` |
| `x ∪ y` | Visit `x` then `y`, keeping the first occurrence across both |
| `x ∩ y` | Visit `x` and keep the first occurrence of each item present in `y` |
| `x ∖ y` | Visit `x` and keep every occurrence of each item absent from `y` |

The last operation can preserve duplicates. Swapping the arguments to intersection can change result order. [Records and alternatives](11-records.md) give the cases for scalar records and record forms.

```hapanta
"Preserve encounter order" ⊨
    x ← 4‿1‿4‿3‿1
    y ← 3‿8‿1
    (∪ x) ≡ 4‿1‿3
    (x ∪ y) ≡ 4‿1‿3‿8
    (x ∩ y) ≡ 1‿3
    (y ∩ x) ≡ 3‿1
    (x ∖ y) ≡ 4‿4
```

## Grade and insertion boundaries

`⍋ x` produces a positional permutation of exact integer indices placing the key vector in ascending order. `⍒ x` gives the descending permutation. Keys must be ordered scalar data such as numbers, flags, text or characters. Equal keys retain input order in **both** directions. A descending grade therefore cannot in general be obtained by reversing an ascending one. Both orderings put unordered floating values last. The two signs of zero tie for sorting.

The dyads `keys ⍋ probes` and `keys ⍒ probes` require the corresponding order to give insertion boundaries. Each result is before the first equal key or, in its absence, at the boundary between the preceding and following keys. The boundary may be the length of the vector. The result has the probe shape and axis names.

For each probe, initialize the lower bound to zero and the upper bound to the key count. While they differ, take the floor of their average. If that key precedes the probe, advance the lower bound to one past the midpoint. Otherwise set the upper bound to the midpoint. Return the final lower bound. Global ordering is never checked by this search. On unsorted data the computed crossing has no guarantee of being a valid insertion position.

```hapanta
"Stable ties and the insertion boundary" ⊨
    x ← 5‿2‿5‿1
    (⍋ x) ≡ 3‿1‿0‿2
    (⍒ x) ≡ 0‿2‿1‿3
    asc ← x[⍋ x]
    (asc ⍋ 0‿2‿5‿6) ≡ 0‿1‿2‿4
    (x[⍒ x] ⍒ 5‿3‿1) ≡ 0‿2‿3
```

“Equal” for a boundary means tied under the selected ordering. Consider the two signs of zero. Stable grade leaves their input order alone. The negative zero probe has insertion boundary zero, before either sign. Lookup by whole-item match finds the negative sign at position one.

```hapanta
"A sorting tie can span two matching classes" ⊨
    samples ← 0f64‿¯0f64‿2f64
    (⍋ samples) ≡ 0‿1‿2
    (samples ⍋ ¯0f64) ≡ 0
    (samples ⍳ ¯0f64) ≡ ⟨found: 1⟩
```

For an unsorted input the midpoint rule still determines a result. In `2‿4‿1 ⍋ 3`, the first midpoint has value 4 and moves the upper bound to 1. The next has value 2 and moves the lower bound to 1. The returned boundary is 1, though inserting there leaves a smaller key at the end.

A vector of records can participate in membership and classification. To order it, choose an ordered field and use its grade to select the records. For instance, `items[⍋ items.code]` keeps equal codes in encounter order.

```hapanta fault
⍝ grade requires ordered keys
bad ← ⍋ [⟨code: 1⟩ ⋄ ⟨code: 2⟩]
```

## Pattern starts and cuts

For compatible vectors `p` and `x` with matching labels, `p ⍷ x` marks every position at which the whole nonempty pattern matches. It gives one flag per item in `x`. An incomplete suffix fails to match. Matches may overlap. Scalar text requires a deliberate choice of [representation](10-encoding.md) before vector search.

`p ⊆ x` splits a vector using the same nonempty pattern as a delimiter. Starting on the left, emit the prefix before a match and resume after the entire delimiter. Always emit the remaining suffix, even if it is empty. Leading, adjacent and trailing delimiters can all produce empty pieces. No match yields one piece containing the original data.

```hapanta
"Starts can overlap while delimiters are consumed" ⊨
    (b"aa" ⍷ b"aaaa") ≡ true‿true‿true‿false
    pieces ← b"aa" ⊆ b"aaaa"
    (≢ pieces) ≡ 3
    (⊃ pieces[1]) ≡ b""
    (b"x" ⊆ b"") ≡ [⊂ b""]
```

An empty input and an empty delimiter are distinct cases. The final assertion above splits an empty input once. An empty delimiter cannot advance after a match and fails even on a nonempty input.

```hapanta fault
⍝ expected a nonempty pattern
bad ← b"" ⊆ b"abc"
```

Two record shapes on the left of `⊆` provide other ways of choosing the pieces. Every mode returns a positional vector of boxes. Each payload retains the source element form and axis name.

- `⟨cut: c, keep: k⟩` supplies flag vectors matching the data length and axis name. A true cut ends a piece and consumes the item, irrespective of `keep`. For remaining items, a true keep retains the item. Omitting `keep` retains all remaining items. Always emit a final piece.
- `⟨start: a, stop: b⟩` supplies equally long positional integer vectors. The widths may differ. Pair their entries in order and use the [half-open slice rules](15-selection.md#positions-and-boundaries). Check each pair before a mapped consumer runs. Repeated, overlapping and empty ranges are legal. Empty endpoint vectors give zero boxes.

```hapanta
"Filter within pieces or gather independent spans" ⊨
    raw ← b"a-b,,c"
    p ← ⟨cut: raw = 44u8, keep: raw ≠ 45u8⟩ ⊆ raw
    p ≡ (⊂ b"ab")‿(⊂ b"")‿(⊂ b"c")
    bounds ← ⟨start: 2u8‿0u8‿1u8, stop: 4‿3‿1⟩
    (bounds ⊆ b"abcd") ≡ (⊂ b"cd")‿(⊂ b"abc")‿(⊂ b"")
```

## Classification and grouped application

Scan a key vector once in logical order. Give a newly encountered key the next class number, starting at zero. Each key also has a zero-based occurrence number within its class. Monadic `≠` marks first occurrences. `⊐` gives class numbers and `⊒` gives occurrence numbers. Each result uses the original key axis. In particular, `(∪ keys)[⊐ keys]` reconstructs the keys.

`⊔ keys` returns one boxed positional index vector per class, in class order. `keys ⊔ values` gathers the associated values into boxes instead. Require matching vector lengths and labels. Both the group axis and each group's inner axis are positional. Within a group preserve the original order. Use the stable unique vector to associate the group positions with their keys.

```hapanta
Sum xs ← +/ xs

"Class, occurrence and aggregation use the same order" ⊨
    k ← 8‿3‿8‿8‿3
    v ← 1‿10‿2‿3‿20
    (≠ k) ≡ true‿true‿false‿false‿false
    (⊐ k) ≡ 0‿1‿0‿0‿1
    (⊒ k) ≡ 0‿0‿1‿2‿1
    (∪ k)[⊐ k] ≡ k
    (⊃ (⊔ k)[0]) ≡ 0‿2‿3
    (⊃ (k ⊔ v)[1]) ≡ 10‿20
    (k Sum⌸ v) ≡ 6‿30
    (∷ (0 ↑ k) Sum⌸ 0 ↑ v) ≡ ℤ[0]
```

In `keys F⌸ values` the pure monad `F` receives each nonempty group of values once. Assemble its answers in class order. The [result cell constraints](14-cells.md#application-and-assembly) apply, including the need to box nonuniform arrays. Empty input creates no groups and requires a predictable result cell. An implementation can share classification across these operations or accumulate per class, provided it preserves the result, the order within each group and the first visible fault in group order.
