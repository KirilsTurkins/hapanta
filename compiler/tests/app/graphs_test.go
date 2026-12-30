package app

import (
	"math/big"
	"math/bits"
	"math/rand"
	"sort"
	"strconv"
	"strings"
	"testing"
)

// Use finite exhaustive oracles on small inputs. None of the expected
// optima depend on a second implementation of a production algorithm.
type graphChecks struct{ algorithmCases }

type graphEdge struct{ from, to, cost int }

func (q *graphChecks) build(n int, directed bool, edges []graphEdge) {
	var from, to, weight []int
	for _, e := range edges {
		from = append(from, e.from)
		to = append(to, e.to)
		weight = append(weight, e.cost)
	}
	q.line("p ← ⟨vertices: ⍳ %d, directed: %t, from: %s, to: %s, weights: %s⟩", n, directed, algorithmInts(from), algorithmInts(to), algorithmInts(weight))
	q.line("⟨graph: g⟩ ↞ std.graph.FromEdges p")
}

// Enumerate all simple paths. Count how often each interior vertex
// occurs among the tied optima of every ordered source-target pair.
func (q *graphChecks) routes(n int, edges []graphEdge) {
	var distance, flags, closeness, between []string
	score := make([]big.Rat, n)
	for start := 0; start < n; start++ {
		reached, total := 0, 0
		for goal := 0; goal < n; goal++ {
			best, paths := 0, 0
			via := make([]int, n)
			var walk func(int, int, int)
			walk = func(at, cost, seen int) {
				if at == goal {
					if paths == 0 || cost < best {
						best = cost
						paths = 0
						clear(via)
					}
					if cost == best {
						paths++
						for i := range via {
							if i != start && i != goal && seen&(1<<i) != 0 {
								via[i]++
							}
						}
					}
					return
				}
				for _, e := range edges {
					if at == e.from && seen&(1<<e.to) == 0 {
						walk(e.to, cost+e.cost, seen|1<<e.to)
					}
				}
			}
			walk(start, 0, 1<<start)
			distance = append(distance, strconv.Itoa(best))
			flags = append(flags, strconv.FormatBool(paths > 0))
			if paths > 0 && goal != start {
				reached++
				total += best
				for i, k := range via {
					score[i].Add(&score[i], big.NewRat(int64(k), int64(paths)))
				}
			}
		}
		value := new(big.Rat)
		if reached > 0 {
			value.SetFrac64(int64(reached*reached), int64(total*(n-1)))
		}
		closeness = append(closeness, strings.ReplaceAll(value.String(), "/", "r"))
	}
	for i := range score {
		between = append(between, strings.ReplaceAll(score[i].String(), "/", "r"))
	}
	q.line("⟨paths: all⟩ ↞ g std.graph.path.FloydWarshall %d", n*n)
	q.line("(, all.distance) ≡ %s", algorithmCells(distance))
	q.line("(, all.reachable) ≡ %s", algorithmCells(flags))
	q.line("labels ← (std.graph.components.Strong g).labels")
	q.line("(labels =⌜ labels) ≡ all.reachable ∧ ⍉ all.reachable")
	q.line("Check u ←")
	q.line("    ((g std.graph.traversal.BFS u).walk.depth ≥ 0) ≢ all.reachable[u] : false")
	q.line("    ((g std.graph.traversal.DFS u).walk.depth ≥ 0) ≢ all.reachable[u] : false")
	q.line("    a ← (g std.graph.path.Dijkstra u).paths")
	q.line("    b ← (g std.graph.path.BellmanFord u).paths")
	q.line("    (a.distance ≡ all.distance[u]) ∧ (a.reachable ≡ all.reachable[u]) ∧ (a.distance ≡ b.distance) ∧ a.reachable ≡ b.reachable")
	q.line("∧/ Check¨ ⍳ %d", n)
	q.line("(std.graph.centrality.Closeness g).scores ≡ %s", algorithmCells(closeness))
	q.line("(std.graph.centrality.Betweenness g).scores ≡ %s", algorithmCells(between))

	// A potential adds a fixed offset to every path between two
	// endpoints. It can introduce negative edges but no negative cycles.
	q.line("phi ← 7 × ⌽ ⍳ %d", n)
	q.line("signed ← p.weights + phi[p.to] - phi[p.from]")
	q.line("h ← (std.graph.FromEdges p ∪ ⟨weights: signed⟩).graph")
	q.line("shift ← (phi -⌜ phi)")
	q.line("expected ← all.distance - shift")
	q.line("⟨paths: costs⟩ ↞ h std.graph.path.FloydWarshall %d", n*n)
	q.line("costs.reachable ≡ all.reachable")
	q.line("mask ← , all.reachable")
	q.line("(, costs.distance)[mask] ≡ (, expected)[mask]")
	q.line("Signed u ←")
	q.line("    b ← (h std.graph.path.BellmanFord u).paths")
	q.line("    (b.distance ≡ costs.distance[u]) ∧ b.reachable ≡ costs.reachable[u]")
	q.line("∧/ Signed¨ ⍳ %d", n)
	// Every present edge costs at least one, so this is a consistent
	// nonzero potential, including at a target with no incoming arcs.
	q.line("goal ← %d", n-1)
	q.line("heuristic ← {0}⌾_[goal] ([%d] std.array.Fill 1)", n)
	q.line("Search u ←")
	q.line("    result ← g std.graph.path.AStar ⟨from: u, to: goal, heuristic: heuristic⟩")
	q.line("    ¬ all.reachable[u][goal] : result ≡ ⟨unreachable: goal⟩")
	q.line("    result.route.cost = all.distance[u][goal]")
	q.line("∧/ Search¨ ⍳ %d", n)
}

