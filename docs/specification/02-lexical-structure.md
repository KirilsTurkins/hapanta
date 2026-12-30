# Lexical structure

Source text is a sequence of Unicode scalar values encoded as UTF-8. Tokenization preserves spelling. Two characters that render alike can produce different tokens. For instance `∣` is U+2223, `∖` is U+2216 and `\` is U+005C. The [glyph index](30-glyphs.md) lists the code points of the language symbols.

## Decoding and source locations

The source reader consumes one optional UTF-8 byte order mark at the start of the file. It rejects NUL, incomplete sequences, invalid continuations, overlong encodings, surrogates and values above U+10FFFF. These checks also apply inside comments and literals. The reader performs no compatibility folding or case conversion.

Line and column numbers in a source diagnostic begin at one. One decoded scalar advances a column by one regardless of byte count, displayed width or combining behavior. A CR, LF or CR followed by LF ends a physical line. A CRLF pair counts as one terminator. The first character of the next line is at column one. A language server using UTF-16 offsets must translate the positions of supplementary characters.

In `α ← 1 * 2` the unrecognized asterisk is at column 7. The two bytes of `α` contribute one column. The multiplication glyph is `×`. Replacing every asterisk in a file would also change literals and comments.

## Separation and comments

U+0020 separates tokens. Outside a literal or comment a horizontal tab is an error. Layout can also distinguish a suffix from a verb. In `m@[row,col]` the `@` and opening bracket touch. In `labels @ [1‿2 ⋄ 3‿4]` the separated bracket starts the right argument of the axis verb. Likewise `+/@row` selects an axis for a fold. The label immediately follows `@`.

Outside a literal, `⍝` discards the remainder of the physical line. A discarded closing delimiter cannot close a group. A line containing only spaces and a comment contributes no statement and cannot end a body. For example, the following array has two rows even though a comment intervenes.

```hapanta
"Comments and logical lines" ⊨
    grid ← [1‿2 ⋄    ⍝ the ] in this comment is ignored
            3‿4]
    (⍴ grid) ≡ 2‿2
    "⍝" ≡ text ⊥ ['⍝']
```

An open group suppresses the statement break until the matching closer. The pairs are `()`, `[]`, `{}`, `⟨⟩` and `⟦⟧`. Crossed, excess and unclosed delimiters are errors. End of file terminates a complete final statement even when the file lacks a final line break.

## Layout of bodies

The first token on a logical line determines indentation. Module statements begin at column one. An equation ending in `←` or `⇐`, or a test ending in `⊨`, requires a subsequent nonempty logical line indented farther than the heading. That line sets the indentation of the body. Further siblings start at exactly that column. A dedent must return to an enclosing level. No particular number of spaces per level is imposed by the grammar.

A value binding, a guard, a tag binding and a result law require a right side on the same logical line. To continue a long expression, open a group before the physical break. An extra indentation level alone cannot continue it. In this example the first logical line ends immediately after the arrow, where a simple binding requires an expression.

```hapanta reject
⍝ expected an expression after
amount ←
    40 + 2
