package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Apply the equations one step at a time, independently of the
// compiler's polynomial simplification and common rotation.
func cyclicTruth(x []bool, steps int, invert bool, shifts ...int) int {
	for ; steps > 0; steps-- {
		next := make([]bool, len(x))
		for i := range x {
			next[i] = invert
			for _, d := range shifts {
				j := (i + d%len(x) + len(x)) % len(x)
				next[i] = next[i] != x[j]
			}
		}
		x = next
	}
	n := 0
	for _, v := range x {
		if v {
			n++
		}
	}
	return n
}

func TestCyclicCounts(t *testing.T) {
	env := installed(t)
	src := env.write(t, `Count x ←
    Evolve b ← (1 ⌽ b) ⊻ ¯1 ⌽ b
    ≢ ⍸ Evolve⍣24 x ≠ 0i32
Mix x ←
    Advance b ← ¬ b ⊻ (2 ⌽ b) ⊻ ¯5 ⌽ b
    ≢ ⍸ Advance⍣5 3i32 = x
Slide x ←
    Next b ← ¯7 ⌽ b
    ≢ ⍸ Next⍣13 ¯1i32 ≠ x
Mirror x ←
    Move b ← b ⊻ 7 ⌽ b
    ≢ ⍸ Move⍣32 x
Cancel x ←
    Both b ← (1 ⌽ 2 ⌽ b) = 3 ⌽ b
    ≢ ⍸ Both⍣4 x
Flags x ←
    Spread b ← b ⊻ (16 ⌽ b) ⊻ 32 ⌽ b
    ≢ ⍸ Spread⍣2 x
Uneven x ←
    Switch b ← ¬ b ⊻ (8 ⌽ b) ⊻ (11 ⌽ b) ⊻ 19 ⌽ b
    ≢ ⍸ Switch⍣1 x = 3i32
Other x ←
    Run b ← (3 ⌽ b) ∨ b
    ≢ ⍸ Run⍣2 x
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Count v
⎕ std.io.console.Print Mix v
⎕ std.io.console.Print Slide v
⎕ std.io.console.Print Mirror v = 3i32
⎕ std.io.console.Print Cancel v = 0i32
⎕ std.io.console.Print Other v ≠ 0i32
⎕ std.io.console.Print Flags v = 3i32
⎕ std.io.console.Print Uneven v
`)
	for mode, flags := range cpuModes {
		plan := env.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
		if mode == len(cpuModes)-1 {
			excludeText(t, plan, "hp_try_cyclic_count")
		} else {
			checkPlan(t, plan, exactly(7, " = hp_try_cyclic_count "), contains("cyclic parity 24 steps, 4 translations"))
			excludeText(t, plan, "Other  cyclic parity")
		}
		if mode < 2 && strings.Contains(plan, "AVX2=1") {
			requireText(t, plan, "shared rotations=3 distance=16", "shared rotations=2 distance=32", "shared rotations=2 distance=8")
		} else {
			excludeText(t, plan, "shared rotations=")
		}
		exe := env.build(t, src, fmt.Sprintf("ring%d", mode), flags...)
		r := rand.New(rand.NewSource(396))
		for _, n := range []int{0, 1, 2, 3, 7, 8, 15, 16, 31, 32, 33, 34, 35, 36, 48, 49, 56, 63, 64, 65, 79, 80, 81, 112, 127, 128, 129, 224, 255, 256, 257, 511, 1023, 32769} {
			var row strings.Builder
			a, b, c := make([]bool, n), make([]bool, n), make([]bool, n)
			for i := range a {
				v := r.Intn(5) - 1
				fmt.Fprintf(&row, "%d ", v)
				a[i], b[i], c[i] = v != 0, v == 3, v != -1
			}
			other := 0
			for i := range a {
				if a[i] || a[(i+3)%n] || a[(i+6)%n] {
					other++
				}
			}
			want := fmt.Sprintf("%d\n%d\n%d\n%d\n%d\n%d\n%d\n%d",
				cyclicTruth(a, 24, false, 1, -1), cyclicTruth(b, 5, true, 0, 2, -5),
				cyclicTruth(c, 13, false, -7), cyclicTruth(b, 32, false, 0, 7), n, other,
				cyclicTruth(b, 2, false, 0, 16, 32), cyclicTruth(b, 1, true, 0, 8, 11, 19))
			env.success(t, exe, row.String()+"\n", want)
		}
	}
}
