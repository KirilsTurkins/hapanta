# Prepare observations and evaluate predictions

[Library](../../README.md) · [Guides](../README.md) · [std.ml](../../modules.md#ml) · [ML packages](../../packages.md#ml)

The `std.ml` family uses positional feature matrices with observations in rows and features in columns. Supply finite numeric entries. Fitting converts these matrices to binary64. Keep labels in a vector aligned with the rows. All of these operations work on values without file or network grants.

## Split first and fit once

A transformation fitted to the entire dataset leaks information from the evaluation rows. Split indices first. Fit on `train` and pass the fitted model to `Transform` for every later batch. Here the second column is constant. Its fitted scale is one, so a later deviation remains visible.

```hapanta
"Keep test rows out of both the means and the classifier" ⊨
    x ← [0‿5 ⋄ 1‿5 ⋄ 2‿5 ⋄ 8‿5 ⋄ 9‿5 ⋄ 10‿5]
    y ← "low"‿"low"‿"low"‿"high"‿"high"‿"high"
    split ← ⟨count: ≢ x, seed: 27, testSize: 2⟩
    ⟨split: s⟩ ↞ std.ml.validation.TrainTestSplit split
    ⟨standardized: fit⟩ ↞ std.ml.preprocessing.Standardize x[s.train]
    fit.model.scale[1] = 1f64
    ⟨values: query⟩ ↞ fit.model std.ml.preprocessing.Transform x[s.test]
    data ← ⟨x: fit.values, y: y[s.train], k: 1⟩
    ⟨model: model⟩ ↞ std.ml.classification.KNN data
    ⟨labels: predictions⟩ ↞ model std.ml.classification.Predict query
    (y[s.test] std.ml.metrics.Accuracy predictions).accuracy = 1f64
```

`Standardize` returns `values` and `model`, whose `mean` and `scale` are per-column statistics. Scale uses the population standard deviation. `Normalize` instead divides each nonzero row by its Euclidean length. Zero rows remain zero. Both operations require at least one row and one feature.

## Keep a vocabulary

`Categorical` assigns zero-based codes in first-occurrence order. Retain the levels in the model training record. `OneHot` takes that vocabulary explicitly. It reports the first unknown row, which lets the application decide whether to reject the input or map it to an existing fallback level.

```hapanta
"Keep indicator columns in training order" ⊨
    ⟨encoding: e⟩ ↞ std.ml.preprocessing.Categorical "tea"‿"coffee"‿"tea"
    e.codes ≡ 0‿1‿0
    ⟨values: v⟩ ↞ e.levels std.ml.preprocessing.OneHot "coffee"‿"tea"
    v ≡ [0f64‿1f64 ⋄ 1f64‿0f64]
    (e.levels std.ml.preprocessing.OneHot "tea"‿"milk") ≡ ⟨unknown: 1⟩
    (std.ml.preprocessing.Normalize [0‿0 ⋄ 0‿4]).values ≡ [0f64‿0f64 ⋄ 0f64‿1f64]
```

## Score every fold

A seed in `1…2147483647` selects a reproducible version-1 random stream. The upper endpoint is excluded. `TrainTestSplit` reserves exactly `testSize` rows, with at least one row on each side. `KFold` makes one shuffle and partitions it into `k` successive test sets. The first `count mod k` folds get one extra row. Every row appears in exactly one test partition. Splitting is unstratified. For a time series, construct chronological index vectors explicitly.

```hapanta
"Fit a new model inside each scoring callback" ⊨
    x ← 8‿1 ⍴ ⍳ 8
    y ← (f64 ⍕ 2 + 3 × ⍳ 8).packed
    spec ← ⟨count: 8, k: 3, seed: 21⟩
    ⟨folds: folds⟩ ↞ std.ml.validation.KFold spec
    3 = ≢ (⊃ folds[0]).test
    Score part ←
        train ← ⟨x: x[part.train], y: y[part.train], lambda: 0f64⟩
        ⟨model: m⟩ ↞ std.ml.regression.Ridge train
        ⟨values: predicted⟩ ↞ m std.ml.regression.Predict x[part.test]
        ⟨loss: loss⟩ ↞ y[part.test] std.ml.loss.MSE predicted
        ⟨score: loss.value⟩
    ⟨validation: result⟩ ↞ std.ml.validation.CrossValidate spec ∪ ⟨score: Score⟩
    result.mean < 0.000000000001f64
    3 = ≢ result.scores
```

`KFold` returns boxed records because fold lengths can differ. Use `2 ≤ k ≤ count`. `CrossValidate` invokes `score` once per fold with `train` and `test` index vectors and reports the unweighted mean of the fold scores. It stops on the first failure. `failed` contains the zero-based fold and original reply. `invalidScore` identifies a nonfinite or non-binary64 score. The callback decides which metric to optimize.

The splitters check the requested index count before shuffling. `TrainTestSplit` and `CrossValidate` admit up to 16,777,216 observations. `KFold` stores all folds, so the same bound applies to `count × k`. The `limit` reply carries the requested count. For many folds, use `CrossValidate` to materialize one split at a time.

## Interpret labels and scores

Use predicted labels for a confusion matrix and continuous positive-class scores for ROC. Keep the same label type on both sides. A threshold applies to an entire group of tied scores. The curve includes the origin before the first threshold.

```hapanta
"Contrasting a fixed decision with the score ranking" ⊨
    actual ← 0‿0‿1‿1
    predicted ← 0‿0‿0‿1
    ⟨confusion: c⟩ ↞ actual std.ml.metrics.Confusion predicted
    c.levels ≡ 0‿1
    c.counts ≡ [2‿0 ⋄ 1‿1]
    ⟨f1: f⟩ ↞ actual std.ml.metrics.F1 predicted
    f.micro = 0.75f64
    scores ← 0.1f64‿0.4f64‿0.35f64‿0.8f64
    ⟨curve: curve⟩ ↞ actual std.ml.metrics.ROC scores
    (std.ml.metrics.AUC curve).auc = 0.75f64
```

- `Accuracy` divides exact matches by the number of examples. `Confusion` counts actual labels in rows and predictions in columns. Levels follow first occurrence in the actual vector, then previously unseen predictions. The dense matrix accepts up to 4096 levels. `F1` counts observed labels without building this matrix.
- `F1` reports one score per level, `macro` as their arithmetic mean, `weighted` weighted by actual support, and `micro` across all single-label decisions. A class present on just one side scores zero.
- `ROC` needs both classes as exact integers 0 and 1 and a finite binary64 score for every observation. A single class returns `oneClass`. Point `i + 1` uses `score ≥ thresholds[i]`. `AUC` integrates the nondecreasing false-positive and true-positive rates from `(0, 0)` to `(1, 1)`, including vertical segments.

Continue with [fitted models](models.md) or [training and tensors](training.md).
