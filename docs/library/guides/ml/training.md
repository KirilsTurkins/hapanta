# Train parameters and apply tensor filters

[Library](../../README.md) · [Guides](../README.md) · [std.ml](../../modules.md#ml) · [ML packages](../../packages.md#ml)

Use finite binary64 values for activations, losses, gradients, learning rates and optimizer history. Dimensions, indices and steps use exact integers. For a graph of differentiable scalar operations, see [automatic differentiation](../math/autodiff.md).

## Compute probabilities and gradients

`ReLU`, `GELU` and `Sigmoid` preserve shape, including scalar shape. GELU uses the Gaussian CDF through `std.math.special.Erf`. Sigmoid always exponentiates a nonpositive argument. `Softmax` subtracts a separate maximum on each last axis. Supply at least one class in a nonempty array.

```hapanta
"Compare a hard cutoff, smooth gating and a binary probability" ⊨
    x ← ¯1f64‿0f64‿1f64
    (std.ml.activation.ReLU x) ≡ 0f64‿0f64‿1f64
    gated ← std.ml.activation.GELU x
    gated[0] < 0f64
    (∣ gated[2] - 0.8413447461f64) < 0.000000001f64
    (std.ml.activation.Sigmoid ¯1000f64‿0f64‿1000f64) ≡ 0f64‿0.5f64‿1f64
```

Use sigmoid for an individual binary logit. For mutually exclusive classes, softmax normalizes the entire class vector to a distribution.

```hapanta
"Class probabilities and stable loss for extreme logits" ⊨
    logits ← [1000f64‿1000f64 ⋄ 1000f64‿¯1000f64]
    y ← [1f64‿0f64 ⋄ 0f64‿1f64]
    ⟨probabilities: p⟩ ↞ std.ml.activation.Softmax logits
    p[0] ≡ 0.5f64‿0.5f64
    ⟨loss: l⟩ ↞ y std.ml.loss.CrossEntropy logits
    (∣ l.value - 1000.34657359028f64) < 0.00000001f64
    l.gradient ≡ [¯0.25f64‿0.25f64 ⋄ 0.5f64‿¯0.5f64]
```

Pass unnormalized logits to `CrossEntropy`. Passing softmax probabilities as logits applies another softmax. Each target row must be nonnegative and sum to one within `10⁻¹²`. Hard labels can be converted with [one-hot encoding](evaluation.md#keep-a-vocabulary). The value is the average across all class distributions. The gradient is the probability minus the target, divided by the number of distributions.

```hapanta
"Clip the effect of one large residual" ⊨
    t ← 0f64‿1f64
    p ← 0f64‿11f64
    ⟨loss: squared⟩ ↞ t std.ml.loss.MSE p
    ⟨loss: robust⟩ ↞ 1f64 std.ml.loss.Huber ⟨target: t, prediction: p⟩
    squared.value = 50f64
    robust.value = 4.75f64
    robust.gradient ≡ 0f64‿0.5f64
```

Both regression losses average across **all** entries. MSE differentiates the squared residual. Huber uses half its square through the positive `delta` supplied on the left, then a linear tail of slope `delta` in magnitude. Both return derivatives with respect to the prediction. Losses reject empty or unequal shapes.

## Run a training loop

`Start` allocates zero moments with the parameter shape. Each update returns a new `state`. Retain the returned state for the next step so bias correction, momentum and the step count advance. Reusing an old state reproduces that update.

```hapanta
"Train a one-parameter linear model" ⊨
    x ← 1f64‿2f64
    target ← 3f64‿6f64
    ⟨state: initial⟩ ↞ std.ml.optimizer.Start [0f64]
    s Train i ←
        i = 12 : ⟨trained: s⟩
        prediction ← x × s.parameters[0]
        ⟨loss: l⟩ ↞ target std.ml.loss.MSE prediction
        g ← [x ∑ l.gradient]
        options ← ⟨rate: 0.1f64, momentum: 0f64, gradient: g⟩
        ⟨state: next⟩ ↞ s std.ml.optimizer.SGD options
        next Train i + 1
    ⟨trained: result⟩ ↞ initial Train 0
    result.step = 12
    (∣ result.parameters[0] - 3f64) < 0.001f64
    initial.parameters ≡ [0f64]
```

Every method takes a positive `rate` and a same-shaped `gradient`. Moment coefficients satisfy `0 ≤ coefficient < 1`. Supply a positive `epsilon` outside the square root in adaptive methods. Start a fresh state to change methods. `invalid` covers a method mismatch, shape mismatch, invalid rates or invalid coefficients. `nonfinite` reports an update that cannot be represented.

| Method | Additional fields | Rule |
| --- | --- | --- |
| `SGD` | `momentum` | Add the gradient to the previous velocity times momentum. Zero gives plain SGD. |
| [`Adam`](https://arxiv.org/abs/1412.6980) | `beta1`, `beta2`, `epsilon` | Track exponential means of the gradient and its square and correct both for their zero initialization. |
| [`AdamW`](https://arxiv.org/abs/1711.05101) | Adam fields and `weightDecay` | Subtract an additional `rate × weightDecay × oldParameters` with nonnegative decay. This term never enters the moments. |
| `RMSProp` | `decay`, `epsilon` | Maintain an uncentered exponential average of squared gradients without bias correction. |

```hapanta
"Decay parameters even when the data gradient vanishes" ⊨
    ⟨state: s⟩ ↞ std.ml.optimizer.Start [2f64]
    options ← ⟨gradient: [0f64], rate: 0.1f64, weightDecay: 0.2f64,
        beta1: 0.9f64, beta2: 0.999f64, epsilon: 0.00000001f64⟩
    ⟨state: next⟩ ↞ s std.ml.optimizer.AdamW options
    next.parameters[0] = 1.96f64
    next.second ≡ [0f64]
```

RMSProp keeps separate squared-gradient averages for each parameter. With decay 0.75 the first gradient of 2 contributes one to its average. The second parameter receives a zero gradient and stays fixed.

```hapanta
"Scale each coordinate by its own recent gradient magnitude" ⊨
    ⟨state: s⟩ ↞ std.ml.optimizer.Start 2f64‿¯1f64
    config ← ⟨gradient: 2f64‿0f64, rate: 0.375f64, decay: 0.75f64, epsilon: 0.5f64⟩
    ⟨state: next⟩ ↞ s std.ml.optimizer.RMSProp config
    next.second ≡ 1f64‿0f64
    next.parameters ≡ 1.5f64‿¯1f64
```

## Pair axes and slide windows

`Contract` pairs zero-based positions in `leftAxes` and `rightAxes`. Extents must match in pair order. Unpaired left axes come first, followed by unpaired right axes. Empty axis lists produce the outer product. For repeated labels, diagonals or an arbitrary output order, use [Einstein summation](../math/scientific.md#matrices-and-tensors).

```hapanta
"Sum a feature axis against a weight vector" ⊨
    x ← [1‿2‿3 ⋄ 4‿5‿6]
    p ← ⟨left: x, right: 2‿0‿1, leftAxes: [1], rightAxes: [0]⟩
    (std.ml.tensor.Contract p).tensor ≡ 5‿14
```

Spatial operations convert numeric data to binary64. Input order is batch, channels, then one or more spatial axes. A filter has output channels, input channels per group, then spatial axes. The optional group count defaults to one. Each group consumes a consecutive range of channels and produces the same number of output channels as every other group.

```hapanta
"Compare a sliding filter and its spatial reversal" ⊨
    x ← 1‿1‿4 ⍴ 1‿2‿3‿4
    p ← ⟨input: x, kernel: 1‿1‿2 ⍴ 1‿2⟩
    ⟨tensor: y⟩ ↞ std.ml.tensor.Convolve p
    y ≡ 1‿1‿3 ⍴ 5f64‿8f64‿11f64
    ⟨tensor: z⟩ ↞ std.ml.tensor.Convolve p ∪ ⟨flip: true⟩
    z ≡ 1‿1‿3 ⍴ 4f64‿7f64‿10f64
    q ← ⟨input: x, window: [2], mode: "mean", stride: [2]⟩
    (std.ml.tensor.Pool q).tensor ≡ 1‿1‿2 ⍴ 1.5f64‿3.5f64
```

`Convolve` uses neural cross-correlation by default. `flip: true` reverses the spatial axes for mathematical convolution. Padding contributes zeros. `Pool` with `"mean"` or `"max"` uses only real samples. A pooling window with no samples is invalid.

For each spatial axis, optional `stride` and `dilation` default to one, and `before` and `after` padding default to zero. Supply one integer per spatial axis. The effective width is `1 + dilation × (width − 1)`. The output count is one plus the floor of `(input + before + after − effective) / stride`. Padding on either side must be nonnegative and smaller than the effective width. Widths, strides, dilations, channel counts and extents must be positive. The reference algorithms admit at most 16,777,216 spatial window cells and 16,777,216 output cells per call.
