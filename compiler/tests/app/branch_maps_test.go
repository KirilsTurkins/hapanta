package app

import (
	"fmt"
	"strings"
	"testing"
)

const branchMaps = `
Branches x∷i32[·] ←
    linear ← 3i32 × x
    power ← x × x
    +/ power - linear
Repeated x∷i32[·] ←
    p ← x × x
    +\ p + p
Shared x∷i32[·] ←
    p ← 2i32 × x
    q ← x × p
    +/ p - q
Escapes x∷i32[·] ←
    p ← x × x
    q ← x + 1i32
    ⟨total: +/ q - p, copy: p⟩
`

func TestBranchMaps(t *testing.T) {
	env := installed(t)
	src := env.write(t, branchMaps+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Branches v
⎕ std.io.console.Print Shared v
⎕ std.io.console.Print (Repeated v) ≡ +\ 2i32 × v × v
e ← Escapes v
⎕ std.io.console.Print e.copy ≡ v × v
⎕ std.io.console.Print e.total ≡ +/ (v + 1i32) - v × v
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Branches  4 checked operations, ordered faults, sum",
		"Repeated  3 checked operations, ordered faults, scan",
		"Shared  4 checked operations, ordered faults, sum")
	excludeText(t, plan, "Escapes  4 checked operations")
	for mode, flags := range [][]string{nil, {"--max256"}, {"--scalar"}, {"--no-opt"}} {
		exe := env.build(t, src, fmt.Sprintf("branched%d", mode), flags...)
		for _, n := range []int{0, 1, 7, 9, 65, 4095, 4096, 4097, 8207} {
			var in strings.Builder
			var a, b int64
			for j := range n {
				x := int64((j*193)%255 - 127)
				fmt.Fprintf(&in, "%d ", x)
				a += x*x - 3*x
				b += 2 * x * (1 - x)
			}
			env.success(t, exe, in.String()+"\n", fmt.Sprintf("%d\n%d\ntrue\ntrue\ntrue", a, b))
		}
	}

	// An earlier source line fails in a later tile than the square.
	// The failed addition can also precede a later producer error.
	cases := []string{
		"50000 " + strings.Repeat("0 ", 5000) + "800000000",
		strings.Repeat("1000 ", 4500) + "50001",
		strings.Repeat("1000 ", 4500) + "1",
		"50000 " + strings.Repeat("0 ", 72),
	}
	var reference []string
	for mode, flags := range [][]string{{"--no-opt"}, nil, {"--max256"}, {"--scalar"}} {
		exe := env.build(t, src, fmt.Sprintf("fault%d", mode), flags...)
		for k, input := range cases {
			out, msg := env.invoke(t, exe, input+"\n", 1)
			requireText(t, msg, "overflow")
			if mode == 0 {
				reference = append(reference, msg)
			}
			if out != "" || msg != reference[k] {
				t.Fatalf("mode %d case %d got %q %q, want %q", mode, k, out, msg, reference[k])
			}
		}
	}
}
