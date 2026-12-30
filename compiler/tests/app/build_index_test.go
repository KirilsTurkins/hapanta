package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestBuildIndex(t *testing.T) {
	env := installed(t)
	src := env.write(t, indexedExamples+`
Pack x ← (i32 ⍕ (i64 ⍕ x).packed).packed
x ← ⎕ std.io.console.ReadI32 ⟨⟩
a ← ⎕ std.io.console.ReadI32 ⟨⟩
q ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Price ⟨locations: Pack a, x: Pack x, probes: Pack q⟩
`)
	requireText(t, env.compiler(t, "explain", src, "--max256"), "Price  checked indexed sum after permutation")
	fast := env.build(t, src, "packed", "--max256")
	plain := env.build(t, src, "reference", "--no-opt")
	rng := rand.New(rand.NewSource(113072))
	for j, item := range []struct{ n, more, peak int }{
		{1, 1, 0}, {16, 2, 255}, {127, 8, 127}, {4096, 0, 5000}, {8192, 31, 8191},
		{16384, 3, 1023}, {16384, 16, 32767}, {16384, 19, 65535}, {16384, 8, -1}, {32768, 5, 255},
	} {
		order := rng.Perm(item.n)
		index := make([]int, item.n)
		var x, a, q strings.Builder
		for i, k := range order {
			value := rng.Intn(250)
			if i == 0 {
				value = item.peak
			}
			fmt.Fprintf(&x, "%d ", value)
			fmt.Fprintf(&a, "%d ", k)
			index[k] = value
		}
		var sum int64
		for i := range item.n + item.more {
			k := rng.Intn(item.n)
			if i%7 == 0 {
				k = order[0]
			}
			fmt.Fprintf(&q, "%d ", k)
			sum += int64(index[k])
		}
		input := x.String() + "\n" + a.String() + "\n" + q.String() + "\n"
		env.success(t, fast, input, fmt.Sprint(sum))
		if j == 5 || j < 3 {
			env.success(t, plain, input, fmt.Sprint(sum))
		}
	}
	// A repeated destination must survive even if the probe avoids the hole.
	const n = 16384
	var ids strings.Builder
	for i := range n {
		fmt.Fprint(&ids, i%(n-1), " ")
	}
	data := strings.Repeat("11 ", n) + "\n" + ids.String() + "\n" + strings.Repeat("0 ", n+1) + "\n"
	out, msg := env.invoke(t, plain, data, 1)
	actual, err := env.invoke(t, fast, data, 1)
	if actual != out || err != msg || msg == "" {
		t.Fatalf("duplicate got %q %q, want %q %q", actual, err, out, msg)
	}
}
