package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const powers = `
Orbit d ←
    table ← d.table ∷ i32[·]
    Next i∷i32 ← table[i]
    seed ← d.seed ∷ i32
    Next⍣(d.count) seed
`

func TestFunctionalPowers(t *testing.T) {
	env := installed(t)
	src := env.write(t, powers+`
cells ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Orbit ⟨table: 2 ↓ cells, count: ⊥ cells[0], seed: cells[1]⟩
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "successor.power", "functional power with cycle detection")
	bins := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	test := func(column []int, seed, count, want int) {
		t.Helper()
		var data strings.Builder
		fmt.Fprint(&data, count, " ", seed)
		for _, x := range column {
			fmt.Fprint(&data, " ", x)
		}
		data.WriteByte('\n')
		selected := bins
		if count > 300 {
			selected = bins[:2]
		}
		for _, exe := range selected {
			env.success(t, exe, data.String(), strconv.Itoa(want))
		}
	}
	test(nil, 6, 0, 6)
	test([]int{1, 2, 3, 2000}, 0, 4, 2000)
	test([]int{1, 0, 800}, 0, 100, 0)
	// A transient prefix enters a small cycle. The repeated value
	// need not be the seed. Compare a long power without a long test.
	test([]int{1, 2, 3, 4, 2, 2}, 0, 50000000, 2+(50000000-2)%3)
	// Reach a low label exactly halfway, with one more hop, or
	// with one less. Every path from that label has a distinct end.
	for landmark := range 8 {
		column := make([]int, 192)
		for j := range column {
			column[j] = (j + 1) % len(column)
		}
		column[151] = landmark
		for _, steps := range []int{103, 104, 105} {
			test(column, 100, steps, landmark+steps-52)
		}
	}
	// The requested component is valid. An invalid successor in a
	// spare stream must force checked evaluation without a new fault.
	links := make([]int, 257)
	links[1], links[19], links[20] = -1, 20, 19
	test(links, 19, 255, 20)
	// Many visits to the same small set, including a nontrivial tail.
	for j := range links {
		links[j] = (j + 1) % 5
	}
	test(links, 0, 382, 2)
	rng := rand.New(rand.NewSource(777))
	for _, n := range []int{1, 2, 15, 16, 17, 31, 32, 33, 127, 128, 129, 275, 4095, 4096, 4097, 4103, 4112, 11993, 16384, 16385, 65536, 65537} {
		column := make([]int, n)
		perm := rng.Perm(n)
		for i, k := range perm {
			column[k] = perm[(i+1)%n]
		}
		count := n * 5 / 8
		test(column, perm[0], count, perm[count%n])
		if n >= 4096 && n <= 16385 {
			for _, steps := range []int{2 * n, 2*n + 1, 2*n + 97} {
				test(column, perm[0], steps, perm[steps%n])
			}
		}
		// Also check a nonpermutation with duplicated successors.
		for i := range column {
			column[i] = rng.Intn(n)
		}
		seed := rng.Intn(n)
		end := seed
		for range count + 1 {
			end = column[end]
		}
		test(column, seed, count+1, end)
	}
	// Keep the exponent out of the input allocation. Its entire width
	// proves closure for the column and says less about a shorter view.
	closed := source(t, powers+`
cells ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Orbit ⟨table: cells, count: 8199, seed: 3i32⟩
⎕ std.io.console.Print Orbit ⟨table: 256 ↑ cells, count: 100, seed: 155i32⟩
`)
	var consecutive strings.Builder
	for i := 1; i <= 4096; i++ {
		fmt.Fprintf(&consecutive, "%d ", i%4096)
	}
	env.success(t, env.build(t, closed, "closed"), consecutive.String()+"\n", "10\n255")
	compareFaults(t, powers+`
Seed "0" ← 4i32
Seed "1" ← 0i32
⎕ Main env ⇐
    seed ← Seed env.argv[0]
    ⎕ std.io.console.Print Orbit ⟨table: 1i32‿2i32‿4i32, count: 15, seed: seed⟩
`, 2, "index")
}
