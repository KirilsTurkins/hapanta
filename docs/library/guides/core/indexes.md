# Index data, edit snapshots and summarize streams

[Library](../../README.md) · [Guides](../README.md) · [std.collections](../../modules.md#collections) · [Core packages](../../packages.md#core)

These examples use the installed standard library. All the operations are pure. An update returns a new value, so an application can keep earlier results, retry a failed change or branch from a checkpoint.

| Task | Use | Important boundary |
| --- | --- | --- |
| Join disjoint groups | `std.collections.unionfind` | Positions run from zero to the initial count minus one. |
| Look up either side of a pair | `std.collections.bimap` | Both columns must be unique. |
| Adjust one amount and total a range | `std.collections.fenwick` | Use exact integers or rationals. |
| Fold intervals with a custom operation | `std.collections.segmenttree` | The fold must be associative with the supplied identity. |
| Index time intervals | `std.collections.intervaltree` | Intervals are half-open. |
| Index rectangles | `std.collections.spatial` | R-tree bounds include both endpoints. |
| Search points by distance | [KD-tree queries](../math/graphs.md#search-a-point-cloud) | `std.graph.spatial.Nearest` returns squared Euclidean distances. |
| Assign resources at minimum cost | [Rectangular assignment](../math/graphs.md#optimize-a-network) | `std.graph.matching.Assignment` covers the smaller side. |

## Keep components and names consistent

`Union` attaches the smaller set to the larger one. After more unions the representative may change. Keep external identifiers separately. The bidirectional map returns the existing owner on a value conflict.

```hapanta
"Keep a service directory alongside a cluster partition" ⊨
    rows ← ↑ ⟨key: "dns"‿"api"‿"db", value: ⍳ 3⟩
    ⟨built: directory⟩ ↞ std.collections.bimap.Build rows
    ⟨found: api⟩ ↞ directory std.collections.bimap.Lookup "api"
    ⟨found: db⟩ ↞ directory std.collections.bimap.Lookup "db"
    ⟨sets: start⟩ ↞ std.collections.unionfind.Create 3
    link ← ⟨left: api, right: db⟩
    ⟨sets: joined⟩ ↞ start std.collections.unionfind.Union link
    (joined std.collections.unionfind.Find api).found.size = 2
    ¬ (start std.collections.unionfind.Connected link).connected
    (directory std.collections.bimap.Reverse db).found ≡ "db"
    (directory std.collections.bimap.Put ⟨key: "new", value: db⟩) ≡ ⟨conflict: "db"⟩
```

## Adjust amounts and totals

A Fenwick tree stores partial sums. `Prefix stop` excludes the item at `stop`. The update's `delta` must have the same number form as the tree. A segment tree also handles operations such as minimum and concatenation where subtracting prefixes would fail.

```hapanta
"Correct a reading without losing the previous total" ⊨
    xs ← 4‿8‿3‿5
    ⟨tree: old⟩ ↞ std.collections.fenwick.From xs
    ⟨tree: next⟩ ↞ old std.collections.fenwick.Add ⟨index: 1, delta: ¯2⟩
    (old std.collections.fenwick.Prefix 4).sum = 20
    (next std.collections.fenwick.Range ⟨start: 1, stop: 3⟩).sum = 9
    spec ← ⟨items: xs, combine: {⍺ ⌊ ⍵}, identity: 100⟩
    ⟨tree: low⟩ ↞ std.collections.segmenttree.Build spec
    (low std.collections.segmenttree.Query ⟨start: 0, stop: 3⟩).value = 3
```

Here all readings are at most 100. Choose an identity valid for the full input domain. For a deferred range update, provide both `apply` and `compose`. Applying a change to an aggregate must give the same answer as applying it to every item and folding again. Composition combines the earlier change on the left with the later one on the right.

```hapanta
"Add a constant to all readings in one interval" ⊨
    Apply op ← op.value + op.length × op.change
    Sum ← {⍺ + ⍵}
    p ← ⟨items: 4‿8‿3‿5, identity: 0, combine: Sum, apply: Apply, compose: Sum⟩
    ⟨tree: tree⟩ ↞ std.collections.segmenttree.Build p
    edit ← ⟨start: 1, stop: 4, change: 2⟩
    ⟨tree: raised⟩ ↞ tree std.collections.segmenttree.Update edit
    ⟨tree: fixed⟩ ↞ raised std.collections.segmenttree.Put ⟨index: 2, value: 0⟩
    (fixed std.collections.segmenttree.Query ⟨start: 0, stop: 4⟩).value = 21
```

## Choose the boundary rule

Both spatial indexes accept labeled matrices with one object per row. An R-tree starts with the row numbers of the original boxes. Each edit returns a new snapshot. A moved box keeps its number and a new box takes the next unused number. Keep those numbers alongside the labels or payloads you want to retrieve.

```hapanta
"Endpoints belong to the next time slot and to both adjoining boxes" ⊨
    slots ← ↑ ⟨start: 0‿10, stop: 10‿20⟩
    ⟨tree: times⟩ ↞ std.collections.intervaltree.Build slots
    (times std.collections.intervaltree.At 10).indices ≡ [1]
    (times std.collections.intervaltree.Overlaps ⟨start: 8, stop: 11⟩).indices ≡ 0‿1
    low ← (2‿2 ⍴ 0‿0‿1‿1)@[tile,xy]
    high ← low + 1
    ⟨tree: space⟩ ↞ std.collections.spatial.RTree ⟨low: low, high: high, capacity: 8⟩
    corner ← (1‿1)@[xy]
    (space std.collections.spatial.Containing corner).indices ≡ 0‿1
    point ← ⟨low: corner, high: corner⟩
    ⟨tree: fewer⟩ ↞ space std.collections.spatial.Remove 0
    ⟨inserted: added⟩ ↞ fewer std.collections.spatial.Insert point
    added.index = 2
    move ← ⟨index: 1, low: corner + 2, high: corner + 3⟩
    ⟨tree: moved⟩ ↞ added.tree std.collections.spatial.Update move
    (moved std.collections.spatial.Overlaps point).indices ≡ [2]
    (space std.collections.spatial.Overlaps point).indices ≡ 0‿1
```

## Branch an edit history

A persistent vector stores immutable chunks in a balanced tree. A rope uses the same representation with larger character chunks. Updating a position rebuilds its path and keeps the remaining branches. Use `From []` to infer the cell type on the first append or `From (0 ↑ [1])` to start an empty integer vector. Call `Items` or `Text` when you need the flat value. Text positions count Unicode scalars, so a combining mark has a position of its own.

```hapanta
"Keep the original vector and edit a Unicode document" ⊨
    initial ← std.collections.persistent.From (2‿4‿8)@[revision]
    ⟨vector: changed⟩ ↞ initial std.collections.persistent.Put ⟨index: 1, value: 6⟩
    (initial std.collections.persistent.At 1).found = 4
    (std.collections.persistent.Items changed) ≡ (2‿6‿8)@[revision]
    ⟨split: parts⟩ ↞ changed std.collections.persistent.Split 1
    ⟨vector: rotated⟩ ↞ parts.right std.collections.persistent.Concat parts.left
    (std.collections.persistent.Items rotated) ≡ (6‿8‿2)@[revision]
    source ← std.collections.rope.From "hello 🌏"
    edit ← ⟨start: 6, stop: 7, text: "reader"⟩
    ⟨rope: updated⟩ ↞ source std.collections.rope.Replace edit
    (std.collections.rope.Text updated) ≡ "hello reader"
    (std.collections.rope.Text source) ≡ "hello 🌏"
```

Use an empty span to insert text and empty replacement text to delete it. Invalid spans return `invalid`. Joining two existing ropes with `Concat` leaves both inputs available.

## Search repeated text

Build a suffix array when many needles target one document. Compile an Aho–Corasick matcher when the same pattern set will scan many documents. Both searches retain overlaps. Suffix queries allow an empty needle at every boundary. Compiling a set with an empty pattern reports its position.

```hapanta
"Reuse one text index and one pattern index" ⊨
    suffixes ← std.collections.suffix.Build "banana"
    suffixes.order ≡ 5‿3‿1‿0‿4‿2
    (suffixes std.collections.suffix.Find "ana") ≡ 1‿3
    (std.collections.suffix.LongestRepeated suffixes) ≡ "ana"
    ⟨matcher: search⟩ ↞ std.collections.trie.Compile "ana"‿"na"
    hits ← search std.collections.trie.FindAll "banana"
    hits.pattern ≡ 0‿1‿0‿1
    hits.start ≡ 1‿2‿3‿4
    hits.stop ≡ 4‿4‿6‿6
```

## Compare sequences

Use `LCS` for the retained cells and `Changes` for a shortest insertion and deletion script. Both take positional vectors. For a labeled vector, `, source` gives the cells in order and `(@ source) @` puts the axis name back on the result.

Scored alignment accepts labeled vectors directly. Choose `Global` to cover both entire inputs or `Local` to find the best matching regions. The budget counts the boundary row and column. The output positions use `¯1` for a gap.

```hapanta
"Identify the deleted byte and check a patch" ⊨
    a ← b"abcd"
    b ← b"acd"
    source ← a@[sample]
    kept ← (@ source) @ (, source) std.algorithm.diff.LCS b
    kept ≡ b@[sample]
    (a std.algorithm.diff.Apply a std.algorithm.diff.Changes b).patched ≡ b
    opts ← ⟨match: 3, mismatch: ¯2, gap: ¯2, limit: 20⟩
    ⟨alignment: fit⟩ ↞ ⟨left: source, right: b⟩ std.algorithm.alignment.Global opts
    fit.right ≡ 0‿¯1‿1‿2
    fit.score = 7
```

## Summarize streams

Count-Min estimates the frequency of one byte key. Hash collisions can increase that estimate. HyperLogLog estimates how many different keys were observed. Its error can go either way. Merging matching Count-Min dimensions adds frequencies. Merging HyperLogLog counters of equal precision computes the register maxima, so duplicates across partitions have no extra effect.

```hapanta
"Count visits separately from distinct visitors" ⊨
    ⟨sketch: visits⟩ ↞ std.collections.sketch.Create ⟨width: 64, depth: 4, limit: 256⟩
    ⟨sketch: next⟩ ↞ visits std.collections.sketch.Add ⟨key: b"user", count: 8⟩
    (next std.collections.sketch.Estimate b"user") = 8
    ⟨counter: empty⟩ ↞ std.collections.hyperloglog.Create 8
    users ← empty std.collections.hyperloglog.Add b"user"
    (users std.collections.hyperloglog.Add b"user") ≡ users
    (std.collections.hyperloglog.Estimate users).estimate < 1.01f64
```

Use a quantile summary for a rank estimate and a reservoir for a reproducible sample of the actual observations. In both cases batch boundaries leave the final state unchanged. A reservoir uses an explicit random stream, including its remaining draw budget.

```hapanta
"Retain ranks and a bounded sample across two batches" ⊨
    ⟨summary: q⟩ ↞ std.collections.quantile.Create 1r100
    ⟨summary: first⟩ ↞ q std.collections.quantile.Feed 8‿4‿6
    ⟨summary: all⟩ ↞ first std.collections.quantile.Feed 3‿2
    (all std.collections.quantile.Estimate 1r2).estimate = 4
    state ← std.math.random.Seed ⟨version: 1, seed: 42⟩
    ⟨reservoir: r⟩ ↞ state std.math.random.Reservoir 3
    ⟨reservoir: a⟩ ↞ r std.math.random.Feed 8‿4‿6
    ⟨reservoir: b⟩ ↞ a std.math.random.Feed 3‿2
    b.seen = 5
    (≢ b.values) = 3
    (r std.math.random.Feed 8‿4‿6‿3‿2).reservoir ≡ b
```

For the exact quantile of a complete array, see `std.math.stats.Quantile`. The streaming summary returns an observed value, with its accuracy specified in ranks. Use the complete array when you need interpolation.

See the [index contracts and stream limits](../../catalog/arrays.md#range-indexes-and-stream-summaries) and [sampling contract](../../catalog/values.md#reproducible-experiments). <!-- checkout -->