// Enumerate source-side subsets and sum crossing capacities.
func graphMinCut(n int, edges []graphEdge) int {
	best := int(^uint(0) >> 1)
	for mask := 1; mask < 1<<(n-1); mask += 2 {
		cost := 0
		for _, e := range edges {
			if mask&(1<<e.from) != 0 && mask&(1<<e.to) == 0 {
				cost += e.cost
			}
		}
		best = min(best, cost)
	}
	return best
}

// Connectivity plus n-1 edges characterizes a spanning tree.
func graphTreeCost(n int, edges []graphEdge) int {
	best := int(^uint(0) >> 1)
	for mask := 0; mask < 1<<len(edges); mask++ {
		if bits.OnesCount(uint(mask)) != n-1 {
			continue
		}
		cost, seen := 0, 1
		for i, e := range edges {
			if mask&(1<<i) != 0 {
				cost += e.cost
			}
		}
		for step := 1; step < n; step++ {
			for i, e := range edges {
				pair := (1 << e.from) | (1 << e.to)
				if mask&(1<<i) != 0 && seen&pair != 0 {
					seen |= pair
				}
			}
		}
		if seen == (1<<n)-1 {
			best = min(best, cost)
		}
	}
	return best
}

// Enumerate injective choices, allowing omissions for the cardinality
// problem and requiring a complete assignment on the smaller side.
func graphPairs(rows, cols int, cost []int) (int, int) {
	cardinality, best := 0, int(^uint(0)>>1)
	var choose func(int, int, int, int)
	choose = func(i, used, total, count int) {
		if i == rows {
			cardinality = max(cardinality, count)
			if bits.OnesCount(uint(used)) == min(rows, cols) {
				best = min(best, total)
			}
			return
		}
		choose(i+1, used, total, count)
		for j := 0; j < cols; j++ {
			if used&(1<<j) != 0 {
				continue
			}
			w := cost[i*cols+j]
			included := count
			if w <= 0 {
				included++
			}
			choose(i+1, used|1<<j, total+w, included)
		}
	}
	choose(0, 0, 0, 0)
	return cardinality, best
}

func (q *graphChecks) directedGraphs(rng *rand.Rand) {
	for sample := 0; sample < 5; sample++ {
		n := sample + 2
		q.group("All simple paths and terminal cuts, n=%d", n)
		var edges []graphEdge
		for i := 0; i < n; i++ {
			for j := 0; j < n; j++ {
				if sample != 0 && (rng.Intn(10) < 4 || j == i+1) {
					edges = append(edges, graphEdge{i, j, 1 + rng.Intn(4)})
				}
			}
		}
		q.build(n, true, edges)
		q.routes(n, edges)
		q.line("⟨flow: f⟩ ↞ g std.graph.flow.MaxFlow ⟨source: 0, sink: %d⟩", n-1)
		q.line("f.value = %d", graphMinCut(n, edges))
		q.line("f.value = (std.graph.flow.MinCut f).value")
		q.line("∧/ (f.amount ≥ 0) ∧ f.amount ≤ f.capacity")
		q.line("Balance i ← (+/ f.amount[f.from = i]) - +/ f.amount[f.to = i]")
		q.line("(Balance 0) = f.value")
		q.line("(Balance %d) = - f.value", n-1)
		if n > 2 {
			q.line("∧/ 0 = Balance¨ 1 + ⍳ %d", n-2)
		}
	}
}

