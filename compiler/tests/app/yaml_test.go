package app

import (
	"encoding/hex"
	"encoding/json"
	"fmt"
	"strings"
	"testing"
)

// The expected strings come from the original values, independently of
// the YAML reader and writer. Exercise both compiler modes with the same
// bytes, including names with punctuation and quoted YAML keywords.
func testYAMLDocuments(t *testing.T) {
	const runner = `Evaluate line ←
    bytes ← (std.bytes.Unhex line).bytes
    result ← std.formats.yaml.Parse bytes
    ("limit" ⍙ result).exists : result.limit
    ("malformed" ⍙ result).exists : "!"
    out ← std.formats.yaml.Write result.parsed
    ⟨parsed: root⟩ ↞ std.formats.yaml.Parse out
    out ≢ std.formats.yaml.Write root : "unstable"
    "array" ≡ std.formats.json.Kind root : "array"
    shape ← ⟨name: text, enabled: flag, id: u16⟩
    ⟨decoded: config⟩ ↞ shape std.formats.json.As root
    (std.bytes.Hex std.text.Utf8 config.name) , "|" , (⍕ config.id) , "|" , ⍕ config.enabled
`
	var inputs, expected []string
	add := func(input, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(input)))
		expected = append(expected, want)
	}
	for i, name := range []string{
		"", "yes", "on", "false", "null", "~", "009", "1.0", "0xa", "a: b", "'s", "x # y",
		"🌱", "München", "a\tb", "a\nb", "\x00\x7f\u0080\u0085", "\u2028\u2029", "\ufeff", "\"\\",
	} {
		active := i%2 == 0
		quoted, err := json.Marshal(name)
		if err != nil {
			t.Fatal(err)
		}
		want := fmt.Sprintf("%x|%d|%t", name, i, active)
		add(fmt.Sprintf("---\r\nname: %s # string\r\nid: 0x%X\r\nenabled: %t\r\n...\r\n", quoted, i, active), want)
		add(fmt.Sprintf("{enabled: %t, id: 0o%o, name: %s,}", active, i, quoted), want)
		if !strings.ContainsAny(name, "\x00\n") {
			add(fmt.Sprintf("id: %d\nname: '%s'\nenabled: %t", i, strings.ReplaceAll(name, "'", "''"), active), want)
		}
	}
	for _, n := range []int{1, 2, 63, 100, 127, 128, 129, 256} {
		want := "array"
		if n >= 128 { // The leaf occupies the last level.
			want = "depth"
		}
		add(strings.Repeat("- ", n)+"0", want)
		add(strings.Repeat("[", n)+"0"+strings.Repeat("]", n), want)
	}
	for _, invalid := range []string{
		"\xff", "x: \xc0\x80", "- [1,,2]", "key: {x: 1, 'x': 2}", "a: &a [*a]",
		"---\nfoo\n---\nbar", "a: |22\n  x", "a: [\"bad\\xG0\"]",
	} {
		add(invalid, "!")
	}
	checkLineApplication(t, runner, inputs, expected)
}
