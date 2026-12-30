package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestSplitGroup(t *testing.T) {
	env := installed(t)
	src := env.write(t, indexedExamples+`
Pack x ← (i32 ⍕ (i64 ⍕ x).packed).packed
k ← ⎕ std.io.console.ReadI32 ⟨⟩
v ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Top ⟨keys: Pack k, x: Pack v⟩
`)
	plan := env.compiler(t, "explain", src, "--max256")
	if strings.Contains(plan, "AVX2=1") {
		requireText(t, plan, "independent half-width bucket totals")
	}
	fast := env.build(t, src, "lanes", "--max256")
	plain := env.build(t, src, "reference", "--no-opt")
	rng := rand.New(rand.NewSource(901372))
	for j, n := range []int{1, 2, 15, 16, 17, 31, 32, 63, 64, 65, 123, 128, 255, 256, 257, 511, 512, 513, 8192, 270913} {
		sums := map[int]int64{}
		var k, v strings.Builder
		for i := range n {
			key := rng.Intn(512)
			amount := rng.Intn(4096)
			switch j % 6 {
			case 0:
				key = 511
			case 1:
				key = i % 2
			case 2:
				if i%3 != 0 {
					key = 0
				}
			case 3:
				key = i%513 - 1
			case 4:
				if i == n-1 {
					key = 512
				}
			case 5:
				if i%3 == 0 {
					amount = -amount
				}
			}
			sums[key] += int64(amount)
			fmt.Fprintf(&k, "%d ", key)
			fmt.Fprintf(&v, "%d ", amount)
		}
		best := int64(-1 << 63)
		for _, sum := range sums {
			best = max(best, sum)
		}
		in := k.String() + "\n" + v.String() + "\n"
		env.success(t, fast, in, fmt.Sprint(best))
		if n < 10000 {
			env.success(t, plain, in, fmt.Sprint(best))
		}
	}
	for j, input := range []string{
		strings.Repeat("3 ", 32) + "\n" + strings.Repeat("67108863 ", 32) + "\n",
		strings.Repeat("3 ", 32) + "\n" + strings.Repeat("67108864 ", 32) + "\n",
		"0 0 0\n2147483647 1 -1\n",
	} {
		if j == 0 {
			env.success(t, fast, input, "2147483616")
			continue
		}
		out, msg := env.invoke(t, plain, input, 1)
		got, err := env.invoke(t, fast, input, 1)
		requireText(t, msg, "overflow")
		if got != out || err != msg {
			t.Fatalf("case %d got %q %q, want %q %q", j, got, err, out, msg)
		}
	}
}
