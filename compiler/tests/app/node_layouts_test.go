package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// A successful split always owns the last descriptor. Exercise both
// endpoints, untrusted ordinals and downstream uses of the text view.
func testNodeLayouts(t *testing.T) {
	const ops = `Kind x ←
    fields ← "/" std.text.Split x
    fields[0] ≡ "read" : 1
    fields[0] ≡ "read-all" : 2
    fields[0] ≡ "write" : 3
    4
Summary x ←
    fields ← "/" std.text.Split x
    ⟨n: ≢ fields, ok: fields[0] ∊ "read"‿"write"‿"", last: ≢ ⊤ fields[¯1], first: fields[0]⟩
Bytes x ←
    raw ← ⊤ x
    0 = ≢ raw : 256
    raw[0]
⎕ Saved x ←
    fields ← "/" std.text.Split x
    _ ← ⎕ std.io.console.Print (≢ fields) ≡ 2
    fields[1] ≡ "kept"
`
	const program = ops + `Evaluate line ←
    s ← Summary line
    ":" std.text.Join (std.text.Show Kind line)‿(std.text.Show s.n)‿(std.text.Show s.ok)‿(std.text.Show s.last)‿(std.bytes.Hex ⊤ s.first)
`
	var lines, want []string
	for _, head := range []string{"", "read", "write", "read-all", "read-All", "read!", "read0", "read\x00", "δ", "界🌿", "other"} {
		for _, n := range []int{0, 1, 7, 8, 31, 32, 63, 64, 65, 125, 127, 128, 255, 1021, 1024, 1025} {
			for _, tail := range []string{"", "/λ/", "//tail", "/\x00終"} {
				line := head + strings.Repeat("x", n) + tail
				words := strings.Split(line, "/")
				kind := map[string]int{"read": 1, "read-all": 2, "write": 3}[words[0]]
				if kind == 0 {
					kind = 4
				}
				lines = append(lines, line)
				want = append(want, fmt.Sprintf("%d:%d:%t:%d:%s", kind, len(words), kind == 1 || kind == 3 || words[0] == "", len(words[len(words)-1]), hex.EncodeToString([]byte(words[0]))))
			}
		}
	}
	plan := checkLineModes(t, tool(t), program, lines, want, cpuModes)
	requireText(t, plan, "Summary  proved node layouts=", "Kind  proved node layouts=")
	t.Logf("verified %d layout chains in %d modes", len(lines), len(cpuModes))

	plan = verifyCellModes(t, ops+`Names x ←
    names ← ⍙ x
    0 = ≢ names : true
    (names[0] ≡ "a") ∧ names[¯1] ≡ "b"
Unknown x ← x[0] ≡ "read"
Identity x ←
    value ← std.text.Replace ⟨in: x, find: "/", with: "/"⟩
    value ≡ "kept"
index Piece x ←
    fields ← "/" std.text.Split x
    ⟨n: ≢ fields, item: fields[index]⟩
⎕ std.io.console.Print (Bytes "first") ≡ 102u8
⎕ std.io.console.Print (Bytes "") ≡ 256
⎕ std.io.console.Print Names ⟨⟩
⎕ std.io.console.Print Names ⟨a: 1, b: 2⟩
⎕ std.io.console.Print Unknown ("read"‿"write")@[key]
⎕ std.io.console.Print Identity "kept"
⎕ std.io.console.Print (¯1 Piece "a/b") ≡ ⟨n: 2, item: "b"⟩
⎕ std.io.console.Print (0u8 Piece "a/b") ≡ ⟨n: 2, item: "a"⟩
⎕ std.io.console.Print (1i64 Piece "a/b") ≡ ⟨n: 2, item: "b"⟩
⎕ std.io.console.Print (1‿0 Piece "a/b") ≡ ⟨n: 2, item: "b"‿"a"⟩
⎕ std.io.console.Print (false‿true Piece "a/b") ≡ ⟨n: 2, item: ["b"]⟩
answer ← ⎕ Saved "one/kept"
⎕ std.io.console.Print answer
`, 13, cpuModes)
	requireText(t, plan, "Saved  request continuations=1", "Names  proved node layouts=")
	excludeText(t, plan, "Unknown  proved node layouts=", "Identity  proved node layouts=")
	compareFaults(t, ops+`Bad key ←
    words ← "/" std.text.Split key
    key ≡ "0" : words[1] ≡ "abc"
    key ≡ "1" : words[¯2]
    key ≡ "2" : (⍙ ⟨⟩)[0]
    key ≡ "3" : (⊤ key)[1]
    Summary 1
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, ".hap:")
}