// Sweep every subset of the six possible forward arcs in a fixed
// topological order. Longest-path depths and ancestor bits determine
// the layers independently of the library's ready-queue algorithm.
func (q *graphChecks) schedules() {
	q.group("All subgraphs of an ordered four-task schedule")
	from := []int{2, 2, 2, 0, 0, 3}
	to := []int{0, 3, 1, 3, 1, 1}
	var depths, needed []int
	for mask := range 1 << len(from) {
		depth := [4]int{}
		ancestors := [4]int{1, 2, 4, 8}
		for i, u := range from {
			if mask&(1<<i) == 0 {
				continue
			}
			v := to[i]
			depth[v] = max(depth[v], 1+depth[u])
			ancestors[v] |= ancestors[u]
		}
		depths = append(depths, depth[:]...)
		needed = append(needed, ancestors[1])
	}
	q.line("from ← %s", algorithmInts(from))
	q.line("to ← %s", algorithmInts(to))
	q.line("depths ← 64‿4 ⍴ %s", algorithmInts(depths))
	q.line("needed ← %s", algorithmInts(needed))
	q.line("Check i ←")
	q.line("    keep ← 1 = 2 ∣ ⌊ i ÷ 1‿2‿4‿8‿16‿32")
	q.line("    p ← ⟨vertices: ⍳ 4, directed: true, from: from[keep], to: to[keep]⟩")
	q.line("    g ← (std.graph.FromEdges p).graph")
	q.line("    order ← ⍋ depths[i]")
	q.line("    (std.graph.dag.Topological g).order ≢ order : false")
	q.line("    (std.graph.dag.Cycle g) ≢ ⟨acyclic: ⟨⟩⟩ : false")
	q.line("    plan ← (g std.graph.dag.Resolve [1]).resolved")
	q.line("    want ← 1 = 2 ∣ ⌊ needed[i] ÷ 1‿2‿4‿8")
	q.line("    plan.order ≢ order[want[order]] : false")
	q.line("    (≢ plan.layers) ≠ 1 + depths[i][1] : false")
	q.line("    Layer j ← (⊃ plan.layers[j]) ≡ ⍸ want ∧ j = depths[i]")
	q.line("    ∧/ Layer¨ ⍳ ≢ plan.layers")
	q.line("∧/ Check¨ ⍳ 64")
}

func (q *graphChecks) spanningTrees(rng *rand.Rand) {
	for n := 2; n <= 6; n++ {
		q.group("All connected edge subsets, n=%d", n)
		var edges []graphEdge
		for i := 0; i < n; i++ {
			for j := i + 1; j < n; j++ {
				if j == i+1 || rng.Intn(2) == 0 {
					edges = append(edges, graphEdge{i, j, rng.Intn(13) - 6})
				}
			}
		}
		q.build(n, false, edges)
		q.line("Check tree ←")
		q.line("    result ← (std.graph.FromEdges p ∪ tree).graph")
		q.line("    ((≢ tree.from) = %d) ∧ (tree.cost = %s) ∧ 1 = (std.graph.components.Connected result).count", n-1, hapantaInteger(graphTreeCost(n, edges)))
		q.line("Check (std.graph.tree.Prim g).tree")
		q.line("Check (std.graph.tree.Kruskal g).tree")
	}
}

func (q *graphChecks) assignments(rng *rand.Rand) {
	for _, shape := range [][2]int{{1, 4}, {3, 2}, {2, 5}, {4, 4}, {5, 3}, {5, 5}} {
		rows, cols := shape[0], shape[1]
		q.group("All injective assignments, %d by %d", rows, cols)
		cost := make([]int, rows*cols)
		var edges []graphEdge
		for i := range cost {
			cost[i] = rng.Intn(13) - 5
			if cost[i] <= 0 {
				edges = append(edges, graphEdge{i / cols, rows + i%cols, 1})
			}
		}
		size, best := graphPairs(rows, cols, cost)
		q.build(rows+cols, false, edges)
		q.line("⟨matching: matched⟩ ↞ g std.graph.matching.Bipartite ⍳ %d", rows)
		q.line("matched.size = %d", size)
		q.line("(matched.size = ≢ ∪ matched.left) ∧ matched.size = ≢ ∪ matched.right")
		q.line("prices ← %d‿%d ⍴ %s", rows, cols, algorithmInts(cost))
		q.line("∧/ 0 ≥ (, prices)[(%d × matched.left) + matched.right - %d]", cols, rows)
		q.line("⟨assignment: a⟩ ↞ std.graph.matching.Assignment prices")
		q.line("a.cost = %s", hapantaInteger(best))
		q.line("a.cost = +/ (, prices)[a.columns + %d × a.rows]", cols)
		q.line("(%d = ≢ ∪ a.rows) ∧ %d = ≢ ∪ a.columns", min(rows, cols), min(rows, cols))
	}
}

