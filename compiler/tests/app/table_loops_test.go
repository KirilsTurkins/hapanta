package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestTableLoops(t *testing.T) {
	env := installed(t)
	src := env.write(t, `
rows ← ⟨key: ℤ[·], value: ℤ[·]⟩
Read bytes ←
    raw ← ⊥ bytes
    base ← 2 × ⍳ ⌊ (≢ raw) ÷ 2
    ⟨key: raw[base], value: raw[1 + base]⟩

data∷rows Report id ←
    keys ← ⍸ data.key = id
    active ← keys[⍸ data.value[keys] ≠ 0]
    state Acc i ←
        v ← data.value[i]
        v = 0 : state
        order ← state.order + (i + 1) × v
        ⟨order: order, count: state.count + 1, last: v⟩
    result ← ⟨order: 0, count: 0, last: 0⟩ Acc/ keys
    fields ← id‿result.order‿result.count‿result.last‿(≢ active)‿(id - result.order)
    " · " std.text.Join ⍕¨ fields

Run bytes ←
    data ← Read bytes
    Row key ← data Report key
    ⊤ "λ" , (";" std.text.Join Row¨ ⍳ 5) , "!"

v ← ⎕ std.io.console.ReadI32 ⟨⟩
answer ← Run (u8 ⍕ 1 ↓ v).packed
⟨decoded: result⟩ ↞ std.text.FromUtf8 answer
⎕ std.io.console.Print result
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Run  checked native loop")
	exes := []string{env.build(t, src, "report"), env.build(t, src, "reference", "--no-opt")}
	rng := rand.New(rand.NewSource(403))
	for _, n := range []int{0, 1, 2, 3, 7, 9, 16, 29, 71, 256, 997} {
		var fields strings.Builder
		fmt.Fprint(&fields, n)
		var order, count, last [5]int
		for i := 0; i < n; i++ {
			k, v := rng.Intn(7), rng.Intn(201)
			if i%7 == 0 {
				k = 255
			}
			if i%6 == 0 {
				v = 0
			}
			if v != 0 && k < len(count) {
				order[k] += (i + 1) * v
				count[k]++
				last[k] = v
			}
			fmt.Fprintf(&fields, " %d %d", k, v)
		}
		if n%2 == 1 {
			fmt.Fprint(&fields, " 3")
		}
		var want []string
		for k := range count {
			want = append(want, fmt.Sprintf("%d · %d · %d · %d · %d · %d", k, order[k], count[k], last[k], count[k], k-order[k]))
		}
		for _, exe := range exes {
			env.success(t, exe, fields.String()+"\n", "λ"+strings.Join(want, ";")+"!")
		}
	}
}
