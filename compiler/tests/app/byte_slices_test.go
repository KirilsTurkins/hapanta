package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

func testByteSlices(t *testing.T) {
	var definitions, checks strings.Builder
	count := 0
	check := func(expr string, want bool) {
		fmt.Fprintf(&checks, "⎕ std.io.console.Print (%s) ≡ %t\n", expr, want)
		count++
	}
	spell := func(s string) string { return "b" + strconv.Quote(s) }
	for n := 1; n <= 16; n++ {
		s := "abcdefghijklmnop"[:n]
		key := spell(s)
		fmt.Fprintf(&definitions, "Head%d x ← ((%d ⌊ ≢ x) ↑ x) ≡ %s\n", n, n, key)
		fmt.Fprintf(&definitions, "Tail%d x ← %s ≢ ((- ((≢ x) ⌊ %d)) ↑ x)\n", n, key, n)
		fmt.Fprintf(&definitions, "First%d x ← %s ≡ (%d ↑ x)\n", n, key, n)
		fmt.Fprintf(&definitions, "Last%d x ← (¯%d ↑ x) ≢ %s\n", n, n, key)
		inputs := []string{"", s[:n-1], s, s + "tail", "head" + s, s + strings.Repeat("X", 127), strings.Repeat("9", 128) + s}
		for i := range s {
			inputs = append(inputs, s[:i]+"!"+s[i+1:])
		}
		for _, raw := range inputs {
			prefix, suffix := strings.HasPrefix(raw, s), strings.HasSuffix(raw, s)
			call := func(name string) string { return fmt.Sprintf("%s%d %s", name, n, spell(raw)) }
			check(call("Head"), prefix)
			check(call("Tail"), !suffix)
			if len(raw) >= n {
				check(call("First"), prefix)
				check(call("Last"), !suffix)
			}
		}
	}
	definitions.WriteString(`Route x ←
    raw ← std.text.Utf8 x
    ((12 ⌊ ≢ raw) ↑ raw) ≡ b"/assets/img/" : true
    false
Ends x ← b"xyz" ≡ (¯3 ↑ ⊤ x)
Begin x ← (3 ↑ ⊤ x) ≡ b"abc"
Shared x ←
    raw ← ⊤ x
    cut ← (3 ⌊ ≢ raw) ↑ raw
    (cut ≡ b"abc") ∧ (cut ≡ 3 ↑ raw)
Different x ← ((3 ⌊ ≢ x) ↑ b"abc") ≡ b"abc"
Wider x ← ((4 ⌊ ≢ x) ↑ x) ≡ b"abc"
Unrelated x ← ((3 ⌊ ≢ x) ↑ ⊤ x) ≡ b"abc"
Over x ← (17 ↑ x) ≡ b"abcdefghijklmnopq"
⎕ Saved x ←
    part ← 3 ↑ x
    saved ← part ≡ b"abc"
    _ ← ⎕ std.io.console.Print saved
    part
`)
	for _, x := range []string{"", "/assets/img", "/assets/img/", "/assets/img/19", "/assets/img🚀", "/assets/im💡", "/assets/img/東京"} {
		check("Route "+strconv.Quote(x), strings.HasPrefix(x, "/assets/img/"))
	}
	for _, x := range []string{"abc", "🚀", "abcλ", "abc東京xyz", "abc⍵xyz", "aβ", "xyz", "🚀xyz", "βabc"} {
		check("Ends "+strconv.Quote(x), strings.HasSuffix(x, "xyz"))
		check("Begin "+strconv.Quote(x), strings.HasPrefix(x, "abc"))
	}
	check(`Shared "abcd"`, true)
	check(`Different b"x"`, false)
	check(`Wider b"abc!"`, false)
	check(`Unrelated "βλ"`, false)
	check(`Over b"abcdefghijklmnopqr"`, true)
	check(`Head3 [97u8 ⋄ 98u8 ⋄ 99u8]`, true)
	check(`Head3 [97u8‿120u8 ⋄ 98u8‿120u8 ⋄ 99u8‿120u8]`, false)
	check(`First3 [97u8] , b"bc"`, true)
	check(`Head3 (std.bytes.Unhex "61626300ff").bytes`, true)
	check(`Tail3 (std.bytes.Unhex "00ff616263").bytes`, false)
	checks.WriteString("taken ← ⎕ Saved b\"abcd\"\n⎕ std.io.console.Print taken ≡ b\"abc\"\n")
	count += 2
	plan := verifyCellModes(t, definitions.String()+checks.String(), count, cpuModes)
	for _, verb := range []string{"Head", "Tail", "First", "Last"} {
		for n := 1; n <= 16; n++ {
			requireText(t, plan, fmt.Sprintf("%s%d  direct byte slice comparisons=1", verb, n))
		}
	}
	for _, name := range []string{"Route", "Ends", "Begin"} {
		requireText(t, plan, name+"  direct byte slice comparisons=1")
	}
	for _, name := range []string{"Shared", "Different", "Wider", "Unrelated", "Over", "Saved"} {
		excludeText(t, plan, name+"  direct byte slice comparisons=")
	}
	// The checked text conversion reports its declaration in text.hap.
	// Compare complete diagnostics, allowing both source paths.
	compareFaults(t, definitions.String()+`Bad n ←
    n ≡ "0" : First3 b"x"
    n ≡ "1" : Last3 b"ab"
    n ≡ "2" : First16 b""
    n ≡ "3" : Begin "β"
    n ≡ "4" : Ends ""
    n ≡ "5" : Route 7
    n ≡ "6" : First3 ⟨x: 1⟩
    Last3 b"bc"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 8, ".hap:")
	t.Logf("verified %d answers in %d modes", count, len(cpuModes))
}
