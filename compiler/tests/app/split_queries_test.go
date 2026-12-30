package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Each line supplies arbitrary operand values. The oracle uses Go's
// left-to-right, non-overlapping semantics and retains empty fields.
func testSplitQueries(t *testing.T) {
	const ops = `Length x ← ≢ x.find std.text.Split x.in
Empty x ← 0 = ≢ x.find std.text.Split x.in
Full x ← 0 ≠ ≢ x.find std.text.Split x.in
index Field x ←
    parts ← x.find std.text.Split x.in
    parts[index]
Edit x ← x.with std.text.Join x.find std.text.Split x.in
`
	const program = ops + `Hex textValue ← std.bytes.Hex ⊤ textValue
Evaluate line ←
    columns ← "|" std.text.Split line
    edit ← ⟨find: columns[0], with: columns[1], in: columns[2]⟩
    n ← Length edit
    a ← 0 Field edit
    b ← ¯1 Field edit
    c ← (⌊ n ÷ 2) Field edit
    d ← Edit edit
    Empty edit : ↯ "empty split"
    ¬ Full edit : ↯ "nonempty split"
    d ≢ std.text.Replace edit : ↯ "replacement"
    ":" std.text.Join (std.text.Show n)‿(Hex a)‿(Hex b)‿(Hex c)‿(Hex d)
`
	var lines, want []string
	hexWord := func(s string) string { return hex.EncodeToString([]byte(s)) }
	add := func(key, glue, text string) {
		parts := strings.Split(text, key)
		n := len(parts)
		lines = append(lines, key+"|"+glue+"|"+text)
		want = append(want, fmt.Sprintf("%d:%s:%s:%s:%s", n, hexWord(parts[0]), hexWord(parts[n-1]), hexWord(parts[n/2]), hexWord(strings.ReplaceAll(text, key, glue))))
	}
	for _, pair := range [][2]string{{"/", "--"}, {"aa", "Z"}, {"aba", ""}, {"δ", "δ"}, {"αβγ", "🌤"}, {"🍵", "茶"}, {"a界🌎", "x"}, {"zzzzzzzzz", "!"}, {"aaaaaaaab", "a"}, {"界λ界λ", ".."}} {
		key, glue := pair[0], pair[1]
		for _, s := range []string{"", "x", "aaa", "ababa", "a\x00b", "éε界", key, key + "a" + key, key + key, "🍵" + key + "ϕ", strings.Repeat(key, 66) + "尾", strings.Repeat("a", 93) + key + "aa"} {
			add(key, glue, s)
		}
	}
	for _, n := range []int{1, 7, 8, 15, 16, 30, 31, 32, 33, 62, 63, 64, 65, 127, 128, 129, 257, 4097} {
		add("🌍", "/", strings.Repeat("a", n)+"🌍𐐷🌍")
	}
	// Every partial final block, plus adjacent markers on either side
	// of the vector boundary. The last vector may overlap earlier stores.
	word := []rune(strings.Repeat("ab/éZ", 40))
	for n := 1; n <= 193; n++ {
		add("/", ":", string(word[:n]))
		add("x", "?", strings.Repeat("x", n))
	}
	add("/", ":", strings.Repeat("é", 16383)+"/x")
	add("/", ":", strings.Repeat("é", 16384)+"/x")
	add("z", "", strings.Repeat("λ", 16385))
	add("x", "ab", strings.Repeat("é", 16383)+"x")
	add("x", "abc", strings.Repeat("é", 16383)+"x")
	plan := checkLineModes(t, tool(t), program, lines, want, cpuModes)
	requireText(t, plan, "Length  direct split counts=1", "Empty  direct split counts=1", "Full  direct split counts=1", "Field  direct split selections=1", "Edit  fused text replacements=1", "Replace  fused text replacements=1")
	t.Logf("verified %d split observations in %d modes", len(lines), len(cpuModes))

	plan = verifyCells(t, ops+`Both x ←
    words ← "/" std.text.Split x
    ⟨size: ≢ words, first: words[0]⟩
Branch x ←
    words ← "/" std.text.Split x
    x ≡ "unused" : "no"
    words[0]
⎕ Saved x ←
    words ← "/" std.text.Split x
    _ ← ⎕ std.io.console.Print true
    words[1]
⎕ Recover x ←
    word ← 1 Field x
    _ ← ⎕ std.io.console.Print true
    ⟨word: word, next: 1 + x.n⟩
⎕ Check x ←
    s ← ⎕ Saved x.in
    r ← ⎕ Recover x
    ⎕ std.io.console.Print (s ≡ "λ") ∧ r ≡ ⟨word: "λ", next: 1152921504606846976⟩
edit ← ⟨in: "a/λ/c", find: "/", n: 1152921504606846975⟩
⎕ std.io.console.Print (Both edit.in) ≡ ⟨size: 3, first: "a"⟩
⎕ std.io.console.Print (Branch edit.in) ≡ "a"
⎕ std.io.console.Print (0u8 Field edit) ≡ "a"
⎕ std.io.console.Print (1u32 Field edit) ≡ "λ"
⎕ std.io.console.Print (2u64 Field edit) ≡ "c"
⎕ std.io.console.Print (¯2i64 Field edit) ≡ "λ"
⎕ std.io.console.Print (0‿2‿1 Field edit) ≡ "a"‿"c"‿"λ"
⎕ std.io.console.Print (false‿true‿false Field edit) ≡ ["λ"]
⎕ Check edit
`, 11)
	requireText(t, plan, "Saved  request continuations=1", "Recover  request continuations=1", "Field  direct split selections=1")
	for _, name := range []string{"Both", "Branch", "Saved"} {
		excludeText(t, plan, name+"  direct split selections=", name+"  direct split counts=")
	}
	// The bracket belongs to the caller. Empty delimiters and failed
	// text checks belong to the imported source. Compare full locations.
	compareFaults(t, ops+`Bad key ←
    edit ← ⟨in: "a/λ/c", find: "/"⟩
    key ≡ "0" : ¯4 Field edit
    key ≡ "1" : 3 Field edit
    key ≡ "2" : 18446744073709551615u64 Field edit
    key ≡ "3" : Length ⟨in: "abc", find: ""⟩
    key ≡ "4" : Empty ⟨in: "abc", find: ""⟩
    key ≡ "5" : Edit ⟨in: "", find: "", with: "x"⟩
    key ≡ "6" : Edit ⟨in: "a/b", find: "/", with: 9⟩
    key ≡ "7" : Edit ⟨in: 7, find: "/"⟩
    key ≡ "8" : 1 Field ⟨in: "abc", find: 8⟩
    Edit ⟨in: "abc", find: ""⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 10, ".hap:")
}
