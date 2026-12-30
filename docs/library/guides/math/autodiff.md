# Differentiate a graph by the chain rule

[Library](../../README.md) · [Guides](../README.md) · [std.math](../../modules.md#math) · [Math packages](../../packages.md#math)

Use `std.math.autodiff` for first derivatives of real, scalar operations. Every result includes the value at the supplied point. The equations operate entirely in memory. For a black-box Hapanta function sampled at displaced points, see [numerical differentiation](scientific.md).

## Write a calculation once

Consider `sin(x × y) + x²`. At `(2, 0)` its value is 4. Changing `x` by a small amount has first-order coefficient 4, and changing `y` has coefficient 2. Allocate slots to `x` and `y`, then append operations in evaluation order. The last line names the one output to differentiate.

```hapanta
"Two inputs with a shared operand" ⊨
    steps ← [
        ⟨op: "mul", a: 0, b: 1⟩ ⋄
        ⟨op: "sin", a: 2, b: 2⟩ ⋄
        ⟨op: "mul", a: 0, b: 0⟩ ⋄
        ⟨op: "add", a: 3, b: 4⟩
    ]
    p ← ⟨x: 2f64‿0f64, steps: steps, outputs: [5]⟩
    ⟨gradient: g⟩ ↞ std.math.autodiff.Gradient p
    g.value = 4f64
    g.derivative ≡ 4f64‿2f64
```

`x` is a nonempty binary64 vector. Optional `constants` are a binary64 vector following the inputs. Step `i` produces slot `(≢ x) + (≢ constants) + i`. Both operand indices must refer to earlier slots. Repeat `a` as `b` for a unary step. Outputs are a nonempty vector of zero-based slot numbers and can include constants, inputs and repeated values.

| Operation | Domain and derivative convention |
| --- | --- |
| `add`, `sub`, `mul`, `div` | Standard arithmetic. Division requires a nonzero denominator. |
| `pow` | Positive base, real exponent. Differentiates both operands. Use `mul` for a square at zero or a negative input. |
| `neg`, `sin`, `cos`, `exp` | Real unary operations. Angles use radians. |
| `expm1`, `log1p` | Compute exp(x) − 1 and log(1 + x) accurately near zero. The logarithm requires x > −1. |
| `log`, `sqrt` | Strictly positive input. The derivative of the square root at zero is unbounded. |
| `relu` | Slope one above zero and zero elsewhere, including the chosen convention at zero. |

## Choose a derivative product

If the result has `m` entries and the input has `n` entries, the Jacobian has shape `m‿n`. A forward pass pushes a direction through the graph. A reverse pass starts at the selected outputs and accumulates the contributions of every use of a slot. Products avoid allocating a full Jacobian.

```hapanta
"Check the tangent and pullback against a small Jacobian" ⊨
    steps ← [⟨op: "mul", a: 0, b: 1⟩ ⋄ ⟨op: "add", a: 0, b: 1⟩]
    p ← ⟨x: 2f64‿3f64, steps: steps, outputs: 2‿3⟩
    v ← 1f64‿¯2f64
    w ← 4f64‿2f64
    ⟨jvp: a⟩ ↞ p std.math.autodiff.JVP v
    ⟨vjp: b⟩ ↞ p std.math.autodiff.VJP w
    ⟨jacobian: j⟩ ↞ std.math.autodiff.Jacobian p
    a.value ≡ 6f64‿5f64
    j.derivative ≡ [3f64‿2f64 ⋄ 1f64‿1f64]
    a.product ≡ j.derivative ∑ v
    b.product ≡ w ∑ j.derivative
    (w ∑ a.product) = v ∑ b.product
    ("invalid" ⍙ std.math.autodiff.Gradient p).exists
```

Use `JVP` for sensitivity along a particular direction and `VJP` for a weighted sum of output derivatives. `Gradient` seeds the single output with one. `Jacobian` reuses the recorded local derivatives for all output rows. No finite-difference step size is involved. These operators differentiate only the supplied steps. They do not trace arbitrary language functions or mutate a global tape.

## Reuse a linearization for a loss

A loss often needs the model's actual output before it can choose a reverse seed. `Linearize` evaluates the graph once and captures its local partial derivatives. Bind the returned `push` and `pull` functions to verbs. Each call starts with fresh accumulation slots. You can apply several seeds to the same point without recomputing the primal values.

```hapanta
"Backpropagate a two-class loss through the recorded logits" ⊨
    steps ← [⟨op: "mul", a: 0, b: 2⟩ ⋄ ⟨op: "mul", a: 1, b: 2⟩]
    p ← ⟨x: 0f64‿0f64, constants: [3f64], steps: steps, outputs: 3‿4⟩
    ⟨linear: t⟩ ↞ std.math.autodiff.Linearize p
    ⟨loss: loss⟩ ↞ 0f64‿1f64 std.ml.loss.CrossEntropy t.value
    Pull ← t.pull
    Push ← t.push
    ⟨product: gradient⟩ ↞ Pull loss.gradient
    gradient ≡ 1.5f64‿¯1.5f64
    (Push 1f64‿0f64).product ≡ 3f64‿0f64
    (Pull 0f64‿1f64).product ≡ 0f64‿3f64
```

The captured functions refer to this evaluation only. After an optimizer update, call `Linearize` on the updated graph. A push takes one binary64 entry per input, and a pull takes one per output. Each returns `⟨product⟩` on success.

## Fit a weight and bias

Keep observed features and targets constant. The same objective can be evaluated at the next parameter vector by replacing `x`. Here a single step fits the observation exactly within rounding error.

```hapanta
"Use a scalar loss to update two parameters" ⊨
    steps ← [
        ⟨op: "mul", a: 0, b: 2⟩ ⋄
        ⟨op: "add", a: 4, b: 1⟩ ⋄
        ⟨op: "sub", a: 5, b: 3⟩ ⋄
        ⟨op: "mul", a: 6, b: 6⟩
    ]
    p ← ⟨x: 1f64‿0f64, constants: 2f64‿5f64, steps: steps, outputs: [7]⟩
    ⟨gradient: g⟩ ↞ std.math.autodiff.Gradient p
    g.derivative ≡ ¯12f64‿¯6f64
    ⟨state: initial⟩ ↞ std.ml.optimizer.Start p.x
    config ← ⟨rate: 0.1f64, gradient: g.derivative, momentum: 0f64⟩
    ⟨state: next⟩ ↞ initial std.ml.optimizer.SGD config
    ⟨gradient: fitted⟩ ↞ std.math.autodiff.Gradient {next.parameters}⌾_.x p
    fitted.value < 0.000000000001f64
```

Check `invalid` for an unknown operation, undefined rule, wrong direction length, empty output list or forward reference. `nonfinite` reports a nonfinite input or derivative. A domain error in any evaluated step fails the graph, even if its output was omitted. See [training](../ml/training.md) for batch losses and adaptive updates.
