package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// All three spellings of the scalar observation use the same dot products.
// The ordinary column sum must retain its vector shape.
const productNormTail = `a Squared b ←
    cells ← a +.× b
    +/ , cells × cells
a Norm b ←
    v ← , a +.× b
    (ℤ ⍕ +/ v × v).packed
a Twice b ←
    cells ← a +.× b
    +/ +/ cells × cells
a ByColumn b ←
    cells ← a +.× b
    +/ cells × cells
`

func TestProductNorm(t *testing.T) {
	env := installed(t)
	path := env.write(t, productNormTail+`
dims ← ⊥ ⎕ std.io.console.ReadI32 ⟨⟩
a ← (2 ↑ dims) ⍴ (f64 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
b ← (1 ↓ dims) ⍴ (f64 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print a Norm b
⎕ std.io.console.Print (ℤ ⍕ a Squared b).packed
⎕ std.io.console.Print (ℤ ⍕ a Twice b).packed
⎕ std.io.console.Print ≢ a ByColumn b
`)
	plan := env.compiler(t, "explain", path, "--max256", "--ir")
	if strings.Contains(plan, "AVX2=1") {
		checkPlan(t, plan, exactly(3, "squared product norm with exactness guard"), exactly(3, "AVX2 exact product norm"))
	}
	for _, mode := range []string{"--sse2", "--scalar", "--no-opt"} {
		excludeText(t, env.compiler(t, "explain", path, mode, "--ir"), "hp_try_product_norm", "AVX2 exact product norm")
	}
	fast := env.build(t, path, "product", "--max256")
	host := env.build(t, path, "native")
	plain := env.build(t, path, "ordinary", "--no-opt")
	rng := rand.New(rand.NewSource(350267))
	// Four-row tiles, eight-column tails and padding in every dimension.
	shapes := [][3]int{{1, 2, 3}, {4, 8, 8}, {4, 8, 16}, {4, 8, 24}, {12, 32, 32}, {12, 8, 40}, {20, 16, 56}, {7, 11, 45}, {19, 39, 20}, {37, 9, 83}, {42, 64, 127}, {12, 8, 8}, {8, 8, 8}, {16, 8, 16}, {8, 24, 24}}
	for j, dims := range shapes {
		m, k, n := dims[0], dims[1], dims[2]
		var input strings.Builder
		fmt.Fprintln(&input, m, k, n)
		matrix := func(count int, left bool) []int64 {
			data := make([]int64, count)
			for i := range data {
				v := rng.Intn(31) - 15
				switch j {
				case 11:
					// The last lane alone exceeds the guarded range.
					if i == count-1 && !left {
						v = 4096
					}
				case 12:
					v = 1
					if i == count-1 && left {
						v = -32768
					}
				case 13:
					// A valid final sum larger than a dword.
					if left {
						v = 1
					} else {
						v = 4095
					}
				case 14:
					v = 0
					if i == count-1 && left {
						v = -1 << 31
					}
				}
				data[i] = int64(v)
				fmt.Fprint(&input, v, " ")
			}
			fmt.Fprintln(&input)
			return data
		}
		a, b := matrix(m*k, true), matrix(k*n, false)
		var sum int64
		for row := range m {
			for col := range n {
				var x int64
				for h := range k {
					x += a[row*k+h] * b[h*n+col]
				}
				sum += x * x
			}
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d", sum, sum, sum, n)
		for _, exe := range []string{fast, host, plain} {
			answer, err := env.invoke(t, exe, input.String(), 0)
			if strings.TrimSpace(answer) != want || err != "" {
				t.Fatalf("shape %v with %s got %q %q, want %q", dims, exe, answer, err, want)
			}
		}
	}
}

func TestProductNormReplay(t *testing.T) {
	plan := verifyCells(t, productNormTail+`
a ← 4‿8 ⍴ (f64 ⍕ ⍳ 32).packed
b ← 8‿16 ⍴ (f64 ⍕ ⍳ 128).packed
c ← b ÷ 4f64
d ← 8‿16 ⍴ ((127 ↑ , b) , [¯1.5f64])
z ← [4 ⋄ 8] std.array.Fill ¯0f64
inf ← 8‿16 ⍴ ((127 ↑ , b) , [1f64 ÷ 0f64])
nan ← 8‿16 ⍴ ((127 ↑ , b) , [0f64 ÷ 0f64])
⎕ std.io.console.Print (a Squared c) ≡ +/ a ByColumn c
⎕ std.io.console.Print (a Squared d) ≡ +/ a ByColumn d
⎕ std.io.console.Print (z Squared b) ≡ 0f64
⎕ std.io.console.Print (a Squared inf) ≡ 1f64 ÷ 0f64
⎕ std.io.console.Print "nan" ≡ std.math.number.Classify a Squared nan
⎕ std.io.console.Print (a Squared b) ≡ (a@[r,k]) Squared (b@[k,c])
⎕ std.io.console.Print (a Squared b) ≡ (⍉ b) Squared (⍉ a)
⎕ std.io.console.Print (∷ f64[4,8] Squared f64[8,16]) ≡ f64
`, 8)
	excludeText(t, plan, "ByColumn  squared product norm")
}
