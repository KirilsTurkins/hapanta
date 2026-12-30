# Selection and structural update

Selection reads part of a value. A **view** packages a sequence of selections and field projections for reuse. Updating through that view produces a new enclosing value. All existing references retain the data they could observe before the update.

## Positions and boundaries

Given an axis of length `n`, normalize a signed negative position `p` by adding `n` once. Leave all other positions unchanged. An element index must then satisfy `0 ≤ p < n`. A slice boundary may also equal `n`. A result below zero or beyond the appropriate upper limit is a fault. Negative indexing is therefore relative to the end and never wraps around repeatedly.

An integer position can be exact or fixed-width. Each endpoint can use a different width. A slice `lo…hi` needs both endpoints and must satisfy `lo ≤ hi` after normalization. It includes the position at `lo` and excludes the one at `hi`. Equal boundaries give zero cells. On an empty axis `0…0` succeeds and scalar `0` fails.

| Selector | Action on the selected axis |
| --- | --- |
| Scalar integer | Choose that position and remove the axis |
| Slice | Retain the axis with length `hi - lo` |
| Integer vector | Gather positions in vector order, retaining the axis with the length of the vector |
| Flag vector | Keep true positions in increasing order, retaining the axis with the count of true flags |

A gather may repeat a position. Every position must be valid even when a surrounding operation would discard some of the gathered result. A mask needs exactly the selected length. If the mask is named, its name must match the selected axis. A retained axis keeps the name of the source axis.

```hapanta
"Compare a position with a singleton gather" ⊨
    x ← 10‿11‿12‿13
    x[¯1] ≡ 13
    x[[¯1]] ≡ [13]
    x[1u16…¯1i8] ≡ 11‿12
    x[4…4] ≡ ⍳ 0
    x[¯1‿0‿3] ≡ 13‿10‿13
    x[x ≥ 12] ≡ 12‿13
    (x std.array.At 4) ≡ ⟨absent: ⟨⟩⟩
```

The last expression uses a library operation for uncertain positions in a positional vector. A successful `At` returns a record with field `found`. Direct bracket selection requires success.

In the Windows profile the normalized index calculation uses signed 64-bit positions. An unsigned vector is an admissible representation, but every position actually supplied must fit in this calculation. A large unsigned value cannot become a negative position by reinterpretation. For a known source extent, a gather checks its entire list before a subsequent take can shorten the result.

```hapanta fault
⍝ index 3 outside axis of length 3
bad ← 0 ↑ (⍳ 3)[1‿3]
```

## Selector labels and predicted lengths

A mask states a condition about each existing position. Its length must agree, and a named mask must designate this same axis. An unnamed mask may select from a named array. A gather specifies a new sequence of positions. Its own label does not rename the axis or require agreement with the source. The first two results below have the same axis and elements in opposite orders.

```hapanta
"Select by correspondence or by position" ⊨
    prices ← (10‿11‿12)@[day]
    wanted ← (2‿0)@[request]
    mask ← (true‿false‿true)@[day]
    prices[mask] ≡ (10‿12)@[day]
    prices[wanted] ≡ (12‿10)@[day]
    prices[true‿false‿true] ≡ prices[mask]
```

```hapanta fault
⍝ mask does not match the selected axis
sales ← (⍳ 3)@[day]
bad ← sales[(true‿false‿true)@[site]]
```

For an index of scalar integer form, the selected axis disappears even when the value of the index is unknown. A gather of known length supplies a result length without supplying any positions. A flag vector of known length alone leaves the number of true flags unknown. Concrete flags settle that question. A slice length follows from its normalized endpoints when both and the source extent are known.

