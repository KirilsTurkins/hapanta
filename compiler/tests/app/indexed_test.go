package app

import (
	"fmt"
	"math/rand"
	"slices"
	"strings"
	"testing"
)

const indexedExamples = `
Count x ← ≢ ⍸ 7i32 < +\ (x ∷ i32[·])
Rise x ←
    p ← [0i32] , +\ (x ∷ i32[·])
    ⌈/ p - ⌊\ p
Weighted m ←
    a ← , ⍉ (m ∷ i32[·,·])
    w ← (i32 ⍕ 2 + 4 ∣ ⍳ ≢ a).packed
    +/ w × a
Top d ←
    k ← d.keys ∷ i32[·]
    x ← d.x ∷ i32[·]
    ⌈/ k (+/)⌸ x
Combine d ←
    u ← d.keys ∷ i32[·]
    v ← d.data ∷ i32[·]
    p ← ⍳ d.n
    at ← (p + v ⍋ u) , (p + u ⍋ v + 1i32)
    sorted ← {u , v}⌾_[at] (0i32 × u , v)
    w ← (i32 ⍕ 3 + 8 ∣ ⍳ 2 × d.n).packed
    +/ w × sorted
Revenue d ←
    dates ← d.keys ∷ i32[·]
    scores ← d.x ∷ i32[·]
    times ← d.probes ∷ i32[·]
    prefix ← [0i32] , +\ scores
    low ← dates ⍋ times
    high ← dates ⍋ times + 5i32
    +/ prefix[high] - prefix[low]
Sorted d ←
    x ← d.x ∷ i32[·]
    ordered ← x[⍋ x]
    w ← (i32 ⍕ 1 + 3 ∣ ⍳ d.n).packed
    +/ w × ordered
Place d ←
    x ← d.x ∷ i32[·]
    ordered ← {x}⌾_[d.locations] (0i32 × x)
    w ← (i32 ⍕ 2 + 8 ∣ ⍳ d.n).packed
    +/ w × ordered
Price d ←
    i ← d.locations ∷ i32[·]
    x ← d.x ∷ i32[·]
    q ← d.probes ∷ i32[·]
    prices ← {x}⌾_[i] (0i32 × i)
    +/ prices[q]
`

func TestIndexedPlans(t *testing.T) {
	env := installed(t)
	src := env.write(t, indexedExamples+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
x ← n ↑ 1 ↓ v
a ← n ↑ (1 + n) ↓ v
b ← n ↑ (1 + 2 × n) ↓ v
m ← n ↑ (1 + 3 × n) ↓ v
q ← n ↑ (1 + 4 × n) ↓ v
s ← (1 + 5 × n) ↓ v
d ← ⟨n: n, keys: a, data: b, x: x, locations: m, probes: q⟩
⎕ std.io.console.Print Count (n ↑ s)
⎕ std.io.console.Print Rise (n ↑ s)
⎕ std.io.console.Print Weighted 4‿n ⍴ s
⎕ std.io.console.Print Weighted n‿4 ⍴ s
⎕ std.io.console.Print Top d
⎕ std.io.console.Print Combine d
⎕ std.io.console.Print Revenue d
⎕ std.io.console.Print Sorted d
⎕ std.io.console.Print Place d
⎕ std.io.console.Print Price d
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Count  prefix threshold count", "Rise  largest prefix rise", "Weighted  transposed weighted sum",
		"Combine  two ordered runs with periodic weights", "Sorted  frequency order with periodic weights", "Place  compact permuted output with periodic weights",
		"Revenue  dense prefix over sorted keys", "Top  maximum of bucket sums", "Price  checked indexed sum after permutation")
	exes := []string{env.build(t, src, "indexed"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "original", "--no-opt")}
	rng := rand.New(rand.NewSource(453))
	for _, n := range []int{1, 2, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33, 64, 67, 103, 127, 128, 129, 143, 257, 512} {
		x, keys, other, probes, s := make([]int, n), make([]int, n), make([]int, n), make([]int, n), make([]int, 4*n)
		order := rng.Perm(n)
		for i := range s {
			s[i] = rng.Intn(161) - 80
			if n == 32 {
				s[i] = -1
			}
		}
		for i := range x {
			x[i] = rng.Intn(100)
			keys[i], other[i] = rng.Intn(2*n), rng.Intn(2*n)
			probes[i] = rng.Intn(n)
			switch n {
			case 67:
				x[i] -= 90
			case 127:
				x[i] = 254
			case 128:
				// Adjacent equal keys cross all pack boundaries.
				x[i], keys[i], other[i] = 255, 7, 7
			case 129:
				// Every pair changes, including the first tail item.
				x[i], keys[i], other[i] = i%17, i, 2*i
			case 143:
				x[i] = 1 + rng.Intn(911)
			}
		}
		if n == 17 {
			keys[n-1] = 4096
		}
		slices.Sort(keys)
		slices.Sort(other)
		placed := make([]int, n)
		groups := map[int]int{}
		total, smallest, best, count, query, price := 0, 0, 0, 0, 0, 0
		top := -1000000
		for i, k := range keys {
			placed[order[i]] = x[i]
			groups[k] += x[i]
			total += s[i]
			if total > 7 {
				count++
			}
			smallest = min(smallest, total)
			best = max(best, total-smallest)
			for _, p := range probes {
				if p <= k && k < p+5 {
					query += x[i]
				}
			}
		}
		for _, k := range groups {
			top = max(top, k)
		}
		for _, p := range probes {
			price += placed[p]
		}
		weighted := func(xs []int, m, bias int) int {
			var result int
			for i, k := range xs {
				result += k * (i%m + bias)
			}
			return result
		}
		transpose := func(rows, cols int) int {
			var t []int
			for c := 0; c < cols; c++ {
				for r := 0; r < rows; r++ {
					t = append(t, s[r*cols+c])
				}
			}
			return weighted(t, 4, 2)
		}
		both := append(slices.Clone(keys), other...)
		sorted := slices.Clone(x)
		slices.Sort(both)
		slices.Sort(sorted)
		var row strings.Builder
		fmt.Fprint(&row, n)
		for _, array := range [][]int{x, keys, other, order, probes, s} {
			for _, k := range array {
				fmt.Fprintf(&row, " %d", k)
			}
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d\n%d\n%d\n%d\n%d\n%d\n%d", count, best, transpose(4, n), transpose(n, 4), top,
			weighted(both, 8, 3), query, weighted(sorted, 3, 1), weighted(placed, 8, 2), price)
		for _, exe := range exes {
			env.success(t, exe, row.String()+"\n", want)
		}
	}
	compareFaults(t, indexedExamples+`
Fail "0" ← Place ⟨n: 2, x: 1i32‿2i32, locations: 1i32‿1i32⟩
Fail "1" ← Price ⟨x: 4i32‿8i32, locations: 0i32‿0i32, probes: [0i32]⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Fail env.argv[0]
`, 2, "repeated destination")
	compareFaults(t, indexedExamples+`
Fail "0" ← Count 2147483647i32‿1i32‿¯1i32‿0i32‿0i32‿0i32‿0i32‿0i32
Fail "1" ← Rise ¯2i32‿2147483647i32‿2i32‿0i32‿0i32‿0i32‿0i32‿0i32
Fail "2" ← Price ⟨x: [2147483647i32], locations: [0i32], probes: 0i32‿0i32⟩
Fail "3" ← Top ⟨keys: 1i32‿1i32, x: 2147483647i32‿1i32⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Fail env.argv[0]
`, 4, "overflow")
}
