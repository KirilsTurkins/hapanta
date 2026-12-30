package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Enumerate the wire alphabet independently of the Hapanta state scan.
// Send hex so even NUL, lone line endings and non-UTF-8 bytes reach the parser.
func TestHTTPFields(t *testing.T) {
	t.Run("wire", testHTTPFieldLines)
	t.Run("bounds", testHTTPFieldLimits)
}

func testHTTPFieldLines(t *testing.T) {
	const program = `Evaluate line ←
    bytes ← (std.bytes.Unhex line).bytes
    parsed ← std.http.ParseFields bytes
    ("malformed" ⍙ parsed).exists : "malformed"
    ("limit" ⍙ parsed).exists : parsed.limit
    text ⊥ std.formats.json.Encode parsed.fields
`
	var inputs, expected []string
	check := func(wire, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(wire)))
		expected = append(expected, want)
	}
	field := func(name, value string) string {
		return `{"name":` + jsonQuoted(name) + `,"value":` + jsonQuoted(value) + `}`
	}
	check("", "[]")
	check("T:\t  \t", "["+field("t", "")+"]")
	check("A:one\r\nB-1:\ttwo:\t three\t \r\na:", "["+field("a", "one")+","+field("b-1", "two:\t three")+","+field("a", "")+"]")
	for _, wire := range []string{"a", ":value", " :z", "a :x", " a:x", "a\t:x", "a:x\r", "a:x\n", "a:x\r\n", "a:x\nb:y", "a:x\rb:y", "a:x\r\n\tmore", "a:x\r\n new:y", "a:x\r\n\r\nb:y", "A:\u00a0", "a:1\r\nb:2\r\nwrong"} {
		check(wire, "malformed")
	}
	const token = "!#$%&'*+-.^_`|~0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
	for i := 0; i <= 255; i++ {
		b := string([]byte{byte(i)})
		want := "malformed"
		if strings.Contains(token, b) {
			want = "[" + field(strings.ToLower(b)+"x", "y") + "]"
		}
		check(b+"X:y", want)
		want = "malformed"
		if i == 9 || (i >= 32 && i < 127) {
			want = "[" + field("x", "a"+b+"z") + "]"
		}
		check("X:a"+b+"z", want)
	}
	// Values include leading and trailing OWS, interior whitespace and
	// colons. A single malformed line invalidates the whole section.
	for _, n := range []int{7, 8, 9, 63, 64, 65, 96, 127, 128} {
		lines, rows := make([]string, n), make([]string, n)
		for i := range lines {
			name := fmt.Sprintf("X-Mixed-%d", i%11)
			value := []string{"", "\t", " \t ", ":\tb", "\t : \t", " x\t y  ", "y:z"}[i%7]
			lines[i] = name + ":" + value
			rows[i] = field(strings.ToLower(name), strings.Trim(value, " \t"))
		}
		check(strings.Join(lines, "\r\n"), "["+strings.Join(rows, ",")+"]")
		lines[n-1] = "X-Invalid : value"
		check(strings.Join(lines, "\r\n"), "malformed")
	}
	for _, count := range []int{1, 2, 63, 64, 65, 127, 128, 129} {
		var lines, rows []string
		for i := 0; i < count; i++ {
			value := fmt.Sprint(i)
			lines = append(lines, "X-Key: "+value)
			rows = append(rows, field("x-key", value))
		}
		want := "[" + strings.Join(rows, ",") + "]"
		if count > 128 {
			want = "fields"
		}
		check(strings.Join(lines, "\r\n"), want)
	}
	plan := checkLineApplication(t, program, inputs, expected)
	requireText(t, plan, "Scan  ordered scan with FieldMark", "Scan  typed byte positions without a flag vector")
	t.Logf("verified %d sections", len(inputs))
}

func testHTTPFieldLimits(t *testing.T) {
	verifyCells(t, `data ← b"X:" , [65534] ▽ [120u8]
accepted ← std.http.ParseFields data
⎕ std.io.console.Print 65534 = ≢ ⊤ accepted.fields[0].value
⎕ std.io.console.Print (std.http.ParseFields data , b"z") ≡ ⟨limit: "bytes"⟩
⎕ std.io.console.Print (std.http.ParseFields b"Y: a\r\nX: b") ≡ ⟨fields: ⟨name: "y", value: "a"⟩‿⟨name: "x", value: "b"⟩⟩
`, 3)
	compareFaults(t, `⎕ Main env ⇐
    bad ← (⊤ "A:" , env.argv[0])@[key]
    ⎕ std.io.console.Print std.http.ParseFields bad
`, 1, "expected u8[·], got u8[key:3]")
}
