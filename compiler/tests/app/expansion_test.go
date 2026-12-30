package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

func TestExpansions(t *testing.T) {
	t.Run("tables", testExpansionValues)
	t.Run("diagnostics", testExpansionFailures)
}

const variableBits = `a Glue b ← ⊂ (⊃ a) , ⊃ b
Piece c∷u8 ←
    c = 0u8 : ⊂ b""
    c = 1u8 : ⊂ b"ABCDEFGH"
    c < 10u8 : ⊂ (c + 10u8)‿c‿c
    c = 254u8 : ⊂ 255u8‿0u8
    ⊂ [c]

Sequence data ← ⊃ Glue/ Piece data
Tree data ← ⊃ Glue/₂ Piece data
Only c∷u8 ←
    c = 0u8 : ⊂ b""
    c < 128u8 : ⊂ [c]
    ⊂ b"??"
Ascii data ← std.text.FromUtf8 ⊃ Glue/ Only data
Direct data ← text ⊥ ⊃ Glue/ Only data
Balanced data ← text ⊥ ⊃ Glue/₂ Only data
Discard c∷u8 ← ⊂ b""
Blank data ← std.text.FromUtf8 ⊃ Glue/₂ Discard data
`

func wantSequence(data []byte) []byte {
	var out []byte
	for _, c := range data {
		switch {
		case c == 0:
		case c == 1:
			out = append(out, "ABCDEFGH"...)
		case c < 10:
			out = append(out, c+10, c, c)
		case c == 254:
			out = append(out, 255, 0)
		default:
			out = append(out, c)
		}
	}
	return out
}

