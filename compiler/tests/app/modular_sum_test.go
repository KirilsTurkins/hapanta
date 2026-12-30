package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestModularSums(t *testing.T) {
	env := installed(t)
	src := env.write(t, `Sum x∷i32[·] ←
    n ← ≢ x
    +/ x[n ∣ 17 × ⍳ n]
Repeat x ←
    n ← ≢ x
    +/ x[n ∣ ¯7 + 12 × ⍳ n]
Reversed x ←
    n ← ≢ x
    +/ x[n ∣ 2 - 5 × ⍳ n]
Constant x ←
    n ← ≢ x
    +/ x[n ∣ 1 + 0 × ⍳ n]
Short x ←
    n ← ≢ x
    +/ x[n ∣ 4 × ⍳ n - 1]
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Sum v
⎕ std.io.console.Print Repeat v
⎕ std.io.console.Print Reversed v
⎕ std.io.console.Print Constant v
⎕ std.io.console.Print Short v
`)
	for mode, flags := range cpuModes {
		plan := env.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
		if mode == len(cpuModes)-1 {
			excludeText(t, plan, "hp_try_modular_sum")
		} else {
			checkPlan(t, plan, exactly(4, " = hp_try_modular_sum "))
			excludeText(t, plan, "Short  modular orbit")
		}
		exe := env.build(t, src, fmt.Sprintf("orbit%d", mode), flags...)
		r := rand.New(rand.NewSource(192))
		for _, n := range []int{1, 2, 3, 5, 12, 15, 16, 17, 31, 32, 33, 48, 49, 56, 63, 64, 65, 112, 224, 255, 256, 257, 511, 1023, 32769} {
			var row strings.Builder
			v := make([]int, n)
			for i := range v {
				v[i] = r.Intn(10000) - 5000
				fmt.Fprintf(&row, "%d ", v[i])
			}
			sum := func(a, b, count int) int {
				total := 0
				for i := 0; i < count; i++ {
					total += v[((i*a+b)%n+n)%n]
				}
				return total
			}
			env.success(t, exe, row.String()+"\n", fmt.Sprintf("%d\n%d\n%d\n%d\n%d", sum(17, 0, n), sum(12, -7, n), sum(-5, 2, n), sum(0, 1, n), sum(4, 0, n-1)))
		}
	}

	// Reading in storage order would miss an overflow at source index one.
	src = env.write(t, `Permute x ←
    n ← ≢ x
    +/ x[n ∣ 2 × ⍳ n]
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Permute v
`)
	var ref string
	for i, flags := range [][]string{{"--no-opt"}, nil, {"--max256"}, {"--sse2"}, {"--scalar"}} {
		exe := env.build(t, src, fmt.Sprintf("fault%d", i), flags...)
		out, msg := env.invoke(t, exe, "2147483647 -1 1\n", 1)
		if i == 0 {
			ref = msg
		}
		requireText(t, msg, "overflow", "case.hap:3:")
		if out != "" || msg != ref {
			t.Fatalf("%v gave %q %q, want %q", flags, out, msg, ref)
		}
		env.success(t, exe, "2147483647 1 -1\n", "2147483647")
	}
}
