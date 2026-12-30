package app

import (
	"math/rand"
	"slices"
	"sort"
	"strconv"
	"strings"
	"testing"
)

// Use ordinary flat slices for the model. In particular, retain every
// predecessor version instead of undoing writes to a single collection.
type indexChecks struct{ algorithmCases }

func (q *indexChecks) ranges(rng *rand.Rand) {
	const n = 37
	base := make([]int, n)
	for i := range base {
		base[i] = rng.Intn(35) - 17
	}
	values := slices.Clone(base)
	sums := func(a []int) int {
		total := 0
		for _, x := range a {
			total += x
		}
		return total
	}
	q.group("Random point increments and half-open intervals")
	q.line("xs ← %s", algorithmInts(values))
	q.line("f0 ← (std.collections.fenwick.From xs).tree")
	q.line("s0 ← (std.collections.segmenttree.Build ⟨items: xs, identity: 0, combine: {⍺ + ⍵}⟩).tree")
	for step := 1; step <= 20; step++ {
		at, delta := rng.Intn(n), rng.Intn(25)-12
		values[at] += delta
		q.line("f%d ← (f%d std.collections.fenwick.Add ⟨index: %d, delta: %s⟩).tree", step, step-1, at, hapantaInteger(delta))
		q.line("s%d ← (s%d std.collections.segmenttree.Put ⟨index: %d, value: %s⟩).tree", step, step-1, at, hapantaInteger(values[at]))
		a, b := rng.Intn(n+1), rng.Intn(n+1)
		if a > b {
			a, b = b, a
		}
		q.line("bounds%d ← ⟨start: %d, stop: %d⟩", step, a, b)
		expected := hapantaInteger(sums(values[a:b]))
		q.line("(f%d std.collections.fenwick.Range bounds%d).sum = %s", step, step, expected)
		q.line("(s%d std.collections.segmenttree.Query bounds%d).value = %s", step, step, expected)
		q.line("(f%d std.collections.fenwick.Prefix %d).sum = %s", step, b, hapantaInteger(sums(values[:b])))
	}
	q.line("(f0 std.collections.fenwick.Prefix %d).sum = %s", n, hapantaInteger(sums(base)))
	q.line("(s0 std.collections.segmenttree.Query ⟨start: 0, stop: %d⟩).value = %s", n, hapantaInteger(sums(base)))

	q.group("Overlapping affine actions on non-power-of-two lengths")
	q.line("Apply op ← (op.change.scale × op.value) + op.length × op.change.add")
	q.line("a Compose b ← ⟨scale: a.scale × b.scale, add: (b.scale × a.add) + b.add⟩")
	q.line("s0 ← (std.collections.segmenttree.Build ⟨items: %s, identity: 0, combine: {⍺ + ⍵}, apply: Apply, compose: Compose⟩).tree", algorithmInts(base))
	for step := 1; step <= 22; step++ {
		a, b := rng.Intn(n+1), rng.Intn(n+1)
		if a > b {
			a, b = b, a
		}
		scale, add := rng.Intn(4)-1, rng.Intn(10)-5
		for i := a; i < b; i++ {
			base[i] = scale*base[i] + add
		}
		q.line("s%d ← (s%d std.collections.segmenttree.Update ⟨start: %d, stop: %d, change: ⟨scale: %s, add: %s⟩⟩).tree", step, step-1, a, b, hapantaInteger(scale), hapantaInteger(add))
		a, b = rng.Intn(n+1), rng.Intn(n+1)
		if a > b {
			a, b = b, a
		}
		q.line("(s%d std.collections.segmenttree.Query ⟨start: %d, stop: %d⟩).value = %s", step, a, b, hapantaInteger(sums(base[a:b])))
	}
	q.line("Cell i ← (s22 std.collections.segmenttree.Query ⟨start: i, stop: i + 1⟩).value")
	q.line("%s ≡ Cell¨ ⍳ %d", algorithmInts(base), n)
}

