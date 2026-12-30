package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestPlanePairs(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
Outside data ←
    a ← data.x ∷ i32[·]
    b ← data.y ∷ i32[·]
    ≢ ⍸ 2500i32 < (b × b) + a × a
Joint data ←
    a ← data.x ∷ i32[·]
    b ← data.y ∷ i32[·]
    (⊥ +/ b) + ((⊥ +/ b × a) - ⊥ +/ a)
Picked data ←
    a ← data.x ∷ i32[·]
    b ← data.y ∷ i32[·]
    +/ b[a < 17i32]
x ← ⎕ std.io.console.ReadI32 ⟨⟩
y ← ⎕ std.io.console.ReadI32 ⟨⟩
d ← ⟨x: x, y: y⟩
⎕ std.io.console.Print Picked d
⎕ std.io.console.Print Joint d
⎕ std.io.console.Print Outside d
`)
	ir := env.compiler(t, "explain", src, "--ir", "--max256")
	if strings.Contains(ir, "AVX2=1") {
		requireText(t, ir, "paired product bounds", "packed sums of squares", "selected magnitude bound")
	}
	fast := env.build(t, src, "packed", "--max256")
	plain := env.build(t, src, "ordinary", "--no-opt")
	rng := rand.New(rand.NewSource(421104))
	for k, n := range []int{8, 9, 13, 16, 24, 31, 32, 33, 39, 40, 41, 63, 64, 65, 191, 256, 721, 4097, 12309} {
		var xs, ys strings.Builder
		var outside, joint, picked int64
		for i := range n {
			x, y := int64(rng.Intn(32)), int64(rng.Intn(143))
			if i == 0 {
				x, y = 30, 40
			}
			if i == n-1 {
				switch k % 5 {
				case 0:
					x, y = 0, 32767
				case 1:
					x, y = 2, 32768
				case 2:
					x, y = 1, -32767
				case 3:
					x, y = 32767, 32767
				}
			}
			fmt.Fprintf(&xs, "%d ", x)
			fmt.Fprintf(&ys, "%d ", y)
			if x*x+y*y > 2500 {
				outside++
			}
			joint += y + y*x - x
			if x < 17 {
				picked += y
			}
		}
		input := xs.String() + "\n" + ys.String() + "\n"
		for _, exe := range []string{fast, plain} {
			env.success(t, exe, input, fmt.Sprintf("%d\n%d\n%d", picked, joint, outside))
		}
	}
	for _, pair := range [][2]int{{0, -2147483648}, {32767, 32767}, {32768, 32768}, {-1, 2147483647}, {30000, -30000}, {0, 2147483647}} {
		in := strings.Repeat(fmt.Sprintf("%d ", pair[0]), 41) + "\n" + strings.Repeat(fmt.Sprintf("%d ", pair[1]), 41) + "\n"
		x, e := env.invoke(t, plain, in, 1)
		got, err := env.invoke(t, fast, in, 1)
		requireText(t, e, "overflow")
		if got != x || err != e {
			t.Fatalf("inputs %v: got %q %q, want %q %q", pair, got, err, x, e)
		}
	}
}

// Products, both margins and a threshold over the same data exercise
// independent accumulator order and the packed-word block boundary.
func TestCompactProducts(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
Observe data ←
    a ← data.first ∷ i32[·]
    b ← data.second ∷ i32[·]
    (⊥ +/ b) + ((⊥ +/ a × b) - ⊥ +/ a)
Masked data ←
    a ← data.first ∷ i32[·]
    b ← data.second ∷ i32[·]
    +/ b[a < 64i32]
Magnitude data ←
    a ← data.first ∷ i32[·]
    b ← data.second ∷ i32[·]
    ≢ ⍸ 10000i32 ≥ (a × a) + b × b
x ← ⎕ std.io.console.ReadI32 ⟨⟩
y ← ⎕ std.io.console.ReadI32 ⟨⟩
d ← ⟨first: x, second: y⟩
⎕ std.io.console.Print Observe d
⎕ std.io.console.Print Masked d
⎕ std.io.console.Print Magnitude d
`)
	bins := []string{env.build(t, src, "packed", "--max256"), env.build(t, src, "host"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(33915))
	lengths := []int{8, 31, 32, 63, 64, 65, 66, 71, 72, 79, 80, 87, 88, 95, 96, 99, 127, 128, 129, 255, 4095, 4096, 4097, 4127, 4159, 4160, 8191, 8192, 8193, 11419, 51217}
	for _, n := range lengths {
		var xs, ys strings.Builder
		var cross, masked, count int64
		for j := 0; j < n; j++ {
			x, y := int64(rng.Intn(128)), int64(rng.Intn(128))
			if n == 4096 || n == 8193 {
				x, y = 127, 127
			}
			if n == 99 && j == 0 {
				y = 128
			}
			if n == 127 && j == n-1 {
				x = -120
			}
			fmt.Fprintf(&xs, "%d ", x)
			fmt.Fprintf(&ys, "%d ", y)
			cross += y + x*y - x
			if x < 64 {
				masked += y
			}
			if x*x+y*y <= 10000 {
				count++
			}
		}
		input := xs.String() + "\n" + ys.String() + "\n"
		for _, exe := range bins {
			env.success(t, exe, input, fmt.Sprintf("%d\n%d\n%d", cross, masked, count))
		}
	}
}
