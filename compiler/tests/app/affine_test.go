package app

import (
	"fmt"
	"strings"
	"testing"
)

// Spell the same address as the end of one row and the start of
// the next minus one. The final row may end at the allocation boundary.
const affineRows = `
Totals raw ←
    bytes ← ⊥ (raw ∷ u8[·])
    n ← ⌊ ((≢ bytes) - 2) ÷ 7
    s Step i ←
        m ← 7 × (i + 1)
        low ← bytes[m - 5]
        high ← bytes[m + 1]
        s + low + 256 × high
    0 Step/ ⍳ n
`

func TestAffineBounds(t *testing.T) {
	env := installed(t)
	body := affineRows + `
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print Totals raw
`
	src := env.write(t, body)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Totals  checked native loop", "affine bounds=")
	versions := []string{env.build(t, src, "native"), env.build(t, src, "reference", "--no-opt")}
	for _, n := range []int{1, 2, 9, 603} {
		for suffix := range 7 {
			var input strings.Builder
			data := make([]int, 2+n*7+suffix)
			for i := range data {
				data[i] = (31*i + 11*n + 7*suffix) % 256
				fmt.Fprintf(&input, "%d ", data[i])
			}
			input.WriteByte('\n')
			sum := 0
			for i := range n {
				sum += data[2+7*i] + 256*data[8+7*i]
			}
			for _, exe := range versions {
				env.success(t, exe, input.String(), fmt.Sprint(sum))
			}
		}
	}
	// The next byte is present only for a partial final row. Checking
	// the full backing allocation instead of the slice would miss this.
	bad := strings.Replace(affineRows, "bytes[m + 1]", "bytes[m + 2]", 1)
	compareFaults(t, bad+`
Bad "0" ← b"__1234567"
Bad "1" ← 16 ↑ b"__1234567abcdefg12"
Bad "2" ← 3 ↓ b"zzz__1234567abcdefg1234567"
⎕ Main env ⇐
    ⎕ std.io.console.Print Totals Bad env.argv[0]
`, 3, "outside axis")
}
