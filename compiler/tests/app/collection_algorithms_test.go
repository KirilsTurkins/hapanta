package app

import (
	"fmt"
	"math/rand"
	"sort"
	"strconv"
	"strings"
	"testing"
)

// Exercise the installed public paths and compare against independent
// ordering, enumeration and edit-distance calculations in both modes.
func TestCollectionAlgorithms(t *testing.T) {
	i := installed(t)
	rng := rand.New(rand.NewSource(507))
	var src strings.Builder
	listings := guideListings(t, i.libraryGuide("core/collections.md"))
	src.WriteString(strings.Join(listings, "\n\n"))
	cases := len(listings)
	start := func(title string) {
		cases++
		fmt.Fprintf(&src, "\n%q ⊨\n", fmt.Sprintf("%s %d", title, cases))
	}
	line := func(format string, args ...any) {
		fmt.Fprintf(&src, "    "+format+"\n", args...)
	}
	vec := func(a []int) string {
		if len(a) == 0 {
			return "(⍳ 0)"
		}
		v := make([]string, len(a))
		for j, x := range a {
			v[j] = strconv.Itoa(x)
		}
		if len(v) == 1 {
			return "[" + v[0] + "]"
		}
		return strings.Join(v, "‿")
	}
	random := func(n int) []int {
		x := make([]int, n)
		for j := range x {
			x[j] = rng.Intn(7)
		}
		return x
	}
	for _, n := range []int{1, 2, 9, 17, 31, 65} {
		start("Stable selection, bounds and frequencies")
		keys := random(n)
		ids := make([]int, n)
		for j := range ids {
			ids[j] = j
		}
		sort.SliceStable(ids, func(i, j int) bool { return keys[ids[i]] > keys[ids[j]] })
		sorted := append([]int(nil), keys...)
		sort.Ints(sorted)
		line("xs ← %s", vec(keys))
		line("ordered ← %s", vec(sorted))
		line("bag ← std.collections.multiset.From xs")
		for _, k := range []int{0, n / 2, n} {
			line("%s ≡ (%d std.algorithm.select.TopK xs).indices", vec(ids[:k]), k)
			if k < n {
				line("⟨found: %d⟩ ≡ %d std.algorithm.select.Nth xs", sorted[k], k)
			}
		}
		for _, x := range []int{0, 3, 6, 7} {
			lo := sort.SearchInts(sorted, x)
			hi := sort.SearchInts(sorted, x+1)
			line("%d = ordered std.algorithm.search.UpperBound %d", hi, x)
			line("%d = bag std.collections.multiset.Count %d", hi-lo, x)
			if lo == hi {
				line("⟨absent: ⟨⟩⟩ ≡ ordered std.algorithm.search.Binary %d", x)
			} else {
				line("⟨found: %d⟩ ≡ ordered std.algorithm.search.Binary %d", lo, x)
			}
		}
		line("⟨invalid: ⟨⟩⟩ ≡ %d std.algorithm.select.TopK xs", n+1)
	}
	for j := 0; j < 12; j++ {
		start("Patch round trip and minimal cost")
		a, b := random(j), random(11-j)
		line("old ← %s", vec(a))
		line("new ← %s", vec(b))
		line("edits ← old std.algorithm.diff.Changes new")
		line("Cost e ← (≢ (⊃ e).remove) + ≢ (⊃ e).insert")
		line("%d = +/ Cost¨ edits", sequenceEditCost(a, b))
		line("⟨patched: new⟩ ≡ old std.algorithm.diff.Apply edits")
		line("⟨conflict: 0⟩ ≡ old std.algorithm.diff.Apply [⊂ ⟨at: %d, remove: (⍳ 0), insert: new⟩]", j+1)
	}
	for _, ordered := range []bool{false, true} {
		op := "Combinations"
		if ordered {
			op = "Permutations"
		}
		start(op)
		line("space ← 3 std.algorithm.combinatorics.%s ⍳ 4", op)
		rank := 0
		for a := 0; a < 4; a++ {
			for b := 0; b < 4; b++ {
				for c := 0; c < 4; c++ {
					if a == b || b == c || c == a || (!ordered && (a > b || b > c)) {
						continue
					}
					line("%d‿%d‿%d ≡ (space std.algorithm.combinatorics.At %d).found", a, b, c, rank)
					rank++
				}
			}
		}
		line("%d = space.count", rank)
		line("⟨absent: ⟨⟩⟩ ≡ space std.algorithm.combinatorics.At %d", rank)
	}
	// Enumerate combinations independently so jumps over many positions
	// are checked on both sides of an entire block and near both ends.
	start("Sparse combination ranks")
	line("choices ← 3 std.algorithm.combinatorics.Combinations ⍳ 223")
	rank := 0
	for a := 0; a < 221; a++ {
		for b := a + 1; b < 222; b++ {
			for c := b + 1; c < 223; c++ {
				if rank%123457 == 0 || (a == 80 && b == 81 && c == 82) ||
					(a == 79 && b == 221) || (a == 219 && b == 221) {
					line("%d‿%d‿%d ≡ (choices std.algorithm.combinatorics.At %d).found", a, b, c, rank)
				}
				rank++
			}
		}
	}
	line("%d = choices.count", rank)
	start("Ring wrap and bit packing")
	line("r0 ← std.collections.ring.Empty 3")
	line("s0 ← std.collections.bitset.Empty 35")
	var bits [5]byte
	for j := 0; j < 13; j++ {
		x := rng.Intn(35)
		line("r%d ← r%d std.collections.ring.Push %d", j+1, j, j)
		line("s%d ← s%d std.collections.bitset.Put ⟨index: %d, value: true⟩", j+1, j, x)
		bits[x/8] |= 1 << (x % 8)
	}
	line("10‿11‿12 ≡ {⊃ ⍵}¨ std.collections.ring.Items r13")
	line("s13.bytes ≡ (std.bytes.Unhex \"%x\").bytes", bits)
	line("⟨invalid: ⟨⟩⟩ ≡ s13 std.collections.bitset.Test 35")
	start("Text indexing, group order and prefix limits")
	words := []string{"ä", "alto", "β", "", "alpha", "α", "apple", "α", "also"}
	line("t0 ← std.collections.trie.Empty ⟨⟩")
	line("f0 ← std.collections.bloom.Create ⟨bits: 512, hashes: 5⟩")
	line("m0 ← std.collections.multimap.From []")
	line("o0 ← std.collections.ordered.From []")
	byKey := make(map[string][]int)
	for j, word := range words {
		line("t%d ← t%d std.collections.trie.Add %q", j+1, j, word)
		line("f%d ← f%d std.collections.bloom.Add ⊤ %q", j+1, j, word)
		line("m%d ← m%d std.collections.multimap.Add ⟨key: %q, value: %d⟩", j+1, j, word, j)
		line("o%d ← o%d std.collections.ordered.Put %q", j+1, j, word)
		byKey[word] = append(byKey[word], j)
	}
	var unique []string
	for k := range byKey {
		unique = append(unique, k)
	}
	sort.Strings(unique)
	var prefix []string
	for _, word := range unique {
		line("t%d std.collections.trie.Contains %q", len(words), word)
		line("f%d std.collections.bloom.MayContain ⊤ %q", len(words), word)
		line("%s ≡ (m%d std.collections.multimap.Lookup %q).found", vec(byKey[word]), len(words), word)
		if strings.HasPrefix(word, "al") {
			prefix = append(prefix, strconv.Quote(word))
		}
	}
	line("%s ≡ (t%d std.collections.trie.Complete ⟨prefix: \"al\", limit: 2⟩).words", strings.Join(prefix[:2], "‿"), len(words))
	line("%s ≡ o%d std.collections.ordered.Range ⟨start: \"al\", stop: \"am\"⟩", strings.Join(prefix, "‿"), len(words))
	line("⟨invalid: ⟨⟩⟩ ≡ t%d std.collections.trie.Complete ⟨prefix: \"\", limit: ¯1⟩", len(words))
	for _, policy := range []string{"lru", "lfu"} {
		start("Timed cache model " + policy)
		line("c0 ← std.collections.cache.Create ⟨capacity: 3, policy: %q, ttl: 7⟩", policy)
		type entry struct{ value, uses, touched, expiry int }
		m := make(map[int]entry)
		for j := 0; j < 32; j++ {
			now := j / 2
			for k, v := range m {
				if v.expiry <= now {
					delete(m, k)
				}
			}
			key := rng.Intn(5)
			e, ok := m[key]
			if j%3 != 2 {
				if !ok && len(m) == 3 {
					victim := -1
					for k, v := range m {
						w := m[victim]
						if victim < 0 || policy == "lfu" && v.uses < w.uses || (policy == "lru" || v.uses == w.uses) && v.touched < w.touched {
							victim = k
						}
					}
					delete(m, victim)
				}
				e.value, e.expiry = j, now+7
				line("c%d ← (c%d std.collections.cache.Put ⟨key: %d, value: %d, now: %d⟩).cache", j+1, j, key, j, now)
			} else {
				line("hit%d ← c%d std.collections.cache.Get ⟨key: %d, now: %d⟩", j, j, key, now)
				line("c%d ← hit%d.cache", j+1, j)
				if !ok {
					line("(\"absent\" ⍙ hit%d).exists", j)
					continue
				}
				line("hit%d.found = %d", j, e.value)
			}
			e.uses++
			e.touched = j
			m[key] = e
		}
		line("⟨invalid: ⟨⟩⟩ ≡ c32 std.collections.cache.Prune 0")
	}
	collectionTraces(start, line, vec)
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, cases, mode...)
	}
}

