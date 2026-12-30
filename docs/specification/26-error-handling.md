# Faults, alternatives and tests

A failed operation can be expressed in three different ways. A **source error** prevents a program from being translated. A **fault** stops the current computation when a reached operation violates its contract. A **recoverable result** is a value whose form admits several outcomes. Only the last can be examined through ordinary field selection and equation dispatch after the operation returns.

## Boundaries between outcomes

| Situation | Consequence |
| --- | --- |
| Malformed token, missing module or overlapping equations | Reject the source |
| A [resolved call](18-functions.md#when-argument-forms-are-checked) contradicts its single heading's known cell requirements | Reject the source, including a call inside a skipped branch |
| Actual argument fails to match any case at execution | Fault at the reached call, before entering a body |
| An [unresolved result check](19-laws.md#verification-obligations) fails | Fault on return, before the caller can use the value |
| Invalid data index, checked overflow or missing required field at execution | Fault at the reached operation |
| Checked lookup with no matching element | Ordinary reply with tag `absent` |
| Conditional publication with an old ticket | Ordinary reply with tag `conflict` |
| A false test assertion | Failed test with its name and assertion site |

An empty array is successful data when the operation admits that shape. A missing record can be a valid answer. An operation that must choose one array element cannot manufacture a placeholder on an empty axis. The interface of the operation determines which outcome is admitted.

## Tag propagation

The left side of `↞` must be a one-field pattern. Evaluate the right side once. In an equation, inspect the result as follows.

1. If it is a scalar record containing exactly the requested field, retrieve the payload. Bind the indicated name, unpack nested fields, or discard the payload at `_`. Continue with the next statement.
2. Otherwise return the **entire original result** immediately from the current equation. The caller receives the original tag and payload in the usual alternative case. The return remains subject to any [result law](19-laws.md).
3. In a lifted call or mapped operand the return ends the present use. It does not abandon the other coordinates of the surrounding computation.

The match requires one tag. A multi-field record containing a field with the requested spelling still takes the second path. The current profile also forwards an untagged value through that path. Declare a closed result form at the boundary when only particular alternatives may leave the equation.

```hapanta
Divide ⟨top: a, bottom: b⟩ ←
    b = 0 : ⟨zero: ⟨⟩⟩
    ⟨ratio: a ÷ b⟩

Percent pair ←
    ⟨ratio: x⟩ ↞ Divide pair
    ⟨percent: 100 × x⟩

Describe ⟨percent: x⟩ ← "available"
Describe ⟨zero: _⟩ ← "no baseline"

"Preserve the case the caller can handle" ⊨
    good ← Percent ⟨top: 2, bottom: 5⟩
    bad ← Percent ⟨top: 2, bottom: 0⟩
    good.percent = 40
    bad ≡ ⟨zero: ⟨⟩⟩
    (Describe bad) ≡ "no baseline"
```

```hapanta
Extract reply ←
    ⟨ok: ⟨amount: x⟩⟩ ↞ reply
    ⟨paid: x⟩

"Only a single matching tag continues the body" ⊨
    (Extract ⟨ok: ⟨amount: 9⟩⟩) ≡ ⟨paid: 9⟩
    original ← ⟨ok: ⟨amount: 9⟩, pending: true⟩
    (Extract original) ≡ original
    (Extract 42) ≡ 42
```

Nested unpacking happens **after** success of the outer tag check. A required nested field that is missing can therefore fault. It does not trigger a retry of the original match.

## Raising and ordering faults

`↯ message` evaluates its argument as one text and raises a fault at the expression site. It has no successful result. A guard that skips a branch also skips any computation of its message. A program can choose a recoverable tag when a caller is expected to act on an input condition. An explicit fault is appropriate when continuing would violate an invariant.

```hapanta fault
⍝ negative quantity
Price n∷ℤ ←
    n < 0 : ↯ "negative quantity"
    3 × n
⎕ std.io.console.Print Price 4‿¯1‿¯2
```

The first bad element has ordinal one. The second negative quantity does not determine the reported failure. The [evaluation rules](05-evaluation-order.md#ordering-within-a-frame) specify the ordering of expressions and cells. Operations such as [pairwise reduction](21-reduction.md#pairwise-reduction) specify their own traversal. Concurrent tasks use the guarantees of their coordinator.

A fault has no ordinary value to unpack with `↞`. A release required by a resource scope still takes place. Prior publications and external interactions are governed by their own contracts. A source location, a logical element position where specified and the failed precondition together identify what failed. The reference compiler can include extra details such as an expression rendering.

## Test declarations

A text literal followed by `⊨` declares a named test. A single expression must produce a true scalar flag. In a block, local bindings and tag bindings prepare assertions. Each bare result expression is an assertion, and at least one assertion is required. The test can perform requests under the same per-statement limit as a request body. A guard at test-block level has no enclosing equation to return from and is invalid.

A flag array does not count as one assertion. Apply a reduction for a collection of conditions or use structural match for one whole-value comparison. These checks answer different questions when labels or element kinds differ.

```hapanta
"Check a shape and a condition separately" ⊨
    x ← (3‿5‿8)@[day]
    (∷ x) ≡ ℤ[day:3]
    ∧/ x > 0
    ⟨found: k⟩ ↞ x ⍳ 5
    k ≡ 1
```

A tag binding directly inside a test or at script level requires the specified tag. There is no enclosing equation to which it can forward a mismatch. The following test deliberately fails before evaluating the assertion on `k`.

```hapanta test-fault
⍝ expected tag found
"A missing item fails the expectation" ⊨
    ⟨found: k⟩ ↞ 4‿5 ⍳ 9
    k ≡ 0
```

A test run executes the selected tests and reports a failure if an assertion fails, a required tag is missing or a reached operation faults. A regular application run does not execute test bodies. A quoted test establishes evidence for its particular inputs. A [law](19-laws.md) places a contract on all admitted successful results of its equation.