func (q *indexChecks) partition(rng *rand.Rand) {
	q.group("Union-find against a relabeled flat partition")
	const n = 19
	roots := make([]int, n)
	for i := range roots {
		roots[i] = i
	}
	count := n
	q.line("s0 ← (std.collections.unionfind.Create %d).sets", n)
	for step := 1; step <= 32; step++ {
		a, b := rng.Intn(n), rng.Intn(n)
		x, y := roots[a], roots[b]
		if x != y {
			count--
			for i, k := range roots {
				if k == x {
					roots[i] = y
				}
			}
		}
		q.line("s%d ← (s%d std.collections.unionfind.Union ⟨left: %d, right: %d⟩).sets", step, step-1, a, b)
		q.line("s%d.count = %d", step, count)
		probe := rng.Intn(n)
		size := 0
		for _, k := range roots {
			if k == roots[probe] {
				size++
			}
		}
		q.line("(s%d std.collections.unionfind.Find %d).found.size = %d", step, probe, size)
		q.line("(s%d std.collections.unionfind.Connected ⟨left: %d, right: %d⟩).connected ≡ %t", step, probe, a, roots[probe] == roots[a])
	}
	q.line("s0.count = %d", n)
}

// Model a sequence of replacements, duplicate values and removals with
// separate ordinary maps. The independent order slice records reinsertion.
func (q *indexChecks) bijection(rng *rand.Rand) {
	q.group("Bimap ownership and insertion order across edits")
	values, owners := map[int]int{}, map[int]int{}
	var order []int
	q.line("b0 ← (std.collections.bimap.Build []).built")
	for step := 1; step <= 32; step++ {
		key, value := rng.Intn(8), rng.Intn(9)
		old, present := values[key]
		owner, occupied := owners[value]
		switch {
		case step%4 == 0:
			q.line("b%d ← b%d std.collections.bimap.Remove %d", step, step-1, key)
			if present {
				delete(values, key)
				delete(owners, old)
				i := slices.Index(order, key)
				order = slices.Delete(order, i, i+1)
			}
		case occupied && owner != key:
			q.line("⟨conflict: %d⟩ ≡ b%d std.collections.bimap.Put ⟨key: %d, value: %d⟩", owner, step-1, key, value)
			q.line("b%d ← b%d", step, step-1)
		default:
			q.line("b%d ← (b%d std.collections.bimap.Put ⟨key: %d, value: %d⟩).updated", step, step-1, key, value)
			if present {
				delete(owners, old)
			} else {
				order = append(order, key)
			}
			values[key] = value
			owners[value] = key
		}
		if len(order) == 0 {
			q.line("0 = ≢ std.collections.bimap.Entries b%d", step)
			continue
		}
		items := make([]int, len(order))
		for i, k := range order {
			items[i] = values[k]
		}
		q.line("entries%d ← std.collections.bimap.Entries b%d", step, step)
		q.line("%s ≡ entries%d.key", algorithmInts(order), step)
		q.line("%s ≡ entries%d.value", algorithmInts(items), step)
	}
	for i := 0; i < 10; i++ {
		if v, ok := values[i]; ok {
			q.line("⟨found: %d⟩ ≡ b32 std.collections.bimap.Lookup %d", v, i)
		} else {
			q.line("⟨absent: ⟨⟩⟩ ≡ b32 std.collections.bimap.Lookup %d", i)
		}
		if k, ok := owners[i]; ok {
			q.line("⟨found: %d⟩ ≡ b32 std.collections.bimap.Reverse %d", k, i)
		} else {
			q.line("⟨absent: ⟨⟩⟩ ≡ b32 std.collections.bimap.Reverse %d", i)
		}
	}
	q.line("0 = ≢ std.collections.bimap.Entries b0")
}

