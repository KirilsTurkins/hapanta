# Values and forms

A **value** is a result a program can use. A **form** describes admissible values. A form can specify the kind of element, rank, labels, known extents and relations among extents. A scalar record form can in turn describe arrays in its fields. A program can pass a form explicitly or use it to predict a result.

## Built-in forms

| Form | Domain |
| --- | --- |
| `unit` | The single empty record `⟨⟩` |
| `flag` | The values `false` and `true` |
| `ℤ`, `ℚ` | Exact integers and exact rational numbers |
| `i8`, `i16`, `i32`, `i64` | Signed integers with the stated bit width |
| `u8`, `u16`, `u32`, `u64` | Unsigned integers with the stated bit width |
| `f32`, `f64` | Binary floating values of the stated width |
| `char` | One Unicode scalar |
| `text` | A sequence of Unicode scalars treated as one atom |

The numeric domains have their own [operations and conversion rules](08-numbers.md). In particular a scalar `flag` cannot stand for an integer count. A text value has rank zero regardless of its encoded length. The byte literal `b"one"` has form `u8[3]`.

A form bound to another name retains its identity. For example, `point ← ⟨x: ℤ, y: ℤ⟩` introduces a shorter name for a structural description. Another declaration with the same fields and field forms describes the same set. A [seal](12-abstraction.md) supplies distinct identity when structure alone is insufficient.

## Describing, checking and testing

The monad `∷x` describes the evaluated value of `x`. A dyad `x ∷ T` requires agreement with the form `T` and returns the checked value. The dyad `x ⍰ T` returns one flag indicating agreement. A non-form in the right position is an error even in the flag-returning variant.

```hapanta
point ← ⟨x: ℤ, y: ℤ⟩

"Descriptions preserve structure" ⊨
    origin ← ⟨y: 0, x: 0⟩
    (∷origin) ≡ point
    (origin ∷ point) ≡ origin
    origin ⍰ point
    ¬ ⟨x: 0, y: 0, z: 0⟩ ⍰ point
    ¬ [origin] ⍰ point
    [origin] ⍰ point[1]
```

Agreement checks the entire value at this boundary. It neither performs parsing nor changes the numeric representation to make a value fit. An untyped empty stack can acquire its element description from context. In `[] ∷ i16[0]` it supplies a positional empty vector of signed 16-bit integers. A nonempty `ℤ` vector whose elements happen to fit still requires a conversion.

## Dimensions and constraints

Forming an array description adds an ordered list of axes to an element description. An array has either positional axes throughout or distinct named axes throughout. Numeric lengths are nonnegative. `·` in an extent position leaves the length unconstrained. A bare data name in a dimension list denotes an axis, while a name after a colon denotes an extent variable.

| Spelling | Admitted shapes |
| --- | --- |
| `ℤ[3]` | A positional vector of exactly three integers |
| `ℤ[·,3]` | A positional matrix with three columns, including zero rows |
| `ℤ[day]` or `ℤ[day:·]` | One axis named `day` of any length |
| `ℤ[row:m,col:n]` | Independent lengths bound as `m` and `n` for use in the body and result law |
| `ℤ[row:n,col:n]` | A named square matrix, possibly zero by zero |
| `ℤ[row,col]` | A named matrix with independent extents |
| `⟨a: ℤ[row:n], b: u8[byte:n]⟩` | Two vectors whose extents must agree even though their axes and element forms differ |

For one check, begin with a fresh set of length bindings. Visit each dimension after matching its label and position. A literal length must equal the actual extent. An unbound extent variable acquires that extent. A subsequent occurrence must agree with the acquired value. Each independent check starts over. Repeated anonymous unknown lengths impose no equality.

```hapanta
parallel ← ⟨x: ℤ[time:n], y: ℤ[time:n]⟩
Fits pair ← pair ⍰ parallel

"Lengths are shared inside a check" ⊨
    short ← [3]@[time]
    long ← (4‿5)@[time]
    Fits ⟨x: short, y: short⟩
    Fits ⟨x: long, y: long⟩
    ¬ Fits ⟨x: short, y: long⟩
```

Trying an alternative uses a private set of tentative bindings. Failure of that branch must leave the next branch free to bind its own extents. A successful alternative can supply bindings needed elsewhere in the enclosing check.

In a heading, the bound length can also be used as an integer in the body. The body of `Last xs∷ℤ[day:n] ← xs[day: n - 1]` therefore has access to `n`. A zero length satisfies the heading but leaves no valid last element. Form membership alone does not establish safety.

## Carrying dimension bindings

Use `⊩` when a check needs the lengths measured by an earlier check. The monad `⊩ ⟨value: x, pattern: t⟩` starts with no bindings. The dyad `seen ⊩ ⟨value: x, pattern: t⟩` starts with the bindings in `seen`. Each field in that record names a dimension variable and holds a nonnegative scalar `ℤ` smaller than the reserved unknown length `2⁶⁴ − 1`. The empty record `⟨⟩` is a valid starting point.

