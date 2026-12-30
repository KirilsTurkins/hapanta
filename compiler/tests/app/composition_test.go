package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const composedFunctions = `
Compact raw ←
    data ← ⊥ (raw ∷ i32[·])
    pos ← ⍸ data ≠ 0
    data[pos]

Octets word ← (u8 ⍕ (⌊ word ÷ 256)‿(256 ∣ word)).packed

Encode xs∷ℤ[·] ←
    low ← 256 ∣ xs
    high ← ⌊ xs ÷ 256
    (u8 ⍕ , ⍉ 2‿(≢ xs) ⍴ low , high).packed

Package raw ←
    selected ← Compact raw
    payload ← Encode selected
    body ← b"abc" , (Octets ≢ payload) , payload , Octets ≢ selected
    pad ← 19 ∣ 19 - 19 ∣ ≢ body
    body , [pad] ▽ [7u8]

ReadLater raw ←
    x ← raw ∷ ℤ[·]
    At i ← x[3 + i]
    +/ At¨ ⍳ 2

SumLater raw ← ReadLater Compact raw

`

func TestComposedCalls(t *testing.T) {
	env := installed(t)
	src := env.write(t, composedFunctions+`
x ← ⎕ std.io.console.ReadI32 ⟨⟩
bytes ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print (Package x) ≡ bytes
⎕ std.io.console.Print SumLater x
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Package  composed 4 pure calls with private columns", "SumLater  composed 2 pure calls with private columns")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(67514))
	for _, n := range []int{5, 6, 9, 38, 86, 217, 1024, 32768} {
		var input strings.Builder
		var selected []int
		for i := range n {
			x := 0
			if i < 5 || (n != 32768 && rng.Intn(3) != 0) {
				x = 1 + rng.Intn(65535)
				selected = append(selected, x)
			}
			fmt.Fprintf(&input, "%d ", x)
		}
		m := len(selected)
		data := append([]byte("abc"), byte(2*m/256), byte(2*m))
		for _, n := range selected {
			data = append(data, byte(n), byte(n/256))
		}
		data = append(data, byte(m/256), byte(m))
		for len(data)%19 != 0 {
			data = append(data, 7)
		}
		input.WriteByte('\n')
		for _, x := range data {
			fmt.Fprintf(&input, "%d ", x)
		}
		input.WriteByte('\n')
		for _, exe := range exes {
			env.success(t, exe, input.String(), fmt.Sprintf("true\n%d", selected[3]+selected[4]))
		}
	}
	// A compacted column retains enough storage for six cells, but
	// element four is outside its logical prefix. A preceding effect
	// must also run exactly once if the checked body declines.
	past := env.write(t, composedFunctions+`
⎕ Main env ⇐
    previous ← ⎕ std.io.console.Print 7
    ⎕ std.io.console.Print SumLater 0i32‿1i32‿0i32‿2i32‿3i32‿4i32
`)
	var message string
	for i, opts := range bothModes {
		exe := env.build(t, past, fmt.Sprintf("past-%d", i), opts...)
		out := command{failure: true}.execute(t, exe)
		if strings.ReplaceAll(string(out.stdout), "\r\n", "\n") != "7\n" || !strings.Contains(string(out.stderr), "index") || (i > 0 && message != string(out.stderr)) {
			t.Fatalf("prefix fault stdout %q, stderr %q, expected %q", out.stdout, out.stderr, message)
		}
		message = string(out.stderr)
	}
	compareFaults(t, composedFunctions+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Package 1i32‿0i32‿2i32‿65536i32
`, 1, "packed")
}
