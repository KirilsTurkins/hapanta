package app

import (
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
)

var jsonBaseline = flag.String("json-baseline", "", "optional previously installed compiler for JSON compatibility")

func TestJSON(t *testing.T) {
	t.Run("strings", testJSONStrings)
	t.Run("compound", testJSONCompound)
	t.Run("encodingFaults", testJSONEncodingFaults)
	t.Run("decodeStrings", testJSONDecodeStrings)
	t.Run("decodeNumbers", testJSONDecodeNumbers)
	t.Run("flat", testJSONFlatRecord)
	t.Run("stringObjects", testJSONStringObjects)
	t.Run("navigation", testJSONNavigation)
	t.Run("openMessages", testJSONOpenMessages)
	t.Run("canonical", testJSONCanonical)
	t.Run("decodeContainers", testJSONDecodeContainers)
	t.Run("vectors", testJSONVectors)
	t.Run("columns", testJSONColumns)
	t.Run("columnLimits", testJSONColumnLimits)
	t.Run("budgets", testJSONBudgets)
	t.Run("depth", testJSONDeep)
	t.Run("guardLimits", testJSONLimitFaults)
}

// Exercise the token reader independently of the cursor index. Go supplies
// the syntax oracle for every prefix. Duplicate names, numeric limits and
// UTF-16 surrogate pairing have stricter rules in the editor protocol.
func testJSONOpenMessages(t *testing.T) {
	var inputs, expected []string
	add := func(s string, accept bool) {
		inputs = append(inputs, hex.EncodeToString([]byte(s)))
		if accept {
			expected = append(expected, "ok")
		} else {
			expected = append(expected, "malformed")
		}
	}
	for _, s := range []string{
		`{"jsonrpc":"2.0","id":9,"params":{"a.b":[null,2.5,true,"λ🚀"]}}`,
		`[{"\u0000":0,"":false,"~":{},"\\":"\uD83D\uDE80"},[],3.25e-4]`,
		" \r\n[42,\t-9, \"\\\"quoted\\\"\", [null]]  ",
	} {
		for i := 1; i <= len(s); i++ {
			add(s[:i], json.Valid([]byte(s[:i])))
		}
	}
	for _, s := range []string{
		`{"nested":[{"a":1,"\u0061":2}]}`, `{"":"a","":"b"}`, `"\uD800"`, `"\uDC00"`,
		"\"\xff\"", "truefalse", "0.", "1e", "01", "[1,]", "null[]", "{:}", strings.Repeat("3", 65),
	} {
		add(s, false)
	}
	add(strings.Repeat("7", 64), true)
	for _, n := range []int{39, 40} {
		add(strings.Repeat("[", n)+"null"+strings.Repeat("]", n), n == 39)
	}
	checkLineApplication(t, `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    ("decoded" ⍙ std.dev.message.Decode data).exists : "ok"
    "malformed"
`, inputs, expected)
}

// A comparison against the archived compiler is optional. Every run
// checks the same independent expectations, including unoptimized builds.
func jsonLines(t *testing.T, program string, inputs, expected []string) string {
	t.Helper()
	ir := checkLineApplication(t, program, inputs, expected)
	excludeText(t, ir, "hp_json_encode")
	if *jsonBaseline != "" {
		t.Run("previous", func(t *testing.T) { checkLineAppCompiler(t, *jsonBaseline, program, inputs, expected) })
	}
	t.Logf("verified %d messages", len(inputs))
	return ir
}

// This profile always spells a control as six bytes. Non-ASCII text is
// copied literally, even if an HTML renderer would escape the character.
func jsonQuoted(s string) string {
	var out strings.Builder
	out.WriteByte('"')
	for _, c := range s {
		switch {
		case c < 32:
			fmt.Fprintf(&out, "\\u%04x", c)
		case c == '"' || c == '\\':
			out.WriteByte('\\')
			out.WriteRune(c)
		default:
			out.WriteRune(c)
		}
	}
	out.WriteByte('"')
	return out.String()
}

func testJSONStrings(t *testing.T) {
	values := []string{"", "\"\\/\b\n\r\t\u0000", "🦊 αβγ <&>\u2028\u2029", "a\u0308", "表", "a\x00b", strings.Repeat("λ\x00\"key\\x", 4981)}
	for c := 0; c < 256; c++ {
		values = append(values, string(rune(c)))
	}
	rng := rand.New(rand.NewSource(613361))
	for i := 0; i <= 257; i++ {
		var v strings.Builder
		for j := 0; j < i; j++ {
			switch rng.Intn(4) {
			case 0:
				v.WriteRune(rune(rng.Intn(128)))
			case 1:
				v.WriteRune(0x10000 + rune(rng.Intn(0x100000)))
			case 2:
				v.WriteRune(0x800 + rune(rng.Intn(0xd000)))
			case 3:
				v.WriteString("\"\\")
			}
		}
		values = append(values, v.String())
	}
	var inputs, expected []string
	for _, s := range values {
		inputs = append(inputs, hex.EncodeToString([]byte(s)))
		expected = append(expected, jsonQuoted(s))
	}
	ir := jsonLines(t, `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    ⟨decoded: word⟩ ↞ std.text.FromUtf8 data
    (std.text.FromUtf8 std.formats.json.Encode word).decoded
`, inputs, expected)
	requireText(t, ir, "hp_expand_tree")
}

