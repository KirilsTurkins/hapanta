package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const unitFrontier = `a Distance b ←
    n ← ≢ b
    origin ← ⍳ 1 + n
    scores Step token ←
        changes ← {⍵ × 0}⌾_[⍸ token = b] ([n] ▽ [1])
        direct ← (¯1 ↓ scores) + changes
        candidates ← [scores[0] + 1] , (1 + 1 ↓ scores) ⌊ direct
        (⌊\ candidates - origin) + origin
    last ← origin Step/ a
    last[n]
`

// Compute actual cell costs. Do not share bit encodings, equality
// tables, carries or an implementation of prefix minima with the compiler.
func minimumCost(a, b []int, mismatch int) int {
	row := make([]int, len(b)+1)
	for i := range row {
		row[i] = i
	}
	for _, x := range a {
		diagonal := row[0]
		row[0]++
		for j, y := range b {
			penalty := mismatch
			if x == y {
				penalty = 0
			}
			above := row[j+1]
			row[j+1] = min(above+1, row[j]+1, diagonal+penalty)
			diagonal = above
		}
	}
	return row[len(b)]
}

func TestFrontier(t *testing.T) {
	env := installed(t)
	input := `x ← ⎕ std.io.console.ReadI32 ⟨⟩
y ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print x Distance y
`
	src := env.write(t, unitFrontier+input)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "hp_try_frontier", "bit-parallel minimum-cost frontier")
	requireText(t, plan, "hp_fold ", "hp_scan_min")
	exe := env.build(t, src, "front")
	ref := env.build(t, src, "ordinary", "--no-opt")
	rng := rand.New(rand.NewSource(1725))
	tokens := func(n, kind int) []int {
		result := make([]int, n)
		for i := range result {
			switch kind {
			case 0:
				result[i] = rng.Intn(8)
			case 1:
				result[i] = rng.Intn(425) - 200
			case 2:
				result[i] = i % 2
			case 3:
				result[i] = int(rng.Int31())
			}
		}
		return result
	}
	line := func(v []int) string { return strings.Trim(fmt.Sprint(v), "[]") + "\n" }
	check := func(a, b []int, ordinary bool) {
		t.Helper()
		data := line(a) + line(b)
		want := strconv.Itoa(minimumCost(a, b, 1))
		env.success(t, exe, data, want)
		if ordinary {
			env.success(t, ref, data, want)
		}
	}
	for j, n := range []int{0, 1, 2, 17, 31, 32, 63, 64, 65, 66, 100, 127, 128, 129, 191, 192, 193, 255, 256, 257, 513, 785} {
		a, b := tokens(n, j%2), tokens(n+7, j%2)
		check(a, b, n <= 129)
		check(b, a, false)
		c := tokens(n, 2)
		check(c, c, false)
		d := tokens(n, 4)
		check(d, c, false)
		if n > 62 {
			d[0] = 1
			d[n-1] = 1
			d[n/2] = -1
			check(d, c, false)
		}
	}
	check(tokens(264, 3), tokens(323, 3), false)
	check([]int{-2147483648, 2147483647}, []int{2147483647, -2147483648}, true)
	check([]int{1, 2}, nil, true)

	// The chosen equation is also valid for character and byte words.
	verifyCells(t, unitFrontier+`⎕ std.io.console.Print 3 = b"kitten" Distance b"sitting"
⎕ std.io.console.Print 1 = (char ⊥ "λ🌙a") Distance (char ⊥ "λ🌙b")
⎕ std.io.console.Print 0 = (char ⊥ "🔷") Distance (char ⊥ "🔷")
`, 3)
	weighted := env.write(t, strings.Replace(unitFrontier, "▽ [1]", "▽ [2]", 1)+input)
	excludeText(t, env.compiler(t, "explain", weighted, "--ir"), "hp_try_frontier")
	env.success(t, env.build(t, weighted, "weighted"), "1 2 3\n1 5 3\n", "2")
}
