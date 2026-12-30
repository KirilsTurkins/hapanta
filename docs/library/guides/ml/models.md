# Fit models to observation rows

[Library](../../README.md) · [Guides](../README.md) · [std.ml](../../modules.md#ml) · [ML packages](../../packages.md#ml)

Use these interfaces with nonempty, finite numeric matrices. Features occupy columns and each row is one observation. Models are ordinary values that can be used repeatedly on matrices of the same width. The fitting and prediction operations require no host grants. See [preparing observations](evaluation.md) for splitting and standardization.

## Predict a numeric response

`Ridge` and `Lasso` fit an intercept and minimize half the **mean** squared residual plus a penalty. Ridge adds `lambda × sum(w²) / 2` and lasso adds `lambda × sum(abs(w))`. The intercept is unpenalized. Thus the same `lambda` keeps its meaning when each observation is duplicated.

```hapanta
"Compare shrinkage and sparsity at the same penalty" ⊨
    train ← ⟨x: 2‿1 ⍴ ¯1‿1, y: 1‿5, lambda: 2f64⟩
    ⟨model: ridge⟩ ↞ std.ml.regression.Ridge train
    settings ← ⟨limit: 40, tolerance: 0.00000001f64⟩
    ⟨model: lasso⟩ ↞ std.ml.regression.Lasso train ∪ settings
    lasso.coefficients ≡ [0f64]
    ⟨values: y⟩ ↞ ridge std.ml.regression.Predict 1‿1 ⍴ [3]
    (∣ y[0] - 5f64) < 0.000001f64
```

Ridge uses a centered thin SVD, discarding numerical null directions. At zero penalty this yields a minimum-norm slope. Lasso soft-thresholds one coordinate at a time and updates residuals as it goes. It stops when the maximum change in a sweep is at most `tolerance × max(1, max(abs(w)))`.

## Save the prediction pipeline

A model trained on standardized columns also needs the training means and scales when it runs on new rows. Store all four arrays in one [SafeTensors file](../formats/models.md), preserving the scalar intercept and the feature order. This example reads back the bytes it just produced. When loading someone else's file, check the expected metadata, names, types and dimensions before looking up values.

```hapanta
"Restore a fitted predictor and its training statistics by name" ⊨
    ⟨standardized: train⟩ ↞ std.ml.preprocessing.Standardize 2‿1 ⍴ 3‿7
    ⟨model: fit⟩ ↞ std.ml.regression.Ridge ⟨x: train.values, y: 1‿5, lambda: 0f64⟩
    name Item values ← ⊂ ⟨name: name, values: values⟩
    arrays ← [
        "coefficients" Item fit.coefficients ⋄ "intercept" Item fit.intercept ⋄
        "mean" Item train.model.mean ⋄ "scale" Item train.model.scale
    ]
    meta ← [⟨key: "model", value: fit.kind⟩]
    ⟨bytes: data⟩ ↞ std.formats.safetensors.Encode ⟨metadata: meta, tensors: arrays⟩
    ⟨model: file⟩ ↞ std.formats.safetensors.Decode data
    names ← {(⊃ ⍵).name}¨ file.tensors
    Get key ← (⊃ file.tensors[(names ⍳ key).found]).values
    stats ← ⟨mean: Get "mean", scale: Get "scale"⟩
    model ← ⟨kind: file.metadata[0].value, coefficients: Get "coefficients", intercept: Get "intercept"⟩
    ⟨values: x⟩ ↞ stats std.ml.preprocessing.Transform 1‿1 ⍴ [9]
    ⟨values: y⟩ ↞ model std.ml.regression.Predict x
    (∣ y[0] - 7f64) < 0.00000001f64
```

The test point is 9 in the original units. The restored mean of 5 and scale of 2 transform it to 2. The fitted slope of 2 and intercept of 3 then give a prediction of 7. Refitting the transform on the one new row would erase its distance from the training mean.

## Estimate a binary probability

`Logistic` requires responses containing both 0 and 1. Its objective averages binary log loss and adds the ridge penalty. Stable log-likelihood terms, an analytic gradient and backtracking avoid taking the logarithm of a rounded probability. Use a positive penalty for separable data.

```hapanta
"Decide a threshold outside the logistic fit" ⊨
    train ← ⟨x: 4‿1 ⍴ ¯2‿¯1‿1‿2, y: 0‿0‿1‿1, lambda: 0.5f64⟩
    settings ← ⟨limit: 100, tolerance: 0.0000001f64⟩
    ⟨model: m⟩ ↞ std.ml.regression.Logistic train ∪ settings
    ⟨values: p⟩ ↞ m std.ml.regression.Predict 2‿1 ⍴ ¯3‿3
    (p ≥ 0.5f64) ≡ false‿true
```

All three regression models expose `coefficients` and `intercept`. Pass a nonnegative binary64 `lambda`. Iterative fits require a positive integer `limit` and positive binary64 `tolerance`. Logistic fitting tests the gradient norm. Check `oneClass`, `stalled` or `unconverged` before using a result.

## Classify without numeric label codes

Each classifier takes the same `x` and `y` and returns a `model`. Their common `Predict` operation returns the original labels. Class ties resolve to the first level seen in training.

```hapanta
"Fit three classifiers to the same observations" ⊨
    train ← ⟨x: 4‿1 ⍴ 0‿1‿8‿9, y: "L"‿"L"‿"R"‿"R"⟩
    ⟨model: k⟩ ↞ std.ml.classification.KNN train ∪ ⟨k: 3⟩
    tree ← train ∪ ⟨maxDepth: 3, minLeaf: 1⟩
    ⟨model: t⟩ ↞ std.ml.classification.DecisionTree tree
    ⟨model: b⟩ ↞ std.ml.classification.NaiveBayes train ∪ ⟨smoothing: 0.01f64⟩
    q ← 2‿1 ⍴ 2‿7
    (k std.ml.classification.Predict q).labels ≡ "L"‿"R"
    (t std.ml.classification.Predict q).labels ≡ "L"‿"R"
    (b std.ml.classification.Predict q).labels ≡ "L"‿"R"
```

| Fit | Training and prediction rule |
| --- | --- |
| `KNN` | Retain training data. Take `1 ≤ k ≤ rows` nearest rows by Euclidean distance with a uniform vote. Distance ties keep row order. Scale features when their measurement units differ. |
| `DecisionTree` | Search all distinct sorted split points of continuous features using weighted Gini impurity. The left branch includes equality. Each child needs `minLeaf ≥ 1` rows. `maxDepth` ranges from 0 to 64. A depth of zero predicts the training majority. |
| `NaiveBayes` | Fit a separate Gaussian per class and feature with empirical priors. Add positive binary64 `smoothing` to every population variance. Compare log posteriors to avoid multiplying small densities. |

## Reduce the feature dimension

The rows of `components` are projection axes. `scores` contains one projected row per input. Reuse the fitted `mean` and axes with `Project`. PCA orders directions by decreasing singular value and reports sample variance and the fraction of total variance captured. If the total variance is zero, all fractions are zero.

```hapanta
"One axis explains the line" ⊨
    x ← [1‿2 ⋄ 2‿4 ⋄ 3‿6]
    ⟨pca: p⟩ ↞ std.ml.decomposition.PCA ⟨x: x, components: 1⟩
    (∣ p.ratio[0] - 1f64) < 0.000001f64
    ⟨scores: q⟩ ↞ p std.ml.decomposition.Project 1‿2 ⍴ 2‿4
    (∣ q[0][0]) < 0.000001f64
```

ICA whitens with the leading singular directions, then applies deflationary [FastICA](https://www.cs.helsinki.fi/u/ahyvarin/papers/NN00new.pdf) with a hyperbolic tangent contrast. Successive directions are normalized and orthogonalized. Iteration stops when one minus the absolute inner product of successive unit directions reaches the tolerance. Component signs and order are arbitrary. Check the recovered mixture or the source distributions.

```hapanta
"Recover centered observations from independent components" ⊨
    x ← [3f64‿1f64 ⋄ 1f64‿3f64 ⋄ ¯1f64‿¯3f64 ⋄ ¯3f64‿¯1f64]
    options ← ⟨seed: 43, tolerance: 0.000000000001f64, limit: 100⟩
    ⟨ica: f⟩ ↞ std.ml.decomposition.ICA options ∪ ⟨x: x, components: 2⟩
    reconstruction ← f.scores ∑ ⍉ f.mixing
    (⌈/ , ∣ reconstruction - x) < 0.00001f64
```

NMF uses [multiplicative updates](https://proceedings.neurips.cc/paper/2000/hash/f9d1152547c0bde01830b7e8bd60024c-Abstract.html) on nonnegative entries. It returns `left` of shape `rows‿components` and `right` of shape `components‿columns`. The Frobenius residual is `error`. A fit finishes when relative reconstruction error or relative change in the residual reaches the tolerance. Different seeds can select different local minima.

```hapanta
"Factor nonnegative counts" ⊨
    x ← [1‿2‿3 ⋄ 2‿4‿6]
    options ← ⟨components: 1, seed: 11, limit: 100, tolerance: 0.000001f64⟩
    ⟨nmf: fit⟩ ↞ std.ml.decomposition.NMF options ∪ ⟨x: x⟩
    fit.error < 0.00001f64
    (⍴ fit.left) ≡ 2‿1
    (⍴ fit.right) ≡ 1‿3
```

Choose `components` from one through the smaller matrix dimension. PCA and ICA require at least two rows. ICA also requires that many independent directions in the centered data, otherwise it reports `rank`. A degenerate fixed-point update reports `degenerate`. ICA and NMF require `0 < tolerance < 1`, a positive iteration limit and a seed from 1 through 2147483646. NMF returns its last factors under `unconverged` if it exhausts the limit.

## Group unlabeled observations

```hapanta
"Choose a cluster count or discover dense groups" ⊨
    x ← 6‿1 ⍴ 0‿1‿2‿10‿11‿12
    settings ← ⟨x: x, k: 2, seed: 12, limit: 20⟩
    ⟨clusters: k⟩ ↞ std.ml.clustering.KMeans settings
    k.inertia = 4f64
    ⟨labels: ids⟩ ↞ k std.ml.clustering.Predict 2‿1 ⍴ 1‿12
    ids[0] ≠ ids[1]
    density ← ⟨x: x, epsilon: 1f64, minPoints: 3⟩
    ⟨clusters: d⟩ ↞ std.ml.clustering.DBSCAN density
    d.labels ≡ 0‿0‿0‿1‿1‿1
    linkage ← ⟨x: x, k: 2, linkage: "average"⟩
    ⟨clusters: h⟩ ↞ std.ml.clustering.Hierarchical linkage
    h.labels ≡ d.labels
    5 = ≢ h.merges
```

All three methods use Euclidean distance. Their label numbers describe one fitted partition. Compare membership when checking multiple fits.

- `KMeans` seeds one row, takes the farthest remaining candidates and iterates until assignments stabilize. Empty clusters receive a poorly represented observation from a nonsingleton cluster. `distinct` reports too few unique points. `inertia` is the sum of squared distances to the resulting centers.
- `DBSCAN` includes the point itself and points exactly `epsilon` away. `minPoints` counts that closed neighborhood. Only core points expand a component. Earlier groups keep a shared border. Noise receives label `¯1`.
- `Hierarchical` supports `"single"`, `"complete"` and size-weighted `"average"` linkage. It returns the partition at `k` groups and the full merge history. Merge `i` produces parent `rows + i` from `left` and `right` at `distance` with `size` leaves. The dense pairwise workspace limits this operation to 4096 rows.