```

## Identifiers and roles

A name starts with an admitted name character. Subsequent characters are admitted name characters or ASCII digits. Scanning takes the longest such sequence. An underscore has its own syntactic role. The spelling `line2` is one name, whereas `line_2` contains three tokens. Names are case sensitive. ASCII digits alone cannot start a name.

The Windows x64 profile uses the following precise ranges, inclusive. The exclusions take precedence. These ranges are a scanner rule, independent of the platform's Unicode category database.

| Class | Code points |
| --- | --- |
| Latin and extensions | U+0041 through U+005A, U+0061 through U+007A, U+00C0 through U+02AF |
| Other scripts | U+0370 through U+1FFF, U+3040 through U+D7AF, U+F900 through U+FAFF, U+20000 through U+3134F |
| Additional names | `∆`, `ℤ`, `ℚ` |
| Exclusions | Operator and punctuation glyphs, high minus and the comment marker |

The initial character determines grammatical role. A verb name starts with `A` through `Z`, `∆`, U+00C0 through U+00DE except U+00D7, U+0391 through U+03AB, or U+0410 through U+042F. Other admitted initials are data names. `∆` belongs to the name. It permits verb spelling in uncased scripts. `∆` and Greek capital delta `Δ` are distinct. The final component of a qualified path determines the role of the complete reference.

```hapanta
width ∆area height ← width × height
"Name roles" ⊨ (3 ∆area 4) ≡ 12
```

`true` and `false` denote flags. `ℤ`, `ℚ`, `char`, `text`, `flag`, `unit` and the width names listed under [built-in forms](07-type-system.md#built-in-forms) denote forms. Qualification roots and lexical bindings have separate [resolution rules](04-names.md).

## Numeric tokens

In these productions a quoted string is literal source. Brackets mean optional material and braces mean repetition. `digit` is an ASCII decimal digit. `hex` is a digit or a letter from A through F in either case.

```ebnf
digits    = digit { digit }
sign      = [ "¯" ]
integer   = sign digits
hexNumber = sign "0x" hex { hex }
ratio     = integer "r" digits
decimal   = integer [ "." digits ] [ "e" sign digits ]
number    = hexNumber | ratio | decimal [ suffix ]
suffix    = ( "i" | "u" | "f" ) digits
```

Scanning a decimal point requires a digit on its right. A decimal therefore needs digits on both sides of the point. The exponent marker is lowercase `e`. `¯` starts a signed literal or exponent and must touch its digits. The ASCII minus in `- 3` is an applied verb. The scanner recognizes the hexadecimal branch before looking for width suffixes. Thus `0xff32` is an exact hexadecimal integer. The ratio branch ends after the denominator.

An unsuffixed decimal with neither point nor exponent denotes an exact integer. A point, exponent or rational separator selects `ℚ`. A rational denominator must be positive. An integer suffix requires an integer spelling within its range. A floating suffix selects its stated precision even on a spelling such as `3f32`. Valid widths are defined by the [numeric domains](08-numbers.md). Unsupported suffixes, out-of-range literals and a missing exponent are errors.

```hapanta
"Spelling determines the numeric domain" ⊨
    0x2A ≡ 42
    4.2e1 ≡ 42r1
    1e¯2 ≡ 1r100
    (∷¯128i8) ≡ i8
    (∷3f32) ≡ f32
```

## Interpreting a numeric token

A signed decimal with `p` digits after the point and exponent `e` contributes its signed digit string with the point removed, multiplied by ten to the power `e - p`. Take `e` as zero when the exponent is absent. Thus `¯2.50e¯1` means `¯250` times ten to the power `¯3`. Its exact value is `¯1r4`. The lexical presence of the point still matters when the value happens to be integral.

| Token | Domain | Interpretation |
| --- | --- | --- |
| `0x1e2` | `ℤ` | Three hexadecimal digits, value 482 |
| `1e2` | `ℚ` | 100 as a rational |
| `1.00` | `ℚ` | 1 as a rational |
| `¯128i8` | `i8` | Lower endpoint of the signed byte range |
| `0.1f32` | `f32` | A rounded binary value, different from `1r10` |
| `¯0f64` | `f64` | A zero with the sign bit set |

An explicit minus in a signed token is part of the range check. The token `¯128i8` fits. In `- 128i8` the positive literal must fit before the monadic verb can run. An unsigned literal cannot include the negative sign, even on zero. A rational denominator of all zeros is a source error.

```hapanta reject
⍝ zero denominator
part ← 5r000
```

The Windows profile accepts an explicit exponent from -100000 through 100000 when constructing an exact decimal. The bound is on the written exponent before subtracting the number of fractional digits. An out-of-range exact exponent can pass syntax and analysis, then fail when the program evaluates the literal. A floating suffix uses the range of its own format.

```hapanta fault
⍝ decimal exponent out of range
distance ← 1e100001
```

## Quoted literals

Single quotes enclose one scalar after escape processing. Double quotes enclose atomic text of any length. An adjacent lowercase `b` before the opening double quote instead creates a positional vector of UTF-8 bytes. Recognition of this prefix precedes ordinary name scanning at the token boundary. In `b "A"` the name and text are separate tokens.

| Spelling inside a literal | Decoded value |
| --- | --- |
| `\n`, `\r`, `\t` | LF, CR and horizontal tab respectively |
| `\\` | One backslash |
| `\"`, `\'` | A double or single quote |
| Two consecutive copies of the active delimiter | One copy of the delimiter, continuing the literal |

A physical newline cannot occur inside a token. Unknown escapes fail. A string of two scalars that displays as one combined character is still too long for a character literal. A byte literal encodes the decoded characters. For arbitrary binary data use a vector such as `0u8‿255u8`.

```hapanta
"Quoting and UTF-8" ⊨
    "a""b" ≡ "a\"b"
    (⊤ "\r\n") ≡ 13u8‿10u8
    b"β" ≡ 206u8‿178u8
    (∷'β') ≡ char
```

The following input is well-formed UTF-8 but fails as a single character token.

```hapanta reject
⍝ a character holds one Unicode scalar
letter ← 'ab'
```
