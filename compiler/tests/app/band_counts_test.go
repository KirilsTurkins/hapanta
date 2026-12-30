package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const bandEquations = `
Encoded d ←
    x ← d.x ∷ i32[·]
    change ← x - [0i32] , ¯1 ↓ x
    twice ← 2i32 × change
    code ← twice ⌈ ¯1i32 - twice
    (≢ ⍸ code ≥ 128i32) + 3 × ≢ ⍸ code < 16384i32

Nearby d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    gap ← y - x
    error ← ∣ (3i32 × gap) - 11i32
    within ← (gap ≥ ¯8i32) ∧ gap < 16i32
    (≢ ⍸ error ≤ 13i32) + 3 × ≢ ⍸ within

Between d ←
    x ← d.x ∷ i32[·]
    outside ← (x < 7i32) ∨ x ≥ 25i32
    (≢ ⍸ outside) + 2 × ≢ ⍸ x = 25i32

Tails d ←
    x ← d.x ∷ i32[·]
    gap ← x - [0i32] , ¯1 ↓ x
    aa ← (gap ≥ ¯32767i32) ∧ gap ≤ 32766i32
    ab ← gap ≠ ¯1i32
    ac ← (gap < 1i32) ∨ gap > 5i32
    ad ← (gap ≥ ¯21i32) ∧ gap < 27i32
    (≢ ⍸ aa) + (≢ ⍸ ab) + (≢ ⍸ ac) + ≢ ⍸ ad

Project v ← (i32 ⍕ (i64 ⍕ v).packed).packed
`

func TestBandCounts(t *testing.T) {
	env := installed(t)
	src := env.write(t, bandEquations+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
d ← ⟨x: 1 ↓ Project v, y: Project ⌽ 1 ↓ v⟩
⎕ std.io.console.Print Encoded d
⎕ std.io.console.Print Nearby d
⎕ std.io.console.Print Between d
⎕ std.io.console.Print Tails d
`)
	plan := env.compiler(t, "explain", src, "--max256")
	if strings.Contains(plan, "AVX2=1") {
		checkPlan(t, plan, exactly(4, "interval preimage"))
	}
	fast := env.build(t, src, "bands", "--max256")
	reference := env.build(t, src, "reference", "--no-opt")
	rng := rand.New(rand.NewSource(711))
	sizes := []int{1, 7, 8, 15, 16, 63, 64, 65, 78, 79, 112, 127, 128, 129, 257, 511, 1031, 4099, 65553}
	for i := range 32 {
		sizes = append(sizes, 80+i)
	}
	flag := func(ok bool) int {
		if ok {
			return 1
		}
		return 0
	}
	for _, n := range sizes {
		edge := []int{0, 63, 127, 63, 8255, 63, 8254, 61, 7, 24, 25, 26, 0, 32766, 65533, 32766, 0, 32768, 0, 1048575, 0, 1, 2, 3, 33, 12}
		xs := make([]int, n)
		var input strings.Builder
		// Every call uses a slice. An out-of-range value just before it
		// must never become the initial predecessor of a first difference.
		fmt.Fprint(&input, "5163 ")
		for i := range xs {
			x := rng.Intn(80)
			if i%7 == 3 {
				x = rng.Intn(200001)
			}
			if i < len(edge) {
				x = edge[i]
			}
			if n == 511 || n == 257 {
				x -= 40000
			}
			xs[i] = x
			fmt.Fprintf(&input, "%d ", x)
		}
		var previous, count, near, between, tails int
		for i, x := range xs {
			change := x - previous
			twice := 2 * change
			code := max(twice, -1-twice)
			count += flag(code >= 128) + 3*flag(code < 16384)
			gap := xs[n-1-i] - x
			v := 3*gap - 11
			near += flag(v >= -13 && v <= 13) + 3*flag(-8 <= gap && gap < 16)
			between += flag(x < 7 || x >= 25) + 2*flag(x == 25)
			tails += flag(-32767 <= change && change <= 32766) + flag(change != -1) + flag(change < 1 || change > 5) + flag(-21 <= change && change < 27)
			previous = x
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d", count, near, between, tails)
		for _, exe := range []string{fast, reference} {
			env.success(t, exe, input.String()+"\n", want)
		}
	}
}

func TestBandFaults(t *testing.T) {
	compareFaults(t, bandEquations+`
Tail id ←
    id ≡ "0" : 10i32‿2147483647i32
    id ≡ "1" : 1i32‿¯2147483648i32
    0i32‿¯1073741825i32
⎕ Main env ⇐
    x ← ([103] std.array.Fill 3i32) , Tail env.argv[0]
    value ← Encoded ⟨x: Project x⟩
    print ← ⎕ std.io.console.Print value
    0
`, 3, "overflow")
}