func escapedComponent(s string) string {
	var word strings.Builder
	const alphabet = "0123456789ABCDEF"
	for i := 0; i < len(s); i++ {
		c := s[i]
		if (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || strings.IndexByte("-._~", c) >= 0 {
			word.WriteByte(c)
		} else {
			word.WriteByte('%')
			word.WriteByte(alphabet[c>>4])
			word.WriteByte(alphabet[c&15])
		}
	}
	return word.String()
}

func testExpansionValues(t *testing.T) {
	root := t.TempDir()
	var lines strings.Builder
	n := 0
	add := func(data []byte, word string) {
		n++
		var ascii strings.Builder
		for _, c := range data {
			if c >= 128 {
				ascii.WriteString("??")
			} else if c != 0 {
				ascii.WriteByte(c)
			}
		}
		fmt.Fprintf(&lines, "%x|%x|%x|%s|%s\n", data, wantSequence(data), ascii.String(), hex.EncodeToString([]byte(word)), escapedComponent(word))
	}
	rng := rand.New(rand.NewSource(4167))
	letters := []rune("aZ.b~0!%/_+?&:éю💙\U00010000\x00\n\t")
	lengths := []int{127, 128, 129, 255, 256, 257, 511, 512, 513, 1023, 1024, 1025, 2049, 4095, 4096, 4097, 8201}
	for size := 1; size <= 97; size++ {
		lengths = append(lengths, size)
	}
	for _, size := range lengths {
		data := make([]byte, size)
		var s strings.Builder
		for i := range data {
			data[i] = byte(rng.Uint32())
			s.WriteRune(letters[rng.Intn(len(letters))])
		}
		add(data, s.String())
	}
	for i := 0; i < 256; i++ {
		data := []byte(strings.Repeat("x", 96))
		data[i%32] = byte(i)
		data[95] = byte(i)
		add(data, strings.Repeat("q", i%65)+string(rune(i))+strings.Repeat("Z", 64))
	}
	add([]byte{0}, "")
	add([]byte(strings.Repeat("a", 9000)), strings.Repeat("abc_9~Z.", 1200))
	add(make([]byte, 9000), "\x00")
	add([]byte(strings.Repeat("\x01", 9000)), strings.Repeat("%", 3000))
	save(t, filepath.Join(root, "values"), lines.String())
	app := source(t, variableBits+`Check ⟨state: i, item: line⟩ ←
    p ← "|" std.text.Split line.text
    ⟨bytes: data⟩ ↞ std.bytes.Unhex p[0]
    ⟨bytes: expected⟩ ↞ std.bytes.Unhex p[1]
    ⟨bytes: letters⟩ ↞ std.bytes.Unhex p[2]
    ⟨bytes: word⟩ ↞ std.bytes.Unhex p[3]
    ⟨decoded: original⟩ ↞ std.text.FromUtf8 word
    encoded ← std.uri.Escape original
    encoded ≢ p[4] : ⟨stop: ⟨escape: i⟩⟩
    (std.uri.Unescape encoded) ≢ ⟨decoded: original⟩ : ⟨stop: ⟨unescape: i⟩⟩
    expected ≢ Tree data : ⟨stop: ⟨tree: i⟩⟩
    expected ≢ Sequence data : ⟨stop: ⟨fold: i⟩⟩
    (Ascii data) ≢ std.text.FromUtf8 letters : ⟨stop: ⟨ascii: i⟩⟩
    (Blank data) ≢ ⟨decoded: ""⟩ : ⟨stop: ⟨blank: i⟩⟩
    (Direct data) ≢ text ⊥ letters : ⟨stop: ⟨direct: i⟩⟩
    (Balanced data) ≢ text ⊥ letters : ⟨stop: ⟨balanced: i⟩⟩
    ⟨continue: i + 1⟩
⎕ Run input ← ⎕ input std.task.stream.FoldUntil ⟨initial: 0, step: Check⟩
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "values", run: Run⟩
    log ← ⎕ std.io.console.Print reply
    0
`)
	grant := "files=read:" + root
	ir := run(t, "explain", app, "--grant", grant, "--ir")
	for _, op := range []string{"hp_expand_fold ", "hp_expand_tree ", "hp_expand_fold_text ", "hp_expand_tree_text ", "hp_expand_fold_decode ", "hp_expand_tree_decode ", "Escape  expanded ASCII"} {
		if !strings.Contains(ir, op) {
			for _, s := range strings.Split(ir, "\n") {
				if strings.Contains(s, "expand") {
					t.Log(s)
				}
			}
			t.Fatalf("missing %s", op)
		}
	}
	for _, mode := range [][]string{nil, {"--scalar"}, {"--sse2"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app, "--grant", grant}, mode...)...), []string{fmt.Sprintf("⟨finished: %d⟩", n)})
	}
}

func testExpansionFailures(t *testing.T) {
	body := variableBits + `Overflow c∷u8 ← ⊂ [c + 1u8]
Short c∷u8 ←
    alphabet ← b"0123456789ABCDE"
    ⊂ alphabet[16‿16 ⊤ ⊥ c]
Small c∷u8 ←
    alphabet ← b"0123456789ABCDEF"
    ⊂ alphabet[2‿16 ⊤ ⊥ c]
Try key ←
    key ≡ "0" : Ascii 9
    key ≡ "1" : Tree 1u8
    key ≡ "2" : Ascii b""
    key ≡ "3" : Sequence "first"‿"last"
    key ≡ "4" : ⊃ Glue/₂ Overflow b"some words" , [255u8]
    key ≡ "5" : ⊃ Glue/₂ Short b"hello world"
    key ≡ "6" : ⊃ Glue/₂ Small 0u8‿1u8‿32u8
    key ≡ "7" : Ascii 2‿2 ⍴ b"abcd"
    key ≡ "8" : Direct b""
    key ≡ "9" : Balanced 2‿2 ⍴ b"abcd"
    key ≡ "10" : Direct 1u8
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`
	ir := run(t, "explain", source(t, body), "--ir", "--grant", "argv")
	if n := strings.Count(ir, "hp_expand_tree "); n != 1 {
		t.Errorf("expected 1 safe tree, got %d", n)
	}
	compareFaults(t, body, 11, "")
}