func (q *graphChecks) pointClouds(rng *rand.Rand) {
	for d := 1; d <= 4; d++ {
		n := 19
		if d == 2 {
			n = 97 // Exercise several branches in both range searches.
		}
		coords := make([]int, n*d)
		for i := range coords {
			coords[i] = rng.Intn(9) - 4
		}
		q.group("Scan the whole %d-dimensional cloud", d)
		q.line("points ← %d‿%d ⍴ %s", n, d, algorithmInts(coords))
		q.line("⟨tree: tree⟩ ↞ std.graph.spatial.KDTree points")
		for probe, k := range []int{1, 5, 12, n} {
			target := make([]int, d)
			low := make([]int, d)
			high := make([]int, d)
			for i := range target {
				target[i] = rng.Intn(7) - 3
				low[i], high[i] = target[i]-2, target[i]+2
			}
			order := make([]int, n)
			dist := make([]int, n)
			var box, ball []int
			for i := range order {
				order[i] = i
				inside := true
				for j, y := range target {
					diff := coords[i*d+j] - y
					dist[i] += diff * diff
					inside = inside && diff >= -2 && diff <= 2
				}
				if inside {
					box = append(box, i)
				}
			}
			sort.SliceStable(order, func(i, j int) bool { return dist[order[i]] < dist[order[j]] })
			for _, i := range order {
				if dist[i] <= probe*probe {
					ball = append(ball, i)
				}
			}
			check := func(name string, ids []int) {
				cost := make([]int, len(ids))
				for j, id := range ids {
					cost[j] = dist[id]
				}
				q.line("%s%d.indices ≡ %s", name, probe, algorithmInts(ids))
				q.line("%s%d.squared ≡ ((%s) ÷ 1)", name, probe, algorithmInts(cost))
			}
			q.line("near%d ← (tree std.graph.spatial.Nearest ⟨point: %s, k: %d⟩).neighbors", probe, algorithmInts(target), k)
			check("near", order[:k])
			q.line("ball%d ← (tree std.graph.spatial.Within ⟨point: %s, radius: %d⟩).neighbors", probe, algorithmInts(target), probe)
			check("ball", ball)
			q.line("(tree std.graph.spatial.Range ⟨low: %s, high: %s⟩).selection.indices ≡ %s", algorithmInts(low), algorithmInts(high), algorithmInts(box))
		}
	}
}

func TestGraphAlgorithms(t *testing.T) {
	env := installed(t)
	rng := rand.New(rand.NewSource(4397))
	var checks graphChecks
	checks.directedGraphs(rng)
	checks.schedules()
	checks.spanningTrees(rng)
	checks.assignments(rng)
	checks.pointClouds(rng)
	checks.group("Invalid input and exact budgets")
	checks.line("p ← ⟨vertices: 0‿1, from: [0], to: [1], weights: [¯1], directed: true⟩")
	checks.line("⟨graph: g⟩ ↞ std.graph.FromEdges p")
	checks.line("(\"duplicateVertex\" ⍙ std.graph.FromEdges p ∪ ⟨vertices: 0‿0⟩).exists")
	checks.line("(g std.graph.path.Dijkstra 0) ≡ ⟨negativeWeight: 0⟩")
	checks.line("(g std.graph.flow.MaxFlow ⟨source: 0, sink: 1⟩) ≡ ⟨negativeCapacity: 0⟩")
	checks.line("(g std.graph.path.FloydWarshall 3) ≡ ⟨limit: 4⟩")
	checks.line("(g std.graph.path.FloydWarshall 4).paths.distance[0][1] = ¯1")
	checks.line("sparse ← (g std.graph.Sparse 2).sparse")
	checks.line("csr ← (\"csr\" std.math.sparse.Compress sparse).compressed")
	checks.line("bad ← csr ∪ ⟨indices: [1r2]⟩")
	checks.line("(\"invalid\" ⍙ std.graph.FromMatrix p ∪ ⟨matrix: bad⟩).exists")
	checks.line("ring ← 3‿3 ⍴ 0‿1‿0‿0‿0‿1‿1‿0‿0")
	checks.line("(\"asymmetric\" ⍙ std.graph.FromMatrix ⟨vertices: ⍳ 3, directed: false, matrix: ring⟩).exists")
	path := env.write(t, checks.String())
	for i, mode := range bothModes {
		env.test(t, path, checks.count, mode...)
		// Supply both endpoints after linking to exercise the route planner at run time.
		app := env.build(t, "library/tests/cases/math/paths.hap", "routes"+strconv.Itoa(i), mode...)
		env.success(t, app, "a\nd\n", "a -> c -> b -> d costs 6")
		env.success(t, app, "c\nd\n", "c -> b -> d costs 4")
		env.success(t, app, "z\nz\n", "z costs 0")
		env.success(t, app, "a\nz\n", "no route")
		env.success(t, app, "d\na\n", "no route")
		env.success(t, app, "a\nunknown\n", "unknown vertex")
		env.success(t, app, "unknown\na\n", "unknown vertex")
	}
}