func testJSONCompound(t *testing.T) {
	const program = `Wire value ← (std.text.FromUtf8 std.formats.json.Encode value).decoded
leaf ← ⟨caption: "λ", due: ¯14i32, ok: true, end: ⟨⟩⟩
items ← (leaf‿leaf)@[entry]
matrix ← (2‿3 ⍴ ⍳ 6)@[row,col]
empty ← 2‿0‿3 ⍴ (0 ↑ [1])
nested ← ⟨items: items, matrix: matrix, title: "escaped \" title", empty: empty⟩
⎕ std.io.console.Print Wire nested
⎕ std.io.console.Print Wire 0‿3 ⍴ (0 ↑ [true])
⎕ std.io.console.Print Wire ¯0f64‿0f64‿0.125f64
⎕ std.io.console.Print Wire ¯0f32‿1.5f32
⎕ std.io.console.Print Wire 9999999999999999999999999999999999999999999999999
⎕ std.io.console.Print Wire ⟨⟩
`
	row := `{"caption":"λ","due":-14,"end":{},"ok":true}`
	want := []string{`{"empty":[[],[]],"items":[` + row + "," + row + `],"matrix":[[0,1,2],[3,4,5]],"title":"escaped \" title"}`,
		"[]", "[-0,0,0.125]", "[-0,1.5]", "9999999999999999999999999999999999999999999999999", "{}"}
	// Each dimension remains visible even beyond the recursive call
	// budget that a per-row callback would consume.
	dims := strings.Repeat("1‿", 127) + "1"
	path := source(t, program+"⎕ std.io.console.Print Wire "+dims+" ⍴ 3\n")
	want = append(want, strings.Repeat("[", 128)+"3"+strings.Repeat("]", 128))
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", path}, mode...)...), want)
	}
	plan := run(t, "explain", path, "--ir")
	requireText(t, plan, "hp_tail_join", "hp_form_part")
	excludeText(t, plan, "hp_json_encode")
}

func testJSONEncodingFaults(t *testing.T) {
	sourcePath := source(t, `key ← ⍠ ℤ
Encode mode ←
    mode ≡ "sealed" : std.formats.json.Encode ⟨private: key ⊂ 17⟩
    mode ≡ "form" : std.formats.json.Encode text
    mode ≡ "nan" : std.formats.json.Encode 0f64 ÷ 0f64
    mode ≡ "infinity" : std.formats.json.Encode ⟨x: 1f32 ÷ 0f32⟩
    mode ≡ "ratio" : std.formats.json.Encode 1r3
    std.formats.json.Encode ⊂ 17
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Encode env.argv[0]
    0
`)
	saved := map[string]string{}
	for i, mode := range bothModes {
		exe := filepath.Join(t.TempDir(), fmt.Sprintf("encoder%d.exe", i))
		run(t, append([]string{"build", sourcePath, "-o", exe, "--grant", "argv"}, mode...)...)
		for _, id := range []string{"sealed", "form", "nan", "infinity", "ratio", "box"} {
			answer := command{exit: 1}.execute(t, exe, id)
			if len(answer.stdout) != 0 {
				t.Fatalf("partial encoding for %s\n%s", id, answer.stdout)
			}
			err := string(answer.stderr)
			fragment := "unsupported JSON value"
			switch id {
			case "infinity", "nan":
				fragment = "JSON numbers must be finite"
			case "form":
				fragment = "cannot encode a form"
			}
			requireText(t, err, fragment)
			if original := saved[id]; original != "" && original != err {
				t.Fatalf("%s changed\n%s\n%s", id, original, err)
			}
			saved[id] = err
		}
	}
}

// Compare the structural fast path and its ordered fallback with an
// independent grammar. The seed has distinct keys separated by enough
// characters that one edit cannot turn them into duplicates.
func testJSONStringObjects(t *testing.T) {
	var inputs, expected []string
	check := func(s string) {
		inputs = append(inputs, hex.EncodeToString([]byte(s)))
		if json.Valid([]byte(s)) {
			expected = append(expected, "ok")
		} else {
			expected = append(expected, "bad")
		}
	}
	const seed = `{"alg":"x","mode":"{}[],:","id":""}`
	check(seed)
	for i := 0; i <= len(seed); i++ {
		if i < len(seed) {
			check(seed[:i] + seed[i+1:])
		}
		for _, c := range []byte("{}[],:\"\\\r\n\t \x00Ax9") {
			check(seed[:i] + string(c) + seed[i:])
			if i < len(seed) {
				check(seed[:i] + string(c) + seed[i+1:])
			}
		}
	}
	for _, n := range []int{1, 2, 7, 128, 1023, 2049} {
		fields := make([]string, n)
		for i := range fields {
			fields[i] = fmt.Sprintf(`"name%d":"λ } %d"`, i, n-i)
		}
		check("{" + strings.Join(fields, ",") + "}")
	}
	jsonLines(t, `Evaluate line ←
    ⟨bytes: bytes⟩ ↞ std.bytes.Unhex line
    ("parsed" ⍙ std.formats.json.Parse bytes).exists : "ok"
    "bad"
`, inputs, expected)
}
