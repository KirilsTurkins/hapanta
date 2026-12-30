package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Exercise all native and overlapping widths, matching the first,
// middle and last spelling as well as a closing empty alternative.
func testInlineMembership(t *testing.T) {
	var defs, checks strings.Builder
	count := 0
	check := func(expr string, want bool) {
		fmt.Fprintf(&checks, "⎕ std.io.console.Print (%s) ≡ %t\n", expr, want)
		count++
	}
	for n := 1; n <= 16; n++ {
		s := "abcdefghijklmnop"[:n]
		a := strings.Repeat("X", n)
		z := strings.Repeat("Z", n)
		opts := []string{a, s, z, s, ""}
		var words []string
		for _, w := range opts {
			words = append(words, strconv.Quote(w))
		}
		fmt.Fprintf(&defs, "Matches%d x ← x ∊ %s\n", n, strings.Join(words, "‿"))
		fmt.Fprintf(&defs, "Reject%d x ←\n    ¬ x ∊ %s : 7\n    2\n", n, strings.Join(words, "‿"))
		inputs := []string{s, a, z, "", s + "!", strings.Repeat("X", 160)}
		for i := range s {
			inputs = append(inputs, s[:i]+"!"+s[i+1:])
		}
		for _, v := range inputs {
			ok := v == a || v == z || v == s || v == ""
			check(fmt.Sprintf("Matches%d %q", n, v), ok)
			check(fmt.Sprintf("7 ≡ Reject%d %q", n, v), !ok)
		}
	}

	defs.WriteString(`Check x ←
    x ∊ ""‿"Ω"‿"xyz"‿"acb"‿"single"‿"🚀β"‿"abcdxyz"‿"λ一" : true
    false
Repeated x ← x ∊ "a"‿"a"‿"a"
Wide x ← x ∊ "a"‿"abcdefghijklmnopq"
Many x ← x ∊ "0"‿"1"‿"2"‿"3"‿"4"‿"5"‿"6"‿"7"‿"8"
Single x ← x ∊ ["a"]
⎕ Saved x ←
    answer ← x ∊ "ok"‿"next"
    _ ← ⎕ std.io.console.Print answer ≡ true‿false
    answer
`)
	for i, x := range []string{"", "Ω", "xyz", "acb", "single", "🚀β", "abcdxyz", "λ一", "Ωλ", "single!", "λ二", "no"} {
		check("Check "+strconv.Quote(x), i < 8)
	}
	check(`Repeated "a"`, true)
	check(`Repeated ""`, false)
	check(`Wide "abcdefghijklmnopq"`, true)
	check(`Many "9"`, false)
	check(`Single "a"`, true)
	check(`Single "b"`, false)
	check(`(Matches3 "abc"‿"xyz"‿"") ≡ true‿false‿true`, true)
	check(`(Matches3 ("abc"‿"xyz")@[row]) ≡ (true‿false)@[row]`, true)
	check(`(Matches3 ["abc"]) ≡ [true]`, true)
	check(`(Matches3 0 ↑ ["abc"]) ≡ 0 ↑ [true]`, true)
	checks.WriteString("values ← ⎕ Saved \"ok\"‿\"miss\"\n⎕ std.io.console.Print values ≡ true‿false\n")
	count += 2
	plan := verifyCellModes(t, defs.String()+checks.String(), count, cpuModes)
	for n := 1; n <= 16; n++ {
		for _, name := range []string{"Matches", "Reject"} {
			requireText(t, plan, fmt.Sprintf("%s%d  inline text membership=1", name, n))
		}
	}
	for _, name := range []string{"Repeated", "Check", "Saved"} {
		requireText(t, plan, name+"  inline text membership=1")
	}
	for _, name := range []string{"Wide", "Many"} {
		excludeText(t, plan, name+"  inline text membership=")
	}
	compareFaults(t, defs.String()+`Bad x ←
    x ≡ "0" : Check ["Ω"]
    x ≡ "1" : Reject4 ["abcd"]
    x ≡ "2" : Check "a"‿"b"
    x ≡ "3" : Reject2 0 ↑ ["a"]
    Check ("a"‿"b")@[index]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
	t.Logf("verified %d answers in %d modes", count, len(cpuModes))
}
