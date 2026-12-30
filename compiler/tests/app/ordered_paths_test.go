package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const orderedPaths = `
net ← ⟨to: ℤ[·,3]⟩
question ← ⟨last: ℤ, avoid: ℤ, first: ℤ⟩
level ← ⟨wave: ℤ[·], history: ℤ[·], parent: ℤ[·]⟩
g∷net Follow s∷level ←
    w ← , g.to[s.wave]
    added ← (∪ w) ∖ s.history
    0 = ≢ added : s ∪ ⟨wave: added⟩
    At x ← x.found
    pos ← At¨ w ⍳ added
    p ← s.wave[⌊ pos ÷ 3]
    tree ← {p}⌾_[added] s.parent
    ⟨wave: added, history: (s.history , added), parent: tree⟩

g∷net Walk q∷question ←
    none ← [] ∷ ℤ[0]
    (q.first = q.avoid) ∨ q.last = q.avoid : none
    Build tree ←
        Up v ←
            v[0] = q.first : v
            Up [tree[v[0]]] , v
        Up [q.last]
    Down s ←
        0 = ≢ s.wave : none
        q.last ∊ s.wave : Build s.parent
        Down g Follow s
    initial ← ⍳ ≢ g.to
    Down ⟨wave: [q.first], history: q.first‿q.avoid, parent: initial⟩

Load x∷u8[·] ←
    i ← 2 × ⍳ ⌊ (≢ x) ÷ 2
    v ← (⊥ x[i]) + 256 × ⊥ x[i + 1]
    count ← v[0]
    data ← ⟨to: count‿3 ⍴ v[1…1 + 3 × count]⟩
    ask ← (1 × count)‿3 ⍴ (1 + 3 × count) ↓ v
    ⟨net: data, rows: ask⟩

Write x ←
    low ← 256 ∣ x
    high ← ⌊ x ÷ 256
    (u8 ⍕ , ⍉ 2‿(≢ x) ⍴ low , high).packed
Item x ← ⟨last: x[0], avoid: x[1], first: x[2]⟩
Solve bytes ←
    data ← Load bytes
    init ← ⟨original: ⟨last: ¯1, avoid: ¯1, first: ¯1⟩, a: 0, b: 0⟩
    s Ask q∷question ←
        i ← 5 ∣ q.first + (3 × q.last) + 71 × q.avoid
        r ← s.saved[i]
        r.original ≡ q : s ∪ ⟨result: (s.result , s.result[r.a…r.b])⟩
        answer ← data.net Walk q
        part ← Write q.first‿q.avoid‿q.last‿(≢ answer) , answer
        replacement ← ⟨original: q, a: ≢ s.result, b: (≢ s.result) + ≢ part⟩
        v ← {replacement}⌾_[i] s.saved
        ⟨result: (s.result , part), saved: v⟩
    seed ← ⟨result: b"", saved: ([5] ▽ [init])⟩
    out ← seed Ask/ Item⍤1 data.rows
    out.result

source ← ⊥ ⎕ std.io.console.ReadI32 ⟨⟩
expected ← ⊥ ⎕ std.io.console.ReadI32 ⟨⟩
d ← Load Write source
⎕ std.io.console.Print (Write expected) ≡ Solve Write source
path ← d.net Walk Item d.rows[0]
⎕ std.io.console.Print path ≡ expected[4…4 + expected[3]]
`

// Independent forward search, preserving the order of the three edges.
func firstRoute(arcs [][3]int, from, to, excluded int) []int {
	if from == excluded || to == excluded {
		return nil
	}
	paths := make([][]int, len(arcs))
	paths[from] = []int{from}
	queue := []int{from}
	for i := 0; i < len(queue); i++ {
		u := queue[i]
		for _, v := range arcs[u] {
			if v != excluded && paths[v] == nil {
				paths[v] = append(append([]int(nil), paths[u]...), v)
				queue = append(queue, v)
			}
		}
	}
	return paths[to]
}

func TestOrderedPaths(t *testing.T) {
	env := installed(t)
	src := env.write(t, orderedPaths)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Walk  ordered bidirectional search", "Solve  batched ordered bidirectional search")
	bins := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(113))
	for _, n := range []int{1, 2, 6, 9, 16, 24, 31, 53, 71, 125, 179, 311} {
		arcs := make([][3]int, n)
		for i := range arcs {
			for j := range arcs[i] {
				arcs[i][j] = rng.Intn(n)
			}
		}
		// Two paths reach 5 in the same layer. Both the prefix and
		// suffix have competing shortest paths in this directed graph.
		if n == 9 {
			arcs = [][3]int{{3, 1, 1}, {2, 2, 2}, {6, 5, 7}, {4, 4, 4}, {7, 6, 5}, {8, 8, 8}, {8, 8, 8}, {8, 8, 8}, {8, 8, 8}}
		}
		if n == 71 {
			for i := range arcs {
				arcs[i] = [3]int{i, i, (i + 1) % n}
			}
		}
		x, y := []int{n}, []int{}
		for _, links := range arcs {
			x = append(x, links[:]...)
		}
		for j := 0; j < n; j++ {
			f, z, skip := rng.Intn(n), rng.Intn(n), rng.Intn(n)
			if j < 2 {
				f, z, skip = 0, n-1, 65535
			}
			if j == 2 {
				skip = f
			}
			if j == 3 {
				skip = z
			}
			if j == 4 {
				skip, z = 65535, f
			}
			if j == 5 {
				f, z, skip = 0, n-1, 65535
			}
			x = append(x, z, skip, f)
			path := firstRoute(arcs, f, z, skip)
			y = append(y, f, skip, z, len(path))
			y = append(y, path...)
		}
		var input strings.Builder
		for _, xs := range [][]int{x, y} {
			for _, v := range xs {
				fmt.Fprintf(&input, "%d ", v)
			}
			input.WriteByte('\n')
		}
		for k, exe := range bins {
			if k == 2 && n > 32 {
				continue
			}
			env.success(t, exe, input.String(), "true\ntrue")
		}
	}
	changed := strings.Replace(orderedPaths, "(∪ w) ∖", "(⌽ ∪ w) ∖", 1)
	excludeText(t, env.compiler(t, "explain", env.write(t, changed), "--ir"), "bidirectional search")
	changed = strings.Replace(orderedPaths, "r.a…r.b", "r.a…r.b - 1", 1)
	excludeText(t, env.compiler(t, "explain", env.write(t, changed), "--ir"), "batched ordered bidirectional search")
}
