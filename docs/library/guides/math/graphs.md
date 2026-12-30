# Analyze graphs and search point clouds

[Library](../../README.md) · [Guides](../README.md) · [std.graph](../../modules.md#graph) · [Math packages](../../packages.md#math)

These operations work entirely on values. The graph records a fixed vertex order and stores outgoing arcs in compressed rows. An isolated vertex needs no edge. Pass the same graph to different algorithms without rebuilding an adjacency matrix.

## Route between named vertices

Supply a unique vector of keys in `vertices`. The keys identify individual vertices. A name such as `stop` identifies the array axis shared by distances, reachability flags and predecessors. The edge columns have their own axis. Each endpoint must be a key in `vertices`.

```hapanta
"Compare a direct flight with a connection" ⊨
    stops ← ("A"‿"B"‿"C"‿"D")@[stop]
    routes ← ⟨vertices: stops, directed: true, from: "A"‿"A"‿"B",
        to: "C"‿"B"‿"C", weights: 9‿3‿2⟩
    ⟨graph: g⟩ ↞ std.graph.FromEdges routes
    ⟨paths: costs⟩ ↞ g std.graph.path.Dijkstra "A"
    costs.distance ≡ (0‿3‿5‿0)@[stop]
    costs.reachable ≡ (true‿true‿true‿false)@[stop]
    (costs std.graph.path.Route "C").route ≡ ⟨vertices: "A"‿"B"‿"C", cost: 5⟩
    (costs std.graph.path.Route "D") ≡ ⟨unreachable: "D"⟩
    (g std.graph.traversal.BFS "A").walk.depth ≡ (0‿1‿1‿¯1)@[stop]
```

Omit `weights` for unit edges. Use exact integers or rationals, fixed integers or finite binary floats. The graph widens fixed integers and converts floats to the exact rationals they represent. Supply a self-loop once. An undirected edge in `FromEdges` also appears once. Repeating an ordered pair, or giving both directions of an undirected pair, produces `duplicate`. Combine parallel observations first using the rule for your domain.

### Choose a path operation

| Call | Use it for | Result |
| --- | --- | --- |
| `g std.graph.traversal.DFS start` | Depth-first discovery in vertex order | `walk.order` has the reached keys. `depth` measures tree depth. Roots and unreached vertices are their own parents. |
| `g std.graph.traversal.Reachable ⟨from, to⟩` | Reachability, including a zero-step path | `reachable` or `unknownVertex` |
| `g std.graph.path.Dijkstra start` | All destinations with nonnegative costs | `paths` or `negativeWeight` |
| `g std.graph.path.BellmanFord start` | Signed costs | `paths` or a reachable `negativeCycle` |
| `g std.graph.path.FloydWarshall limit` | All pairs within a dense cell budget | `paths`, `negativeCycle` anywhere or `limit` |
| `g std.graph.path.AStar ⟨from, to, heuristic⟩` | One destination with a consistent potential | `route`, `unreachable`, `negativeWeight`, `invalidGoal` or `inconsistent` |

For A* give one heuristic value per vertex, with the same axis as `vertices`. The goal value must be zero and every arc must satisfy `h[u] ≤ weight + h[v]`. The algorithm checks the potential before search. For all-pairs results use `paths std.graph.path.Route ⟨from, to⟩`. A false reachability bit marks an unused zero slot. Always read the bit before interpreting the number.

Dijkstra, A* and Prim process equal priorities in insertion order. Each vertex visits its neighbors in the order of the vertex vector. When two routes have the same cost, Dijkstra and A* keep the first predecessor they found. This also keeps predecessor chains finite across zero-cost cycles.

## Exchange matrices and lists

Rows are sources and columns are destinations. A dense numeric zero normally marks absence. Pass a matching flag matrix in `valid` to represent zero-cost arcs, or pass `std.array.mask.WithMask` output as `matrix`. Masked-out cells are skipped before numeric validation. An unmasked boolean matrix puts a unit edge at each true cell. With a separate mask, true and false carry costs one and zero at present cells. Undirected matrices and lists must be symmetric, including the weights.

```hapanta
"Keep free transfers when moving between sparse and dense arrays" ⊨
    keys ← ("A"‿"B"‿"C")@[station]
    entries ← [⟨row: 0, col: 1, value: 0⟩ ⋄ ⟨row: 1, col: 2, value: 4⟩]@[arc]
    ⟨sparse: m⟩ ↞ std.math.sparse.FromEntries ⟨shape: 3‿3, fill: 0, limit: 3, entries: entries⟩
    csr ← ("csr" std.math.sparse.Compress m).compressed
    ⟨graph: g⟩ ↞ std.graph.FromMatrix ⟨vertices: keys, directed: true, matrix: csr⟩
    (g std.graph.path.Dijkstra "A").paths.distance ≡ (0‿0‿4)@[station]
    (g std.graph.Neighbors "A").neighbors.weights ≡ [0]
    (g std.graph.Matrix 8) ≡ ⟨limit: 9⟩
    ⟨dense: d⟩ ↞ g std.graph.Matrix 9
    d.valid[0][1]
    (std.graph.FromMatrix d).graph ≡ g
    (g std.graph.Sparse 3).sparse.entries ≡ (, entries)
```

`FromMatrix` accepts coordinate, CSR and CSC matrices with zero fill. Every stored entry denotes an edge. Names on sparse entries and pointer vectors describe storage. The graph drops them at import. Vertex-aligned results inherit the axis of `vertices`, such as `station` above.

`g std.graph.Sparse limit` sets the sparse value's expansion limit. `g std.graph.Matrix limit` and Floyd–Warshall check the square of the vertex count against the limit before dense work. The budget counts cells per matrix. Give the constructors a dense array with named axes to preserve those names on export.

`std.graph.Edges g` returns the three columns `from`, `to` and `weights` in vertex order. `std.graph.Adjacency g` returns a vector of boxed `⟨vertices, weights⟩` rows, one per vertex. Reuse it with `std.graph.FromAdjacency ⟨vertices, directed, lists⟩`. For unit edges a row may be a boxed vector of neighbor keys, including `⊂ []` for an empty row. `std.graph.Transpose g` reverses directed arcs.

### Handle rejected input

Check the result tag before using a constructed graph. The examples below use valid inputs and propagate errors with `↞`. The shape of each record and the flag type of `directed` are part of the call contract.

| Result | What to check |
| --- | --- |
| `dimension`, `axes` | Give endpoints and costs the same length and axis. Use one adjacency row per vertex with the vertex vector’s axis. A dense matrix and its mask must have identical shapes and axes. |
| `unknownVertex`, `duplicateVertex` | Use unique keys of the same type as the endpoints. `unknownVertex` carries a key and `duplicateVertex` carries the zero-based position of a repeat. |
| `duplicate`, `asymmetric` | Combine repeated arcs before construction. For undirected input, give each edge once in edge columns and both directions in a matrix or list. |
| `invalidRow`, `invalidMask`, `invalidFill` | Check the boxed row at the reported position, provide a flag mask for dense data only, or use zero fill for sparse values. |
| `invalidNumber`, `nonfinite` | Use real costs and coordinates. Mark absent dense cells as missing before importing nonfinite data. |

## Schedule dependencies

An arc goes from a prerequisite to the operation that needs it. Request every vertex with `std.graph.dag.Topological g`, or choose a vector of targets. The latter follows incoming arcs to collect prerequisites and ignores unrelated cycles. Execute one layer at a time to keep prerequisites ahead of dependents.

```hapanta
"Resolve a target even though an unrelated job depends on itself" ⊨
    p ← ⟨vertices: "fetch"‿"check"‿"build"‿"other", directed: true,
        from: "fetch"‿"check"‿"other", to: "build"‿"build"‿"other"⟩
    ⟨graph: jobs⟩ ↞ std.graph.FromEdges p
    (std.graph.dag.Cycle jobs).cycle ≡ "other"‿"other"
    ⟨resolved: plan⟩ ↞ jobs std.graph.dag.Resolve ["build"]
    (⊃ plan.layers[0]) ≡ "fetch"‿"check"
    plan.order ≡ "fetch"‿"check"‿"build"
```

`std.graph.components.Connected g` groups vertices ignoring direction. `std.graph.components.Strong g` groups mutually reachable vertices. Both return a count, vertex-aligned component labels starting at zero and boxed groups of keys.

## Optimize a network

| Task | Call and interpretation |
| --- | --- |
| Connect all sites | `std.graph.tree.Kruskal g` and `std.graph.tree.Prim g` return a minimum `tree` for a connected undirected graph or a `forest` with the component count. Both include the chosen edge columns and total cost. |
| Route capacity | `g std.graph.flow.MaxFlow ⟨source, sink⟩` uses nonnegative weights as capacities. The `flow` reports the amount on every arc, the total value and the final reachable partition. Use `std.graph.flow.MinCut flow` to list the crossing arcs. |
| Match vertices | `g std.graph.matching.Bipartite left` ignores direction and cost. Every edge must cross between the supplied keys and their complement. Read paired `left` and `right` columns and both unmatched sets from `matching`. |
| Assign resources | `std.graph.matching.Assignment costs` minimizes the total over a complete rectangular cost matrix. The `assignment` contains zero-based row and column indices for the smaller side's full assignment. |

```hapanta
"The same optimum appears as flow and cut capacity" ⊨
    p ← ⟨vertices: 0‿1‿2, directed: true, from: 0‿0‿1, to: 1‿2‿2, weights: 5‿2‿3⟩
    ⟨graph: g⟩ ↞ std.graph.FromEdges p
    ⟨flow: f⟩ ↞ g std.graph.flow.MaxFlow ⟨source: 0, sink: 2⟩
    f.value = 5
    (std.graph.flow.MinCut f).value = f.value
    (std.graph.matching.Assignment [3‿1‿4 ⋄ 2‿8‿5]).assignment.cost = 3
```

## Rank vertices

`std.graph.centrality.Closeness g` uses outward distances. For a vertex reaching `r` other vertices it returns the reciprocal mean of those distances times `r ÷ (n - 1)`. An isolate scores zero. `std.graph.centrality.Betweenness g` sums each vertex's share of shortest paths, excluding endpoints. Undirected pairs count once. These exact `scores` require strictly positive weights.

Use `g std.graph.centrality.PageRank ⟨damping: 0.85f64, tolerance: 0.000000001f64, limit: 200⟩` for nonnegative weights. The initial scores, teleportation and redistribution from dangling vertices are uniform. Check for `ranking` or `unconverged` before using the scores. Both include the iteration count and the last L1 change.

## Search a point cloud

For intersection and containment queries on boxes, use the [editable R-tree](../core/indexes.md#choose-the-boundary-rule). To maintain connected groups as edges arrive, use [disjoint sets](../core/indexes.md#keep-components-and-names-consistent).

Build a KD-tree once and reuse it across queries. Each row is a point. Query coordinates use the trailing axis of the input. Euclidean distances are reported squared so comparisons remain exact. Ties follow original row order.

```hapanta
"Look up the closest rows and points on a box boundary" ⊨
    cloud ← (3‿2 ⍴ 3‿4‿1‿0‿0‿1)@[site,xy]
    ⟨tree: tree⟩ ↞ std.graph.spatial.KDTree cloud
    origin ← (0‿0)@[xy]
    (tree std.graph.spatial.Nearest ⟨point: origin, k: 1⟩).neighbors.indices ≡ [1]
    ⟨neighbors: near⟩ ↞ tree std.graph.spatial.Nearest ⟨point: origin, k: 2⟩
    near.indices ≡ 1‿2
    near.squared ≡ 1r1‿1r1
    near.points ≡ (2‿2 ⍴ 1‿0‿0‿1)@[site,xy]
    (tree std.graph.spatial.Within ⟨point: origin, radius: 5⟩).neighbors.indices ≡ 1‿2‿0
    region ← ⟨low: origin, high: (1‿0)@[xy]⟩
    (tree std.graph.spatial.Range region).selection.indices ≡ [1]
```

The index needs at least one coordinate axis and allows zero rows. Choose `k` between zero and the row count. The ball and box include their boundaries. Negative radii, inverted bounds and excessive counts return `invalid`. Query shape and axis mismatches return `dimension` and `axes`.

## Connect nearby sites

Use a radius query on each row to form an undirected adjacency list. The query includes the site itself. Exclude its row number so distinct sites at the same coordinates stay connected. Here B connects A and C, while Z stands alone.

```hapanta
"Build a proximity network without a square distance matrix" ⊨
    sites ← "A"‿"B"‿"C"‿"Z"
    cloud ← (4‿2 ⍴ 0‿0‿3‿0‿6‿0‿20‿1)@[site,xy]
    ⟨tree: tree⟩ ↞ std.graph.spatial.KDTree cloud
    Adjacent i ←
        ⟨neighbors: near⟩ ↞ tree std.graph.spatial.Within ⟨point: cloud[i], radius: 3⟩
        ⊂ sites[near.indices ∖ [i]]
    lists ← (Adjacent¨ ⍳ ≢ sites)@[site]
    ⟨graph: g⟩ ↞ std.graph.FromAdjacency ⟨vertices: sites@[site], directed: false, lists: lists⟩
    (std.graph.components.Connected g).labels ≡ (0‿0‿0‿1)@[site]
    (std.graph.centrality.Betweenness g).scores ≡ (0r1‿1r1‿0r1‿0r1)@[site]
    opts ← ⟨damping: 0.85f64, tolerance: 0.000000001f64, limit: 200⟩
    ⟨ranking: rank⟩ ↞ g std.graph.centrality.PageRank opts
    rank.scores[1] > rank.scores[0]
    rank.scores[0] > rank.scores[3]
```
