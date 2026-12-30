package app

import (
	"encoding/hex"
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Exercise the WebDAV grammars with independently constructed messages.
// Cross the chunk boundaries used by the condition and response parsers.
func TestDAVFields(t *testing.T) {
	const program = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    word ← text ⊥ 1 ↓ raw
    Count _ ←
        r ← std.dav.If word
        ¬ ("lists" ⍙ r).exists : "invalid"
        rows ← r.lists
        std.text.Show +/ {≢ (⊃ ⍵).terms}¨ rows
    Response _ ←
        r ← std.dav.MultiStatus 1 ↓ raw
        ¬ ("responses" ⍙ r).exists : "invalid"
        std.text.Show ≢ r.responses
    Move _ ←
        r ← std.dav.order.ParsePosition word
        ¬ ("position" ⍙ r).exists : "invalid"
        (std.dav.order.Position r.position).field.value
    raw[0] = 73u8 : Count 0
    raw[0] = 77u8 : Response 0
    Move 0
`
	var inputs, expected []string
	check := func(kind, wire, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(kind+wire)))
		expected = append(expected, want)
	}
	const fail = "invalid"
	const tag = `[ W/"hold" ]`
	for _, n := range []int{1, 2, 63, 64, 65, 127, 128, 129} {
		count := strconv.Itoa(n)
		check("I", "("+strings.Repeat("Not\t<urn:lock>", n)+")", count)
		check("I", "</path> "+strings.Repeat("("+tag+") ", n), count)
		check("I", "("+strings.Repeat("<urn:lock>", n)+tag, fail)
		check("I", strings.Repeat("(<urn:lock>)", n)+" </extra>", fail)
		var xml strings.Builder
		xml.WriteString(`<multistatus xmlns="DAV:">`)
		for i := 0; i < n; i++ {
			fmt.Fprintf(&xml, `<response><href>/x/%d</href><status>HTTP/1.1 200 OK</status></response>`, i)
		}
		check("M", xml.String()+"</multistatus>", count)
		check("M", xml.String()+`<response><href>/x/0</href><status>HTTP/1.1 409 Conflict</status></response></multistatus>`, fail)
	}
	for _, uri := range []string{"urn:uuid:a", "https://example.test/a?b", "dav:lock", "urn:%25", "URN:x/y"} {
		check("I", "(<"+uri+">)", "1")
	}
	for _, uri := range []string{"", ":x", "/relative", "urn:%a", "urn:x#fragment", "urn:x y", "[host]", "//origin.example/", "https://[bad", "urn:a\tb", "mø:a", "1:bad"} {
		check("I", "(<"+uri+">)", fail)
	}
	for _, field := range []string{"()", " (Not) ", "(Not Not <urn:tag>)", "([W/\"x\"junk])", "(<x>)", "</a> ()", "([\"a\rb\"])", "(<urn:a>) junk"} {
		check("I", field, fail)
	}
	for _, field := range []string{"A", "%2F", "%3F", "a..", "+", "a:@b", "x%2fy", "a.b"} {
		check("P", "  BeFoRe\t"+field+" ", "before "+field)
	}
	for _, field := range []string{"", "/", "//", ".", "..", "a\tb", "a\nb", "a\u00a0b", "a?", "a#b", "%", "%0", "%z1"} {
		check("P", "after "+field, fail)
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d WebDAV conditions, responses and positions", len(inputs))
}