func (q *indexChecks) branches(rng *rand.Rand) {
	q.group("Edits branch from arbitrary old vector roots")
	versions := [][]int{rng.Perm(67)}
	q.line("v0 ← std.collections.persistent.From %s", algorithmInts(versions[0]))
	for step := 1; step <= 20; step++ {
		parent := rng.Intn(len(versions))
		a := slices.Clone(versions[parent])
		idx := rng.Intn(len(a))
		value := rng.Intn(999)
		switch step % 4 {
		case 0:
			a = append(a, value)
			q.line("v%d ← (v%d std.collections.persistent.Append %d).vector", step, parent, value)
		case 1:
			a[idx] = value
			q.line("v%d ← (v%d std.collections.persistent.Put ⟨index: %d, value: %d⟩).vector", step, parent, idx, value)
		case 2:
			q.line("p%d ← (std.collections.persistent.Pop v%d).popped", step, parent)
			q.line("p%d.item = %d", step, a[len(a)-1])
			q.line("v%d ← p%d.vector", step, step)
			a = a[:len(a)-1]
		case 3:
			// Rotate a historical version without flattening either half.
			q.line("split%d ← (v%d std.collections.persistent.Split %d).split", step, parent, idx)
			q.line("v%d ← (split%d.right std.collections.persistent.Concat split%d.left).vector", step, step, step)
			a = slices.Concat(a[idx:], a[:idx])
		}
		versions = append(versions, a)
	}
	for i, v := range versions {
		q.line("%s ≡ std.collections.persistent.Items v%d", algorithmInts(v), i)
	}
	q.group("Rope edits cross Unicode scalar and leaf boundaries")
	source := strings.Repeat("aλ🍂Q", 413)
	out := []rune(source)
	q.line("r0 ← std.collections.rope.From 413 std.text.Repeat \"aλ🍂Q\"")
	for step := 1; step <= 18; step++ {
		pos := rng.Intn(len(out) + 1)
		end := min(len(out), pos+rng.Intn(44))
		insert := strings.Repeat("π🌏", rng.Intn(18))
		out = slices.Replace(out, pos, end, []rune(insert)...)
		q.line("r%d ← (r%d std.collections.rope.Replace ⟨start: %d, stop: %d, text: %q⟩).rope", step, step-1, pos, end, insert)
		low := max(0, pos-10)
		high := min(len(out), pos+19)
		q.line("%q ≡ std.collections.rope.Text (r%d std.collections.rope.Slice ⟨start: %d, stop: %d⟩).rope", string(out[low:high]), step, low, high)
	}
	q.line("%q ≡ std.collections.rope.Text r18", string(out))
	q.line("%q ≡ std.collections.rope.Text r0", source)
}

func intersectsBox(low, high, from, to []int) bool {
	for i := range low {
		if high[i] < from[i] || low[i] > to[i] {
			return false
		}
	}
	return true
}

func (q *indexChecks) rectangles(rng *rand.Rand) {
	for _, d := range []int{1, 2, 3, 5} {
		const n = 43
		low, high := make([]int, n*d), make([]int, n*d)
		for i := range low {
			low[i] = rng.Intn(19) - 9
			high[i] = low[i] + rng.Intn(12) + 1
		}
		q.group("R-tree against direct tests in %d dimensions", d)
		q.line("lo ← %d‿%d ⍴ %s", n, d, algorithmInts(low))
		q.line("hi ← %d‿%d ⍴ %s", n, d, algorithmInts(high))
		q.line("tree ← (std.collections.spatial.RTree ⟨low: lo, high: hi, capacity: %d⟩).tree", d+1)
		if d == 1 {
			q.line("t ← (std.collections.intervaltree.Build ↑ ⟨start: (, lo), stop: (, hi)⟩).tree")
		}
		for j := 0; j < 10; j++ {
			a, b := make([]int, d), make([]int, d)
			for i := range a {
				a[i] = rng.Intn(26) - 12
				b[i] = a[i] + rng.Intn(8)
			}
			var hits, points, intervals, at []int
			for i := 0; i < n; i++ {
				l, h := low[i*d:(i+1)*d], high[i*d:(i+1)*d]
				if intersectsBox(l, h, a, b) {
					hits = append(hits, i)
				}
				if intersectsBox(l, h, a, a) {
					points = append(points, i)
				}
				if d == 1 {
					if a[0] < b[0] && high[i] > a[0] && low[i] < b[0] {
						intervals = append(intervals, i)
					}
					if low[i] <= a[0] && a[0] < high[i] {
						at = append(at, i)
					}
				}
			}
			q.line("%s ≡ (tree std.collections.spatial.Overlaps ⟨low: %s, high: %s⟩).indices", algorithmInts(hits), algorithmInts(a), algorithmInts(b))
			q.line("%s ≡ (tree std.collections.spatial.Containing %s).indices", algorithmInts(points), algorithmInts(a))
			if d == 1 {
				q.line("%s ≡ (t std.collections.intervaltree.Overlaps ⟨start: %s, stop: %s⟩).indices", algorithmInts(intervals), hapantaInteger(a[0]), hapantaInteger(b[0]))
				q.line("%s ≡ (t std.collections.intervaltree.At %s).indices", algorithmInts(at), hapantaInteger(a[0]))
			}
		}
	}
}