// Full dynamic programming matrix with insertions and deletions only.
func sequenceEditCost(a, b []int) int {
	d := make([][]int, len(a)+1)
	for i := range d {
		d[i] = make([]int, len(b)+1)
		d[i][0] = i
	}
	for j := range d[0] {
		d[0][j] = j
	}
	for i, x := range a {
		for j, y := range b {
			d[i+1][j+1] = 1 + min(d[i][j+1], d[i+1][j])
			if x == y {
				d[i+1][j+1] = d[i][j]
			}
		}
	}
	return d[len(a)][len(b)]
}

// Use a plain slice for the deque, stable sorting for the heap, and a
// sorted set of keys for range queries. Check intermediate snapshots too.
func collectionTraces(start func(string), line func(string, ...any), vec func([]int) string) {
	rng := rand.New(rand.NewSource(461))
	start("Mixed ends, transfers and retained snapshots")
	line("d0 ← std.collections.deque.Empty ⟨⟩")
	var xs []int
	for i := 0; i < 80; i++ {
		end := "Front"
		if rng.Intn(2) == 0 {
			end = "Back"
		}
		if i < 14 || len(xs) == 0 || i < 60 && rng.Intn(2) == 1 {
			if i < 14 {
				end = "Back"
			}
			line("d%d ← d%d std.collections.deque.Push%s %d", i+1, i, end, i)
			if end == "Back" {
				xs = append(xs, i)
			} else {
				xs = append([]int{i}, xs...)
			}
			continue
		}
		if i == 14 {
			end = "Front"
		}
		var want int
		if end == "Front" {
			want, xs = xs[0], xs[1:]
		} else {
			want, xs = xs[len(xs)-1], xs[:len(xs)-1]
		}
		line("⟨popped: x%d⟩ ↞ std.collections.deque.Pop%s d%d", i, end, i)
		line("%d = x%d.value", want, i)
		line("d%d ← x%d.queue", i+1, i)
	}
	line("0 = (std.collections.deque.PopFront d14).popped.value")
	line("13 = (std.collections.deque.PopBack d14).popped.value")

	start("Stable priority equivalence classes")
	line("h0 ← std.collections.heap.Empty { (⌊ ⍺ ÷ 4) > ⌊ ⍵ ÷ 4 }")
	type item struct{ id, priority int }
	var items []item
	for i := 0; i < 48; i++ {
		x := rng.Intn(20)
		items = append(items, item{i, x})
		line("h%d ← h%d std.collections.heap.Push ⟨priority: %d, id: %d⟩", i+1, i, x, i)
	}
	sort.SliceStable(items, func(i, j int) bool { return items[i].priority/4 > items[j].priority/4 })
	line("q0 ← h%d", len(items))
	for i, want := range items {
		line("⟨popped: p%d⟩ ↞ std.collections.heap.Pop q%d", i, i)
		line("p%d.item.id = %d", i, want.id)
		line("q%d ← p%d.queue", i+1, i)
	}
	line("⟨empty: ⟨⟩⟩ ≡ std.collections.heap.Pop q%d", len(items))

	start("Differential ordered edits and ranges")
	line("o0 ← std.collections.ordered.From []")
	live := map[int]bool{}
	for i := 0; i < 36; i++ {
		x := rng.Intn(14)
		op := "Put"
		if i%3 == 2 {
			op = "Remove"
			delete(live, x)
		} else {
			live[x] = true
		}
		line("o%d ← o%d std.collections.ordered.%s %d", i+1, i, op, x)
		lo, hi := rng.Intn(9), rng.Intn(15)
		var want []int
		for k := range live {
			if k >= lo && k < hi {
				want = append(want, k)
			}
		}
		sort.Ints(want)
		line("%s ≡ o%d std.collections.ordered.Range ⟨start: %d, stop: %d⟩", vec(want), i+1, lo, hi)
	}
	for i := 0; i < 5; i++ {
		start("Snapshot reconciliation in both input orders")
		a, b := rng.Perm(20)[:12], rng.Perm(20)[:14]
		before, after := map[int]bool{}, map[int]bool{}
		for _, k := range a {
			before[k] = true
		}
		for _, k := range b {
			after[k] = true
		}
		var removed, added, changed []int
		for _, k := range a {
			if after[k] {
				changed = append(changed, k)
			} else {
				removed = append(removed, k)
			}
		}
		first := -1
		for _, k := range b {
			if !before[k] {
				added = append(added, k)
			} else if first < 0 {
				first = k
			}
		}
		line("a ← %s", vec(a))
		line("b ← %s", vec(b))
		line("x ← (std.collections.map.Build ↑ ⟨key: a, value: a⟩).built")
		line("y ← (std.collections.map.Build ↑ ⟨key: b, value: (1 + b)⟩).built")
		line("diff ← x std.collections.map.Diff y")
		line("%s ≡ diff.removed.key", vec(removed))
		line("%s ≡ diff.added.key", vec(added))
		line("%s ≡ diff.changed.before.key", vec(changed))
		line("%d = (x std.collections.map.Merge ⟨with: y⟩).conflict.key", first)
		line("Take pair ← pair.right")
		line("m ← (x std.collections.map.Merge ⟨with: y, resolve: Take⟩).merged")
		line("%s ≡ (std.collections.map.Entries m).key", vec(append(a, added...)))
		line("a ≡ (std.collections.map.Entries x).value")
		line("b ≡ (std.collections.map.Entries y).value - 1")
	}
}
