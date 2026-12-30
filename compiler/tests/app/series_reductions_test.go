package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const seriesReductions = `
Primes n ←
    row Strike i ←
        ¬ row[i] : row
        count ← 1 + (⌊ n ÷ i) - i
        hits ← i × i + ⍳ count
        {false ∧ ⍵}⌾_[hits] row
    flags ← 2 ≤ ⍳ n + 1
    ≢ ⍸ flags Strike/ 2 + ⍳ (ℤ ⍕ ⌊ √ (f64 ⍕ n).packed).packed - 1
Choose d ←
    row Offer i ←
        w ← ⊥ d.widths[i]
        candidate ← ([w] ▽ [0i32]) , d.points[i] + (0 - w) ↓ row
        row ⌈ candidate
    final ← ([53] ▽ [0i32]) Offer/ ⍳ d.n
    final[41]
Paths d ←
    next ← d.next ∷ i32[·,·]
    cost ← d.cost ∷ i32[·,·]
    Tick v∷i32[·] ←
        prior ← (⍴ next) ⍴ v[, next]
        v ⌊ ⌊/@1 cost + prior
    +/ Tick⍣3 d.seed
Total d ←
    a ← d.left ∷ f64[·]
    b ← d.right ∷ f64[·]
    (ℤ ⍕ +/ a × b).packed
`

