# Text, bytes and radices

The encoding verbs have several domains. The left operand of `⊥` distinguishes a target form from a radix. The right operand distinguishes character data, a stream of bytes, a final byte axis and a vector of digits. Choosing the correct unit is part of the call.

## Text as an atom

A `text` value holds a sequence of Unicode scalars. It is one scalar value even when empty. A `char` value holds exactly one Unicode scalar. `b""` is a positional vector of zero bytes. Thus `≢ ""` is one while `≢ b""` is zero. To address a position in a text, choose a unit and turn it into a vector first.

| Expression | Result unit and shape |
| --- | --- |
| `⊤ word` | Positional vector of UTF-8 bytes, form `u8[·]` when the input is described only by `text` |
| `char ⊥ word` | Positional vector with one `char` for each scalar |
| `u32 ⊥ word` | Positional vector of unsigned scalar code points |
| `u32 ⊥ letters` | One code point per `char` cell with all original axes preserved |
| `char ⊥ codes` | One `char` per `u32` cell after validating every scalar |
| `text ⊥ vector` | One text from a positional vector of `char`, `u32` or valid UTF-8 `u8` |

The scalar domain runs from U+0000 through U+10FFFF excluding U+D800 through U+DFFF. A decoded text value can contain a zero scalar even though the [source reader](02-lexical-structure.md) rejects a literal NUL byte in a file. No primitive in the table normalizes, changes case or segments grapheme clusters. For user-perceived text boundaries select an operation such as `std.text.Graphemes` from the library edition.

```hapanta
"Two scalars in three bytes" ⊨
    word ← "Aβ"
    (≢ word) ≡ 1
    (⊤ word) ≡ 65u8‿206u8‿178u8
    (char ⊥ word) ≡ 'A'‿'β'
    (u32 ⊥ word) ≡ 65u32‿946u32
    (text ⊥ 65u32‿946u32) ≡ word
    (text ⊥ ⊤ word) ≡ word
    (≢ char ⊥ "") ≡ 0
```

Conversion of character arrays respects shape. Given a matrix of `char`, `u32 ⊥ matrix` is a matrix of code points. A caller seeking one text must choose the order of its characters and feed a positional vector to the text constructor. The conversion of one scalar text producing a vector is a different case.

## Invalid sequences

A strict decoder consumes the entire input. It rejects unexpected continuation bytes, truncated sequences, overlong encodings, encoded surrogates and scalars above the Unicode limit. A malformed UTF-8 sequence is identified by its starting byte, counting from zero. A byte order mark in a data vector is input data and occupies three bytes.

The faulting form `text ⊥ bytes` suits a precondition. The checked form `text ⍕ bytes` returns `⟨packed: word⟩` or `⟨mismatch: offset⟩`. The library operation `std.text.FromUtf8` instead uses `decoded` and `invalid`. Choose the correct tags when propagating the result.

```hapanta
"Data errors can remain values" ⊨
    truncated ← 65u8‿206u8
    (text ⍕ truncated) ≡ ⟨mismatch: 1⟩
    (std.text.FromUtf8 truncated) ≡ ⟨invalid: 1⟩
    (text ⍕ b"") ≡ ⟨packed: ""⟩
    (text ⍕ 192u8‿128u8) ≡ ⟨mismatch: 0⟩
```

```hapanta fault
⍝ invalid Unicode scalar at index 1
letters ← char ⊥ 65u32‿55296u32
```

## Binary fields

The numeric case of `⊤ x` accepts fixed integers and floating values. Append one axis to the input shape. The length of that axis is the field width in bytes, most significant byte first. The element form becomes `u8`. Each signed integer uses its two's-complement representation. Floating fields preserve the bit pattern, including signed zeros and NaN payloads.

| Input element | Final axis length |
| --- | ---: |
| `i8`, `u8` | 1 |
| `i16`, `u16` | 2 |
| `i32`, `u32`, `f32` | 4 |
| `i64`, `u64`, `f64` | 8 |

A scalar input gives a positional vector. A positional array gains a positional axis. A named frame gains the first available name from `byte`, `byte1`, `byte2` and so on. The extra axis exists even at width one and even when the frame has no elements.

For the inverse, `T ⊥ bytes` requires a scalar fixed-width target form and a `u8` array of positive rank. Require the exact final extent for `T`, remove that axis, and interpret each row as one field. An unknown final length in a form query leaves a width check for concrete data. An actual mismatched length fails even with no rows. The target need not be the original kind when an intentional bit reinterpretation is wanted.

```hapanta
"Field boundaries and byte order" ⊨
    words ← 258i16‿¯2i16
    big ← ⊤ words
    big ≡ [1u8‿2u8 ⋄ 255u8‿254u8]
    (i16 ⊥ big) ≡ words
    (, ⌽⍤1 big) ≡ 2u8‿1u8‿254u8‿255u8
    (u16 ⊥ big) ≡ 258u16‿65534u16
    (⊤ u16[byte:0]) ≡ u8[byte:0,byte1:2]
    (u32 ⊥ ⊤ ¯0f32) ≡ 2147483648u32
```

For little-endian fields reverse each final byte vector with `⌽⍤1`. Reversing the entire flattened stream also reverses field order. With two 16-bit integers this distinction is already visible. For a stream of unknown length, validate the count or use a checked reader such as `u16 std.bytes.UnpackLittle bytes` before expecting whole fields.

## Radix encoding

With a scalar exact integer base `b ≥ 2` and a nonnegative exact integer `n`, `b ⊤ n` emits the shortest nonempty positional vector of exact digits. The most significant digit comes first. The representation of zero is `[0]`. A form-only query cannot in general determine the length.

A positional vector of exact radices instead specifies one place for each element. Every radix must be at least two. Starting at the final position, divide the remaining number by that position's radix, write the remainder and continue with the quotient. A nonzero quotient after the first position is a capacity fault. Equivalently, `n` must be less than the product of the radices. A typed empty radix vector admits only zero and yields an empty digit vector.

## Radix decoding

`bases ⊥ digits` consumes a positional vector of exact or fixed-width integer digits. A scalar exact radix applies to every position. A vector of exact radices must have exactly the length of the digits. Start the accumulator at zero. At each position check `0 ≤ digit < radix`, multiply the accumulator by the radix and add the digit. Check the first digit as well. The result is an exact integer. Decoding an empty digit vector yields zero.

```hapanta
"Fixed and variable places" ⊨
    clock ← 24‿60‿60
    (clock ⊤ 3661) ≡ 1‿1‿1
    (clock ⊥ 0‿2‿3) ≡ 123
    (2 ⊤ 5) ≡ 1‿0‿1
    (2 ⊤ 0) ≡ [0]
    (10 ⊥ b"258" - 48u8) ≡ 258
    (clock ⊤ clock ⊥ 0‿0‿9) ≡ 0‿0‿9
```

The radix vector `24‿60‿60` can encode through 86,399. Its first place still has a maximum of 23. The result of decoding then re-encoding preserves leading zeros for a vector of radices. A scalar radix can discard them because it specifies shortest representation.

```hapanta fault
⍝ value exceeds radix capacity
tooLate ← 24‿60‿60 ⊤ 86400
```
