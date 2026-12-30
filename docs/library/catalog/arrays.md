# Arrays, collections and numerical analysis

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#array) · [Common contract](../maintainers/contracts.md) · [Optimization laws](../maintainers/performance.md)

Start with `⍴`, `⍳`, `⍋`, `⌸`, masks, a focused update or a fold when those already express the desired operation. A named library algorithm should add a check, policy, useful result form or mathematical contract. A new spelling for every primitive would split the language in two.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| array.cells | core/arrays | A | - | pure | At Fill Windows |
| array.axes | core/arrays | A | - | pure | Axes Rename Permute Unlabel |
| array.edges | core/arrays | B | - | pure | Pad Chunks |
| array.concat | core/arrays | B | - | pure | Concat |
| array.selection | core/arrays | B | - | pure | Gather Scatter |
| array.series | core/arrays | B | - | pure | RollingSum SegmentedSum Neighborhoods |
| collections.map.index | core/collections | A | - | pure | Build Lookup Entries |
| collections.map.update | core/collections | B | collections.map.index | pure | Put Remove |
| collections.map.snapshot | core/collections | B | collections.map.index | pure | Merge Diff |
| collections.set.keys | core/collections | B | collections.map.index | pure | From Contains Union Intersect Except Items |
| collections.deque.queue | core/collections | B | - | pure | Empty PushFront PushBack PopFront PopBack |
| collections.heap.priority | core/collections | B | - | pure | Empty Push Pop |
| collections.multiset.frequency | core/collections | B | collections.map.index collections.map.update | pure | From Count Adjust |
| collections.multimap.groups | core/collections | B | collections.map.index collections.map.update | pure | From Lookup Add Remove |
| collections.ordered.index | core/collections | B | - | pure | From Build Lookup Put Remove Range |
| collections.bitset.flags | core/collections | B | - | pure | Empty Test Put Count Union Intersect Except |
| collections.trie.words | core/collections | B | - | pure | Empty Add Remove Contains Complete |
| collections.trie.patterns | core/collections | B | collections.trie.words | pure | Compile FindAll |
| collections.ring.buffer | core/collections | B | - | pure | Empty Push Pop Items |
| collections.cache.eviction | core/collections | B | - | pure | Create Put Get Prune Invalidate |
| collections.bloom.membership | core/collections | B | collections.bitset.flags | pure | Create Add MayContain |
| collections.unionfind.sets | core/collections | B | - | pure | Create Find Connected Union Groups |
| collections.segmenttree.ranges | core/collections | B | - | pure | Build Query Put Update |
| collections.fenwick.sums | core/collections | B | - | pure | From Add Prefix Range |
| collections.intervaltree.overlap | core/collections | B | algorithm.search.bounds | pure | Build Overlaps At |
| collections.bimap.pairs | core/collections | B | collections.map.index collections.map.update | pure | Build Lookup Reverse Entries Put Remove |
| collections.persistent.vector | core/collections | B | - | pure | From At Put Append Pop Split Concat Items |
| collections.rope.text | core/collections | B | - | pure | From Concat At Slice Replace Text |
| collections.suffix.index | core/collections | B | - | pure | Build Find LongestRepeated |
| collections.spatial.boxes | math/spatial | B | array.axes | pure | RTree Overlaps Containing Insert Update Remove |
| collections.hyperloglog.cardinality | core/sketches | B | bytes.hash.operations math.scalar | pure | Create Add Estimate Merge |
| collections.sketch.frequency | core/sketches | B | bytes.hash.operations | pure | Create Add Estimate Merge |
| collections.quantile.ranks | core/sketches | B | algorithm.search.bounds | pure | Create Feed Estimate |
| algorithm.search.bounds | core/algorithms | B | - | pure | Binary UpperBound |
| algorithm.select.ranks | core/algorithms | B | - | pure | Partition Nth TopK |
| algorithm.combinatorics.choices | core/algorithms | B | math.combinatorics.exact | pure | Combinations Permutations Product At |
| algorithm.diff.sequence | core/algorithms | B | - | pure | Changes Apply LCS |
| algorithm.alignment.scores | core/algorithms | B | - | pure | Global Local |
| data.table.outer | data/tables | B | data.table.matches algorithm.search.bounds | pure | LeftJoin RightJoin FullJoin CrossJoin AsOfJoin |
| data.table.reshape | data/tables | B | - | pure | Pivot Unpivot Explode Flatten Nest |
| data.table.edit | data/tables | B | data.schema.fields | pure | Rename Drop SelectColumns Reorder Concat |
| data.window.ordered | data/tables | B | - | pure | Rank DenseRank Lag Lead Rolling Expanding |
| data.missing.fill | data/tables | B | - | pure | ForwardFill BackwardFill Interpolate |
| data.schema.fields | data/tables | B | - | pure | Infer Validate Evolve |
| data.dataset.scan | data/pipeline | B | data.table.groups | pure | Partition Scan Next |
| data.query.plan | data/pipeline | B | data.dataset.scan | pure | Plan Execute |
| data.table.groups | data/tables | B | collections.map.index | pure | GroupBy |
| data.table.lookup | data/tables | B | collections.map.index | pure | Join |
| data.table.many | data/tables | B | data.table.groups | pure | ExpandJoin |
| data.table.columns | data/tables | B | array.axes | pure | FromColumns ToColumns |
| data.table.report | data/tables | B | data.table.groups | pure | DistinctBy OrderBy CountBy Summarize |
| data.table.matches | data/tables | B | data.table.groups | pure | GroupJoin PartitionJoin InnerJoin |
| array.mask.values | core/arrays | B | array.axes | pure | WithMask Valid Coalesce |
| math.sparse.matrix | math/algebra | B | array.axes array.cells | pure | FromEntries Entries Dense Multiply |
| math.interval.enclosure | math/arithmetic | B | - | pure | Bounds Calculate Error |
| math.decimal.scale | math/arithmetic | B | math.number.round | pure | Quantize Calculate |
| math.precision.significand | math/arithmetic | B | math.number.round | pure | Quantize Calculate |
| math.numbertheory.arithmetic | math/arithmetic | B | - | pure | GCD LCM Divisors Totient Mobius |
| math.symbolic.polynomials | math/calculus | B | - | pure | Simplify Differentiate Evaluate |
| math.sequence.terms | math/calculus | B | - | pure | Recurrence Series |
| math.pde.diffusion | math/calculus | B | - | pure | Heat |
| math.finiteelement.linear | math/calculus | B | - | pure | Poisson |
| math.optimize.box | math/calculus | B | - | pure | Projected |
| math.optimize.nonlinear | math/calculus | B | math.linalg.factor | pure | LeastSquares |
| math.linearprogram.simplex | math/programming | B | - | pure | Maximize |
| math.constraint.search | math/programming | B | - | pure | Solve |
| math.quaternion.rotations | math/algebra | B | math.geometry.vectors math.scalar | pure | AxisAngle Multiply Slerp Transform |
| math.geometry.planar | math/algebra | B | - | pure | Hull Contains Clip Voronoi Delaunay |
| math.geometry.boxes | math/algebra | B | - | pure | Bounds Overlap Ray |
| math.montecarlo.trials | math/statistics | B | math.random.sequence | pure | Simulate Integrate |
| math.stats.posterior | math/statistics | B | - | pure | Bayes |
| math.stats.resampling | math/statistics | B | math.random.sampling array.cells | pure | Bootstrap Permutation |
| math.stats.comparisons | math/statistics | B | math.distribution.laws math.special.real math.scalar | pure | ANOVA ChiSquare MannWhitney |
| math.stats.estimation | math/statistics | B | - | pure | KaplanMeier Density Adjust |
| math.timeseries.forecast | math/statistics | B | array.cells | pure | ARIMA |
| math.timeseries.state | math/statistics | B | - | pure | Kalman ChangePoint |
| ml.tensor.decomposition | ml/tensors | B | math.linalg.spectral math.linalg.tensor | pure | HOSVD |
| math.stats.basic | math/statistics | B | - | pure | Mean Variance |
| math.stats.selection | math/statistics | B | - | pure | Quantile Median |
| math.stats.paired | math/statistics | B | math.stats.basic | pure | WeightedMean Covariance FitLine |
| math.stats.report | math/statistics | B | math.stats.basic math.stats.selection | pure | Describe |
| math.stats.rolling | math/statistics | B | array.series | pure | RollingMean |
| math.linalg.triangular | math/algebra | B | array.axes | pure | SolveTriangular |
| math.linalg.factor | math/algebra | B | math.linalg.triangular | pure | Solve Factor LeastSquares |
| math.linalg.square | math/algebra | B | math.linalg.factor | pure | Trace Determinant Inverse Power |
| math.linalg.orthogonal | math/algebra | B | math.linalg.factor | pure | QR Cholesky |
| math.linalg.spectral | math/algebra | B | math.linalg.orthogonal | pure | Eigen SVD Pseudoinverse Rank Condition Norm Exponential |
| math.linalg.tensor | math/algebra | B | array.axes array.cells | pure | Einsum |
| math.sparse.storage | math/algebra | B | math.sparse.matrix | pure | Transpose Add Compress Expand |
| math.sparse.solvers | math/algebra | B | math.sparse.storage math.number.float | pure | Cholesky Iterate |
| graph.representation | math/graphs | B | math.sparse.storage array.axes array.cells array.mask.values | pure | FromEdges FromMatrix FromAdjacency Edges Adjacency Transpose Neighbors Matrix Sparse |
| graph.traversal.walk | math/graphs | B | graph.representation | pure | BFS DFS Reachable |
| graph.path.weighted | math/graphs | B | graph.representation collections.heap.priority | pure | Dijkstra AStar |
| graph.path.relax | math/graphs | B | graph.representation | pure | BellmanFord FloydWarshall Route |
| graph.components.partition | math/graphs | B | graph.representation | pure | Connected Strong |
| graph.tree.forest | math/graphs | B | graph.representation collections.heap.priority | pure | Prim |
| graph.tree.kruskal | math/graphs | B | graph.representation collections.unionfind.sets | pure | Kruskal |
| graph.dag.schedule | math/graphs | B | graph.representation | pure | Topological Cycle Resolve |
| graph.flow.network | math/graphs | B | graph.representation | pure | MaxFlow MinCut |
| graph.matching.pairs | math/graphs | B | graph.representation | pure | Bipartite Assignment |
| graph.centrality.distance | math/graphs | B | graph.path.weighted | pure | Betweenness Closeness |
| graph.centrality.rank | math/graphs | B | graph.representation math.number.round | pure | PageRank |
| graph.spatial.index | math/spatial | B | array.axes | pure | KDTree Nearest Within Range |
| math.complex.arithmetic | math/functions | B | - | pure | Add Multiply Divide Conjugate |
| math.complex.functions | math/functions | B | math.complex.arithmetic math.scalar | pure | Polar Rectangular Exp Log Sqrt Sin Cos Power |
| math.special.real | math/functions | B | math.scalar | pure | LogGamma Gamma Beta Erf BesselJ |
| math.combinatorics.exact | core/algorithms | B | - | pure | Factorial Binomial |
| math.integrate.quadrature | math/calculus | B | - | pure | Trapezoid Simpson Adaptive |
| math.differentiate.central | math/calculus | B | - | pure | Derivative Jacobian Hessian |
| math.autodiff.graph | math/calculus | B | math.scalar | pure | Linearize JVP VJP Gradient Jacobian |
| math.ode.steps | math/calculus | B | - | pure | Solve |
| math.optimize.iteration | math/calculus | B | - | pure | Root Minimize Descent |
| math.interpolate.curves | math/calculus | B | - | pure | Linear Cubic Spline |
| math.polynomial.coefficients | math/calculus | B | - | pure | Evaluate Differentiate Interpolate |
| math.polynomial.zeros | math/calculus | B | math.polynomial.coefficients math.complex.functions | pure | Roots |
| math.stats.moments | math/statistics | B | math.stats.report | pure | StandardDeviation Correlation Mode Moments Outliers |
| math.stats.regression | math/statistics | B | math.linalg.factor | pure | Regression PolynomialRegression |
| math.stats.inference | math/statistics | B | math.stats.moments math.distribution.laws | pure | MeanTest Confidence |
| math.timeseries.series | math/statistics | B | - | pure | Lag Lead Resample EMA |
| math.distribution.laws | math/statistics | B | math.special.real math.scalar | pure | PDF CDF Quantile |
| math.distribution.sampling | math/statistics | B | math.distribution.laws math.random.sequence | pure | Sample |
| math.fft.transform | math/signals | B | math.complex.arithmetic math.scalar | pure | Forward Inverse Real Restore |
| math.signal.time | math/signals | B | - | pure | Convolve Correlate Autocorrelation Filter Smooth Peaks |
| math.signal.frequency | math/signals | B | math.fft.transform math.scalar | pure | Resample Window Spectrum |
| math.wavelet.haar | math/signals | B | - | pure | Forward Inverse Denoise |
| math.geometry.vectors | math/algebra | B | math.linalg.spectral | pure | Cross Normalize Plane Intersect Transform |
| math.units.quantities | math/measurement | B | - | pure | Quantity Convert Add Multiply Divide |
| ml.preprocessing.center | ml/preparation | B | array.axes | pure | Transform |
| ml.preprocessing.scale | ml/preparation | B | ml.preprocessing.center math.stats.moments | pure | Standardize |
| ml.preprocessing.length | ml/preparation | B | array.axes math.linalg.spectral | pure | Normalize |
| ml.preprocessing.categories | ml/preparation | B | - | pure | Categorical OneHot |
| ml.validation.folds | ml/evaluation | B | math.random.sampling | pure | TrainTestSplit KFold CrossValidate |
| ml.metrics.labels | ml/evaluation | B | - | pure | Accuracy Confusion F1 |
| ml.metrics.curves | ml/evaluation | B | - | pure | ROC AUC |
| ml.activation.point | ml/training | B | - | pure | ReLU Sigmoid |
| ml.activation.gaussian | ml/training | B | math.special.real | pure | GELU |
| ml.activation.distribution | ml/training | B | - | pure | Softmax |
| ml.loss.residual | ml/training | B | - | pure | MSE Huber |
| ml.loss.logits | ml/training | B | ml.activation.distribution | pure | CrossEntropy |
| ml.optimizer.state | ml/training | B | - | pure | Start SGD RMSProp |
| ml.optimizer.moments | ml/training | B | math.scalar | pure | Adam AdamW |
| ml.tensor.pairs | ml/tensors | B | math.linalg.tensor | pure | Contract |
| ml.tensor.spatial | ml/tensors | B | - | pure | Pool Convolve |
| ml.regression.shrink | ml/supervised | B | array.axes math.linalg.spectral | pure | Ridge |
| ml.regression.coordinates | ml/supervised | B | array.axes | pure | Lasso |
| ml.regression.binary | ml/supervised | B | array.axes math.scalar math.optimize.iteration ml.activation.point | pure | Logistic |
| ml.regression.predict | ml/supervised | B | array.axes ml.activation.point | pure | Predict |
| ml.classification.fit | ml/supervised | B | array.axes ml.preprocessing.categories | pure | KNN DecisionTree NaiveBayes |
| ml.classification.query | ml/supervised | B | array.axes | pure | Predict |
| ml.decomposition.projection | ml/unsupervised | B | array.axes | pure | Project |
| ml.decomposition.principal | ml/unsupervised | B | array.axes math.linalg.spectral | pure | PCA |
| ml.decomposition.independent | ml/unsupervised | B | array.axes math.linalg.spectral math.random.sequence ml.activation.point | pure | ICA |
| ml.decomposition.nonnegative | ml/unsupervised | B | array.axes math.linalg.spectral math.random.sequence | pure | NMF |
| ml.clustering.centroids | ml/unsupervised | B | array.axes math.random.sampling | pure | KMeans |
| ml.clustering.distance | ml/unsupervised | B | array.axes | pure | Predict DBSCAN Hierarchical |

