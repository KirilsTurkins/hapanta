# Boxes and seals

Two operations can create a scalar around another value. A **box** preserves an inner shape for later inspection. A **seal** gives a representation a separate nominal identity and controls who may construct and open it. Their selection depends on the number of operands.

## Ordinary boxes

For a value `v` of any rank, `⊂ v` is one box. Its payload is `v` with its axes intact. The monad `⊃` requires one scalar box and returns its payload. One use removes exactly one layer. Both operations also act on forms. For example, `⊂ ℤ[·]` describes a box of an integer vector of any length. Testing a populated vector against `(⊂ ℤ[2])[·]` checks the length of every payload.

```hapanta
"Keep three independent lengths" ⊨
    groups ← (⊂ 6‿7)‿(⊂ [8])‿(⊂ 0 ↑ [9])
    groups ⍰ (⊂ ℤ[·])[3]
    ¬ groups ⍰ (⊂ ℤ[2])[3]
    (≢ groups) ≡ 3
    (⊃ groups[1]) ≡ [8]
    (⊃ ⊂ ⊂ 42) ≡ ⊂ 42
    (⊃ ⊂ ℤ[2]) ≡ ℤ[2]
```

Outer indexing selects boxes. To select a stored element, open the selected box before indexing again. `(⊃ groups[0])[1]` is `7` in the example. `⊃ groups` fails because a vector is outside the domain of the monad. To assemble compatible payloads under a new leading axis use [mix](13-arrays.md#split-and-mix). A split into boxes can therefore defer a rectangularity check until a result is required.

## Declaring a seal

A module-scope declaration `k ← ⍠ T` binds a key for the representation form `T`. The identity belongs to the declaration. Reusing the key preserves the identity. Evaluating a different declaration produces a distinct identity even if both descriptions are structurally identical and both modules use the same local spelling. Creation inside an equation is a source error.

| Expression | Precondition | Result |
| --- | --- | --- |
| `k ⊂ T` | `T` agrees with the declared representation | The nominal scalar form |
| `k ⊂ v` | `v` agrees with that representation | One sealed value |
| `k ⊃ t` | `t` is the matching nominal scalar form | The declared representation form |
| `k ⊃ x` | `x` is one value of the matching seal | The stored representation |

Both dyads require the **key** on the left. A nominal form obtained by inspecting a value can check membership. It grants no access to the representation. A mismatched key, a plain box, a vector of sealed values passed as a whole or a representation that violates the declaration causes a fault.

```hapanta
partKey ← ⍠ ℤ
lotKey ← ⍠ ℤ
part ⇐ partKey ⊂ ℤ
lot ⇐ lotKey ⊂ ℤ
Part n∷ℤ ⇐ partKey ⊂ n
Serial p∷part ⇐ partKey ⊃ p
Label p∷part ⇐ "part"
Label l∷lot ⇐ "lot"

"Identifiers with the same representation stay distinct" ⊨
    ids ← Part 3‿5‿8
    (∷ ids) ≡ part[3]
    (Serial ⌽ ids) ≡ 8‿5‿3
    (∷ 0 ↑ ids) ≡ part[0]
    (partKey ⊃ part) ≡ ℤ
    part ≢ lot
    ¬ ids[0] ⍰ lot
    (Label ids[0]) ≡ "part"
    (Label lotKey ⊂ 3) ≡ "lot"
```

```hapanta fault
⍝ different seal
a ← ⍠ ℤ
b ← ⍠ ℤ
⎕ std.io.console.Print a ⊃ b ⊂ 4
```

## Abstraction across a module boundary

In the preceding module the exports include the forms, constructors and observers marked `⇐`. A client can name `part` and select its equation without knowing how a serial number is represented. The private key remains inaccessible through ordinary member lookup. A module that explicitly returns the key gives its caller the corresponding operations.

An annotation on `Serial` causes [cell extraction](14-cells.md) before the body runs. This is why `Serial ids` opens a vector element by element, while `partKey ⊃ ids` requires a scalar. Indexing, reversal and empty selection preserve the nominal element identity. A replacement from the other seal violates the element contract even if the two payloads have identical bits.

A sealed record has no directly projectable public fields. Generic display can identify a resource without disclosing its contents. A portable data exchange therefore uses an explicit public conversion. A seal controls access within the language and does not provide encryption or a persistence format. For the other use of `⍠` with a step verb, see [private state](25-concurrency.md#private-state).
