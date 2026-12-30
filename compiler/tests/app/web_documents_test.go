package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Use complete byte strings so malformed UTF-8 and line separators reach
// the codec unmodified. Keep transport and any external service out of it.
func TestWebDocuments(t *testing.T) {
	var inputs, expected []string
	check := func(kind, value string, ok bool) {
		inputs = append(inputs, kind+hex.EncodeToString([]byte(value)))
		expected = append(expected, fmt.Sprint(ok))
	}

	base := "Contact: mailto:ops@example.org\nExpires: 2030-01-01T00:00:00Z\n"
	for _, eol := range []string{"\n", "\r\n", "   \n", "\t\r\n"} {
		start := strings.ReplaceAll(base, "\n", eol)
		check("s", start, true)
		check("s", start+"# comments may contain 日本語"+eol, true)
		check("s", start+"#\x00"+eol, false)
		check("s", start+"Expires: 2030-01-01T00:00:00Z"+eol, false)
		check("s", start+"Contacts: protocol-defined, extension"+eol, true)
		check("s", start+"Preferred-Languages: en, de"+eol+"preferred-languages: fr"+eol, false)
		for _, u := range []string{"mailto:a@b", "tel:+1-2345", "https://example.net:8443/contact", "https://[::1]/", "openpgp4fpr:012345"} {
			check("s", start+"CONTACT: "+u+eol, true)
		}
		for _, u := range []string{"", " ", "https:", "http://example.net", "https://:80/", "https://a@b", "a@b", "/relative", "a%zz", "https://example.net/%x"} {
			check("s", start+"Contact: "+u+eol, false)
		}
	}
	for i := 0; i <= 127; i++ {
		ok := i >= 33 && i <= 126 && i != ':'
		check("s", base+"X"+string(rune(i))+"Key: hello\n", ok)
	}
	for _, v := range []string{"\r", "\rkeep\n", " \r\r\n", "Name:value\n", "Key:\ta\n", "Key: value\xff\n", "key: missing LF", "X: u\x00\n"} {
		check("s", base+v, false)
	}
	for _, u := range []string{"/", "/graphql", "/graph?var=abc%2F", "/!", "/x+1", "/x:word?name=?", "/%23"} {
		check("q", u, true)
	}
	for _, u := range []string{"", "x", "https://example.net", "//example.net", "/a b", "/\r\n", "/x#fragment", "/x?%", "/x%2?", "/é"} {
		check("q", u, false)
	}
	for _, data := range []string{`"data":null,`, `"data":{"item":null},`, ""} {
		document := func(item string, ok bool) { check("r", `{`+data+`"errors":[{`+item+`}]}`, ok) }
		msg := `"message":"Failure on line 1"`
		document(msg, true)
		document(msg+`,"extensions":{"reason":"offline"}`, true)
		document(msg+`,"extensions":null`, false)
		document(msg+`,"message":"again"`, false)
		for _, n := range []string{"-1", "0", "1", "42", "99999999999999999999999", "true", "null", "1.25", `"abc"`, "[]", "{}"} {
			positive := n == "1" || n == "42" || strings.HasPrefix(n, "9")
			document(msg+`,"locations":[{"line":1,"column":`+n+`}]`, positive)
			document(msg+`,"path":["user",`+n+`]`, positive || n == "0" || n == `"abc"`)
			document(`"message":`+n, n == `"abc"`)
		}
		for _, v := range []string{"[]", "[null]", "[{}]", "null", `["a",null]`, `[{"column":1}]`} {
			document(msg+`,"locations":`+v, false)
		}
	}
	for n := 1; n <= 65; n++ {
		record := `{"message":"not ready","locations":[{"line":5,"column":2}],"path":["user",1]}`
		prefix := `{"data":{"other":true},"errors":[` + strings.Repeat(record+",", n-1)
		check("r", prefix+record+"]}", true)
		check("r", prefix+`{"message":"bad","path":[-1]}]}`, false)
	}
	for _, v := range []string{`{"data":{}}`, `{"data":{"user":null},"additional":123}`, `{"data":{},"extensions":{}}`} {
		check("r", v, true)
	}
	for _, v := range []string{`{"data":null}`, `{"data":true}`, `{"data":{},"errors":[]}`, `{"data":{"a":1,"a":2}}`, `{"errors":[{}]}`, `{"extensions":{}}`} {
		check("r", v, false)
	}

	checkLineApplication(t, `Evaluate input ←
    raw ← ⊤ input
    code ← text ⊥ 1 ↑ raw
    ⟨bytes: data⟩ ↞ std.bytes.Unhex text ⊥ 1 ↓ raw
    code ≡ "s" : ("document" ⍙ std.web.securitytxt.Parse data).exists
    code ≡ "q" : ("request" ⍙ ⟨path: (text ⊥ data)⟩ std.web.graphql.Request ⟨query: "{ a }"⟩).exists
    ("result" ⍙ std.web.graphql.Reply data).exists
`, inputs, expected)
	t.Logf("verified %d web document cases", len(inputs))
}