// A slice slot is an assigned index. Retire a slot on removal, then
// branch from earlier slices to check that edits preserve old queries.
func (q *indexChecks) editBoxes(rng *rand.Rand) {
	type box struct {
		low, high [2]int
		retired   bool
	}
	draw := func() (r box) {
		for i := range r.low {
			r.low[i] = rng.Intn(19) - 9
			r.high[i] = r.low[i] + rng.Intn(7)
		}
		return r
	}
	for _, capacity := range []int{2, 3, 8} {
		q.group("R-tree edits and retained snapshots with capacity %d", capacity)
		initial := make([]box, 19)
		var low, high []int
		for i := range initial {
			initial[i] = draw()
			low = append(low, initial[i].low[:]...)
			high = append(high, initial[i].high[:]...)
		}
		q.line("lo ← %d‿2 ⍴ %s", len(initial), algorithmInts(low))
		q.line("hi ← %d‿2 ⍴ %s", len(initial), algorithmInts(high))
		q.line("t0 ← (std.collections.spatial.RTree ⟨low: lo, high: hi, capacity: %d⟩).tree", capacity)
		history := [][]box{initial}
		check := func(version int, probe box) {
			var hits, points []int
			for i, r := range history[version] {
				if r.retired {
					continue
				}
				if intersectsBox(r.low[:], r.high[:], probe.low[:], probe.high[:]) {
					hits = append(hits, i)
				}
				if intersectsBox(r.low[:], r.high[:], probe.low[:], probe.low[:]) {
					points = append(points, i)
				}
			}
			q.line("%s ≡ (t%d std.collections.spatial.Overlaps ⟨low: %s, high: %s⟩).indices", algorithmInts(hits), version, algorithmInts(probe.low[:]), algorithmInts(probe.high[:]))
			q.line("%s ≡ (t%d std.collections.spatial.Containing %s).indices", algorithmInts(points), version, algorithmInts(probe.low[:]))
		}
		for step := 1; step <= 30; step++ {
			from := step - 1
			if step%10 == 0 {
				from = rng.Intn(step)
			}
			current := slices.Clone(history[from])
			id := rng.Intn(len(current))
			for current[id].retired {
				id = (id + 1) % len(current)
			}
			probe := draw()
			switch step % 3 {
			case 1:
				q.line("added%d ← (t%d std.collections.spatial.Insert ⟨low: %s, high: %s⟩).inserted", step, from, algorithmInts(probe.low[:]), algorithmInts(probe.high[:]))
				q.line("added%d.index = %d", step, len(current))
				q.line("t%d ← added%d.tree", step, step)
				current = append(current, probe)
			case 2:
				q.line("t%d ← (t%d std.collections.spatial.Update ⟨index: %d, low: %s, high: %s⟩).tree", step, from, id, algorithmInts(probe.low[:]), algorithmInts(probe.high[:]))
				current[id] = probe
			default:
				probe = current[id]
				q.line("t%d ← (t%d std.collections.spatial.Remove %d).tree", step, from, id)
				q.line("⟨absent: %d⟩ ≡ t%d std.collections.spatial.Remove %d", id, step, id)
				current[id].retired = true
			}
			history = append(history, current)
			check(step, probe)
			check(from, probe)
		}
	}
}