Use an equation to observe the prediction. Inside `At`, `v` is an ordinary data parameter and `v[key]` selects from it. Passing a description for `v` asks for the result of that selection. Writing `sales[i16[3]]` directly below would give brackets on a known form, which specify [dimensions](07-type-system.md#computed-dimensions).

```hapanta
v At key ← v[key]
Slice xs ← xs[1…¯1]

"Predict the surviving axis" ⊨
    sales ← ℤ[day:4]
    (sales At ℤ) ≡ ℤ
    (sales At i16[3]) ≡ ℤ[day:3]
    (sales At flag[4]) ≡ ℤ[day]
    (sales At true‿false‿false‿true) ≡ ℤ[day:2]
    (Slice sales) ≡ ℤ[day:2]
```

## More than one selector

Read a bracket list from left to right. Each unlabeled selector acts on the current leading axis. A named selector acts on the axis with that name. Selecting distinct named axes therefore has the same coordinate effect as specifying their restrictions together. Unmentioned axes retain their relative order. A name cannot occur twice in one list. The order of the selectors can still determine which invalid selection fails first.

In `a[1,2]` the first scalar removes the first axis before the second scalar acts. In `a[1…3,0]` the slice keeps the leading axis. The second selector takes the first major cell of that slice. To keep several rows and independently select a column, give the axes names.

```hapanta
"Track the surviving axes after each selector" ⊨
    a ← 3‿4 ⍴ ⍳ 12
    a[1,2] ≡ 6
    a[1…3,0] ≡ 4‿5‿6‿7
    m ← a@[row,col]
    m[col: 2,row: 1] ≡ 6
    m[row: 1…3,col: 0] ≡ (4‿8)@[row]
    m[col: 3‿1,row: 0] ≡ (3‿1)@[col]
```

## Materializing positions

The monad `⍸ mask` takes a flag vector and returns a positional vector of exact integer indices. Its dyad `T ⍸ mask` accepts a scalar integer form for the output. Only true positions need to fit. The first true position outside the chosen representation causes a fault. False positions past the limit do not affect the result. A form query generally knows the output rank but cannot infer how many flags will be true.

```hapanta
"Choose an index width from the positions retained" ⊨
    mask ← ((⍳ 300) < 3)@[sample]
    (⍸ mask) ≡ 0‿1‿2
    (i8 ⍸ mask) ≡ 0i8‿1i8‿2i8
    bytes ← b"a,b,c"
    bytes[u16 ⍸ bytes = 44u8] ≡ b",,"
```

## Views and captured selectors

A path rooted at `_` denotes a unary selector. `_.stock[day: i]` first selects the field and then one day. The selector expressions, including a computed field name, are fixed when the view is created. The root is supplied on each application. A direct field view can also serve as a [field path](11-records.md#enumeration-and-optional-access).

In `F⌾View x`, read the focus using `View`, apply `F` to it and reconstruct each enclosing level from the inside out. The result is a new root. This operation is defined for structural views. A general function that happens to compute the same selected value supplies no reconstruction steps.

```hapanta
Raise i ←
    Day ← _.stock[day: i]
    {⍵ + 1}⌾Day ⟨stock: (3‿5‿7)@[day], code: "A"⟩

"Only the selected positions change" ⊨
    (Raise 1).stock ≡ (3‿6‿7)@[day]
    (Raise 1).code ≡ "A"
    old ← ⟨stock: 4‿6‿8, paid: false⟩
    new ← {⍵ × 2}⌾_.stock[2‿0] old
    new.stock ≡ 8‿6‿16
    old.stock ≡ 4‿6‿8
    ({1}⌾_.paid old).paid ≡ 1
```

## Replacement constraints

Replacing an entire field of one record can change that field's form. Replacing an array selection must preserve the selected shape and element form. Consequently an update inside an array of records must also leave the enclosing record compatible with its array. A projection across all rows is a read operation. For a change to one record's field, select that record first, as in `_[i].price`. Surrounding form assertions continue to apply.

Each destination of an array update must be unique after normalization. A scalar result cannot fill a vector focus implicitly. If the focus computation fails, or the replacement fails the destination constraints, there is no partially updated result.

```hapanta fault
⍝ repeated destination in update
a ← 4‿6‿8
⎕ std.io.console.Print {⍵ + 1}⌾_[¯1‿2] a
```

Both positions in the last example designate the third element. The read would produce `8‿8`. Even equal candidate replacements do not define a legal write.

A slice update preserves its length and boundaries. Reversing the selected middle interval below leaves the first and last byte alone. A replacement with one scalar would change the selected shape and is illegal even if its kind agrees.

```hapanta
"Rebuild from the innermost focus" ⊨
    packet ← ⟨header: ⟨id: b"abcd"⟩, body: b"data"⟩
    middle ← packet.header.id[1…3]
    next ← ⌽⌾_.header.id[1…3] packet
    middle ≡ b"bc"
    next.header.id ≡ b"acbd"
    next.body ≡ packet.body
    packet.header.id ≡ b"abcd"
```

```hapanta fault
⍝ update must preserve the selected shape and form
bad ← {0}⌾_[1…3] ⍳ 3
```
