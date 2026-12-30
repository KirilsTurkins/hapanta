package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestByteObservations(t *testing.T) {
	env := installed(t)
	var body strings.Builder
	body.WriteString(`
Price d ←
    x ← d.raw ∷ u8[·]
    specials ← x ∊ 8u8‿9u8‿12u8‿22u8
    delimiters ← x ∊ 71u8‿72u8
    rare ← (x < 19u8) ∧ ¬ specials
    d.fixed + (3 × ≢ ⍸ delimiters ∨ specials) + 7 × ≢ ⍸ rare
Other d ←
    x ← d.raw ∷ u8[·]
    v ← x ∊ 1u8‿17u8‿100u8‿254u8‿190u8‿123u8
    (≢ ⍸ 45u8 < x) + 20 × ≢ ⍸ v
Budget d ←
    samples ← d.data ∷ i32[·]
    changes ← (1 ↓ samples) ≠ ¯1 ↓ samples
    positions ← [0] , (1 + ⍸ changes) , [d.n]
    sizes ← (1 ↓ positions) - ¯1 ↓ positions
    5 × +/ ⌈ sizes ÷ 17
`)
	widths := []int{1, 2, 3, 4, 8}
	for _, width := range widths {
		fmt.Fprintf(&body, `
Decode%d input ←
    raw ← input.raw ∷ u8[·]
    words ← input.count‿%d ⍴ raw - 48u8
    Value item∷u8[·] ← 10 ⊥ item
    +/ Value⍤1 words
`, width, width)
	}
	body.WriteString(`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
codes ← (u8 ⍕ n ↑ 1 ↓ v).packed
samples ← n ↑ (1 + n) ↓ v
digits ← (u8 ⍕ (1 + 2 × n) ↓ v).packed
⎕ std.io.console.Print Price ⟨raw: codes, fixed: 7⟩
⎕ std.io.console.Print Other ⟨raw: codes⟩
⎕ std.io.console.Print Budget ⟨data: samples, n: n⟩
`)
	for _, width := range widths {
		fmt.Fprintf(&body, "⎕ std.io.console.Print Decode%d ⟨raw: ((%d × n) ↑ digits), count: n⟩\n", width, width)
	}
	src := env.write(t, body.String())
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Price  byte weight sum", "Other  byte weight sum", "Budget  bounded run count")
	for _, width := range widths {
		requireText(t, plan, fmt.Sprintf("Decode%d  positional digit sum", width))
	}
	exes := []string{env.build(t, src, "observer"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "original", "--no-opt")}
	rng := rand.New(rand.NewSource(45))
	for _, n := range []int{1, 4, 7, 8, 9, 16, 17, 18, 31, 32, 33, 63, 64, 65, 123, 256, 277, 1005} {
		var fields strings.Builder
		fmt.Fprint(&fields, n)
		price, other := 7, 0
		for i := 0; i < n; i++ {
			k := (i + 41*n) % 256
			fmt.Fprintf(&fields, " %d", k)
			switch k {
			case 8, 9, 12, 22, 71, 72:
				price += 3
			default:
				if k < 19 {
					price += 7
				}
			}
			if k > 45 {
				other++
			}
			switch k {
			case 1, 17, 100, 254, 190, 123:
				other += 20
			}
		}
		packets := 0
		current := 0
		for i := 0; i < n; {
			run := 1 + rng.Intn(51)
			if n < 20 {
				run = n
			}
			if n%4 == 0 {
				run = 1
			}
			if run > n-i {
				run = n - i
			}
			packets += (run + 16) / 17
			current = 1 - current
			for j := 0; j < run; j++ {
				fmt.Fprintf(&fields, " %d", current)
			}
			i += run
		}
		digits := make([]int, 8*n)
		for i := range digits {
			digits[i] = rng.Intn(10)
			if n == 123 {
				digits[i] = 9
			}
			fmt.Fprintf(&fields, " %d", digits[i]+48)
		}
		want := fmt.Sprintf("%d\n%d\n%d", price, other, packets*5)
		for _, w := range widths {
			var total int64
			for i := 0; i < n; i++ {
				var val int64
				for _, d := range digits[w*i : w*(i+1)] {
					val = val*10 + int64(d)
				}
				total += val
			}
			want += fmt.Sprintf("\n%d", total)
		}
		for _, exe := range exes {
			env.success(t, exe, fields.String()+"\n", want)
		}
	}
	compareFaults(t, `
Read x ←
    raw ← x.data ∷ u8[·]
    fields ← x.rows‿4 ⍴ raw - 48u8
    Value d∷u8[·] ← 10 ⊥ d
    +/ Value⍤1 fields
Bad "0" ← 58u8
Bad "1" ← 255u8
⎕ Main env ⇐
    raw ← ([35] ▽ [55u8]) , [Bad env.argv[0]]
    ⎕ std.io.console.Print Read ⟨data: raw, rows: 9⟩
`, 2, "digit outside its radix")
}
