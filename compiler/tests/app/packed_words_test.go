package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const packedEquations = `
Pair n ← (u8 ⍕ (256 ∣ n)‿(⌊ n ÷ 256)).packed
Triples xs ←
    low ← 256 ∣ xs
    middle ← 256 ∣ ⌊ xs ÷ 256
    high ← ⌊ xs ÷ 65536
    (u8 ⍕ , ⍉ 3‿(≢ xs) ⍴ high , middle , low).packed
Decimal d ← (u8 ⍕ , ⍉ 2‿4 ⍴ (10 ∣ d.data) , (⌊ d.data ÷ 10)).packed
Remainders x ← (u8 ⍕ (251 ∣ x)‿(113 ∣ x)).packed
Mixed d ← (u8 ⍕ (256 ∣ d.first)‿(⌊ d.second ÷ 256)).packed
`

func TestPackedWords(t *testing.T) {
	env := installed(t)
	src := env.write(t, packedEquations+`
x ← ⊥ ⎕ std.io.console.ReadI32 ⟨⟩
expected ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print (Triples x) ≡ expected
⎕ std.io.console.Print (⊥ Pair 65535) ≡ 255‿255
⎕ std.io.console.Print (⊥ Pair 5140) ≡ 20‿20
⎕ std.io.console.Print (⊥ Decimal ⟨data: 8‿23‿92‿144⟩) ≡ 8‿0‿3‿2‿2‿9‿4‿14
⎕ std.io.console.Print (⊥ Mixed ⟨first: 255, second: 512⟩) ≡ 255‿2
⎕ std.io.console.Print (⊥ Remainders ¯1) ≡ 250‿112
⎕ std.io.console.Print (⊥ Remainders 18446744073709551616) ≡ (251 ∣ 18446744073709551616)‿(113 ∣ 18446744073709551616)
`)
	ir := env.compiler(t, "explain", src, "--ir")
	for _, name := range []string{"Pair", "Triples", "Decimal", "Remainders"} {
		requireText(t, ir, name+"  interleaved byte digits")
	}
	excludeText(t, ir, "Mixed  interleaved byte digits")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "source", "--no-opt")}
	rng := rand.New(rand.NewSource(59041))
	for _, n := range []int{1, 2, 3, 33, 513, 8192} {
		var words, bytes strings.Builder
		for i := 0; i < n; i++ {
			x := rng.Intn(1 << 24)
			fmt.Fprintf(&words, "%d ", x)
			fmt.Fprintf(&bytes, "%d %d %d ", x>>16, (x>>8)&255, x&255)
		}
		for _, exe := range exes {
			env.success(t, exe, words.String()+"\n"+bytes.String()+"\n", "true"+strings.Repeat("\ntrue", 6))
		}
	}
	compareFaults(t, packedEquations+`
⎕ Main env ⇐
    env.argv[0] ≡ "0" : ⎕ std.io.console.Print Pair 65536
    env.argv[0] ≡ "1" : ⎕ std.io.console.Print Pair ¯1
    ⎕ std.io.console.Print Triples 1‿2‿16777216
`, 3, "packed")
}