// Exercise a fixed point, partial tiles and distance vectors on both
// sides of a typical L1 size. The graph and sums are computed here
// independently from the generated program.
func TestMinPlusRows(t *testing.T) {
	env := installed(t)
	src := env.write(t, seriesReductions+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
edges ← n‿4 ⍴ (4 × n) ↑ 1 ↓ v
weights ← n‿4 ⍴ (4 × n) ↑ (1 + 4 × n) ↓ v
seed ← (1 + 8 × n) ↓ v
first ← Paths ⟨next: edges, cost: weights, seed: seed⟩
⎕ std.io.console.Print first
⎕ std.io.console.Print seed[0]
`)
	fast := env.build(t, src, "native")
	checked := env.build(t, src, "checked", "--scalar")
	original := env.build(t, src, "ordinary", "--no-opt")
	rng := rand.New(rand.NewSource(5078))
	for _, n := range []int{8, 31, 40, 255, 512, 8192, 16384, 32768} {
		edges := make([]int, 4*n)
		weights := make([]int, 4*n)
		seed := make([]int, n)
		for i := range seed {
			seed[i] = rng.Intn(10000)
		}
		for e := range edges {
			edges[e] = rng.Intn(n)
			weights[e] = rng.Intn(431)
			if n == 8 {
				edges[e] = e / 4
			}
			if n == 40 {
				weights[e] -= 343
			}
		}
		var input strings.Builder
		fmt.Fprint(&input, n)
		for _, list := range [][]int{edges, weights, seed} {
			for _, x := range list {
				fmt.Fprint(&input, " ", x)
			}
		}
		prev := seed
		for pass := 0; pass < 3; pass++ {
			result := make([]int, n)
			copy(result, prev)
			for e, v := range edges {
				result[e/4] = min(result[e/4], prev[v]+weights[e])
			}
			prev = result
		}
		total := 0
		for _, v := range prev {
			total += v
		}
		want := fmt.Sprintf("%d\n%d", total, seed[0])
		for _, exe := range []string{fast, checked, original} {
			env.success(t, exe, input.String()+"\n", want)
		}
	}
}

func TestSeriesReductions(t *testing.T) {
	env := installed(t)
	src := env.write(t, seriesReductions+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
k ← ⊥ v[1]
a ← n ↑ 2 ↓ v
b ← n ↑ (2 + n) ↓ v
s ← n ↑ (2 + 2 × n) ↓ v
e ← n‿k ⍴ (n × k) ↑ (2 + 3 × n) ↓ v
c ← n‿k ⍴ (2 + (3 + k) × n) ↓ v
⎕ std.io.console.Print Primes n
⎕ std.io.console.Print Choose ⟨widths: a, points: b, n: n⟩
⎕ std.io.console.Print Paths ⟨next: e, cost: c, seed: s⟩
⎕ std.io.console.Print Total ⟨left: (f64 ⍕ a).packed, right: (f64 ⍕ b).packed⟩
⎕ std.io.console.Print Total ⟨left: 1.5f64‿2.5f64‿3f64‿1f64, right: 3f64‿1f64‿1f64‿0f64⟩
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Primes  odd multiple elimination", "Choose  descending shifted maximum", "Paths  simultaneous min-plus steps", "Total  integral product bound", "checked min-plus rows, dynamic degree")
	exes := []string{env.build(t, src, "rows"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "unfused", "--no-opt")}
	rng := rand.New(rand.NewSource(2026))
	for _, n := range []int{1, 2, 3, 4, 5, 7, 8, 9, 16, 24, 25, 31, 32, 49, 63, 64, 65, 67, 81, 121, 128, 256, 512} {
		degree := 4
		switch n {
		case 5, 65:
			degree = 1
		case 2, 33:
			degree = 2
		case 24:
			degree = 3
		case 31, 128:
			degree = 7
		case 49:
			degree = 17
		}
		weights, points, seed := make([]int, n), make([]int, n), make([]int, n)
		next, cost := make([]int, n*degree), make([]int, n*degree)
		var product, primes int
		var row [53]int
		for i := range weights {
			p := i + 1
			if p >= 2 {
				prime := true
				for d := 2; d*d <= p; d++ {
					if p%d == 0 {
						prime = false
						break
					}
				}
				if prime {
					primes++
				}
			}
			weights[i], points[i], seed[i] = rng.Intn(54), rng.Intn(320)-100, rng.Intn(200)
			if n == 16 {
				points[i] = 100000
			}
			if n == 32 {
				seed[i] = 6
			}
			if i == 0 {
				weights[i] = 0
				points[i] = 1
			}
			if i == 1 {
				weights[i] = 1
			}
			for j := len(row) - 1; j >= weights[i]; j-- {
				row[j] = max(row[j], row[j-weights[i]]+points[i])
			}
			product += points[i] * weights[i]
		}
		for i := range next {
			next[i], cost[i] = rng.Intn(n), rng.Intn(31)
			if n == 64 || n == 128 || n == 65 {
				cost[i] -= 12
			}
		}
		prior := seed
		for pass := 0; pass < 3; pass++ {
			out := make([]int, n)
			for i, x := range prior {
				for e := i * degree; e < (i+1)*degree; e++ {
					x = min(x, prior[next[e]]+cost[e])
				}
				out[i] = x
			}
			prior = out
		}
		sum := 0
		for _, k := range prior {
			sum += k
		}
		var text strings.Builder
		fmt.Fprint(&text, n, " ", degree)
		for _, values := range [][]int{weights, points, seed, next, cost} {
			for _, x := range values {
				fmt.Fprintf(&text, " %d", x)
			}
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d\n10", primes, row[41], sum, product)
		for _, exe := range exes {
			env.success(t, exe, text.String()+"\n", want)
		}
	}
	compareFaults(t, seriesReductions+`
Fail "0" ← Choose ⟨widths: 0i32‿1i32, points: 2147483647i32‿1i32, n: 2⟩
Fail "1" ← Paths ⟨next: 8‿4 ⍴ ([32] ▽ [0i32]), cost: 8‿4 ⍴ ([32] ▽ [2147483647i32]), seed: [8] ▽ [1i32]⟩
Fail "2" ← Paths ⟨next: 3‿4 ⍴ (4‿4‿4 ▽ 0i32‿1i32‿2i32), cost: 3‿4 ⍴ ([12] ▽ [0i32]), seed: 2147483647i32‿1i32‿¯1i32⟩
Fail "3" ← Paths ⟨next: 2‿1 ⍴ 0i32‿1i32, cost: 2‿1 ⍴ ¯1i32‿0i32, seed: ¯2147483646i32‿0i32⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Fail env.argv[0]
`, 4, "overflow")
	compareFaults(t, seriesReductions+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Paths ⟨next: 8‿4 ⍴ ([32] ▽ [8i32]), cost: 8‿4 ⍴ ([32] ▽ [0i32]), seed: [8] ▽ [1i32]⟩
`, 1, "outside axis")
	compareFaults(t, seriesReductions+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Total ⟨left: [4] ▽ [0f64], right: [4] ▽ [¯1f64]⟩
`, 1, "missing field packed")
}
