package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

// Compute the entire product directly. Neither the oracle nor the
// unoptimized case uses a Gram matrix or assumes positive cross terms.
func TestProductGram(t *testing.T) {
	env := installed(t)
	path := env.write(t, productNormTail+`
dims ← ⊥ ⎕ std.io.console.ReadI32 ⟨⟩
a ← (2 ↑ dims) ⍴ (f64 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
b ← (1 ↓ dims) ⍴ (f64 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print a Norm b
`)
	host := env.compiler(t, "host")
	if strings.Contains(host, "AVX2=1") {
		requireText(t, env.compiler(t, "explain", path, "--max256", "--ir"), "symmetric Gram pairs")
	}
	fast := env.build(t, path, "product", "--max256")
	plain := env.build(t, path, "reference", "--no-opt")
	rng := rand.New(rand.NewSource(99017))
	for _, dims := range [][3]int{
		{16, 1, 64}, {17, 1, 61}, {31, 1, 23}, {64, 2, 63}, {65, 5, 97},
		{96, 2, 96}, {79, 3, 111}, {128, 7, 129}, {293, 11, 245},
		{281, 13, 327}, {300, 20, 300}, {127, 19, 131}, {2049, 3, 4097},
	} {
		m, k, n := dims[0], dims[1], dims[2]
		var lines strings.Builder
		fmt.Fprintln(&lines, m, k, n)
		a, b := make([]int64, m*k), make([]int64, k*n)
		for i := range a {
			x := rng.Intn(13) - 6
			if m == 96 {
				x = 32767
			}
			if m == 79 {
				x = 32760 - rng.Intn(15)
			}
			a[i] = int64(x)
			fmt.Fprint(&lines, x, " ")
		}
		fmt.Fprintln(&lines)
		for j := range b {
			x := rng.Intn(13) - 6
			if m == 96 {
				x = 1 - 2*(j/n)
			}
			b[j] = int64(x)
			fmt.Fprint(&lines, x, " ")
		}
		fmt.Fprintln(&lines)
		var total int64
		for row := range m {
			for col := range n {
				var dot int64
				for d := range k {
					dot += a[row*k+d] * b[d*n+col]
				}
				total += dot * dot
			}
		}
		want := strconv.FormatInt(total, 10)
		t.Run(fmt.Sprintf("%dx%dx%d", m, k, n), func(t *testing.T) {
			env.success(t, fast, lines.String(), want)
			if m*n <= 1<<20 {
				env.success(t, plain, lines.String(), want)
			}
		})
	}
}

func TestGramFallback(t *testing.T) {
	body := productNormTail + `
Ordinary input ← +/ , input × input
a ← (96‿2) std.array.Fill 32767f64
b ← (2‿96) std.array.Fill 32767f64
fraction ← {0.5f64}⌾_[95,1] a
wrong ← {65537f64}⌾_[1,95] b
nan ← {0f64 ÷ 0f64}⌾_[95,1] a
⎕ std.io.console.Print (a Squared b) ≡ Ordinary a +.× b
⎕ std.io.console.Print (fraction Squared b) ≡ Ordinary fraction +.× b
⎕ std.io.console.Print (a Squared wrong) ≡ Ordinary a +.× wrong
⎕ std.io.console.Print "nan" ≡ std.math.number.Classify nan Squared b
c ← (96‿2) std.array.Fill 1f64
d ← (2‿96) std.array.Fill 21f64
⎕ std.io.console.Print (a Squared d) ≡ Ordinary a +.× d
⎕ std.io.console.Print (a Twice d) ≡ +/ a ByColumn d
⎕ std.io.console.Print (c Squared b) ≡ Ordinary c +.× b
`
	verifyCells(t, body, 7)
}
