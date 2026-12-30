package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// RFC 7838 gives each ALPN octet exactly one spelling. Include the
// non-UTF-8 values, every HTTP token byte and the required %25 escape.
func TestHTTPMetadata(t *testing.T) {
	const program = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    word ← text ⊥ 1 ↓ raw
    Alt _ ←
        parsed ← std.http.altsvc.Parse word
        ¬ ("alternatives" ⍙ parsed).exists : "invalid"
        (std.http.altsvc.Write parsed.alternatives).value
    File _ ←
        parsed ← std.http.metadata.Disposition word
        ¬ ("disposition" ⍙ parsed).exists : "invalid"
        std.bytes.Hex std.text.Utf8 parsed.disposition.filename
    Links _ ←
        parsed ← std.http.link.Parse word
        ¬ ("links" ⍙ parsed).exists : "invalid"
        (std.http.link.Write parsed.links).value
    raw[0] = 65u8 : Alt 0
    raw[0] = 70u8 : File 0
    Links 0
`
	var inputs, expected []string
	check := func(kind, wire, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(kind+wire)))
		expected = append(expected, want)
	}
	const literal = "!#$&'*+-.^_\x60|~0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz"
	const authority = `=":443"; ma=60`
	for i := 0; i <= 255; i++ {
		esc := fmt.Sprintf("%%%02X", i)
		if strings.ContainsRune(literal, rune(i)) {
			word := string(rune(i)) + authority
			check("A", word, word)
			check("A", esc+authority, "invalid")
		} else {
			check("A", esc+authority, esc+authority)
			if low := strings.ToLower(esc); low != esc {
				check("A", low+authority, "invalid")
			}
		}
	}
	for _, octet := range []string{"%FF", "a", "%25"} {
		for _, n := range []int{254, 255, 256} {
			word := strings.Repeat(octet, n) + authority
			want := word
			if n > 255 {
				want = "invalid"
			}
			check("A", word, want)
		}
	}
	for _, wire := range []string{`h2=":0"`, `h2=":65536"`, `h2=":443"; ma=-1`, `h2="host:"`, `h2="a@b:80"`, `h2="[::1:443"`, `h2=":443"; ma=1; MA=2`, `h2=":443";persist=1;persist=0`} {
		check("A", wire, "invalid")
	}
	// A quoted-pair can straddle the end of a scanner window.
	for _, width := range []int{1, 15, 30, 31, 32, 33, 62, 63, 64, 65, 127, 128, 255, 511} {
		left := strings.Repeat("x", width)
		for _, tail := range []string{`a,b;c`, `a\"bc`, `a\\bc`, `\"\\`} {
			wire := `</r>; rel=item; title="` + left + tail + `"`
			check("L", wire, wire)
		}
		check("L", `</r>; rel=item; title="`+left+`\"`, "invalid")
		check("F", `inline; filename="dir/`+left+`\".txt"`, hex.EncodeToString([]byte(left+`".txt`)))
	}
	for _, file := range []string{"é.txt", "abc+def", "🚀.txt", "документ.pdf", "a b.txt", "100%.dat"} {
		var encoded strings.Builder
		for _, v := range []byte(file) {
			fmt.Fprintf(&encoded, "%%%02X", v)
		}
		check("F", "attachment; filename=x; filename*=UTF-8'en'"+encoded.String(), hex.EncodeToString([]byte(file)))
	}
	for _, suffix := range []string{"%00", "x%09y", "x%0d%0a", "%FF", "%C3", "%2f", "dir%5C..", "%2e", "%", "a*"} {
		check("F", "inline; filename*=UTF-8''"+suffix, "invalid")
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d alternative services, links and disposition fields", len(inputs))
}
