package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestSumMethods(t *testing.T) {
	env := installed(t)
	src := env.write(t, slotEquations+`
Total x ← +/ (x ∷ i32[·])
Poly row ←
    x ← row.values ∷ i32[·]
    +/ (x × x) - 3i32 × x
First row ←
    hi ← row.values ∷ i32[64]
    +/ hi
Guarded row ←
    checked ← row.other ∷ i32
    +/ (row.values ∷ i32[·])
v ← ⎕ std.io.console.ReadI32 ⟨⟩
a ← One ⟨run: Total, input: v⟩
b ← One ⟨run: Poly, input: ⟨values: 1 ↓ v⟩⟩
⎕ std.io.console.Print a.single
⎕ std.io.console.Print b.single
⎕ std.io.console.Print (First ⟨values: 64 ↑ v⟩) ≡ +/ 64 ↑ v
⎕ std.io.console.Print (Guarded ⟨other: 3i32, values: v⟩) ≡ a.single
`)
	avx2 := strings.Contains(env.compiler(t, "host"), "AVX2=1")
	const mark = "  bounded sum method over borrowed argument"
	var reference []string
	for i, flags := range [][]string{{"--no-opt"}, nil, {"--max256"}, {"--scalar"}} {
		plan := env.compiler(t, append([]string{"explain", src}, flags...)...)
		if avx2 && (i == 1 || i == 2) {
			requireText(t, plan, "Poly"+mark, "Total"+mark)
			excludeText(t, plan, "First"+mark, "Guarded"+mark)
		} else {
			excludeText(t, plan, mark)
		}
		exe := env.build(t, src, fmt.Sprintf("sum%d", i), flags...)
		for _, n := range []int{64, 65, 66, 79, 128, 255, 1026} {
			var in strings.Builder
			var total, poly int64
			for j := range n {
				x := int64((j*23+1)%113 - 48)
				fmt.Fprintf(&in, "%d ", x)
				total += x
				if j != 0 {
					poly += x*x - 3*x
				}
			}
			env.success(t, exe, in.String()+"\n", fmt.Sprintf("%d\n%d\ntrue\ntrue", total, poly))
		}
		for j, in := range []string{"2147483647 1 -1 " + strings.Repeat("0 ", 66), strings.Repeat("0 ", 65) + "50000"} {
			out, msg := env.invoke(t, exe, in+"\n", 1)
			requireText(t, msg, "overflow")
			if i == 0 {
				reference = append(reference, msg)
			}
			if out != "" || msg != reference[j] {
				t.Fatalf("mode %d case %d got %q %q, want %q", i, j, out, msg, reference[j])
			}
		}
	}
}
