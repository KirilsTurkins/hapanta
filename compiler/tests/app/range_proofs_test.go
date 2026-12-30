package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestRangeProofs(t *testing.T) {
	env := installed(t)
	// Decode the final four positions. No guard byte is available to
	// the machine code on an input whose last row is complete.
	fields := strings.ReplaceAll(groupedRows, "6 × ⍳ ⌊ (≢ raw) ÷ 6", "7 × ⍳ ⌊ (≢ raw) ÷ 7")
	fields = strings.Replace(fields, "(i64 ⍕ Cost 3)", "(i64 ⍕ (100i32 × Cost 3) + Cost 5)", 1)
	src := env.write(t, fields+`
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⟨decoded: answer⟩ ↞ std.text.FromUtf8 Batch raw
⎕ std.io.console.Print answer
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "adjacent decimal fields, pairs=0, quartets=1", "range proofs=", "direct branches=")
	bins := []string{env.build(t, src, "native"), env.build(t, src, "plain", "--no-opt")}
	// Non-digits above '9' remain valid operands of the original
	// arithmetic. Rejecting the fast path must not reject the row.
	for _, digits := range [][4]int{{48, 48, 48, 48}, {57, 57, 57, 57}, {50, 51, 55, 56}, {58, 49, 48, 52}, {255, 51, 48, 57}, {50, 58, 50, 53}, {51, 57, 72, 48}, {49, 57, 57, 255}} {
		sum := 0
		var data strings.Builder
		data.WriteString("48 48 48")
		for _, k := range digits {
			sum = sum*10 + k - 48
			fmt.Fprintf(&data, " %d", k)
		}
		data.WriteByte('\n')
		low := 1
		if sum == 0 {
			low = 0
		}
		var rows []string
		for i := range 6 {
			if i == 0 || i == 5 {
				rows = append(rows, fmt.Sprintf("%d;0;%d;1;%d;0", i, low, sum))
			} else {
				rows = append(rows, fmt.Sprintf("%d;0;0;0;0;0", i))
			}
		}
		want := "report " + strings.Join(rows, "|") + "."
		for _, exe := range bins {
			env.success(t, exe, data.String(), want)
		}
	}
	compareFaults(t, fields+`
Bad "0" ← b"000/123"
Bad "1" ← b"0001/23"
Bad "2" ← b"00012/3"
Bad "3" ← b"000123/"
⎕ Main env ⇐
    ⎕ std.io.console.Print Batch Bad env.argv[0]
`, 4, "expected a nonnegative machine integer")
}
