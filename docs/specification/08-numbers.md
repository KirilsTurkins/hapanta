# Numbers and arithmetic

Numeric primitives operate on scalar cells. Arrays acquire their result shape through [frame agreement](14-cells.md). The element domains below decide which operations exist, which checks precede a result, and whether a computation can change precision.

## Numeric domains and promotion

`ℤ` denotes mathematical integers. `ℚ` denotes exact rational numbers. A rational is characterized by a numerator and positive denominator with common factors removed. Zero has one rational value. An integral rational retains form `ℚ` unless an operation such as floor explicitly returns an integer.

A fixed-width signed integer of width `w` has range from negative two to the power `w - 1` through two to the power `w - 1` minus one. The unsigned range is zero through two to the power `w` minus one. The following limits are inclusive.

| Width | Signed minimum | Signed maximum | Unsigned maximum |
| --- | ---: | ---: | ---: |
| 8 | -128 | 127 | 255 |
| 16 | -32768 | 32767 | 65535 |
| 32 | -2147483648 | 2147483647 | 4294967295 |
| 64 | -9223372036854775808 | 9223372036854775807 | 18446744073709551615 |

A binary operation requiring a common numeric domain admits equal forms. Operations defined over both exact domains also admit an integer with a rational, taking the rational domain. Fixed integers and floating numbers do not participate in this promotion. Width, signedness and family must agree. `1i16 + 1u16` and `1 + 1f64` therefore require an explicit conversion.

```hapanta
"Exact arithmetic stays exact" ⊨
    (9007199254740993 + 2) ≡ 9007199254740995
    (0.1 + 0.2) ≡ 3r10
    (1 + 1r2) ≡ 3r2
    (6 ÷ 3) ≡ 2r1
    (∷6 ÷ 3) ≡ ℚ
```

An exact integer operation may exceed the size of a processor register. The implementation may use a bounded fast path when it can recover the exact result. Resource exhaustion is possible. Returning wrapped high bits would change the result.

## Determining the result