func (q *indexChecks) substrings(rng *rand.Rand) {
	alphabet := []rune("abπ🌏a")
	words := []string{"a", "aa", "baa", "ab", "abπ", "a", "🌏a", "πa", "🌏", "🦊"}
	byLength := make([]int, len(words))
	quoted := make([]string, len(words))
	for j, w := range words {
		byLength[j] = j
		quoted[j] = strconv.Quote(w)
	}
	sort.SliceStable(byLength, func(i, j int) bool { return len([]rune(words[byLength[i]])) > len([]rune(words[byLength[j]])) })
	for _, n := range []int{1, 2, 31, 96, 129} {
		q.group("Naive scalar suffix order and direct substring scans of length %d", n)
		x := make([]rune, n)
		order, lcp := make([]int, n), make([]int, n)
		for j := range x {
			x[j] = alphabet[rng.Intn(len(alphabet))]
			order[j] = j
		}
		sort.Slice(order, func(i, j int) bool { return string(x[order[i]:]) < string(x[order[j]:]) })
		for i := 1; i < n; i++ {
			a, b := x[order[i-1]:], x[order[i]:]
			for k := 0; k < len(a) && k < len(b) && a[k] == b[k]; k++ {
				lcp[i]++
			}
		}
		q.line("xs ← %q", string(x))
		q.line("idx ← std.collections.suffix.Build xs")
		q.line("%s ≡ idx.order", algorithmInts(order))
		q.line("%s ≡ idx.lcp", algorithmInts(lcp))
		q.line("m ← (std.collections.trie.Compile %s).matcher", algorithmCells(quoted))
		q.line("hits ← m std.collections.trie.FindAll xs")
		var patterns, starts, stops []int
		matches := make([][]int, len(words))
		for end := 1; end <= n; end++ {
			for _, j := range byLength {
				start := end - len([]rune(words[j]))
				if start < 0 || string(x[start:end]) != words[j] {
					continue
				}
				matches[j] = append(matches[j], start)
				patterns = append(patterns, j)
				starts = append(starts, start)
				stops = append(stops, end)
			}
		}
		for j, w := range words {
			q.line("%s ≡ idx std.collections.suffix.Find %q", algorithmInts(matches[j]), w)
		}
		q.line("%s ≡ hits.pattern", algorithmInts(patterns))
		q.line("%s ≡ hits.start", algorithmInts(starts))
		q.line("%s ≡ hits.stop", algorithmInts(stops))
	}
}

// Exhaust every alignment path. Local alignment may start or stop at
// any cell. Global alignment must consume both input sequences.
func alignmentOptima(a, b []int) (int, int) {
	global, local := -1000, 0
	var walk func(int, int, int, bool)
	walk = func(i, j, score int, whole bool) {
		local = max(local, score)
		if i == len(a) && j == len(b) && whole {
			global = max(global, score)
		}
		if i < len(a) {
			walk(i+1, j, score-2, whole)
		}
		if j < len(b) {
			walk(i, j+1, score-2, whole)
		}
		if i < len(a) && j < len(b) {
			cost := -1
			if a[i] == b[j] {
				cost = 3
			}
			walk(i+1, j+1, score+cost, whole)
		}
	}
	for i := 0; i <= len(a); i++ {
		for j := 0; j <= len(b); j++ {
			walk(i, j, 0, i+j == 0)
		}
	}
	return global, local
}

func (q *indexChecks) align(rng *rand.Rand) {
	for n := 0; n < 9; n++ {
		a, b := make([]int, n%6), make([]int, (n*3+2)%7)
		for _, xs := range [][]int{a, b} {
			for i := range xs {
				xs[i] = rng.Intn(3)
			}
		}
		var best int
		for mask := 0; mask < 1<<len(a); mask++ {
			k, count := 0, 0
			ok := true
			for i, x := range a {
				if mask&(1<<i) == 0 {
					continue
				}
				for k < len(b) && b[k] != x {
					k++
				}
				if k == len(b) {
					ok = false
					break
				}
				k++
				count++
			}
			if ok {
				best = max(best, count)
			}
		}
		global, local := alignmentOptima(a, b)
		q.group("Enumerate alignments and subsequences %d", n)
		q.line("a ← %s", algorithmInts(a))
		q.line("b ← %s", algorithmInts(b))
		q.line("pair ← ⟨left: a, right: b⟩")
		q.line("limits ← ⟨match: 3, mismatch: ¯1, gap: ¯2, limit: 42⟩")
		q.line("global ← (pair std.algorithm.alignment.Global limits).alignment")
		q.line("local ← (pair std.algorithm.alignment.Local limits).alignment")
		q.line("global.score = %s", hapantaInteger(global))
		q.line("local.score = %s", hapantaInteger(local))
		q.line("Check trace ←")
		q.line("    Score i ←")
		q.line("        x ← trace.left[i]")
		q.line("        y ← trace.right[i]")
		q.line("        (x < 0) ∨ y < 0 : ¯2")
		q.line("        a[x] = b[y] : 3")
		q.line("        ¯1")
		q.line("    0 = ≢ trace.left : trace.score = 0")
		q.line("    trace.score = +/ Score¨ ⍳ ≢ trace.left")
		q.line("Check global")
		q.line("Check local")
		q.line("(⍳ ≢ a) ≡ global.left[global.left ≥ 0]")
		q.line("(⍳ ≢ b) ≡ global.right[global.right ≥ 0]")
		q.line("common ← a std.algorithm.diff.LCS b")
		q.line("%d = ≢ common", best)
		q.line("common ≡ common std.algorithm.diff.LCS a")
		q.line("common ≡ common std.algorithm.diff.LCS b")
		q.line("edits ← a std.algorithm.diff.Changes b")
		q.line("b ≡ (a std.algorithm.diff.Apply edits).patched")
		q.line("Keeps pos ←")
		q.line("    0 = ≢ edits : true")
		q.line("    Drops box ←")
		q.line("        edit ← ⊃ box")
		q.line("        (pos ≥ edit.at) ∧ pos < edit.at + ≢ edit.remove")
		q.line("    ¬ ∨/ Drops¨ edits")
		q.line("Survivors _ ←")
		q.line("    0 = ≢ a : ⍳ 0")
		q.line("    ⍸ Keeps¨ ⍳ ≢ a")
		q.line("kept ← Survivors ⟨⟩")
		q.line("common ≡ a[kept]")
	}
}

