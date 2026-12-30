package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestConditionalFold(t *testing.T) {
	t.Run("extent-faults", testConditionalExtentFaults)
	env := installed(t)
	src := env.write(t, `
Choose d ←
    s Insert i ←
        d.left[i] < s.limit : s
        ⟨limit: d.right[i], total: s.total + 1⟩
    result ← ⟨limit: 0i32, total: ¯7⟩ Insert/ ⍳ d.length
    (⊥ result.limit) + result.total
Keep d ←
    s Update i ←
        d.left[i] ≤ s.limit : s
        ⟨limit: d.right[i], total: s.total + 1⟩
    result ← ⟨limit: 0i32, total: 0⟩ Update/ ⍳ d.length
    result.total
Count d ←
    s Select i ←
        d.left[i] < s.threshold : s
        ⟨accepted: s.accepted + 1, threshold: d.right[i]⟩
    result ← ⟨threshold: 0i32, accepted: ¯7⟩ Select/ ⍳ d.length
    result.accepted
cells ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ cells[0]
request ← ⟨length: n, left: n ↑ 1 ↓ cells, right: (n + 1) ↓ cells⟩
⎕ std.io.console.Print Choose request
⎕ std.io.console.Print Keep request
⎕ std.io.console.Print Count request
`)
	plan := env.compiler(t, "explain", src, "--ir")
	if n := strings.Count(plan, "bounded conditional updates"); n != 3 {
		t.Fatalf("got %d conditional reductions, want all three\n%s", n, plan)
	}
	if n := strings.Count(plan, "reclaimed loop slots="); n < 2 {
		t.Fatalf("expected register reuse for multiple conditional reductions, got %d\n%s", n, plan)
	}
	if n := strings.Count(plan, "shared extent checks="); n < 2 {
		t.Fatalf("expected shared length guards on multiple conditional reductions, got %d\n%s", n, plan)
	}
	bins := []string{env.build(t, src, "native"), env.build(t, src, "reference", "--no-opt")}
	rng := rand.New(rand.NewSource(492))
	for _, n := range []int{0, 1, 2, 7, 8, 9, 15, 16, 17, 31, 32, 33, 47, 48, 63, 64, 65, 79, 80, 95, 96, 101, 127, 128, 129, 255, 256, 257, 271, 272, 273, 512, 513} {
		xs, ys := make([]int, n), make([]int, n)
		var data strings.Builder
		fmt.Fprint(&data, n)
		limit, total, other, kept := 0, -7, 0, 0
		for i := range xs {
			xs[i], ys[i] = rng.Intn(19)-9, rng.Intn(17)-8
			switch i % 13 {
			case 0:
				xs[i], ys[i] = 0, 2147483647
			case 1:
				xs[i], ys[i] = 2147483647, -2147483648
			case 2:
				xs[i], ys[i] = -2147483648, 0
			}
			if (n == 512 || n == 79 || n == 80) && i < 32 {
				xs[i], ys[i] = -1, 1
			}
			if (n == 513 || n == 95 || n == 96) && i < 32 {
				xs[i], ys[i] = 2*i+1, 2*i+2
			}
			if xs[i] >= limit {
				limit = ys[i]
				total++
			}
			if xs[i] > other {
				other = ys[i]
				kept++
			}
			fmt.Fprint(&data, " ", xs[i])
		}
		for _, k := range ys {
			fmt.Fprint(&data, " ", k)
		}
		data.WriteByte('\n')
		want := fmt.Sprintf("%d\n%d\n%d", limit+total, kept, total)
		for _, bin := range bins {
			env.success(t, bin, data.String(), want)
		}
	}
}

func testConditionalExtentFaults(t *testing.T) {
	compareFaults(t, `Choose d ←
    s Insert i ←
        d.left[i] < s.limit : s
        ⟨limit: d.right[i], total: s.total + 1⟩
    result ← ⟨limit: 0i32, total: ¯7⟩ Insert/ ⍳ d.length
    (⊥ result.limit) + result.total
Length mode ←
    mode ≡ "0" : ¯1
    mode ≡ "1" : 5
    ¯9223372036854775808
⎕ Main env ⇐
    n ← Length env.argv[0]
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Choose ⟨length: n, left: 0i32‿1i32, right: 3i32‿5i32⟩
`, 3, "program.hap")
}
