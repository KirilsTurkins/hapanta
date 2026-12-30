# Expressions and control flow

An expression yields a value or fails. Values include verbs, forms and requests. A definition gives the resulting value a name. An expression used as a statement in a script can discard its result. Only an explicit effect, such as a performed print request, writes an answer to a console.

## Reading order

Start with the innermost complete groups. Recognize paths, postfix selections and axis labels, then strands. Form the derived verbs, taking postfix modifiers before binary modifiers. Apply the remaining verbs from right to left, using a data expression immediately before a verb as its left argument. The [grammar](03-grammar.md#expressions-and-calls) describes the cases where a verb itself is the argument.

| Source | Explicit grouping | Result |
| --- | --- | --- |
| `2 × 3 + 4` | `2 × (3 + 4)` | `14` |
| `(2 × 3) + 4` | `(2 × 3) + 4` | `10` |
| `20 - 5 - 2` | `20 - (5 - 2)` | `17` |
| `-/ 20‿5‿2` | `(20 - 5) - 2` by the fold rule | `13` |
| `2 × (3 + 4) - 1` | `2 × ((3 + 4) - 1)` | `12` |
| `≢ 1‿2 , 3‿4` | `≢ ((1‿2) , (3‿4))` | `4` |

Parentheses enclose a phrase. In `F (x) G y` the group finishes only `x` and the phrase still applies `G` before `F`. To finish the first call, write `(F x) G y`. A blank before a parenthesis cannot turn it into an argument list. For several inputs with different roles pass a record or use a dyad.

## Evaluation of operands

For a dyad, evaluate the right argument, the left argument and then the call. For a monad, evaluate its argument before applying it. If an earlier mandatory step fails, the expression produces no later observable result. A selector such as `⊣` returns a chosen argument after evaluation of both. It cannot suppress a failure in the other argument.

Construct a strand or stack by evaluating its member expressions in written order. Construct a record by visiting fields in written order, evaluating a computed name before its value. This order matters when more than one field could fail. It is independent of the order in which the resulting record enumerates its names.

```hapanta fault
⍝ right operand
answer ← (↯ "left operand") + (↯ "right operand")
```

```hapanta fault
⍝ first field
row ← ⟨z: ↯ "first field", a: ↯ "second field"⟩
```

A compiler may schedule work differently when it preserves the chosen failure, the result and the externally visible effects. Resolving a malformed name in a syntactically valid but unreachable expression remains a compilation obligation. Branch selection controls evaluation of valid expressions.

## Completion of an equation

A short equation returns the value of its right side. An indented equation executes its statements in order. Setup statements introduce local bindings and equations. A true guard or a nonmatching tag continuation can finish the body early. Every remaining normal path reaches a final result expression. A stand-alone expression followed by more statements in an equation is an error.

Use `_ ← expression` for a setup step whose value is unwanted. Evaluate the right side once in order, preserving failures. A request still needs `⎕` to run. The discard introduces no binding and cannot supply the final value of an equation.

```hapanta
Positive true ← ⟨⟩
Area sides ←
    _ ← Positive ∧/ sides > 0
    ×/ sides

"Check before multiplying" ⊨ 12 = Area 3‿4
```

A guard evaluates its condition exactly once. It requires a scalar `flag`. If true, evaluation proceeds to the answer expression, which supplies the result of this invocation. If false, the answer expression is skipped. Binding and result checks on a returning path still apply. Returning from a nested equation resumes its caller.

```hapanta
Rate pair ←
    pair.count = 0 : ⟨empty: ⟨⟩⟩
    pair.count < 0 : ↯ "negative count"
    ⟨mean: pair.total ÷ pair.count⟩

"Only the selected branch evaluates" ⊨
    (Rate ⟨count: 0, total: 0⟩) ≡ ⟨empty: ⟨⟩⟩
    (Rate ⟨count: 4, total: 7⟩) ≡ ⟨mean: 7r4⟩
```

A scalar flag has exactly one truth value. An array of flags needs an explicit rule such as `∨/` or `∧/` before it can control a scalar guard. Both arguments of a Boolean dyad are evaluated. Thus `(n ≠ 0) ∧ (10 ÷ n) > 1` can fault at zero. Put the zero case in an earlier guard to avoid the division.

## Ordering within a frame

A pure cell equation completes each logical invocation as a unit for purposes of fault selection. Within an invocation, statements and operands have the order just specified. Across an implicit frame, the earliest failing invocation is the first in row-major frame order. An explicit whole-array statement instead completes its own logical operation across the input before the next statement.

Consider the following two programs on a signed 32-bit vector. Element zero can survive one increment. Element one cannot. The scalar annotation on `Step` places both additions inside each invocation.

```hapanta fault
⍝ overflow at index 0
Step x∷i32 ←
    once ← x + 1i32
    once + 1i32
bad ← Step 2147483646i32‿2147483647i32
```

In the second program, `xs` denotes a complete vector. Computing `once` for element one fails before the second addition starts.

```hapanta fault
⍝ overflow at index 1
StepAll xs ←
    once ← xs + 1i32
    once + 1i32
bad ← StepAll 2147483646i32‿2147483647i32
```

A fused implementation must still distinguish those positions. For a successful single-cell computation over many inputs, the [frame rules](14-cells.md) determine where the answers appear. An empty frame reaches no individual invocation.

## Effects and premature completion

The right side of `⎕` is itself an expression. In `Render ⎕ store Fetch key`, the dyad builds the request, performing it obtains the reply, and `Render` sees that reply. A failed operation inside the request prevents that rendering step. Building a request without performing it leaves the request body unevaluated.

The control transfers in [tag propagation](26-error-handling.md#tag-propagation) and [request scopes](23-requests.md) preserve the same statement order. An earlier effect can remain visible after a later fault. There is no implicit transaction around a body.
