package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestBoundedSums(t *testing.T) {
	env := installed(t)
	src := env.write(t, `Quadratic x∷i32[·] ← +/ 7i32 + x × 5i32 + 3i32 × x
Scaled x∷i32[·] ← +/ 3i32 - (x + 5i32) × x - 6i32
Linear x∷i32[·] ← +/ 2i32 - 7i32 × x
Total x∷i32[·] ← +/ x
Square x∷i32[·] ← +/ x × x
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Quadratic v
⎕ std.io.console.Print Scaled v
⎕ std.io.console.Print Linear v
⎕ std.io.console.Print Total v
⎕ std.io.console.Print Square v
`)
	avx2 := strings.Contains(env.compiler(t, "host"), "AVX2=1")
	for mode, flags := range cpuModes {
		plan := env.compiler(t, append([]string{"explain", src}, flags...)...)
		const marker = "bounded polynomial sum"
		if mode < 2 && avx2 {
			requireText(t, plan, marker)
		} else {
			excludeText(t, plan, marker)
		}
		exe := env.build(t, src, fmt.Sprintf("sum%d", mode), flags...)
		r := rand.New(rand.NewSource(113))
		for _, n := range []int{0, 1, 16, 31, 32, 33, 47, 63, 64, 65, 87, 95, 96, 97, 127, 128, 129, 255, 256, 257, 383, 384, 385, 513, 4097, 16384} {
			var in strings.Builder
			var q, s, l, sum, w int64
			for j := 0; j < n; j++ {
				x := int64(r.Intn(199) - 99)
				if n >= 127 && n < 513 {
					// Nonnegative blocks, a negative word in the final complete
					// unrolled block, and a negative word in the scalar tail.
					x = int64(r.Intn(80))
					if (n == 256 && j == 211) || (n == 385 && j == n-1) {
						x = -71
					}
				}
				if n == 513 && j == n-1 {
					x = -19500
				}
				fmt.Fprintf(&in, "%d ", x)
				q += 7 + x*(5+3*x)
				s += 3 - (x+5)*(x-6)
				l += 2 - 7*x
				sum += x
				w += x * x
			}
			env.success(t, exe, in.String()+"\n", fmt.Sprintf("%d\n%d\n%d\n%d\n%d", q, s, l, sum, w))
		}
	}
	testBoundedFaults(t)
}

func testBoundedFaults(t *testing.T) {
	env := installed(t)
	for k, item := range []struct{ formula, input string }{
		{"7i32 + x × 5i32 + 3i32 × x", strings.Repeat("10000 ", 100) + "30000"},
		{"7i32 + x × 5i32 + 3i32 × x", strings.Repeat("20000 ", 64) + "-2147483648"},
		{"(x × x) - x × x", strings.Repeat("1 ", 65) + "50000"},
		{"7i32 × x", strings.Repeat("4000000 ", 80) + strings.Repeat("-4000000 ", 80)},
		{"x × x", strings.Repeat("4096 ", 129)},
		{"9i32 × x", strings.Repeat("65535 ", 4100)},
		{"(x × x) - x × x", strings.Repeat("3 ", 4096) + "50000"},
	} {
		src := env.write(t, "Sum x∷i32[·] ← +/ "+item.formula+"\nx ← ⎕ std.io.console.ReadI32 ⟨⟩\n⎕ std.io.console.Print Sum x\n")
		var reference string
		for mode, flags := range [][]string{{"--no-opt"}, nil, {"--max256"}, {"--sse2"}, {"--scalar"}} {
			exe := env.build(t, src, fmt.Sprintf("failure%d-%d", k, mode), flags...)
			out, msg := env.invoke(t, exe, item.input+"\n", 1)
			requireText(t, msg, "overflow", "case.hap:1:")
			if mode == 0 {
				reference = msg
			}
			if out != "" || msg != reference {
				t.Fatalf("%v %s gave %q %q, want %q", flags, item.formula, out, msg, reference)
			}
		}
	}
}

// Preserve each checked instruction even if the final polynomial
// cancels. A representable product may be much wider than its sum.
func TestConstantObservation(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
Same x∷i32[·] ← +/ 7i32 + (x × x) - x × x
Inverse x∷i32[·] ← +/ (x + 5i32) - x + 8i32
Clear x∷i32[·] ← +/ (x + x) - 2i32 × x
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Same v
⎕ std.io.console.Print Inverse v
⎕ std.io.console.Print Clear v
`)
	host := run(t, "host")
	if strings.Contains(host, "AVX2=1") {
		requireText(t, env.compiler(t, "explain", src, "--max256"), "constant result from length")
	}
	for k, mode := range cpuModes {
		exe := env.build(t, src, fmt.Sprint("constant", k), mode...)
		for _, n := range []int{1, 63, 64, 65, 127, 128, 129, 513, 4113} {
			cell := "32767 "
			if n == 513 {
				cell = "-32767 "
			}
			env.success(t, exe, strings.Repeat(cell, n)+"\n", fmt.Sprintf("%d\n%d\n0", 7*n, -3*n))
		}
	}
	var failure string
	for k, mode := range bothModes {
		exe := env.build(t, src, fmt.Sprint("overflow", k), mode...)
		out, detail := env.invoke(t, exe, strings.Repeat("3 ", 512)+"50000\n", 1)
		requireText(t, detail, "overflow", "index 512")
		if out != "" || k > 0 && detail != failure {
			t.Fatalf("fault changed\n%s\n%s\n%s", out, failure, detail)
		}
		failure = detail
	}
}
