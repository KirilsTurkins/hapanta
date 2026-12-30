package app

import (
	"fmt"
	"strings"
	"testing"
)

// A gather is a vector even when it names just one position. Verify
// result ordinals, retained inputs, empty prototypes and decline paths.
func testPositionMaps(t *testing.T) {
	var program strings.Builder
	program.WriteString(`Bump x∷ℤ ← x + 1
Label word∷text ← "<" , word , ">"
Issue rule ← ⟨field: rule.field, code: rule.code⟩
mask Pick data ← Bump¨ data[⍸ mask]
mask Decorate data ← Label¨ data[⍸ mask]
mask Issues data ←
    bad ← ⍸ mask
    positions ← (128 ⌊ ≢ bad) ↑ bad
    Issue¨ data[positions]
mask Skip data ←
    positions ← 1 ↓ ⍸ mask
    Bump¨ data[positions]
mask Suffix data ← Bump¨ data[¯2 ↑ ⍸ mask]
mask Retain data ←
    values ← data[⍸ mask]
    ⟨source: values, result: Bump¨ values⟩
mask Reuse data ←
    positions ← ⍸ mask
    ⟨at: positions, result: Bump¨ data[positions]⟩
key Other data ← Bump¨ data[key]
mask Raw data ← Bump¨ data[mask]
mask Offset data ←
    Shift x ← x + ≢ mask
    Shift¨ data[⍸ mask]
mask Added data ←
    a Plus b ← a + b
    7 Plus¨ data[⍸ mask]
n Take flags ← n ↑ ⍸ flags
n Drop flags ← n ↓ ⍸ flags
n Indices flags ← n ↑ u32 ⍸ flags
n Bits flags ← n ↓ ¬ flags
n Words m ← n ↑ ⍳ m
⎕ mask After data ←
    positions ← ⍸ mask
    _ ← ⎕ std.io.console.Print 3 = ≢ positions
    Bump¨ data[positions]
mask ← false‿true‿false‿true‿true
v ← 2‿4‿6‿8‿10
a ← ⟨field: "first", code: "short", value: 1⟩
b ← ⟨field: "second", code: "long", value: 2⟩
rows ← [a ⋄ b ⋄ a ⋄ a ⋄ b]
answer ← ⎕ mask After v
`)
	expected := []string{"true"}
	check := func(lhs, rhs string) {
		fmt.Fprintf(&program, "⎕ std.io.console.Print (%s) ≡ (%s)\n", lhs, rhs)
		expected = append(expected, "true")
	}
	check("answer", "5‿9‿11")
	check("mask Pick v", "5‿9‿11")
	check("mask Decorate \"a\"‿\"λ\"‿\"d\"‿\"e\"‿\"\"", `"<λ>"‿"<e>"‿"<>"`)
	check("mask Issues rows", `[⟨field: "second", code: "long"⟩ ⋄ ⟨field: "first", code: "short"⟩ ⋄ ⟨field: "second", code: "long"⟩]`)
	check("mask Skip v", "9‿11")
	check("mask Suffix v", "9‿11")
	check("mask Retain v", "⟨source: 4‿8‿10, result: 5‿9‿11⟩")
	check("mask Reuse v", "⟨at: 1‿3‿4, result: 5‿9‿11⟩")
	check("2‿0‿2 Other v", "7‿3‿7")
	check("mask Raw v", "5‿9‿11")
	check("mask Offset v", "9‿13‿15")
	check("mask Added v", "11‿15‿17")
	check("¯2 Take mask", "3‿4")
	check("¯2 Drop mask", "[1]")
	check("3 Drop mask", "0 ↑ [1]")
	check("¯2 Indices mask", "3u32‿4u32")
	check("0 Indices mask", "0 ↑ [0u32]")
	check("¯2 Bits mask", "true‿false‿true")
	check("5 Bits mask", "0 ↑ [true]")
	check("¯2 Words 7", "5‿6")
	check("0 Words 7", "0 ↑ [1]")
	for _, length := range []int{0, 1, 2, 7, 31, 32, 63, 64, 65, 129} {
		check(fmt.Sprintf("((⍳ %d) ≥ 0) Pick ⍳ %d", length, length), fmt.Sprintf("1 + ⍳ %d", length))
	}
	app := source(t, program.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Pick  maps over positions=1", "Decorate  maps over positions=1", "Issues  maps over positions=1", "Skip  maps over positions=1", "Suffix  maps over positions=1", "Reuse  maps over positions=1")
	for _, name := range []string{"Retain", "Other", "Raw", "Added"} {
		excludeText(t, plan, name+"  maps over positions=")
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}

	compareFaults(t, `Fail x ← ↯ x
Explode x ←
    x = 9 : Fail "element"
    x
mask Trap data ← Explode¨ data[⍸ mask]
Bad s ←
    s ≡ "0" : true‿false‿true Trap 9‿1
    s ≡ "1" : false‿true‿true‿true Trap 9‿1‿4‿9
    s ≡ "2" : true‿false‿true Trap [1]
    s ≡ "3" : true‿false‿true Trap 3
    false‿false‿true Trap 1‿2‿9
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
}