Separate domain checks from operations on individual elements. For a dyad, form the agreed frame. Determine the result kind even for a frame of volume zero. For a call on forms, return the description without inspecting element values. For concrete arguments, compute the value at each frame position. If the operation is checked, the first failing position is its [logical index](26-error-handling.md#raising-and-ordering-faults).

| Inputs | Sum, difference, product, minimum or maximum | Quotient |
| --- | --- | --- |
| `ℤ` and `ℤ` | `ℤ` | `ℚ` |
| One `ℤ` and one `ℚ` in either order | `ℚ` | `ℚ` |
| `ℚ` and `ℚ` | `ℚ` | `ℚ` |
| The same fixed integer kind on both sides | That kind, with range checks | Unavailable |
| The same floating kind on both sides | That kind, rounded at its width | That kind |
| Other pairs | No common arithmetic domain | No common arithmetic domain |

The table concerns the indicated verbs only. For example, an exponent has its own domain and a comparison produces flags. The result of `(0 ↑ [1]) ÷ 0` is an empty rational vector. Its element domain is valid. There is no position at which the zero would be used as a divisor. The incompatible addition below has no element domain even when the frame is empty.

```hapanta
"Type checks and value checks have different inputs" ⊨
    empty ← 0 ↑ [1]
    result ← empty ÷ 0
    (∷result) ≡ ℚ[0]
    (ℤ[day:4] ÷ ℤ) ≡ ℚ[day:4]
    (ℚ[day:4] + ℤ) ≡ ℚ[day:4]
    (⌊ ℚ[day:4]) ≡ ℤ[day:4]
```

```hapanta reject
⍝ incompatible operands u8 and ℤ
bad ← (0 ↑ [1u8]) + (0 ↑ [2])
```

```hapanta fault
⍝ division requires exact or floating inputs
bad ← 1i16 ÷ 1i16
```

## Elementary scalar verbs

| Phrase | Required result |
| --- | --- |
| `+ x` | Identity. The monad returns its right argument. |
| `- x` and `a - b` | Negation and left minus right |
| `a + b` and `a × b` | Sum and product in the common domain |
| `× x` | Sign in the input domain. Negative, zero and positive map to minus one, zero and one. |
| `∣ x` | Magnitude in the input domain |
| `÷ x` and `a ÷ b` | Reciprocal and quotient. Exact division returns `ℚ`. Floating division retains width. Fixed integer division is unavailable. |
| `⌊ x` and `⌈ x` | Greatest integer no larger than `x` and least integer no smaller than `x`. Rational inputs return `ℤ`. Other numeric inputs retain their forms. |
| `a ⌊ b` and `a ⌈ b` | Minimum and maximum in the common domain |

Exact division by zero faults. For a fixed integer the mathematical result of each primitive must fit the declared range. This covers intermediate values, including those subsequently discarded by a selection. Negating the most negative signed value, taking its magnitude and negating a nonzero unsigned value all fault. A literal outside its declared range fails during analysis.

```hapanta
"Signs and directed rounding" ⊨
    (× ¯12‿0‿4) ≡ ¯1‿0‿1
    (∣ ¯7i16) ≡ 7i16
    (⌊ ¯7 ÷ 3) ≡ ¯3
    (⌈ ¯7 ÷ 3) ≡ ¯2
    (3 ⌈ 2‿4) ≡ 3‿4
    (÷ 4) ≡ 1r4
```

```hapanta reject
⍝ literal does not fit u8
octet ← 256u8
```

```hapanta fault
⍝ fixed integer overflow
magnitudes ← ∣ 0i8‿¯128i8
```

## Residue, powers and counting

For exact integers `m` and `x`, `m ∣ x` requires `m > 0`. Its result is the unique integer `r` satisfying `0 ≤ r < m` and `x = m × q + r` for an integer `q`. The left input is the modulus. With `x = ¯2` and `m = 5` the quotient rounded down is `¯1`, so the residue is `3`.

`x ⋆ n` takes an exact base and a nonnegative exact integer exponent. Repeated multiplication preserves the base domain. Exponent zero yields its multiplicative identity, including at a zero base. For negative powers a caller can take a reciprocal after the positive power and accept the associated zero check.

`! n` is the product of the integers 1 through `n`. `k ! n` counts ways to select `k` of `n` distinct items without distinguishing order. Both arguments must be nonnegative exact integers. For `k ≤ n` the mathematical result is `n! / (k! (n-k)!)`. For `k > n` it is zero. Both operations return `ℤ`. In this profile the exponent, factorial input and both binomial arguments must each lie between 0 and 18446744073709551615 inclusive. This bound applies before computing the result. Even within that range, available time and storage can limit a computation. The result is exact when the computation succeeds.

```hapanta
"Discrete operations" ⊨
    (5 ∣ ¯7‿¯2‿0‿8) ≡ 3‿3‿0‿3
    (0 ⋆ 0) ≡ 1
    (2r3 ⋆ 3) ≡ 8r27
    (! 0) ≡ 1
    (2 ! 5) ≡ 10
    (6 ! 5) ≡ 0
```

A negative dividend is legal for residue. A nonpositive modulus is a fault, even for zero dividend. For powers and counting a negative argument in a count position is a fault.

```hapanta fault
⍝ modulus must be positive at index 1
bad ← 3‿0‿5 ∣ ¯2‿0‿4
```

```hapanta fault
⍝ expected a nonnegative machine integer
bad ← ! ¯1
```

## Floating arithmetic

`f32` and `f64` use binary32 and binary64 representations. The ordinary profile uses nearest rounding with ties to even, gradual underflow and signed zeros for basic arithmetic. Arithmetic at one width stays at that width. Each specified add, subtract, multiply, divide and square root has its own rounding point. An optimization must preserve the rounding points that can affect the answer.

Division of a nonzero finite number by zero produces an infinity with the quotient sign. Zero divided by zero gives a NaN. `× x` preserves a signed zero or NaN and otherwise gives a unit with the argument's sign. `∣ x` clears a negative zero's sign. Minimum and maximum propagate NaN. Between opposite zeros minimum gives negative zero and maximum gives positive zero.

| Operation | Domain and special cases |
| --- | --- |
| `√ x` | Principal square root. Preserve either zero and positive infinity. A negative nonzero argument gives NaN. |
| `⋆ x` | Natural exponential. Zero gives one and negative infinity gives positive zero. |
| `⍟ x` | Natural logarithm. One gives zero, zero gives negative infinity, negative arguments give NaN. |
| `b ⍟ x` | Base logarithm at equal widths. A nonfinite, nonpositive or unit base gives NaN. With a valid base the direction at zero and positive infinity depends on whether the base exceeds one. |

The primitive exponential and logarithm use the native math library. The `std.math` module defines its trigonometric functions, `Expm1`, `Log1p` and `Hypot` in Hapanta. Base two uses a base-two logarithm. Other valid bases can use a quotient of two logarithms. A last-bit guarantee for correctly rounded transcendental results on every target is outside this profile.

## Precision at a boundary

A normalized finite nonzero number has a sign, a leading significand bit, fraction bits and an exponent. A subnormal uses the minimum normal exponent with a zero leading bit. The powers in the next table have base two. Precision includes the implicit leading bit for normal values.

| Property | `f32` | `f64` |
| --- | ---: | ---: |
| Precision in binary digits | 24 | 53 |
| Minimum normal exponent | -126 | -1022 |
| Maximum normal exponent | 127 | 1023 |
| Exponent of the least positive subnormal | -149 | -1074 |
| Last positive integer before the first gap | 16777216 | 9007199254740992 |

At `2 ⋆ 24`, the next larger representable `f32` value is two units away. Adding one to the endpoint is a tie. Rounding to even chooses the endpoint. Asking for an exact representation of the odd integer instead yields a mismatch. A larger integer can fit again. The fit depends on both the position of the leading bit and which lower bits are nonzero.

```hapanta
"Consecutive integers stop at the precision boundary" ⊨
    edge ← 16777216f32
    (edge + 1f32) ≡ edge
    (edge + 2f32) ≡ 16777218f32
    (f32 ⍕ 16777216‿16777217) ≡ ⟨mismatch: 1⟩
    (f32 ⍕ 16777218) ≡ ⟨packed: 16777218f32⟩
    (f64 ⍕ 9007199254740993) ≡ ⟨mismatch: 0⟩
```

The same distinction applies near zero. The least positive subnormal survives conversion. Its half cannot be represented exactly. Converting a floating literal back to a rational observes the actual stored binary fraction.

```hapanta
"Exact conversion can observe the last bit" ⊨
    tiny ← 1 ÷ 2 ⋆ 149
    ⟨packed: value⟩ ↞ f32 ⍕ tiny
    (ℚ ⍕ value) ≡ ⟨packed: tiny⟩
    (f32 ⍕ tiny ÷ 2) ≡ ⟨mismatch: 0⟩
    (ℚ ⍕ 0.1f32) ≡ ⟨packed: 13421773r134217728⟩
```

## Single-round sums and products

`∑ x` removes the first axis and adds each line. `a ∑ b` contracts the last axis of `a` with the first of `b` under the [product shape rules](22-products.md). Both inputs of a contraction need an axis. The result retains every other axis, in order. A scalar has no axis to remove.

For matching `f32` or `f64` inputs, form the mathematical sum or sum of products and round once at the input width, to nearest with ties to even. Finite products can exceed the range of that width and still cancel. The order of the terms cannot affect a finite answer. `+/`, `+/₂` and `+.×` keep their own rounding points.

```hapanta
"A small term between large contributions" ⊨
    x ← 16777216f32‿1f32‿¯16777216f32
    (+/ x) ≡ 0f32
    (∑ x) ≡ 1f32
    (x ∑ 1f32‿1f32‿1f32) ≡ 1f32
    (∑ 255u8‿255u8) ≡ 510
    (∑ f64[sample:·,channel:3]) ≡ f64[channel:3]
```

An empty line gives positive zero. A nonempty line of only negative zeros gives negative zero. Any other exact cancellation gives positive zero. A nonzero total that rounds to zero retains its sign. For a product of zeros or finite numbers, the signs of the factors determine the product sign. A NaN, zero times infinity, or infinities of both signs in one line give NaN. Otherwise any infinite terms determine the sign of the infinite result.

Exact integers and rationals retain exact arithmetic with the usual promotion to rationals. A fixed integer input gives an exact integer result, including for a singleton. The operands still need compatible numeric kinds. To give the sum a name, write `Total x ← ∑ x`. The verb value `Dot ← ∑` takes two arguments.

## Two rounding points or one

The library operation `std.math.number.Fma` takes a record of three equal-width floating operands. It rounds the complete product plus addend once. Ordinary multiplication followed by addition can have a different result even when both operations are individually rounded correctly.

```hapanta
"A residual survives one rounding" ⊨
    delta ← 1f32 ÷ 8388608f32
    above ← 1f32 + delta
    below ← 1f32 - delta
    ordinary ← ¯1f32 + above × below
    fused ← std.math.number.Fma ⟨x: above, y: below, add: ¯1f32⟩
    ordinary ≡ 0f32
    fused ≡ above‿1f32 ∑ below‿¯1f32
    fused ≡ - (delta × delta)
```

Here `delta` is two to the power -23. The exact product is one minus its square. Rounding the product first gives one and the subsequent subtraction gives zero. Rounding after the subtraction preserves the small negative residual. The [fold order](21-reduction.md) can likewise determine which small contributions survive.

## Lossless representation

The monad `⊥ x` widens fixed integers to exact integers, preserving every axis. The dyad `T ⍕ x` with a scalar numeric form `T` attempts to represent every element of `x` exactly in `T`. Success yields `⟨packed: data⟩` with the original shape and labels. Failure yields `⟨mismatch: i⟩` with the first incompatible position in ravel order. No partial output is returned.

- An integer target requires an integral value within range. A rational target can represent finite binary fractions exactly.
- Floating targets require an exact fit of significand and exponent, including subnormal results. A decimal rational such as `1r10` cannot be represented exactly in either binary width.
- Floating negative zero requires a target that preserves its sign. NaNs and infinities fail this conversion even when the target is the same width. Use the [binary layout operations](10-encoding.md) to preserve their bits.
- An empty input has no failing position. Its shape can receive the requested element kind.

```hapanta
"Conversion is all or nothing" ⊨
    (⊥ 258i16‿¯2i16) ≡ 258‿¯2
    (u8 ⍕ 0‿255) ≡ ⟨packed: 0u8‿255u8⟩
    (u8 ⍕ 0‿256‿¯1) ≡ ⟨mismatch: 1⟩
    (f32 ⍕ 1r2) ≡ ⟨packed: 0.5f32⟩
    (f64 ⍕ 1r10) ≡ ⟨mismatch: 0⟩
    (ℤ ⍕ ¯0f32) ≡ ⟨mismatch: 0⟩
```

The monad `⍕ x` produces display text. A consumer requiring an interchange format needs a defined encoding, including a decision about widths and exceptional values. For a separate conversion outcome at every position the library supplies `std.math.number.Convert`.
