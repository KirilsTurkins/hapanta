package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// All observations include the final, possibly overlapping, vector.
// Two comparison directions ensure that masking input values alone is
// insufficient when observing membership of the disk.
const narrowObservations = `Product d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    ((⊥ +/ x) - ⊥ +/ x × y) + ⊥ +/ y
Select d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    +/ x[y < 171i32]
Reverse d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    +/ y[x < 5i32]
In d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    ≢ ⍸ 100000000i32 ≥ (x × x) + (y × y)
Out d ←
    x ← d.x ∷ i32[·]
    y ← d.y ∷ i32[·]
    ≢ ⍸ 100000000i32 < (x × x) + (y × y)
Observe d ←
    d.word : (In d)‿(Out d)
    (Product d)‿(⊥ Select d)‿(⊥ Reverse d)
Narrow xs ← (i32 ⍕ (i64 ⍕ xs).packed).packed
⎕ Main env ⇐
    x ← Narrow ⎕ std.io.console.ReadI32 ⟨⟩
    y ← Narrow ⎕ std.io.console.ReadI32 ⟨⟩
    word ← env.argv[0] ≡ "words"
    first ← ⎕ std.io.console.Print Observe ⟨x: x, y: y, word: word⟩
    second ← ⎕ std.io.console.Print Observe ⟨x: 11 ↓ x, y: 11 ↓ y, word: word⟩
    0
`

func TestNarrowPlanes(t *testing.T) {
	env := installed(t)
	path := env.write(t, narrowObservations)
	ir := env.compiler(t, "explain", path, "--grant", "argv", "--ir", "--max256")
	if strings.Contains(ir, "AVX2=1") && strings.Count(ir, "compact input columns") < 5 {
		t.Fatal("missing compact input reduction", strings.Count(ir, "compact input columns"))
	}
	fast := env.build(t, path, "columns", "--grant", "argv", "--max256")
	plain := env.build(t, path, "plain", "--grant", "argv", "--no-opt")
	rng := rand.New(rand.NewSource(893421))
	for j := 0; j < 40; j++ {
		n := 4096 + j
		if j == 33 {
			n = 4095
		}
		if j == 34 {
			n = 6713
		}
		for _, mode := range []string{"bytes", "words"} {
			var a, b strings.Builder
			var product, left, right, inside [2]int64
			for i := range n {
				x, y := rng.Intn(128), rng.Intn(128)
				if mode == "words" {
					x, y = rng.Intn(16000), rng.Intn(15000)
					if i%23 == 0 {
						x, y = 6000, 8000
					}
					if i == n-1 {
						x, y = 32767, 32767
					}
					if j == 35 {
						x = 17
					}
				} else if j >= 35 {
					x, y = rng.Intn(256), rng.Intn(256)
					if i == n-1 && j == 38 {
						y = -1
					}
					if i == n-1 && j == 39 {
						y = 1024
					}
				}
				fmt.Fprint(&a, x, " ")
				fmt.Fprint(&b, y, " ")
				for k, offset := range []int{0, 11} {
					if i < offset {
						continue
					}
					product[k] += int64(x + y - x*y)
					if y < 171 {
						left[k] += int64(x)
					}
					if x < 5 {
						right[k] += int64(y)
					}
					if x*x+y*y <= 100000000 {
						inside[k]++
					}
				}
			}
			data := a.String() + "\n" + b.String() + "\n"
			var expected []string
			for k, offset := range []int{0, 11} {
				if mode == "bytes" {
					expected = append(expected, fmt.Sprint(product[k]), fmt.Sprint(left[k]), fmt.Sprint(right[k]))
				} else {
					expected = append(expected, fmt.Sprint(inside[k]), fmt.Sprint(int64(n-offset)-inside[k]))
				}
			}
			bins := []string{fast}
			if j%11 == 0 || j >= 35 {
				bins = append(bins, plain)
			}
			for _, bin := range bins {
				result, _ := env.invoke(t, bin, data, 0, mode)
				got := strings.Fields(strings.NewReplacer("[", " ", "]", " ").Replace(result))
				if strings.Join(got, " ") != strings.Join(expected, " ") {
					t.Fatalf("%s %d got %v want %v", mode, n, got, expected)
				}
			}
		}
	}
	data := strings.Repeat("127 ", 140001) + "\n"
	a, fail := env.invoke(t, fast, data+data, 1, "bytes")
	b, want := env.invoke(t, plain, data+data, 1, "bytes")
	if a != b || fail != want || !strings.Contains(fail, "overflow") {
		t.Fatalf("overflow mismatch %q %q", fail, want)
	}
}