// Advance the version-one stream and perform an independent Algorithm R
// update on a mutable slice, including rejection of the high remainder.
func reservoirModel(size, n int) ([]int, int64) {
	var state int64 = 42
	const period int64 = 2147483646
	var items []int
	for i := 0; i < n; i++ {
		if size == 0 {
			continue
		}
		if i < size {
			items = append(items, i)
			continue
		}
		bound := int64(i + 1)
		for {
			state = (48271 * state) % (period + 1)
			if state-1 >= period-period%bound {
				continue
			}
			j := int((state - 1) % bound)
			if j < size {
				items[j] = i
			}
			break
		}
	}
	return items, state
}

func (q *indexChecks) streams(rng *rand.Rand) {
	for _, k := range []int{0, 1, 7, 43, 201} {
		q.group("Reservoir contents and exact stream advance k=%d", k)
		x, state := reservoirModel(k, 177)
		q.line("state ← std.math.random.Seed ⟨version: 1, seed: 42⟩")
		q.line("start ← (state std.math.random.Reservoir %d).reservoir", k)
		q.line("a ← (start std.math.random.Feed ⍳ 21).reservoir")
		q.line("b ← (a std.math.random.Feed 21 ↓ ⍳ 177).reservoir")
		if k == 0 {
			q.line("0 = ≢ b.values")
		} else {
			q.line("%s ≡ b.values", algorithmInts(x))
		}
		q.line("b.next.state = %d", state)
		q.line("b ≡ (start std.math.random.Feed ⍳ 177).reservoir")
	}

	for _, n := range []int{7, 18, 170, 521} {
		q.group("Rank bounds on duplicated order statistics, n=%d", n)
		data := make([]int, n)
		for i := range data {
			data[i] = rng.Intn(57) - 25
		}
		q.line("s ← (std.collections.quantile.Create 1r25).summary")
		q.line("t ← (s std.collections.quantile.Feed %s).summary", algorithmInts(data))
		sort.Ints(data)
		for j := 0; j <= 20; j++ {
			k := max(1, (n*j+19)/20)
			lo, hi := max(1, k-n/25), min(n, k+n/25)
			if j == 0 || j == 20 {
				lo = k
				hi = k
			}
			q.line("v%d ← (t std.collections.quantile.Estimate (%d ÷ 20)).estimate", j, j)
			q.line("(%s ≤ v%d) ∧ v%d ≤ %s", hapantaInteger(data[lo-1]), j, j, hapantaInteger(data[hi-1]))
		}
	}

	q.group("Exact frequencies bound Count-Min and exact cardinality checks the register estimate")
	observations := make([]int, 400)
	freq := map[int]int{}
	for i := range observations {
		x := rng.Intn(220)
		observations[i] = x
		freq[x]++
	}
	q.line("data ← %s", algorithmInts(observations))
	q.line("empty ← (std.collections.sketch.Create ⟨width: 57, depth: 4, limit: 228⟩).sketch")
	q.line("base ← (std.collections.hyperloglog.Create 9).counter")
	q.line("s Next i ←")
	q.line("    i = ≢ data : s")
	q.line("    key ← ⊤ (u32 ⍕ data[i]).packed")
	q.line("    counted ← (s.freq std.collections.sketch.Add ⟨key: key, count: 1⟩).sketch")
	q.line("    ⟨freq: counted, distinct: s.distinct std.collections.hyperloglog.Add key⟩ Next i + 1")
	q.line("all ← ⟨freq: empty, distinct: base⟩ Next 0")
	q.line("est ← (std.collections.hyperloglog.Estimate all.distinct).estimate")
	q.line("(%df64 ≤ est) ∧ est ≤ %df64", len(freq)*8/10, len(freq)*12/10)
	q.line("Probe k ← all.freq std.collections.sketch.Estimate ⊤ (u32 ⍕ k).packed")
	counts := make([]int, 220)
	for i := range counts {
		counts[i] = freq[i]
	}
	q.line("trueCounts ← %s", algorithmInts(counts))
	q.line("probes ← Probe¨ ⍳ 220")
	q.line("∧/ probes ≥ trueCounts")
	q.line("∧/ probes ≤ trueCounts + 35")
}