## Learning and differentiation

The [calculus package](../../../library/packages/math/calculus) evaluates an explicit directed acyclic graph of real scalar operations. `Linearize` returns the values and reusable forward and reverse functions at one point. `JVP` pushes one tangent per input. `VJP` sums cotangents from every occurrence of an output and every use of a slot. `Gradient` requires one output. `Jacobian` places outputs in rows and inputs in columns. Each reports invalid references and undefined local rules before returning derivatives. [Build a graph](../guides/math/autodiff.md).

The `std.ml` family owns the workflow from observation rows to held-out predictions. Models, training state, explicit seeds and split indices are ordinary values. A fitting operation never opens a file, requests entropy or starts a worker. Supply finite positional data and check the result tag before using fitted parameters. The caller owns any effects outside the scoring callback.

- [Preprocessing and evaluation](../guides/ml/evaluation.md) define label order, ties, unknown classes, fold sizes and leakage boundaries.
- [Model fitting](../guides/ml/models.md) defines objectives, convergence criteria, cluster membership and projection axes. Classifiers return training labels. Logistic regression returns positive-class probabilities.
- [Training and tensors](../guides/ml/training.md) define loss reductions, moment updates, axis pairing and padding. Model serialization belongs to the [format contracts](formats.md#model-files).

## Graphs and spatial indexes

[Graph analysis](../guides/math/graphs.md) covers construction, matrix exchange, algorithms and [point cloud queries](../guides/math/graphs.md#search-a-point-cloud). These pure operations take caller-owned data. The graph and KD-tree records are immutable results. Use the constructors before passing a value to an algorithm.

The `std.graph` family owns the rules for vertex identity, edge presence and direction that traversal, paths, flow and scheduling share. Matrix storage remains in `std.math.sparse`. Both [spatial indexes](../guides/core/indexes.md#choose-the-boundary-rule) use one coordinate model. Use `std.graph.spatial` for points and `std.collections.spatial` for boxes.

| Contract | Guarantee |
| --- | --- |
| Graph representation | Unique vertex keys determine row order. Input edge columns must agree in shape and axes. Reject unknown endpoints, duplicate vertex keys, repeated arcs and asymmetric undirected matrices or lists. Dense adjacency uses a presence mask for explicit zeros. Sparse adjacency requires zero fill. Compressed rows keep empty vertices. Sparse storage labels are local to the input. Vertex-aligned results use the axis of the key vector. |
| Traversal and partitions | Traverse outgoing edges in vertex order. A walk reports discovery order, parent keys and depth, with depth −1 for unreached vertices. Label components from zero by first appearance. Weak components ignore direction. Strong components require paths in both directions. |
| Paths | Signed paths use exact comparisons. Dijkstra and A* reject negative costs. A* checks every edge for consistency. Bellman–Ford reports a reachable negative cycle. Floyd–Warshall checks all vertices and the caller's dense cell limit. Only reachable distance slots are meaningful. A cycle witness repeats its first vertex at the end. |
| Trees and schedules | Undirected spanning operations minimize total weight in each component and skip loops. Directed scheduling orders ready vertices by input position within a layer. An edge runs from prerequisite to dependent. Resolving a subset reports cycles only within its prerequisite closure. |
| Flow and matching | Each direction has its own capacity. Flow rejects negative weights and coincident terminals. A minimum cut uses the final residual reachability partition. Bipartite matching maximizes cardinality across a supplied partition. Assignment minimizes total matrix cost over distinct row and column pairs, covering the smaller side. |
| Centrality | Positive distances permit exact shortest-path counts and tied contributions. PageRank uses binary64 scores and nonnegative weights. Exhaustion returns the last estimate under `unconverged`. |
| Spatial index | Rows are points with at least one coordinate. Query vectors match the trailing axis. The balanced KD-tree prunes only when a splitting plane excludes candidates. `Nearest` returns exactly `k` rows for any count from zero to the row count. Both `Nearest` and `Within` order results by exact squared distance, then by input position. `Range` returns input order. Results retain the original axes. Balls and boxes include their boundaries. |

## Example · Names and positions

A name change leaves coordinates untouched. A permutation moves the values along with their axes. Inspect the first row in both results.

```hapanta
"Reordering dimensions changes which values share a row" ⊨
    tray ← [10‿11‿12 ⋄ 20‿21‿22]@[shelf,slot]
    labels ← "slot"‿"shelf"
    renamed ← labels std.array.Rename tray
    moved ← labels std.array.Permute tray
    (std.array.Axes moved) ≡ labels
    (⍴ renamed) ≡ 2‿3
    (⍴ moved) ≡ 3‿2
    moved[0] ≡ (10‿20)@[shelf]
```

Renaming is useful after a domain change, such as assigning a unit to a positional input. Permuting is useful before exporting a column-oriented view. Neither operation joins rows by key. For that, use the [invoice example](../../guides/examples.md#tables).

## Selection, shape and axes

See [joining, rolling totals and missing data](../guides/core/arrays.md) for executable examples, cost bounds and the reasoning behind the contracts.

`At` and `Windows` consume **positional vectors**. They also work with agreed outer frames when the result can be assembled. Use a named cell equation for a different axis convention. No special treatment exists for a dimension of length one.

| Call | One cell in, one cell out | Boundary rule |
| --- | --- | --- |
| `xs std.array.At i` | Vector, exact integer → `found` with one element or `absent` with unit | For length `n` accept `−n ≤ i < n`. Normalize a negative index once. Every index misses an empty vector. |
| `dims std.array.Fill x` | Positional vector of exact extents and one scalar → positional array | Empty dimensions give the scalar. A zero extent preserves the other extents and element form. Negative extent faults. Use a box to repeat an array as one item. |
| `w std.array.Windows xs` | Width and length `n` → `max(0,n+1−w)` rows of width `w` | `w=0` gives `n+1` empty rows. Negative width faults. A stencil with different domain rules keeps them. |
| `std.array.Axes x` | Whole value → ordered vector of axis names as text | Empty for a positional value or scalar. `⍴` supplies extents. Names never infer business identifiers. |
| `names std.array.Rename x` | Complete new name vector and an array → same extents, same coordinates | Simultaneous, including swaps. Names must be unique valid axis names. Use `@[...]` for literal names or `Rename` for labels computed at run time. |
| `order std.array.Permute x` | Complete list of current names or positional ordinals → reordered axes and coordinates | Each axis occurs once. A zero extent still moves. No sorting of the contents. |
| `std.array.Unlabel x` | Whole value → same positional shape in current order | Drops names only. Reattaching the original names reconstructs the value. |
| `std.array.Pad ⟨items, before, after, fill⟩` | Vector with two nonnegative counts and a matching scalar → longer vector | Explicit fill even for empty input. Never invokes a default constructor. |
| `std.array.Concat parts` | Positional vector of boxed arrays → one array joined along its leading axis | Require positive rank and the [comma agreement rules](../../specification/16-structure.md#concatenation-and-columns). Preserve order and trailing dimensions. A single fragment retains its form. No fragments gives `[]`. Include a typed empty fragment for a typed empty result. |
| `w std.array.Chunks xs` | Positive width and vector → vector of boxes containing consecutive vectors | Keep a short final chunk. Empty input yields no chunks. Concatenating the opened chunks recovers the input. |
| `xs std.array.Gather indices` | Vector and vector of exact indices → `found` with a vector or `badIndex` with `⟨position,index⟩` | Normalize like `At`. Validate in input order. Repetitions are legal. Empty selection is typed. |
| `xs std.array.Scatter ⟨indices, values⟩` | Equal-length updates → `updated` with the whole vector, `badIndex` as above or `duplicate` with first and repeated positions | At each update check bounds then uniqueness of the normalized destination. No partial update. Mismatched update lengths violate the form. |

Record arguments in these tables list field names. In source each field has a value, as in the [table examples](../../guides/examples.md#tables). Counts and offsets are exact. `Pad`, `Chunks`, `Gather` and `Scatter` start with positional vectors. The checked selection results are scalar alternatives, including when a payload is a vector.

If a form query knows `w=3` then length two predicts `0‿3` and length five predicts `3‿3`. A value-dependent permutation can conceal which axes survive. Report that missing fact, or require the permutation to be bound before the query. A dynamic name can never be guessed from an example row.

### Windows, boundaries and resets

`width std.array.RollingSum xs` and `width std.math.stats.RollingMean xs` take an exact positive integer width and one vector of exact integers, exact rationals or fixed integers. The result retains the input axis. Position `i` describes the complete window starting at `i`. A width larger than the input gives a typed empty vector. Fixed integers widen before addition. The mean is exact. After computing the first total, scan the differences between incoming and outgoing cells. The number of arithmetic operations is linear in input length. A nonpositive width faults.

`starts std.array.SegmentedSum xs` gives an inclusive running total. The first item starts a segment. A true flag at any position resets the sum before adding that item. Supply one flag per item with the same axis name. The same numeric restrictions and widening rules apply as for rolling sums. Each run subtracts the prefix immediately before its start. Consecutive resets create single-item runs. A flag shape or axis mismatch faults.

`std.array.Neighborhoods ⟨items,radius,mode⟩` returns a positional matrix with one row per item and `1 + 2 × radius` columns. The center column holds the original values. The radius is a nonnegative exact integer. The output size is the product of those two dimensions, so bound both when accepting input. Empty input retains the requested width. A singleton repeats its sole item for every boundary mode. A negative radius, unknown mode or non-vector input faults even when no cells would be returned.

| Mode | Values around the first item of `1‿2‿3` at radius one |
| --- | --- |
| `"clamp"` | `1‿1‿2` repeats the endpoint. |
| `"wrap"` | `3‿1‿2` cycles through the vector. |
| `"reflect"` | `2‿1‿2` mirrors without duplicating an endpoint. |

```hapanta
"Compare a complete rolling window with a reset at a batch boundary" ⊨
    readings ← (255u8‿10u8‿4u8‿9u8)@[sample]
    reset ← (true‿false‿true‿false)@[sample]
    (2 std.array.RollingSum readings) ≡ (265‿14‿13)@[sample]
    (2 std.math.stats.RollingMean readings) ≡ (265r2‿7r1‿13r2)@[sample]
    (reset std.array.SegmentedSum readings) ≡ (255‿265‿4‿13)@[sample]
```

## One key rule across maps, sets and tables

Use comparable, immutable keys with one declared form. Equality is whole-value `≡`. Records compare structurally, ordered axes participate, signed zeros differ and NaNs of the same floating form group together. Text is compared as supplied. An application wanting folded usernames must compute those keys deliberately. Capabilities, verbs and request descriptions are ineligible.

The table's order is independent of hashing. Any private hash must agree with identity on equal keys. Collisions require equality checks. Hash seeds, bucket order and machine word width never leak into serialized data. No public raw hash becomes a persistent key.

| Call | Contract |
| --- | --- |
| `std.collections.map.Build entries` | A positional vector of `⟨key,value⟩` → `built` with an immutable index or `duplicate` with `⟨key,first,again⟩`, at the earliest repeated input position. A typed empty entry vector determines both forms. Keys and values retain their own axes independently of the positional entry vector. |
| `m std.collections.map.Lookup key` | `found` with the stored value or `absent` with unit. A stored unit is still found. Lookup does not insert. |
| `std.collections.map.Entries m` | Positional entries in insertion order, including replacements at their original positions. Rebuilding yields the same lookup behavior and enumeration. |
| `m std.collections.map.Put entry`, `m std.collections.map.Remove key` | Produce a new map value. New keys append. Removal of an absent key preserves the map. Reinsertion after removal appends. Existing snapshots remain valid. |
| `std.collections.set.From xs`, `s std.collections.set.Contains x`, `std.collections.set.Items s` | Positional input, first occurrence wins, membership is a flag. Enumeration yields a positional vector in first-occurrence order. |
| `s std.collections.set.Union t`, `Intersect`, `Except` | Union appends unseen right items. Intersection and difference keep surviving left order. Empty cases follow these same rules. |

A map stores one value per key. A group can hold every occurrence. Keep distinct protocols for immutable maps and [effectful storage](services.md#storage).

The map module seals its rows together with a search equation. Replacing an entry keeps its key and position, so both versions share that equation. Deletion, appending an absent key and merging disjoint sets preserve uniqueness. They can rebuild the position index without searching for duplicates again. A closure such as `Find query ← keys ⍳ query` or `Contains query ← query ∊ keys` can reuse a private index on its immutable capture. Construction alone never traverses the keys. The first concrete query prepares the index and subsequent queries share it, including calls from separate tasks. Unoptimized compilation uses ordinary whole-item search with the same results.

### Merge and compare snapshots

`a std.collections.map.Merge ⟨with: b⟩` keeps the order of `a` and appends new entries in the order of `b`. Supply maps of the same key and value form. The first key in `b` that already occurs in `a` returns `⟨conflict: ⟨key,left,right⟩⟩`, even when the values agree. Add `resolve: Combine` to call a pure verb once per shared key in right order. It takes the conflict record and returns a replacement value of the original form. The result is `⟨merged: map⟩`. Neither input changes.

`a std.collections.map.Diff b` returns `⟨removed,added,changed⟩`. Removals use the old entry order. Additions use the new order. Each change is `⟨before,after⟩` with both complete entries in old-key order. Reordering alone produces no change. Both algorithms match whole keys, including any axes inside them, and process shared keys in a batch.

```hapanta
Add conflict ← conflict.left + conflict.right

"Apply incoming counts without losing the previous snapshot" ⊨
    ⟨built: old⟩ ↞ std.collections.map.Build [⟨key: "orders", value: 7⟩]
    ⟨built: new⟩ ↞ std.collections.map.Build [⟨key: "orders", value: 3⟩]
    ⟨merged: total⟩ ↞ old std.collections.map.Merge ⟨with: new, resolve: Add⟩
    delta ← old std.collections.map.Diff total
    delta.changed[0].before.value = 7
    delta.changed[0].after.value = 10
    (old std.collections.map.Lookup "orders") ≡ ⟨found: 7⟩
```

## Grouping and lookup joins

See [data engineering](../guides/data/engineering.md) for masked joins, ordered columns, windows and scans.

`std.data.table` works on vectors of ordinary scalar records. Storage can be by column, by row or a view. No caller needs a second expression language. A key selector must be pure and produce one comparable key per row. An input may be positional or have one named axis. Result groups use the name `group`. If a surrounding frame would repeat that name, rename the frame before assembly.

- `std.data.table.GroupBy ⟨key,rows⟩` yields one scalar `⟨key,rows⟩` per distinct key, in order of its **first occurrence**. Inside each group keep the input axis and the original relative row order. Unequal group lengths stay in their record fields. Empty input yields a typed vector of length zero on `group`. Group count is data-dependent.
- `std.data.table.ExpandJoin` visits every matching right row in its original order, repeats the left row by that count and retains the left axis name. The first missing key takes precedence over an optional output `limit`. Supply a nonnegative exact integer to check the total before expansion. The default allows the entire product.
- `std.data.table.FromColumns` and `ToColumns` apply record mix to a single row axis. Equal-height vectors must have identical labels. Dense columns share immutable storage. A zero-row result keeps its declared fields.
- `std.data.table.Join ⟨rows,key,lookup,by,duplicates,missing⟩` requires `duplicates: "reject"`. The optional `missing` policy defaults to `"reject"` and also accepts `"skip"`. Other policies fail the precondition. First validate lookup keys in input order. Return `⟨duplicate: ⟨key,first,again⟩⟩` for the first repeated key, even with no left rows. Then visit left rows in order. By default the first miss returns `⟨missing: ⟨key,position⟩⟩`. With `"skip"`, omit unmatched rows. Success returns `⟨joined: pairs⟩` with one `⟨left,right⟩` for each matching left row, including repeated left keys. Preserve the left axis label even if no rows match.
- Joining by compatible axis length alone is always wrong for this operation. Record nesting avoids silent field collisions. A many-to-many join would change the output cardinality, error set and memory bounds. It gets a separate contract.

| Left keys | Right keys | Required outcome |
| --- | --- | --- |
| Ada, Bo, Ada | Bo, Ada | Right indices 1, 0, 1. Grouping the left yields Ada at 0 and 2, then Bo at 1. |
| Ada, Cy | Ada | `missing` for Cy at 1 |
| Cy | Ada, Ada | `duplicate` for Ada at 0 and 1 before inspecting Cy |
| Empty | Empty | `joined` with zero rows and both record forms |
| +0, −0 of the same float width | −0, +0 | Right indices 1, 0 |

For a pure aggregate per group the implementation can accumulate directly by key if it can prove identical encounter order, results and fault order. A prevalidated index may be reused across batches if the lookup snapshot, key semantics and policy are unchanged.

### Reports and partial matches

Use `⟨rows,key⟩` for each of the first four operations. A simple field selector can read a whole scalar column. A computed key keeps the encounter order of the rows. Empty input never calls a user-supplied key or reduction.

| Operation in `std.data.table` | Result |
| --- | --- |
| `DistinctBy` | The first row for each key, in encounter order on the original row axis. |
| `OrderBy` | A stable grade on an ordered scalar key, retaining the row axis. Add `descending: true` for descending order. Ties keep their original order in either direction. |
| `CountBy` | One `⟨key,count⟩` per distinct key on `group`, ordered by first occurrence. Counts use occurrence numbers without copying groups of rows. |
| `Summarize` | Add `reduce: Total`. The pure verb receives the group's complete row vector and returns one value. The result contains `⟨key,value⟩` records on `group`. |

For a join add `lookup` and its key selector `by`. The two selectors must produce compatible keys. Choose the cardinality explicitly. See the [data contracts and executable evidence](../guides/data/engineering.md#contract-evidence) for costs and input limits.

| Operation in `std.data.table` | Missing key | Repeated right key |
| --- | --- | --- |
| `Join` with `duplicates: "reject"` | Report the first miss. | Reject the duplicate before probing the left. |
| `ExpandJoin` | Report the first miss. | Emit each pair in lookup order. |
| `PartitionJoin` | Keep the row in `unmatched`. | Keep the row once in `matched`. Both vectors retain the left order and axis. |
| `GroupJoin` | Return a typed empty right vector. | Each left row yields `⟨left,right⟩` with the matching lookup vector, retaining its own axis and order. |
| `InnerJoin` | Omit the row. | Emit one pair per match on the left axis. Supply an exact nonnegative `limit` on the total pair count. |
| `LeftJoin` and `RightJoin` | Preserve each unmatched row on the driving side once. | Emit all pairs in driving order, then opposite input order. |
| `FullJoin` | Keep the left join and append each unmatched right row once. | Emit every pair, with no second copy for the appended side. |
| `CrossJoin` | An empty side gives zero pairs. No keys are required. | Produce the complete product, with the right row varying fastest. |
| `AsOfJoin` | Keep every left row. A right match must lie between the left time minus `tolerance` and the left time inclusive. | Take the last qualifying right row. Negative tolerance or decreasing right times return `invalid`. |

Supply a nonnegative exact integer `limit` to the three outer joins and `CrossJoin`. Invalid bounds violate the precondition. A well-formed bound below the required count returns `⟨limit: ⟨required,maximum⟩⟩` without allocating the expanded rows. Outer joins return `⟨joined: ⟨left,right⟩⟩` with compact masks on both sides. Each mask retains its source axis. Cross joins return dense pairs on the left axis. The as-of result has the unchanged left table and a compact right column. It needs no cap because its length is exactly the left length.

### Frames, windows and scans

The [frame operations](../guides/data/engineering.md#ordered-columns) use ordered boxed columns. Name lookup is exact. `SelectColumns` accepts a distinct subset in the requested order, `Reorder` requires a permutation and `Drop` removes a distinct subset without reordering the rest. `Rename` takes `⟨from,to⟩` and preserves position. Invalid names or duplicate output names return `invalid`. `Concat` first aligns the right columns by name, then appends data and validity bits separately. A type or nullability conflict returns `⟨mismatch: found⟩` in aligned order.

`std.data.schema.Infer` requires at least one boxed column. Zero observations are valid. A column is dense or holds a flag vector and one packed item per true flag. Reject malformed masks, unequal heights and empty or duplicate names with `invalid`. A successful `schema` contains ordered `⟨name,kind,nullable⟩` fields. `Validate` returns `⟨valid: true⟩` on equality, otherwise `⟨mismatch: found⟩`. `Evolve` requires equal heights, uses the target order and supplies defaults only for absent names. Neither operation casts cells.

`Unpivot` requires nonempty dense columns of positive equal height. It emits column-major triples with zero-based row indices. `Pivot` accepts arbitrary encounter order, orders names by first occurrence and requires exactly one boxed value per coordinate with a consistent cell form per column. Gaps, duplicates and incompatible cells return `invalid`. An empty long frame yields zero columns. `Nest` requires nonnegative exact lengths summing to the input length, otherwise `invalid`. `Flatten` and `Explode` preserve encounter order. Empty groups contribute no elements and still advance the zero-based parent index.

[Ordered observations and queries](../guides/data/engineering.md#windows-and-scans) use immutable inputs. Invalid shifts, rolling widths and negative query bounds return `invalid`. A malformed compact mask is a precondition fault for fills. Successful `Next` returns `⟨batch: ⟨key,rows,rest⟩⟩`. Exhaustion returns `⟨end: ⟨⟩⟩`. Loader failure alternatives propagate unchanged. A successful loader or transformation must produce a vector, otherwise the query returns `invalid`. The result `batches` holds boxed vectors in partition order and never includes a partially successful result on failure.

`InnerJoin` first counts the matching pairs. If the total exceeds `limit` it returns `⟨limit: ⟨required,maximum⟩⟩` before expanding any rows. Otherwise `⟨joined: pairs⟩` contains all matches in left order and then lookup order. The cap bounds output rows. Input columns, the key index and the match counts also need storage.

```hapanta
"Keep unassigned work in the report without duplicating it" ⊨
    work ← ⟨id: 7⟩‿⟨id: 8⟩
    people ← ⟨task: 7, name: "Bo"⟩‿⟨task: 7, name: "Jo"⟩
    q ← ⟨rows: work, key: _.id, lookup: people, by: _.task⟩
    teams ← std.data.table.GroupJoin q
    teams[0].right.name ≡ "Bo"‿"Jo"
    (≢ teams[1].right) = 0
    (std.data.table.PartitionJoin q).unmatched.id ≡ [8]
    (std.data.table.InnerJoin q ∪ ⟨limit: 1⟩) ≡ ⟨limit: ⟨required: 2, maximum: 1⟩⟩
```

## Statistics without accidental rounding

`std.math.stats.Mean` consumes one positional vector of exact integers, one fixed integer width or exact rationals. Widen fixed integers before summation. Return `⟨mean: q⟩` with an exact rational, or `⟨empty: ⟨⟩⟩`. Negative values are valid. A zero mean is distinct from an empty input.

`std.math.stats.Variance ⟨items, correction⟩` takes the same domain and a nonnegative exact integer correction. Return `variance` with the exact sum of squared deviations from the exact mean divided by `n − correction`. For `n ≤ correction` return `insufficient` with `⟨count,correction⟩`. For 1 and 3, corrections zero and one give 1 and 2 respectively. For [moving means](#windows-boundaries-and-resets), use the width as a left argument.

Optional `frequencies` gives the number of copies of each item. Supply an exact integer vector with the same length and axis as `items`. A negative count returns `⟨negativeFrequency: position⟩` at the first offending position. Zero counts contribute nothing. The sample size `n` is the sum of the counts, so all-zero counts yield `insufficient`. The calculation never expands the sample.

```hapanta
"Compute variance for the products that sold" ⊨
    prices ← ⟨id: 1, price: 1⟩‿⟨id: 2, price: 5⟩‿⟨id: 3, price: 3⟩
    sold ← ⟨id: 3, units: 1⟩‿⟨id: 1, units: 2⟩
    q ← ⟨rows: prices, key: _.id, lookup: sold, by: _.id, duplicates: "reject", missing: "skip"⟩
    ⟨joined: sales⟩ ↞ std.data.table.Join q
    sales.left.id ≡ 1‿3
    sample ← ⟨items: sales.left.price, frequencies: sales.right.units, correction: 0⟩
    (std.math.stats.Variance sample) ≡ ⟨variance: 8r9⟩
```

Pairwise operations accept exact or fixed integer data and exact rationals. A paired sample must have equal lengths and identical axis labels. An unmatched label or length violates the precondition. Pairing never broadcasts the two samples into a product.

| Call | Result |
| --- | --- |
| `std.math.stats.WeightedMean ⟨items,weights⟩` | `⟨mean: q⟩` for the weighted sum divided by total weight. Empty input gives `empty`. The first negative weight gives `negativeWeight` with its zero-based index. All-zero weights give `zeroWeight` with unit. |
| `std.math.stats.Covariance ⟨x,y,correction⟩` | `⟨covariance: q⟩` for the sum of centered products divided by `n − correction`. Use zero for a population or one for a sample. The correction and `insufficient` rules match variance. |
| `std.math.stats.FitLine ⟨x,y⟩` | `⟨fitted: ⟨slope,intercept,squaredError⟩⟩` minimizes the sum of squared residuals. Fewer than two points give `insufficient` with correction one. Constant inputs on `x` give `constant` with their common value. |
| `std.math.stats.Describe xs` | `⟨summary: ⟨count,minimum,lowerQuartile,median,upperQuartile,maximum,mean,variance⟩⟩` or `empty` with unit. Variance uses correction zero. One sort supplies all three interpolated quartiles. |

The [source](../../../library/packages/math/statistics/stats.hap) subtracts each vector’s first observation before computing its products. This keeps the differences small for readings clustered around a large baseline. Given these differences `u` and `v`, the expression `(n × +/ u × v) - (+/ u) × +/ v` is `n` times the sum of centered products. It is exact for integer and rational inputs. `Covariance` divides that scalar by `n × (n - correction)`. `FitLine` divides two such products to get the slope. With integer samples, both paths avoid building vectors of rational deviations.

The [independent checks](../../../compiler/tests/app/paired_samples_test.go) subtract the arithmetic means and evaluate the residual at each observation. They compare the two formulas at large offsets and verify quartiles by interpolation. The identity depends on exact arithmetic. Applying it to floats could change the result.

Hapanta already expresses a strict contraction as `x +.× w`. Bind the input cells to express batches and named axes as in [Project](../../guides/examples.md#linear-algebra). Use the glyph or a domain equation for that calculation. The high-level linear algebra boundary begins at solving a problem, choosing a decomposition or exploiting structure.

## Exact quantiles

For `p std.math.stats.Quantile xs` supply a probability from 0 to 1 inclusive. The [implementation](../../../library/packages/math/statistics/stats.hap) checks the probability even when the input is empty. Sort the widened values and locate the zero-based rank `p × (n - 1)`. An integral rank selects a single value. Otherwise interpolate linearly between the surrounding values. `std.math.stats.Median` selects the midpoint, so two middle observations receive equal weight. Both operations return `⟨empty: ⟨⟩⟩` for an empty sample.

```hapanta
"The lower quartile is three quarters of the way from 2 to 6" ⊨
    minutes ← 10‿6‿2‿20
    (1r4 std.math.stats.Quantile minutes) ≡ ⟨quantile: 5r1⟩
    (std.math.stats.Median minutes) ≡ ⟨median: 8r1⟩
    (std.math.stats.Median []) ≡ ⟨empty: ⟨⟩⟩
```

## Collection snapshots and sequence algorithms

See [collection invariants and costs](../guides/core/collections.md) for snapshot laws, resource bounds and executable checks.

The [collection modules](../../../library/packages/core/collections) return new snapshots. Keep the returned value to observe a change. The [algorithm modules](../../../library/packages/core/algorithms) operate on positional vectors. They need no host services.

### Repeated keys and ordered lookup

`std.collections.multiset.From xs` builds an insertion-ordered map of positive exact multiplicities. Read a missing key as zero with `bag std.collections.multiset.Count key`. Apply a signed `⟨key,delta⟩` with `Adjust`. The result is `updated` with a frequency map or `underflow` with the available count. Reaching zero removes the key. Use `std.collections.map.Entries` to enumerate counts.

`std.collections.multimap.From rows` groups `⟨key,value⟩` rows with scalar values. Box an array to keep it as one value. `Add` appends a row's value. `Lookup` returns `found` with the group's vector in encounter order or `absent`. `Remove` deletes the first matching pair, dropping the key when its group becomes empty. For a single grouping without subsequent updates, use `keys ⊔ values`.

`std.collections.ordered.From xs` constructs a sorted set. `std.collections.ordered.Build rows` returns `built` with a sorted map or `duplicate` with the first tied key in sorted order and its original positions. Use orderable scalar keys. Equality here means a tie under [grade](../../specification/17-search.md#grade-and-insertion-boundaries), including both signs of floating zero. `Put` accepts a set key or map row and replaces any tie. `Remove` accepts a key. `Lookup` returns `found` with the stored key or map value, or `absent`. `Range` takes `⟨start,stop⟩`, includes the start, excludes the stop and returns keys or rows. Reversed bounds give an empty result. These flat indexes use binary search for queries and can copy the vector on edits.

```hapanta
"Probe a sorted range and count repeated keys" ⊨
    xs ← 9‿2‿2‿5‿8
    set ← std.collections.ordered.From xs
    2‿5 ≡ set std.collections.ordered.Range ⟨start: 2, stop: 8⟩
    bag ← std.collections.multiset.From xs
    2 = bag std.collections.multiset.Count 2
    keys ← xs[⍋ xs]
    0 = keys ⍋ 2
    2 = keys std.algorithm.search.UpperBound 2
```

### Storage and membership

| Module | Operations and boundaries |
| --- | --- |
| `std.collections.bitset` | `Empty n` allocates one byte per eight flags, rounding up. Zero is legal. Position zero uses the low bit. `Put ⟨index,value⟩` sets or clears a flag. `Test i` returns `found` with a flag. Out-of-range positions and negative sizes give `invalid`. `Count` counts set bits. `Union`, `Intersect` and `Except` require equal logical sizes or give `invalid`. |
| `std.collections.bloom` | `Create ⟨bits,hashes⟩` requires a positive power of two and 1 through min(bits,64) probes. Other configurations give `invalid`. `Add` and `MayContain` take byte vectors. Use `⊤ word` for UTF-8. A positive result can be a collision. Confirm against an exact collection. The rolling hashes are for ordinary data. |
| `std.collections.trie` | Start with `Empty ⟨⟩`. Use `Add`, `Remove` and `Contains` on whole text keys. `Complete ⟨prefix,limit⟩` returns at most that many `words` in Unicode scalar order. A negative limit gives `invalid`. Empty text is a valid key and prefix. No case folding or normalization is implicit. |
| `std.collections.ring` | `Empty capacity` requires a positive integer or gives `invalid`. `Push` overwrites the oldest slot when full. `Pop` returns `empty` or `popped` with `value` and remaining `ring`. `Items` returns a vector of boxes from oldest to newest. |

### Cache policy

`std.collections.cache.Create ⟨capacity,policy⟩` accepts a positive exact capacity and either `"lru"` or `"lfu"`. An optional positive exact `ttl` adds expiration to either policy. Give each request a nonnegative, nondecreasing exact `now` in the same units. Invalid policy, capacity, TTL or time gives `invalid`. No clock is read. The cache scans its bounded entries to expire and locate keys.

`Put ⟨key,value,now⟩` and `Prune now` return `cache` with the next snapshot. `Get ⟨key,now⟩` also returns either `found` with the value or `absent` with unit. Carry the returned cache forward even on a miss. Expiry happens before eviction, including at the deadline. A new entry starts at one use. Hits and replacements increment that count and move the entry to the most recent end. LRU evicts the least recently used entry. Only writes restart a TTL. LFU evicts the least frequently used entry and breaks ties by least recent use.

```hapanta
"Cache time is supplied by the caller" ⊨
    initial ← std.collections.cache.Create ⟨capacity: 2, policy: "lru", ttl: 3⟩
    saved ← initial std.collections.cache.Put ⟨key: "x", value: 7, now: 10⟩
    hit ← saved.cache std.collections.cache.Get ⟨key: "x", now: 12⟩
    hit.found = 7
    miss ← hit.cache std.collections.cache.Get ⟨key: "x", now: 13⟩
    ("absent" ⍙ miss).exists
```

`cache std.collections.cache.Invalidate ⟨key,now⟩` first prunes expired entries and returns `⟨cache: next⟩`. An absent key leaves the remaining order and frequencies unchanged. A clock rollback gives `invalid`.

### Ordered search and virtual selection

With ascending keys, `keys ⍋ probe` already gives the lower bound. `keys std.algorithm.search.UpperBound probe` returns the first position after all ties. `Binary` returns `found` with the first tied index or `absent`. The caller supplies sorted input. These searches do not scan it to verify the order.

`keys std.algorithm.select.Partition pivot` returns stable index vectors `less`, `equal` and `greater`. `rank std.algorithm.select.Nth keys` returns `found` with the value at a zero-based ascending rank or `absent`. `k std.algorithm.select.TopK keys` returns `indices` in stable descending order or `invalid` outside 0 through the key count. Use those indices to gather related rows. Both rank queries use stable grade. They need a vector of positions proportional to the input length. When requesting several ranks, compute the grade once and index it directly.

### Indexed choices and patches

`k std.algorithm.combinatorics.Combinations xs` and `k std.algorithm.combinatorics.Permutations xs` count positional choices without replacement. Positions are lexicographic. Equal input values remain separate choices. Invalid lengths give `invalid`. `std.algorithm.combinatorics.Product axes` takes a vector of boxed vectors and returns a space of boxed tuples, last axis fastest. Zero axes give one empty tuple. An empty axis gives no tuples. For a simple operation over all pairs use the outer product `⌜`.

Each space has an exact `count`. `space std.algorithm.combinatorics.At rank` computes just that row, returning `found` or `absent` for a rank outside the space. The first rank is zero.

`before std.algorithm.diff.Changes after` computes a shortest insertion and deletion script for vectors of the same element form. It trims common ends and splits the remaining longest common subsequence problem recursively. Worst-case work is quadratic. Each boxed splice contains an original offset `at`, the expected vector `remove` and the replacement vector `insert`. `before std.algorithm.diff.Apply edits` returns `patched` with the result or `conflict` with the first out-of-order, out-of-range or mismatched splice index. Unedited positions are copied from the supplied source.

```hapanta
"Select a pair without building all pairs and patch one item" ⊨
    choices ← 2 std.algorithm.combinatorics.Combinations 10‿20‿30
    choices.count = 3
    pair ← (choices std.algorithm.combinatorics.At 1).found
    pair ≡ 10‿30
    changes ← pair std.algorithm.diff.Changes 10‿40
    ⟨patched: 10‿40⟩ ≡ pair std.algorithm.diff.Apply changes
    ⟨conflict: 0⟩ ≡ 10‿20 std.algorithm.diff.Apply changes
```

`before std.algorithm.diff.LCS after` returns one longest common subsequence using the same Hirschberg decomposition as the edit script. Use positional vectors of the same element form. Both operations preserve common ends before solving the middle, so the subsequence contains exactly the cells that survive the edit script.

`pair std.algorithm.alignment.Global options` aligns the entire `left` and `right` vectors. `Local` aligns their highest-scoring contiguous regions. Both accept labeled vectors and compare elements by whole-value identity. Supply exact integers for `match`, `mismatch` and a nonpositive linear `gap`. The nonnegative `limit` counts traceback cells including the top row and left column. Exceeding this budget returns `limit` with the required cell count. An invalid shape, positive gap or negative limit gives `invalid`.

The algorithm keeps adjacent score rows and stores one direction byte per cell. The `alignment` holds `score` and equal-length `left` and `right` position vectors. A gap uses `¯1`. Ties prefer a diagonal, then deletion, then insertion. Local alignment keeps the first optimal end in row-major order and stops at score zero.

## Range indexes and stream summaries

See the [index examples](../guides/core/indexes.md). Build each index with its constructor. Reuse earlier versions freely. The records, node layouts, byte probes and register contents are private to the installation. Rebuild them from application data when changing releases. All positions below are zero-based. Unless specified, pass positional vectors and exact integer counts and offsets.

### Disjoint sets and pairs

- `std.collections.unionfind.Create n` returns `sets` with `count` singleton sets or `invalid` for a negative size. `Find i` returns `found` with `root` and `size`, or `absent`. `Union` and `Connected` take `⟨left, right⟩` and reject an out-of-range position with `invalid`. Joining a pair already in one set returns that same partition. Otherwise the smaller tree joins the larger and equal sizes retain the smaller root position. `Groups` lists boxed member vectors in order of first position. Representatives can change after a union.
- `std.collections.bimap.Build entries` checks forward keys using the map rules. A repeated value gives `duplicateValue` with `value`, `first` and `again`. A successful `built` index supports `Lookup` by key, `Reverse` by value, and `Entries` in forward insertion order. `Put` returns `updated` or `conflict` with the key already owning that value. `Remove` takes a key and returns the new index directly. Released values can be reused.

### Ranges and geometry

Use a half-open range `⟨start, stop⟩` with `0 ≤ start ≤ stop ≤ n` for indexed vector folds. An invalid position or range reports `invalid`. The two trees return `tree` from construction and successful updates.

| Module | Contract |
| --- | --- |
| `std.collections.fenwick` | `From` accepts exact integer or rational vectors. Untyped empty input starts an integer tree. A typed empty input follows the same number rules as a nonempty one. `Add ⟨index, delta⟩` increments one position with the tree's number form. `Prefix stop` and `Range span` return `sum`. The empty sum is zero. |
| `std.collections.segmenttree` | `Build ⟨items, combine, identity⟩` requires an associative pure binary operation and its two-sided identity. `Query` returns `value` in left-to-right fold order and the identity for an empty range. `Put ⟨index, value⟩` replaces one cell. |
| `std.collections.intervaltree` | `Build` takes rows of exact integer or rational endpoints with `start < stop`. An empty or reversed stored interval gives `invalidInterval` with its row position. `At x` uses `start ≤ x < stop`. `Overlaps` accepts a half-open interval, including an empty one, and rejects reversed bounds. |
| `std.collections.spatial` | `RTree ⟨low, high, capacity⟩` packs two identically shaped and labeled real matrices. Capacity is at least two. There may be zero rows and there must be at least one coordinate. Each closed box satisfies `low ≤ high` in every coordinate. `inverted` gives the first bad row. `Overlaps` includes touching boundaries. `Containing` finds boxes containing a point. Use the same coordinate form and axis rules as [KD-tree queries](#graphs-and-spatial-indexes). |

Both interval and box queries return `indices` in ascending row order. Duplicate rows remain distinct. Interval queries use a centered split with two endpoint orders. The R-tree initially groups rows by sorting and tiling their centers. Queries descend only through overlapping parent boxes.

An R-tree edit returns a new snapshot. `Insert ⟨low, high⟩` returns `inserted` containing the new `tree` and its assigned `index`. Indices start at the initial row count and increase by one after each insertion along that branch. `Update ⟨index, low, high⟩` moves or resizes an existing box. `Remove index` retires its index. Both return `tree` on success or `absent` with the missing index. A change to one box leaves all other indices intact. Edits use the same coordinate axes and closed bounds as `Overlaps`. `Update` validates the bounds before searching for the index.

Insertion chooses the child needing the least volume growth and splits an overflowing node near the median of its most dispersed center coordinate. Removal searches the index spans of children, then merges or redistributes an underfull node with a sibling. Overlapping spans can require a scan. The tree shares untouched subtrees with older versions.

Deferred segment updates require two additional callbacks at construction. `apply` receives `⟨value, length, change⟩` and returns the updated summary. `compose` combines an older and a newer change in that order. Each action must distribute over adjacent segments and composition must agree with sequential application. The caller supplies these laws. Supplying only one callback returns `invalid`. Without them `Update ⟨start, stop, change⟩` reports `noAction`. A successful update copies the affected paths while keeping whole untouched branches.

### Immutable sequences and text

`std.collections.persistent.From` accepts a vector and preserves its optional axis on `Items`. A rank mismatch gives `dimension`. `At` returns `found` or `absent`. `Put ⟨index, value⟩` and `Append` return `vector` or `invalidType` for a mismatched cell. A typed empty vector retains its element form. `From []` acquires one on the first insertion. Box nested arrays to store each as a single element. Out-of-bounds replacement gives `invalid`. `Pop` returns `empty` or `popped` with `item` and `vector`. `Split i` returns `split` with `left` and `right` at a boundary from zero through the length, or `invalid`. Both parts keep the original axis. `Concat` returns `vector` for two snapshots with identical axes and compatible cells. Differing axes return `axes` even for an empty side. Differing declared cell forms return `invalidType` even after removing every element. Joining an untyped empty vector adopts the other vector’s element form.

`std.collections.rope.From` accepts text. `Concat` combines two ropes. `At` returns one scalar character in `found`, or `absent`. `Slice` selects a half-open scalar interval. `Replace` takes the same bounds plus `text`. Both return `rope` or `invalid`. `Text` materializes the result. Ropes and persistent vectors share a height-balanced sequence of immutable chunks. A point edit descends one path and copies at most one existing chunk. Concatenation and splits reuse whole subtrees away from the join. Keep the compact tree across edits and materialize when needed.

`std.collections.suffix.Build text` returns `order` containing the start positions of nonempty suffixes in ascending Unicode scalar order. Each `lcp` cell counts shared leading scalars with the preceding suffix. The first is zero. Construction doubles the compared prefix length per round. It keeps one temporary 64-bit rank vector per unfinished round to compute all adjacent prefix lengths, then discards those vectors. `Find` returns all matching starts in position order, including overlaps. The empty pattern matches all boundaries. `LongestRepeated` returns the lexically first longest repeated substring or empty text if none exists.

`std.collections.trie.Compile patterns` returns a `matcher` or `emptyPattern` with the first empty pattern position. Aho–Corasick failure links handle fallback and output links retain terminal suffixes. `FindAll` takes text and returns rows of `⟨pattern, start, stop⟩` with exclusive stops. Matches sort by stop, then decreasing length, then pattern position. Equal input patterns yield distinct rows. Both text indexes use scalar positions without normalization.

### Streaming estimates

| Module | Parameters and guarantees |
| --- | --- |
| `std.collections.hyperloglog` | `Create p` returns a `counter` with `2^p` registers for `4 ≤ p ≤ 18`. `Add bytes` returns the counter directly. `Merge` takes maxima at equal precision. `Estimate` returns a binary64 `estimate` using small- and large-range corrections, or `saturated` when no finite correction exists. |
| `std.collections.sketch` | `Create ⟨width, depth, limit⟩` checks `1 ≤ width ≤ 2^32`, `1 ≤ depth ≤ 64` and a nonnegative cell budget. A table exceeding the budget gives `limit` with the cell count. `Add ⟨key, count⟩` increments by a nonnegative integer. Construction, addition and same-size `Merge` return `sketch`. `Estimate key` returns the minimum counter, an upper bound on the actual count. |
| `std.collections.quantile` | `Create ε` requires `0 < ε < 1/2`. `Feed` takes a vector of finite real samples and returns an updated `summary`. `Estimate q` takes `0 ≤ q ≤ 1` and returns `empty` or an observed value as an exact rational `estimate`. The endpoints select the exact minimum and maximum. |

Invalid parameters give `invalid`. Hash-based merges with a different layout give `incompatible`. The hash inputs are byte vectors. Count-Min uses a separate prefixed XXH32 probe per row. HyperLogLog combines two prefixed probes for its register and leading-zero count. Estimates depend on the input distribution and collisions. Confirm identity with the original keys.

The quantile summary maintains sorted values with lower-rank gaps and upper-rank allowances. For `n > 0` the requested one-based rank is `max(1, ceil(q × n))`. The reported value occurs at a sorted position within `ε × n` of that rank. Duplicates may span several positions. Compression is tied to the total count, so splitting the input into batches preserves the answer. A nonnumeric input gives `invalidNumber` and a nonfinite value gives `nonfinite`. Either rejects the entire batch. See [exact quantiles](#exact-quantiles) and [reservoir sampling](values.md#reproducible-experiments).

## Queues and snapshots

A [deque](../../../library/packages/core/collections/deque.hap) starts with `std.collections.deque.Empty ⟨⟩`. Insert at either end with `PushFront` or `PushBack`. A call to `PopFront` or `PopBack` returns `⟨empty: ⟨⟩⟩` or a `popped` record containing `value` and the remaining `queue`. Each operation leaves earlier snapshots usable.

A [heap](../../../library/packages/core/collections/heap.hap) starts with `std.collections.heap.Empty Before`. The pure verb `Before` must be a strict weak ordering on priorities. The item must have a `priority` field. When neither priority precedes the other, earlier arrivals come out first. An empty pop returns `⟨empty: ⟨⟩⟩`. The `popped` payload contains `item` and `queue`. Passing the old queue to the next pop would read the same item again.

```hapanta
"Urgent work runs first without changing the saved queue" ⊨
    queue ← std.collections.heap.Empty {⍺ < ⍵}
    first ← queue std.collections.heap.Push ⟨priority: 4, job: "sync"⟩
    saved ← first std.collections.heap.Push ⟨priority: 4, job: "send"⟩
    now ← saved std.collections.heap.Push ⟨priority: 1, job: "alert"⟩
    ⟨popped: urgent⟩ ↞ std.collections.heap.Pop now
    ⟨popped: next⟩ ↞ std.collections.heap.Pop urgent.queue
    ⟨popped: old⟩ ↞ std.collections.heap.Pop saved
    urgent.item.job ≡ "alert"
    next.item.job ≡ "sync"
    old.item ≡ next.item
```

## Expanding a lookup

Use [`std.data.table.ExpandJoin`](../../../library/packages/data/tables/table.hap) to keep all matching rows from the lookup. Supply `rows`, `key`, `lookup` and `by`. The only supported `missing` policy is `"reject"`, also the default. The first unmatched left key produces the same `missing` result as `Join`. For each left row, matches appear in lookup order. The output retains the left axis name. Its length is the sum of the match counts. A frequent key on both sides can produce a large result, so check expected multiplicities before expanding.

```hapanta
"Two bookings for the same route each receive both stops" ⊨
    trips ← [⟨route: 5, id: 8⟩ ⋄ ⟨route: 5, id: 9⟩]@[trip]
    stops ← [⟨route: 5, name: "Mill"⟩ ⋄ ⟨route: 5, name: "Park"⟩]
    query ← ⟨rows: trips, key: _.route, lookup: stops, by: _.route⟩
    ⟨joined: pairs⟩ ↞ std.data.table.ExpandJoin query
    pairs.left.id ≡ (8‿8‿9‿9)@[trip]
    pairs.right.name ≡ ("Mill"‿"Park"‿"Mill"‿"Park")@[trip]
```

## Missing observations and sparse storage

A [mask](../../../library/packages/core/arrays/mask.hap) records which observations exist. `std.array.mask.WithMask` checks that `items` and the flag array `valid` have the same shape and axis labels. It preserves the flags and packs just the valid items in ravel order. Changing a discarded payload leaves the masked value equal. `std.array.mask.Valid` returns the flags. `masked std.array.mask.Coalesce replacement` restores the original axes and places the replacement in every discarded position. An observed zero remains zero. Use a scalar replacement of the item form, even when all observations exist. A mismatched shape, axis, packed count or replacement form faults. `Valid` projects the original flags directly.

A [sparse matrix](../../../library/packages/math/algebra/sparse.hap) gives an implicit value to omitted coordinates. `std.math.sparse.FromEntries` takes `shape`, `fill`, `entries` and `limit`. The shape has two nonnegative integer extents and the cell budget is a nonnegative integer. Each entry supplies `row`, `col` and `value`. Coordinates, pointers and compressed indices are zero-based `ℤ` values. Expansion checks integer vectors and pointer bounds before replicating positions. Values must match the fill form. Bad input gives `invalidShape`, `invalidEntry`, `duplicate` or `invalidType`. A successful `sparse` result stores entries in row-major order, including explicitly supplied zeroes.

```hapanta
"Two outputs fit the budget even though six dense cells do not" ⊨
    points ← [⟨row: 1, col: 0, value: 3⟩ ⋄ ⟨row: 0, col: 2, value: 4⟩]
    spec ← ⟨shape: 2‿3, fill: 0, entries: points, limit: 2⟩
    ⟨sparse: m⟩ ↞ std.math.sparse.FromEntries spec
    (std.math.sparse.Entries m) ≡ points[1‿0]
    (std.math.sparse.Dense m) ≡ ⟨limit: 6⟩
    (m std.math.sparse.Multiply 7‿8‿9) ≡ ⟨product: 36‿21⟩
```

`Multiply` accepts a vector or matrix whose leading extent equals the number of columns. It checks the output budget. With nonempty exact integer or rational input and an exact zero fill, it can skip omitted products. Other paths may need a dense matrix and must meet that budget too. Skipping a floating-point zero could discard a product with infinity or NaN.

## Scientific computing

Start with [rounding and exact bounds](../guides/math/scientific.md#exact-arithmetic-and-rounding), [inference](../guides/math/scientific.md#inference-and-resampling) or [planar geometry](../guides/math/scientific.md#rotations-partitions-and-contact).

See [scientific computing](../guides/math/scientific.md) for decomposition shapes and tolerances, solver and sampling policies, supported units and transform conventions. The [matrix cases](../../../library/tests/cases/math/decompositions.hap) check reconstruction, orthogonality and null spaces. For executable boundary cases, see [exact arithmetic](../../../library/tests/cases/math/exact-methods.hap), [solvers](../../../library/tests/cases/math/scientific-solvers.hap), [inference and forecasts](../../../library/tests/cases/math/inference.hap) and [planar partitions](../../../library/tests/cases/math/planar.hap). The [independent numerical tests](../../../compiler/tests/app/scientific_test.go) compare against direct Fourier sums, analytic spectra and probability masses.

## Solving a real system

The [linear algebra module](../../../library/packages/math/algebra/linalg.hap) accepts a matrix and a vector `rhs`. The vector matches the row extent and row axis. Exact integers become rationals. The two inputs must have compatible cell forms and finite values. For a solution `x`, `residual` is the supplied vector minus the matrix product, in input row order. `maxError` is the largest absolute residual. The solution uses the column axis.

| Operation | Input and decision |
| --- | --- |
| `Factor matrix` | For a nonempty square matrix, pivot on the first largest magnitude in each active column. The `factored` record holds `lu`, row `order`, `rank`, `pivotRatio` and `axes`. A singular result identifies the failed step. |
| `SolveTriangular spec` | Set `lower` to select the triangle. A nonzero entry on the opposite side gives `notTriangular`. |
| `Solve spec` | Solve a square system using pivoted factors. A mismatched vector axis gives `axes` even if its length is correct. |
| `LeastSquares spec` | Supply at least as many rows as columns and at least one column. The exact path solves the normal equations. Floating inputs use Householder QR. Dependent columns can give `singular`. |

```hapanta
"Two balances determine two unit prices" ⊨
    counts ← [2‿1 ⋄ 1‿3]@[order,product]
    bills ← (11‿13)@[order]
    ⟨solved: fit⟩ ↞ std.math.linalg.Solve ⟨matrix: counts, rhs: bills⟩
    fit.x ≡ (4r1‿3r1)@[product]
    fit.residual ≡ (0r1‿0r1)@[order]
    (std.math.linalg.Factor [1‿2 ⋄ 2‿4]) ≡ ⟨singular: 1⟩
```

See the [solver tests](../../../library/tests/cases/math/algebra.hap) for rounding tolerances and failures.

For background on spelling out axes, accumulator forms and empty identities see the [Array API reduction specification](https://data-apis.org/array-api/latest/API_specification/generated/array_api.sum.html). [Julia's linear algebra library](https://docs.julialang.org/en/v1/stdlib/LinearAlgebra/) illustrates how matrix structure can select different algorithms. Hapanta defines evaluation order and exactness in [folds and scans](../../specification/21-reduction.md), [products](../../specification/22-products.md) and [arithmetic](../../specification/08-numbers.md).
