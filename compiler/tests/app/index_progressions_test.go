package app

import (
	"fmt"
	"math/big"
	"strings"
	"testing"
)

func TestIndexProgressions(t *testing.T) {
	var body strings.Builder
	count := 0
	for _, n := range []int64{0, 1, 2, 3, 7, 63, 64, 65, 257, 1000, 8125} {
		var sum, squares, cubes, mixed int64
		fourth := new(big.Int)
		for i := int64(0); i < n; i++ {
			sum += i
			squares += i * i
			cubes += i * i * i
			mixed += (7 - i) * (i*i + 4)
			quartic := i * i * i * i
			fourth.Add(fourth, big.NewInt(quartic))
		}
		fmt.Fprintf(&body, `
⎕ std.io.console.Print (∑ ⍳ %[1]d) ≡ %[2]d
x%[1]d ← ⍳ %[1]d
⎕ std.io.console.Print (x%[1]d ∑ x%[1]d) ≡ %[3]d
y%[1]d ← ⍳ %[1]d
⎕ std.io.console.Print (y%[1]d ∑ y%[1]d × y%[1]d) ≡ %[4]d
z%[1]d ← ⍳ %[1]d
⎕ std.io.console.Print ((7 - z%[1]d) ∑ 4 + z%[1]d × z%[1]d) ≡ %[5]s
⎕ std.io.console.Print (∑ (⍳ %[1]d) ⋆ 4) ≡ %[6]s
p%[1]d ← (i32 ⍕ ⍳ %[1]d).packed
⎕ std.io.console.Print (∑ p%[1]d) ≡ %[2]d
⎕ std.io.console.Print (p%[1]d ∑ p%[1]d) ≡ %[3]d
⎕ std.io.console.Print (≢ p%[1]d) ≡ %[1]d
`, n, sum, squares, cubes, productLiteral(big.NewInt(mixed)), fourth.String())
		count += 8
	}
	body.WriteString(`
source ← ⍳ 95
a ← (i32 ⍕ source).packed
⎕ std.io.console.Print source[¯1] ≡ 94
⎕ std.io.console.Print (⊥ a) ≡ ⍳ 95
⎕ std.io.console.Print (∑ a[9…75]) ≡ 2739
⎕ std.io.console.Print (i32 ⍕ ⍳ ℤ) ≡ (i32 ⍕ ℤ[·])
⎕ std.io.console.Print (u8 ⍕ ⍳ 257).mismatch ≡ 256
⎕ std.io.console.Print (∑ (⍳ 99) ÷ 3) ≡ 1617r1
`)
	listing := verifyCells(t, body.String(), count+6)
	requireText(t, listing, "hp_range_sum", "hp_sample_sum", "hp_virtual_represent", "i32 index progression")
	compareFaults(t, `
Try i ←
    i ≡ "0" : i32 ⍕ ⍳ ¯1
    i ≡ "1" : ∑ ⍳ 1‿3
    i ≡ "2" : (⍳ 100) ∑ ⍳ 99
    ∑ ⍳ 3r2
⎕ Main env ⇐
    ⎕ std.io.console.Print Try env.argv[0]
`, 4, "program.hap")
}