func (q *indexChecks) failures() {
	q.group("Check rejections through installed collection and algorithm names")
	q.line("bad ← ⟨invalid: ⟨⟩⟩")
	q.line("bad ≡ std.collections.unionfind.Create ¯1")
	q.line("empty ← std.collections.persistent.From []")
	q.line("bad ≡ empty std.collections.persistent.Split 1")
	q.line("⟨split: cut⟩ ↞ empty std.collections.persistent.Split 0")
	q.line("empty ≡ (cut.left std.collections.persistent.Concat cut.right).vector")
	q.line("bad ≡ (std.collections.fenwick.From [1]).tree std.collections.fenwick.Prefix 2")
	q.line("bad ≡ std.collections.quantile.Create 1")
	q.line("bad ≡ std.collections.hyperloglog.Create 19")
	q.line("bad ≡ (std.collections.rope.From \"ok\") std.collections.rope.Slice ⟨start: 1, stop: 0⟩")
	q.line("⟨limit: 4000⟩ ≡ std.collections.sketch.Create ⟨width: 1000, depth: 4, limit: 3999⟩")
	q.line("⟨emptyPattern: 1⟩ ≡ std.collections.trie.Compile \"abc\"‿\"\"")
	q.line("pair ← ⟨left: b\"abc\", right: b\"xyz\"⟩")
	q.line("⟨limit: 16⟩ ≡ pair std.algorithm.alignment.Global ⟨limit: 15, match: 1, gap: ¯1, mismatch: ¯1⟩")
	q.line("entries ← ↑ ⟨key: 1‿2, value: 5‿8⟩")
	q.line("bimap ← (std.collections.bimap.Build entries).built")
	q.line("⟨conflict: 2⟩ ≡ bimap std.collections.bimap.Put ⟨key: 1, value: 8⟩")
	q.line("⟨found: 5⟩ ≡ bimap std.collections.bimap.Lookup 1")
}

func TestCollectionIndexes(t *testing.T) {
	env := installed(t)
	rng := rand.New(rand.NewSource(917))
	var checks indexChecks
	checks.ranges(rng)
	checks.partition(rng)
	checks.branches(rng)
	checks.rectangles(rng)
	checks.substrings(rng)
	checks.align(rng)
	checks.streams(rng)
	checks.bijection(rng)
	checks.failures()
	checks.editBoxes(rng)
	path := env.write(t, checks.String())
	for i, mode := range bothModes {
		env.test(t, path, checks.count, mode...)
		app := env.build(t, "library/tests/cases/core/substring-indexes.hap", "substrings"+strconv.Itoa(i), mode...)
		env.success(t, app, "banana\nana\n", "2 matches")
		env.success(t, app, "aaaaaa\naaa\n", "4 matches")
		env.success(t, app, "π🍀π🍀π\nπ🍀π\n", "2 matches")
		env.success(t, app, "alpha\nx\n", "0 matches")
		env.success(t, app, "abc\n\n", "empty pattern")
	}
}
