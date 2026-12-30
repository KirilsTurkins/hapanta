package app

import (
	"fmt"
	"strings"
	"testing"
)

// Use an independent byte-string oracle on valid UTF-8. A nonempty match
// cannot start on a continuation byte, even with combining characters.
func TestLimitedReplacement(t *testing.T) {
	env := installed(t)
	var body strings.Builder
	body.WriteString("\"Replace at most the specified number of literals\" ⊨\n")
	for _, sample := range [][3]string{
		{"aaaaaaa", "aa", "aba"}, {"🥝:🥝:🥝", "🥝", ""}, {"ééé", "é", "é"},
		{"==one====two==", "==", "="}, {"abc", "abcd", "x"}, {"", "x", "y"},
	} {
		s, find, with := sample[0], sample[1], sample[2]
		for _, n := range []int{0, 1, 2, 3, 7} {
			fmt.Fprintf(&body, "    (std.text.Replace ⟨in: %q, find: %q, with: %q, limit: %d⟩) ≡ %q\n", s, find, with, n, strings.Replace(s, find, with, n))
		}
	}
	path := env.write(t, body.String())
	for _, mode := range bothModes {
		env.test(t, path, 1, mode...)
	}
	for _, input := range []string{`find: "", limit: 0`, `find: "x", limit: ¯1`, `find: "x", limit: 1r2`} {
		env.fault(t, `⎕ std.io.console.Print std.text.Replace ⟨in: "xx", with: "z", `+input+"⟩", "text.hap")
	}
}

func TestNonTrialNumericBoundaries(t *testing.T) {
	env := installed(t)
	for _, spec := range []string{
		"items: 1‿2, correction: 1r2",
		"items: 1‿2, correction: ¯1",
		"items: 1‿2, frequencies: [1], correction: 0",
		"items: (1‿2)@[a], frequencies: (1‿1)@[b], correction: 0",
		"items: 1‿2, frequencies: 1r2‿1r2, correction: 0",
	} {
		env.fault(t, "⎕ std.io.console.Print std.math.stats.Variance ⟨"+spec+"⟩", "stats.hap")
	}
	var body strings.Builder
	body.WriteString("\"Round rational halves to the nearest integer away from zero\" ⊨\n")
	integer := func(n int) string {
		return strings.Replace(fmt.Sprint(n), "-", "¯", 1)
	}
	for n := -21; n <= 21; n++ {
		want := (n + 2) / 4
		if n < 0 {
			want = (n - 2) / 4
		}
		fmt.Fprintf(&body, "    (\"nearestAway\" std.math.number.Round %sr4) ≡ %s\n", integer(n), integer(want))
	}
	body.WriteString("\n\"All endpoint combinations retain exact scalar comparisons\" ⊨\n")
	for i := 0; i < 4; i++ {
		left, right := i&1 != 0, i&2 != 0
		fmt.Fprintf(&body, "    rule%d ← \"v\" std.web.form.Range ⟨low: 0, high: 2, includeLow: %t, includeHigh: %t⟩\n", i, left, right)
		for v := -1; v <= 3; v++ {
			valid := v == 1 || v == 0 && left || v == 2 && right
			fmt.Fprintf(&body, "    (\"valid\" ⍙ rule%d std.web.form.Check ⟨v: %s⟩).exists ≡ %t\n", i, integer(v), valid)
		}
	}
	path := env.write(t, body.String())
	for _, mode := range bothModes {
		env.test(t, path, 2, mode...)
	}
	env.fault(t, `⎕ std.io.console.Print "v" std.web.form.Range ⟨low: 1, high: 0⟩`, "form.hap")
	env.fault(t, `⎕ std.io.console.Print "v" std.web.form.Range ⟨low: 0, high: 1, includeLow: "false"⟩`, "form.hap")
}
