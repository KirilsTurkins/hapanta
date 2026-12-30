package app

import (
	"fmt"
	"strings"
	"testing"
)

// Several independent callers use the same scalar helpers. Exercise
// overlapping guards, including a Boolean left operand at node zero.
func TestWordHelpers(t *testing.T) {
	env := installed(t)
	src := env.write(t, `v∷u8 Pick w∷u8 ←
    w = 3u8 : 9u8
    v = 2u8 : w
    w < 7u8 : v ∧∵ 3u8
    0u8
v∷u8 Advance w∷u8 ← (v Pick w) ∨∵ 2u8
Inside t∷i32 ← (t ≥ 1i32) ∧ t ≤ 3i32
Weight t∷i32 ←
    Inside t : ¯99i32
    t < 2i32 : 101i32
    t
Score t∷i32 ← 1i32 + Weight t
v∷flag Omit w∷flag ←
    v : false
    w : true
    false
v∷flag Hold w∷flag ← ¬ v Omit w
Guarded w∷u8 ←
    w = 255u8 : 0u8
    1u8 + w
v∷u8 Safe w∷u8 ← v ⊻∵ Guarded w
x ← ⎕ std.io.console.ReadI32 ⟨⟩
b ← (u8 ⍕ x).packed
⎕ std.io.console.Print ⊥ 2u8 Advance/ b
⎕ std.io.console.Print +/ Score x
⎕ std.io.console.Print false Hold/ x < 5i32
⎕ std.io.console.Print ⊥ 0u8 Safe/ b
`)
	values := []int{2, 3, 7, 3, 255, 1, 6, 0, 9, 3, 10, 8, 7}
	for i := 0; i < 256; i++ {
		values = append(values, (37*i)%256)
	}
	var row strings.Builder
	state, score, safe := 2, 0, 0
	hold := false
	for _, x := range values {
		fmt.Fprintf(&row, "%d ", x)
		switch {
		case x == 3:
			state = 9
		case state == 2:
			state = x
		case x >= 7:
			state = 0
		default:
			state &= 3
		}
		state |= 2
		if x > 0 && x <= 3 {
			score += -98
		} else if x < 2 {
			score += 102
		} else {
			score += x + 1
		}
		hold = hold || x >= 5
		safe ^= (x + 1) % 256
	}
	for i, flags := range cpuModes {
		plan := env.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
		if i < len(cpuModes)-1 {
			requireText(t, plan, "fold with Advance", "fold with Hold", "Score  independent fixed-width cells", "transition rows=")
			excludeText(t, plan, "fold with Safe")
		}
		exe := env.build(t, src, fmt.Sprintf("helpers%d", i), flags...)
		env.success(t, exe, row.String()+"\n", fmt.Sprintf("%d\n%d\n%t\n%d", state, score, hold, safe))
	}
}
