package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func testDivisorLanes(t *testing.T, env installation) {
	src := env.write(t, `
a Reduce b ←
    0 = b : a
    b Reduce (b ∣ a)
a Other b ←
    0 = b : a + 1
    b Other (b ∣ a)
Sum input ← +/ (⊥ input.x) Reduce¨ ⊥ input.y
Different input ← +/ (⊥ input.x) Other¨ ⊥ input.y
data ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ data[0]
values ← ⟨x: (n ↑ 1 ↓ data), y: ((n + 1) ↓ data)⟩
⎕ std.io.console.Print Sum values
⎕ std.io.console.Print Different values
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Different  checked native loop", "Sum  checked native loop")
	if strings.Contains(plan, "AVX2 binary gcd reduction") {
		checkPlan(t, plan, exactly(1, "AVX2 binary gcd reduction"))
	} else {
		checkPlan(t, plan, exactly(1, "checked gcd reduction"))
	}
	rng := rand.New(rand.NewSource(497))
	exes := []string{env.build(t, src, "packed"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "reference", "--no-opt")}
	for _, n := range []int{1, 7, 8, 9, 15, 16, 17, 29, 60, 101, 271, 513} {
		x, y := make([]int, n), make([]int, n)
		var sum int64
		for i := range x {
			a, b := rng.Intn(1<<31), rng.Intn(1<<31)
			switch i % 13 {
			case 0, 1, 2, 3:
				a, b = 2147483647, 2147483647
			case 4:
				a = 0
			case 5:
				b = 0
			case 6:
				a, b = 0, 0
			case 7:
				a, b = 1<<30, 1<<29
			case 8:
				a, b = 1, 2147483647
			case 9:
				a, b = 0, 1
			}
			x[i], y[i] = a, b
			for b != 0 {
				a, b = b, a%b
			}
			sum += int64(a)
		}
		var values strings.Builder
		fmt.Fprint(&values, n)
		for _, xs := range [][]int{x, y} {
			for _, k := range xs {
				fmt.Fprintf(&values, " %d", k)
			}
		}
		for _, exe := range exes {
			env.success(t, exe, values.String()+"\n", fmt.Sprintf("%d\n%d", sum, sum+int64(n)))
		}
	}
	// A negative input must leave the vector branch, even on a tail.
	for _, line := range []string{"9 1 4 6 0 3 2 -4 5 1 1 4 1 5 3 2 8 1 1\n", "9 -6 2 9 3 6 4 3 5 9 1 4 6 9 7 11 12 0 0\n"} {
		want, err := env.invoke(t, exes[2], line, 0)
		if err != "" {
			t.Fatal(err)
		}
		for _, exe := range exes[:2] {
			env.success(t, exe, line, strings.TrimSpace(want))
		}
	}
}

func TestNativeLoops(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
left Cycle right ←
    right = 0 : left
    right Cycle (right ∣ left)
Divisors input ← +/ (⊥ input.x) Cycle¨ ⊥ input.y
Lookup input ←
    data ← input.x ∷ i32[·]
    at ← input.y ∷ i32[·]
    +/ data[at]
Steps input ←
    table ← input.x ∷ i32[·]
    Jump v∷i32 ← table[v]
    Jump⍣(3 + ⌊ (5 × input.steps) ÷ 7) 0i32
Adjust x ←
    x < 3i32 : 1
    2 + ⊥ x
Round input ←
    state Update i ←
        v ← input.x[i]
        v < state.min : state
        k ← Adjust v
        ⟨min: input.y[i], first: state.second, second: state.first + k, count: state.count + 1⟩
    ⟨min: 0i32, first: 12, second: 7, count: 0⟩ Update/ ⍳ input.steps
Line input ←
    sum Acc i ← sum + (input.n - i) × i
    input.seed Acc/ ⍳ input.n
Ignored input ←
    f ← input.dropped
    prior Acc i ← prior + i
    1 Acc/ ⍳ input.n
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
x ← n ↑ 1 ↓ v
y ← n ↑ (n + 1) ↓ v
input ← ⟨x: x, y: y, steps: n⟩
r ← Round input
⎕ std.io.console.Print r.first
⎕ std.io.console.Print r.second
⎕ std.io.console.Print r.count
⎕ std.io.console.Print r.min
⎕ std.io.console.Print Lookup input
⎕ std.io.console.Print Steps input
⎕ std.io.console.Print Divisors input
⎕ std.io.console.Print Line ⟨n: n, seed: 9223372036854775807⟩
⎕ std.io.console.Print Line ⟨n: 0, seed: 19⟩
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Lookup  checked indexed sum")
	for _, name := range []string{"Round", "Steps", "Divisors", "Line"} {
		requireText(t, plan, name+"  checked native loop")
	}
	excludeText(t, plan, "Ignored  checked native loop")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(1593))
	for _, n := range []int{1, 2, 3, 7, 13, 16, 31, 86, 621} {
		var fields strings.Builder
		fmt.Fprint(&fields, n)
		x, y := rng.Perm(n), rng.Perm(n)
		for _, xs := range [][]int{x, y} {
			for _, k := range xs {
				fmt.Fprintf(&fields, " %d", k)
			}
		}
		minValue, first, second, count := 0, 12, 7, 0
		totals, hops, gcd := 0, 0, 0
		line := uint64(1<<63 - 1)
		for i, k := range x {
			line += uint64((n - i) * i)
			a, b := k, y[i]
			totals += x[b]
			for b != 0 {
				a, b = b, a%b
			}
			gcd += a
			if k >= minValue {
				d := 2 + k
				if k < 3 {
					d = 1
				}
				first, second, minValue, count = second, first+d, y[i], count+1
			}
		}
		for i := 0; i < 3+5*n/7; i++ {
			hops = x[hops]
		}
		want := fmt.Sprintf("%d\n%d\n%d\n%d\n%d\n%d\n%d\n%d\n19", first, second, count, minValue, totals, hops, gcd, line)
		for _, exe := range exes {
			env.success(t, exe, fields.String()+"\n", want)
		}
	}
	// A negative index is legal in Hapanta. The fast path must defer
	// normalization. Neither an unselected read nor a stale updated
	// field may raise an exception.
	source := env.write(t, `
Index x ←
    ys ← x ∷ i32[·]
    Get k∷i32 ← ys[k]
    Get⍣4 ¯1i32
Run input ←
    state Update i ←
        i = 1 : state
        state + input.x[i]
    0i32 Update/ ⍳ input.n
⎕ std.io.console.Print Index 0i32‿1i32‿2i32
⎕ std.io.console.Print Run ⟨n: 2, x: [17i32]⟩
`)
	env.success(t, env.build(t, source, "fallback"), "", "2\n17")
	compareFaults(t, `
Sum input ←
    state Add i ←
        discarded ← input.x[i]
        state + 1
    0 Add/ ⍳ input.n
⎕ Main env ⇐
    n ← 3 + ≢ env.argv[0]
    ⎕ std.io.console.Print Sum ⟨n: n, x: [5i32]⟩
`, 1, "index")
	compareFaults(t, `
Advance input ←
    Twice k∷i32 ← k + k
    Twice⍣(input.n) 1073741824i32
⎕ Main env ⇐
    ⎕ std.io.console.Print Advance ⟨n: 3 + ≢ env.argv[0]⟩
`, 1, "overflow")
	testDivisorLanes(t, env)
}
