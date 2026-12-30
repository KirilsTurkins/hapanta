package app

import "testing"

func TestSingleRound(t *testing.T) {
	ir := verifyCells(t, `
Total ← ∑
x ← 16777216f32‿1f32‿¯16777216f32
⎕ std.io.console.Print (∑ x) ≡ 1f32
⎕ std.io.console.Print (+/ x) ≡ 0f32
⎕ std.io.console.Print (x Total 1f32‿1f32‿1f32) ≡ 1f32
⎕ std.io.console.Print (x +.× 1f32‿1f32‿1f32) ≡ 0f32
⎕ std.io.console.Print (∑ [1f64‿2f64 ⋄ 3f64‿4f64]) ≡ 4f64‿6f64
a ← [1f32‿3f32 ⋄ 5f32‿2f32]@[r,k]
b ← [0f32‿5f32 ⋄ 2f32‿4f32]@[k,c]
⎕ std.io.console.Print (a ∑ b) ≡ [6f32‿17f32 ⋄ 4f32‿33f32]@[r,c]
⎕ std.io.console.Print (f32[r:7,k:0] ∑ f32[k:0,c:1]) ≡ f32[r:7,c:1]
⎕ std.io.console.Print (∑ f64[·,3]) ≡ f64[3]
⎕ std.io.console.Print (∑ (0 ↑ x)) ≡ 0f32
⎕ std.io.console.Print ((0 ↑ x) ∑ (0 ↑ x)) ≡ 0f32
⎕ std.io.console.Print (∑ 255u8‿255u8) ≡ 510
⎕ std.io.console.Print (127i8‿127i8 ∑ 127i8‿127i8) ≡ 32258
⎕ std.io.console.Print (∑ i64[·]) ≡ ℤ
⎕ std.io.console.Print (2‿3 ∑ 1r3‿2r3) ≡ 8r3
⎕ std.io.console.Print (∑ 1r2‿3r4) ≡ 5r4
⎕ std.io.console.Print (∑ 1 ↓ [7f32] , x) ≡ 1f32
⎕ std.io.console.Print (∑ ¯0f64‿¯0f64) ≡ ¯0f64
⎕ std.io.console.Print (∑ ¯0f64‿0f64) ≡ 0f64
`, 18)
	requireText(t, ir, "hp_single_round")
	compareFaults(t, `
Try i ←
    i ≡ "0" : 1f64‿2f64 ∑ [1f64]
    i ≡ "1" : ([3f64]@[a]) ∑ ([4f64]@[b])
    i ≡ "2" : ∑ 1f64
    i ≡ "3" : [1f32] ∑ [2f64]
    ∑ true‿false
⎕ Main env ⇐
    ⎕ std.io.console.Print Try env.argv[0]
`, 5, "program.hap")
}
