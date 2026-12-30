package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

// Use two independent four-digit factors. A single bin can hold the
// complete count, including the last count before the carry boundary.
func TestJointHistogram(t *testing.T) {
	env := installed(t)
	batch := strings.ReplaceAll(groupedRows, "6 × ⍳ ⌊ (≢ raw) ÷ 6", "11 × ⍳ ⌊ (≢ raw) ÷ 11")
	batch = strings.Replace(batch, "(i64 ⍕ Cost 3)", "(i64 ⍕ ((100i32 × Cost 3) + Cost 5) × (100i32 × Cost 7) + Cost 9)", 1)
	src := env.write(t, batch+loadOctetFiles+`
⎕ Main env ⇐
    raw ← ⎕ env.files Contents "table"
    ⟨decoded: answer⟩ ↞ std.text.FromUtf8 Batch raw
    ⎕ std.io.console.Print answer
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "joint count and sum histogram")
	if strings.Contains(plan, "AVX2 joint histogram") {
		requireText(t, plan, "AVX2 joint histogram, 4 classes, 18 count bits")
	}
	folder := t.TempDir()
	grant := "files=read:" + folder
	bins := []string{env.build(t, src, "native", "--grant", grant), env.build(t, src, "scalar", "--scalar", "--grant", grant), env.build(t, src, "plain", "--no-opt", "--grant", grant)}
	for _, n := range []int{1, 31, 32, 33, 34, 35, 64, 135, 257, 262143, 262144, 262145} {
		// All rows fall into the same group. The final row selects a
		// different sign and an independent inner bin.
		input := strings.Repeat("11099999999", n-1) + "12112030012"
		// An incomplete suffix belongs to no record.
		save(t, filepath.Join(folder, "table"), input+"10099")
		positive, negative := (n-1)*9999*9999, 1203*12
		var rows []string
		best := 1
		if n == 1 {
			best = 0
		}
		for i := range 6 {
			if i == 1 || i == 5 {
				rows = append(rows, fmt.Sprintf("%d;%d;2;%d;%d;%d", i, best, n-1, positive, negative))
			} else {
				rows = append(rows, fmt.Sprintf("%d;0;0;0;0;0", i))
			}
		}
		run := bins
		if n > 300 {
			run = bins[:2]
		}
		for _, exe := range run {
			env.success(t, exe, "", "report "+strings.Join(rows, "|")+".")
		}
	}
	// A nondecimal byte can be legal in the checked source arithmetic.
	// After a partial histogram it must be processed exactly once.
	for _, position := range []int{0, 1, 16, 63, 64} {
		data := []byte(strings.Repeat("01000010001", 65))
		data[position*11+6] = ':'
		save(t, filepath.Join(folder, "table"), string(data))
		for _, exe := range bins {
			env.success(t, exe, "", "report 0;1;0;65;74;0|1;0;0;0;0;0|2;0;0;0;0;0|3;0;0;0;0;0|4;0;0;0;0;0|5;1;0;65;74;0.")
		}
	}
}
