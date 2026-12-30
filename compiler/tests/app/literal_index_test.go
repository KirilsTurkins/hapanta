package app

import (
	"fmt"
	"strings"
	"testing"
)

// Use keys that agree in the prefix, length and suffix. The compiler
// needs a discriminating interior window. Source order is a permutation
// of the values to expose any confusion between key and ordinal.
func TestLiteralIndex(t *testing.T) {
	var sourceText strings.Builder
	const count = 96
	for n := range count {
		i := n * 29 % count
		fmt.Fprintf(&sourceText, "Label %d ← \"n%d\"\n", 1000+i, i)
	}
	for n := range count {
		i := (n*31 + 1) % count
		fmt.Fprintf(&sourceText, "Code \"item%d.suffix\" ← \"t%d\"\n", 1000+i, i)
	}
	sourceText.WriteString(`Evaluate line ←
    number ← (ℤ std.math.number.Parse line).number
    (Label number) , "/" , Code "item" , line , ".suffix"
`)
	var input, want []string
	for i := range count {
		input = append(input, fmt.Sprint(1000+i))
		want = append(want, fmt.Sprintf("n%d/t%d", i, i))
	}
	plan := checkLineModes(t, tool(t), sourceText.String(), input, want, cpuModes)
	requireText(t, plan, "indexed literal equations=96 text", "indexed literal equations=96 integer")
	t.Logf("verified %d pairs of permuted labels in %d modes", count, len(cpuModes))

	const program = `Name "" ← 0
Name "ä" ← 1
Name "猫" ← 2
Name "aa" ← 3
Name "aaΩ" ← 4
Name "a🐘" ← 5
Number ¯11 ← 1
Number 0 ← 2
Number 99 ← 3
Number 1152921504606846975 ← 4
Number ¯1152921504606846976 ← 5
Byte 8u8 ← 1
Byte 10u8 ← 2
Byte 0u8 ← 3
Byte 255u8 ← 4
Package n ←
    Choose 8 ← n + 4
    Choose 99 ← n × 2
    Choose 0 ← n - 1
    Choose 1 ← n
    ⟨step: Choose⟩
entry Apply value ←
    F ← entry.step
    F value
a ← Package 7
b ← Package 39
⎕ std.io.console.Print 0 ≡ Name ""
⎕ std.io.console.Print 1 ≡ Name "ä"
⎕ std.io.console.Print 2 ≡ Name "猫"
⎕ std.io.console.Print 3 ≡ Name "aa"
⎕ std.io.console.Print 4 ≡ Name "aaΩ"
⎕ std.io.console.Print 5 ≡ Name "a🐘"
⎕ std.io.console.Print 1 ≡ Number ¯11
⎕ std.io.console.Print 2 ≡ Number 0
⎕ std.io.console.Print 3 ≡ Number 99
⎕ std.io.console.Print 4 ≡ Number 1152921504606846975
⎕ std.io.console.Print 5 ≡ Number ¯1152921504606846976
⎕ std.io.console.Print 4 ≡ Byte 255u8
⎕ std.io.console.Print 2 ≡ Byte 10u8
⎕ std.io.console.Print 11 ≡ a Apply 8
⎕ std.io.console.Print 78 ≡ b Apply 99
⎕ std.io.console.Print 6 ≡ a Apply 0
⎕ std.io.console.Print 39 ≡ b Apply 1
`
	plan = verifyCellModes(t, program, 17, cpuModes)
	requireText(t, plan, "indexed literal equations=6 text", "indexed literal equations=4 integer",
		"indexed literal results=6 text", "indexed literal results=5 integer", "indexed literal results=4 integer")
	if n := strings.Count(plan, "indexed literal results=4 integer"); n != 1 {
		t.Fatalf("expected only the byte constants to supply a 4-result table, got %d", n)
	}
	excludeText(t, run(t, "explain", source(t, program), "--no-opt", "--ir"), "indexed literal equations=")

	// All immutable addresses are local to the same executable.
	// The result table may mix embedded literals with immediate words.
	const returns = `Emit 902 ← "κείμενο"
Emit 0 ← b"abc"
Emit 8 ← 1006u64
Emit ¯37 ← false
Emit 5 ← ⟨⟩
Emit 19 ← ""
Lookup n ← Emit n
AsNumber "one" ← 1
AsNumber "odd" ← 101
AsNumber "two" ← 2
AsNumber "zero" ← 0
LookupName n ← AsNumber n
⎕ Saved n ←
    code ← Emit n
    _ ← ⎕ std.io.console.Print code ≡ b"abc"
    ⟨code:code⟩
out ← ⎕ Saved 0
⎕ std.io.console.Print out.code ≡ b"abc"
⎕ std.io.console.Print (Lookup 902) ≡ "κείμενο"
⎕ std.io.console.Print (Lookup 0) ≡ b"abc"
⎕ std.io.console.Print (Lookup 8) ≡ 1006u64
⎕ std.io.console.Print (Lookup ¯37) ≡ false
⎕ std.io.console.Print (Lookup 5) ≡ ⟨⟩
⎕ std.io.console.Print (Lookup 19) ≡ ""
⎕ std.io.console.Print (LookupName "one") ≡ 1
⎕ std.io.console.Print (LookupName "odd") ≡ 101
⎕ std.io.console.Print (LookupName "two") ≡ 2
⎕ std.io.console.Print (LookupName "zero") ≡ 0
`
	plan = verifyCellModes(t, returns, 12, cpuModes)
	requireText(t, plan, "indexed literal results=6 integer", "indexed literal results=4 text")
	excludeText(t, run(t, "explain", source(t, returns), "--no-opt", "--ir"), "indexed literal results=")
	// An unused failing arm and an environment-dependent arm both
	// disqualify a family. Only evaluate the selected equation.
	const mixed = `Word 1 ← "ok"
Word 2 ← "maybe"
Word 3 ← ↯ "bad"
Word 4 ← "none"
Use x ← Word x
⎕ std.io.console.Print (Use 1) ≡ "ok"
⎕ std.io.console.Print (Use 2) ≡ "maybe"
`
	plan = verifyCellModes(t, mixed, 2, cpuModes)
	requireText(t, plan, "indexed literal equations=4 integer")
	excludeText(t, plan, "indexed literal results=4 integer")
	// A projection collision, a different scalar kind and a vector all
	// preserve the original selector and its error site.
	compareFaults(t, `Key "abcdAend!" ← 1
Key "abcdBend!" ← 2
Key "abcdCend!" ← 3
Key "abcdDend!" ← 4
N 1 ← 1
N 2 ← 2
N 3 ← 3
N 4 ← 4
Run i ←
    i ≡ "0" : Key "abcdZend!"
    i ≡ "1" : N 101
    i ≡ "2" : N 2u8
    N [2]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Run env.argv[0]
`, 4, "no matching equation")
	compareFaults(t, `Step "red" ← 1
Step "green" ← 2
Step "blue" ← ↯ "selected body"
Step "amber" ← 4
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Step "blue"
`, 1, "selected body")
}
