package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Every length uses the same equation. Vary each byte of a matching
// value independently so checking just a prefix or suffix can't pass.
func testSpellingCases(t *testing.T) {
	var helpers, tests strings.Builder
	var expected []string
	check := func(expr string, want int) {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print %s\n", expr)
		expected = append(expected, strconv.Itoa(want))
	}
	for _, test := range []struct{ name, prefix string }{{"Class", ""}, {"Bytes", "b"}} {
		spell := func(s string) string { return test.prefix + strconv.Quote(s) }
		fmt.Fprintf(&helpers, "%s x ←\n", test.name)
		for n := 0; n <= 16; n++ {
			s := "abcdefghijklmnop"[:n]
			fmt.Fprintf(&helpers, "    x ≡ %s : %d\n", spell(s), n+1)
			check(test.name+" "+spell(s), n+1)
			for i := range s {
				check(test.name+" "+spell(s[:i]+"!"+s[i+1:]), 0)
			}
		}
		// Same size, consecutive and non-consecutive duplicates. If a
		// length has multiple matches, the first source arm wins.
		helpers.WriteString("    x ≡ " + spell("aXc") + " : 18\n")
		helpers.WriteString("    x ≡ " + spell("aXc") + " : 19\n")
		helpers.WriteString("    x ≡ " + spell("abc") + " : 20\n")
		helpers.WriteString("    0\n")
		check(test.name+" "+spell("aXc"), 18)
		check(test.name+" "+spell("abcdefghijklmnopq"), 0)
		for _, other := range []string{"1", "1i64", "97u8", "false", "1‿2", "⟨a: 1⟩", "\"a\"‿\"b\"", "3u32", "⟨⟩"} {
			check(test.name+" "+other, 0)
		}
	}
	helpers.WriteString(`Route word ←
    "/alpha/blue" ≡ word : ⟨index: 1⟩
    ¬ (word ≢ "/alpha/gold") : ⟨index: 2⟩
    word ≡ "/alpha/gray" : ⟨index: 3⟩
    ⟨index: 0⟩
Wide word ←
    word ≡ "λ🐈" : 1
    word ≡ "λ🐱" : 2
    word ≡ "λ" : 3
    0
a Different b ←
    a ≡ "a" : 1
    b ≡ "b" : 2
    0
Mixed word ←
    word ≡ "one" : 1
    word ≡ b"one" : 2
    0
Nested word ←
    word ≡ "a" : 1
    word ≡ "b" : 2 + ≢ word
    word ≡ "c" : 4
    word ≡ "d" : 5
    0
Observed word ←
    same ← word ≡ "a"
    same : ⟨hit: same, id: 7⟩
    word ≡ "b" : 2
    0
⎕ Saved word ←
    word ≡ "go" : 1
    _ ← ⎕ std.io.console.Print 33
    word ≡ "skip" : 2
    0
`)
	for i, path := range []string{"/alpha/pink", "/alpha/blue", "/alpha/gold", "/alpha/gray"} {
		for _, arg := range []string{strconv.Quote(path), `text ⊥ std.text.Utf8 ` + strconv.Quote(path), `text ⊥ 1 ↓ b"x` + path + `"`} {
			check("(Route "+arg+").index", i)
		}
	}
	for i, s := range []string{"λ🐰", "λ🐈", "λ🐱", "λ"} {
		check("Wide "+strconv.Quote(s), i)
	}
	for i, s := range []string{"e", "a", "b", "c", "d"} {
		check("Nested "+strconv.Quote(s), []int{0, 1, 3, 4, 5}[i])
	}
	check(`Bytes "abc"`, 0)
	check(`Class b"abc"`, 0)
	check(`Bytes [97u8]`, 2)
	check(`Bytes b"abc"@[item]`, 0)
	check(`"z" Different "b"`, 2)
	check(`"a" Different "b"`, 1)
	check(`Mixed "one"`, 1)
	check(`Mixed b"one"`, 2)
	check(`(Observed "a").id`, 7)
	check(`Observed "b"`, 2)
	tests.WriteString("a ← ⎕ Saved \"go\"\n⎕ std.io.console.Print a\nb ← ⎕ Saved \"skip\"\n⎕ std.io.console.Print b\n")
	expected = append(expected, "1", "33", "2")
	app := source(t, helpers.String()+tests.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Class  shared spelling tests=20", "Bytes  shared spelling tests=20", "Route  shared spelling tests=3", "Wide  shared spelling tests=3", "Nested  shared spelling tests=4")
	for _, name := range []string{"Different", "Mixed", "Observed", "Saved"} {
		excludeText(t, plan, name+"  shared spelling tests=")
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
	t.Logf("verified %d answers in %d modes", len(expected), len(cpuModes))
	compareFaults(t, `Bad x ←
    x ≡ "0" : 1 ÷ 0
    x ≡ "1" : (1‿2)[9]
    x ≡ "2" : ↯ "selected"
    ↯ "default"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}
