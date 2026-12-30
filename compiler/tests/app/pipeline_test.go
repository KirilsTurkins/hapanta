package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const eventFold = `
Group raw ←
    x ← ⊥ (raw ∷ i32[·])
    state Mark i ←
        x[i] = 0 : ⟨bytes: (state.bytes , [5u8])⟩
        x[i] < 13 : ⟨bytes: (state.bytes , [11u8])⟩
        ⟨bytes: (state.bytes , [33u8])⟩
    start ← ⟨bytes: b""⟩
    events ← start Mark/ ⍳ ≢ x
    at ← ⍸ events.bytes ∊ 11u8‿33u8
    first ← (i32 ⍕ at + x[at]).packed
    second ← (i64 ⍕ at × x[at]).packed
    ⟨counts: first, values: second⟩

Combine columns ←
    a ← columns.counts ∷ i32[·]
    b ← columns.values ∷ i64[·]
    Sum i ← (⊥ a[i]) + ⊥ b[i]
    +/ Sum¨ ⍳ ≢ a

Report raw ← Combine Group raw

raw ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Report raw
`

func TestStreamedFolds(t *testing.T) {
	env := installed(t)
	rng := rand.New(rand.NewSource(884216))
	for _, cross := range []bool{false, true} {
		source := eventFold
		if cross {
			source = strings.Replace(source, "a[i]", "a[(≢ a) - 1 + i]", 1)
			source = strings.Replace(source, "(⊥ a[(≢ a) - 1 + i]) + ⊥ b[i]", "(⊥ a[(≢ a) - 1 + i]) × ⊥ b[i]", 1)
		}
		src := env.write(t, source)
		ir := env.compiler(t, "explain", src, "--ir")
		requireText(t, ir, "Report  composed 2 pure calls with private columns")
		if cross {
			excludeText(t, ir, "streamed fold")
		} else {
			requireText(t, ir, "streamed fold, forwarded decisions")
		}
		bins := []string{env.build(t, src, fmt.Sprintf("fast-%v", cross)), env.build(t, src, fmt.Sprintf("ordinary-%v", cross), "--no-opt")}
		for _, n := range []int{1, 3, 7, 256, 4101} {
			var in strings.Builder
			var a, b []int64
			for i := range n {
				x := rng.Intn(32) - 7
				if i%4 == 1 {
					x = 0
				}
				if i == 0 {
					x = 1
				}
				fmt.Fprintf(&in, "%d ", x)
				if x != 0 {
					a = append(a, int64(i+x))
					b = append(b, int64(i*x))
				}
			}
			var sum int64
			for i := range b {
				if cross {
					sum += a[len(b)-1-i] * b[i]
				} else {
					sum += a[i] + b[i]
				}
			}
			for _, bin := range bins {
				env.success(t, bin, in.String()+"\n", fmt.Sprint(sum))
			}
		}
	}
}