```hapanta
"Share a length across independent checks" ⊨
    xs ← (5‿6)@[row]
    step ← ⊩ ⟨value: xs, pattern: ℤ[row:n]⟩
    step ≡ ⟨bound: ⟨n: 2⟩⟩
    more ← (7‿8‿9)@[row]
    (step.bound ⊩ ⟨value: more, pattern: ℤ[row:n]⟩) ≡ ⟨mismatch: ⟨⟩⟩
    step.bound ≡ ⟨n: 2⟩
```

A successful match returns `⟨bound: dimensions⟩`. The record includes the original bindings and any newly determined lengths. An unknown length in a description supplies no number. A failed match returns `⟨mismatch: ⟨⟩⟩` and discards all tentative bindings. Neither result changes the input record.

The pattern may be a form or a literal to match exactly. The check uses the supplied description of an empty vector. Use `[] ∷ ℤ[0]` to supply a typed empty integer vector. A malformed seed or a right argument other than a scalar record with exactly the fields `value` and `pattern` is an error.

## Computed dimensions

A dimension can use a pure expression for a concrete length. A literal dimension consists of unsigned decimal digits. A bare name in a dimension always has the syntactic meaning given above, even if an ordinary value of that name is in scope. To read a local integer `n` as the length, write `+n`. Monadic plus is the identity. Parentheses around a bare name alone do not turn it into a computation.

| Expression inside a form | Meaning of `n` |
| --- | --- |
| `f32[n]` | Axis named `n`, with unknown extent |
| `f32[row:n]` | Extent variable `n` on the axis `row` |
| `f32[+n]` | Positional axis with the length supplied by the value `n` |
| `f32[row:+n,col:n + 1]` | Two named axes with computed lengths |
| `f32[config.n]` | Positional axis with the length read from a field |

The expression must yield one concrete nonnegative `ℤ`. The Windows x64 profile bounds an individual length by 9223372036854775807. Shape product and storage limits apply independently. Constructing a description alone does not allocate the described elements. In a check, the observed length must agree with the computed one.

```hapanta
Grid n ← f32[row:+n,col:n + 1]
header Verify body ← body ∷ u8[header.length]

"Use values to describe lengths" ⊨
    n ← 3
    (Grid n) ≡ f32[row:3,col:4]
    f32[+n] ≡ f32[3]
    f32[n] ≢ f32[3]
    (⟨length: n⟩ Verify b"abc") ≡ b"abc"
    (⟨length: 0⟩ Verify b"") ≡ b""
```

A vector cannot supply a single computed dimension. A request performance cannot be hidden in a form constructor. When a length comes from an external source, perform the request first and validate its reply.

```hapanta reject
⍝ a computed dimension needs one ℤ length
invalid ← i32[1‿2]
```

```hapanta reject
⍝ a form dimension cannot perform a request
invalid ← i32[⎕ std.io.console.Print 3]
```

## Element slots and compound forms

In a cell heading `x∷·` consumes one unknown element, preserving its actual kind for that application. The two dots of `xs∷·[·]` have separate roles. The first is a generic element slot. The second permits any length for the positional vector. A wildcard overlaps a compatible specific case in [dispatch](18-functions.md).

| Constructor | Interpretation |
| --- | --- |
| `⟨key: text, at: ℤ⟩` | A scalar record with exactly the two named fields |
| `⊂ ℤ[·]` | One box whose payload is an integer vector |
| `⟨found: ℤ⟩ ∪ ⟨absent: unit⟩` | An alternative admitting either tagged record |
| `point → ℤ` | A pure unary operation from points to integers |
| `text ⇝ reply` | A unary request builder accepting text and promising a reply described by `reply` |

A heading can take a description as data. In `∷target Read bytes ← target ⊥ bytes` the left argument must be a form. Evaluating `u16 Read b"AB"` yields a concrete unsigned value. In contrast, a normal data parameter supplied with a form can select [prediction](19-laws.md). The distinction comes from the heading.

## Inspecting a description

The monad `⍰ x` returns a record. Inspection is defined on a value or a form. It can describe an empty batch without selecting a fictitious row.

| Field | Result |
| --- | --- |
| `kind` | The base kind as text. An opaque sealed value reports `"resource"`. |
| `form` | Whether the argument itself is a form |
| `rank` | The number of axes |
| `shape` | Positional integer vector of lengths, with `¯1` for each unknown length |
| `variables` | Positional text vector of length names, with empty text elsewhere |
| `element` | The form remaining after all array axes are removed |
| `cell` | The form remaining after the first axis is removed, or the scalar form for rank zero |
| `choices` | Records with `index` and `pattern` in declaration order for an alternative. Otherwise empty. |
| `shareable` | Whether the value satisfies the plain publication test of [versioned cells](25-concurrency.md). This can inspect contained values. |

```hapanta
"Inspect a shape without sampling" ⊨
    schema ← f64[person:n,sample:3]
    info ← ⍰ schema
    info.form
    info.rank ≡ 2
    info.shape ≡ ¯1‿3
    info.variables ≡ "n"‿""
    info.cell ≡ f64[sample:3]
    info.element ≡ f64
    (@ schema) ≡ "person"‿"sample"
    (⍰ 0 ↑ [9u8]).element ≡ u8
```

The sentinel `¯1` belongs to the inspection result. A negative length cannot be used to construct an array. The rank, labels and known lengths of a form remain available without allocating its possible elements. Inspection of a sealed description does not reveal the private representation.
