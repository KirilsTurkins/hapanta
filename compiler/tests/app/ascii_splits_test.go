package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Observe every field, including empties and interior cuts. The input
// arrives at run time, with the delimiter known at the owning call.
func testAsciiSplits(t *testing.T) {
	const ops = `Parts x ← "/" std.text.Split x
Many x ← "::" std.text.Split x
Unicode x ← "β" std.text.Split x
key Dynamic x ← key std.text.Split x
Length x ← ≢ "/" std.text.Split x
Tab x ← "\t" std.text.Split x
`
	const program = ops + `Hex x ← std.bytes.Hex ⊤ x
Evaluate line ←
    parts ← Parts line
    ":" std.text.Join (std.text.Show ≢ parts)‿(Hex parts[0])‿(Hex parts[¯1])‿(Hex "!" std.text.Join parts)
`
	var lines, want []string
	add := func(line string) {
		parts := strings.Split(line, "/")
		encode := func(x string) string { return hex.EncodeToString([]byte(x)) }
		lines = append(lines, line)
		want = append(want, fmt.Sprintf("%d:%s:%s:%s", len(parts), encode(parts[0]), encode(parts[len(parts)-1]), encode(strings.Join(parts, "!"))))
	}
	for n := 0; n <= 193; n++ {
		add(strings.Repeat("/", n))
		add(strings.Repeat("x", n))
		add(strings.Repeat("p", n) + "/a/\x00/🍵/é//")
		add(strings.Repeat("x", n) + "/" + strings.Repeat("y", 193-n))
		add(strings.Repeat("/.//\x00x", 33)[:n])
	}
	for _, n := range []int{1021, 1022, 1023, 1024, 1025, 1031, 1055, 1087, 1088, 2048, 2049, 4094, 4095, 8191, 16384, 32766} {
		add(strings.Repeat("a", n) + "🌱//b/λ")
		add(strings.Repeat("z", n) + "/")
	}
	// More descriptors than fit in a single transient space.
	add(strings.Repeat("/", 18000))
	plan := checkLineModes(t, tool(t), program, lines, want, cpuModes)
	requireText(t, plan, "Parts  direct text splits=1", "Parts  ASCII split scans=1", "ASCII split masks ")
	t.Logf("verified %d materialized splits in %d modes", len(lines), len(cpuModes))

	plan = verifyCellModes(t, ops+`⎕ Hold x ←
    fields ← "/" std.text.Split x
    _ ← ⎕ std.io.console.Print (≢ fields) ≡ 4
    fields
⎕ std.io.console.Print (Many "a::β::::") ≡ "a"‿"β"‿""‿""
⎕ std.io.console.Print (Unicode "abcββxyz") ≡ "abc"‿""‿"xyz"
⎕ std.io.console.Print ("/" Dynamic "a/b") ≡ "a"‿"b"
⎕ std.io.console.Print 3 ≡ Length "x//"
⎕ std.io.console.Print (Tab "ab\tc\t") ≡ "ab"‿"c"‿""
fields ← ⎕ Hold "α//b/"
⎕ std.io.console.Print fields ≡ "α"‿""‿"b"‿""
`, 7, cpuModes)
	requireText(t, plan, "Hold  request continuations=1", "Hold  ASCII split scans=1", "Tab  ASCII split scans=1", "Length  direct split counts=1")
	for _, name := range []string{"Many", "Unicode", "Dynamic", "Length"} {
		excludeText(t, plan, name+"  ASCII split scans=")
	}

	compareFaults(t, ops+`Bad key ←
    key ≡ "0" : Parts 1
    key ≡ "1" : Parts b"a/b"
    key ≡ "2" : Parts "a"‿"b"
    (Parts "a/b")[2]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, ".hap:")
}
