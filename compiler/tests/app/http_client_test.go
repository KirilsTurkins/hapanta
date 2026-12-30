package app

import (
	"encoding/json"
	"fmt"
	"net/url"
	"strconv"
	"strings"
	"testing"
)

// Separate form data from an ordinary URI query. Form encoding alone
// spells space as '+', preserves '*' and escapes '~'.
func TestHTTPClient(t *testing.T) {
	t.Run("fields", testURIFieldBytes)
	t.Run("message", testTypedHTTPMessage)
	t.Run("response", testTypedHTTPResponse)
	t.Run("binding", testGatewayFields)
}

func queryPart(s string) string { return strings.ReplaceAll(url.QueryEscape(s), "+", "%20") }

func testURIFieldBytes(t *testing.T) {
	const reader = `pair ← ⟨name: text, value: text, hasValue: flag⟩
Evaluate line ←
    ⟨decoded: pairs⟩ ↞ pair[·] std.formats.json.Decode std.text.Utf8 line
    (std.uri.FormatQuery pairs) , "|" , std.uri.FormatForm pairs
`
	form := func(s string) string { return strings.NewReplacer("%2A", "*", "~", "%7E").Replace(url.QueryEscape(s)) }
	var inputs, results []string
	words := []string{"", " ", "+", "&x=y", "%20", "ß", "𐐷", "a/../b", "'\"*~", ":@!()=x", "\x00q\n"}
	for i := 1; i < 128; i++ {
		words = append(words, string(rune(i)))
	}
	for i, w := range words {
		n := []int{1, 2, 7, 8, 9, 64, 256}[i%7]
		var pairs []map[string]any
		var query, body []string
		for j := 0; j < n; j++ {
			name := w
			if j%5 == 1 {
				name = words[(i+j)%len(words)]
			}
			assigned := j%4 != 3 || name == ""
			value := words[(i+7*j)%len(words)]
			if !assigned {
				value = ""
			}
			pairs = append(pairs, map[string]any{"name": name, "value": value, "hasValue": assigned})
			raw := queryPart(name)
			if assigned {
				raw += "=" + queryPart(value)
			}
			query = append(query, raw)
			body = append(body, form(name)+"="+form(value))
		}
		data, err := json.Marshal(pairs)
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, string(data))
		results = append(results, strings.Join(query, "&")+"|"+strings.Join(body, "&"))
	}
	t.Logf("checking %d ordered form and query vectors", len(inputs))
	checkLineApplication(t, reader, inputs, results)
}

const httpOperation = `
none ← ⟨none: ⟨⟩⟩
ok ← ⊂ ⟨status: 200, content: ⟨json: ⟨count: u16⟩⟩⟩
blob ← ⊂ ⟨status: 200, content: ⟨bytes: "application/octet-stream"⟩⟩
done ← ⊂ ⟨status: 204, content: none⟩
error ← ⊂ ⟨status: 409, content: ⟨problem: ⟨⟩⟩⟩
op ← ⟨name: "view", method: "GET", path: "/v%31/{id}", access: std.auth.public, params: ⟨id: text⟩, query: ⟨first: i32, q: text[·]⟩, headers: ⟨⟩, body: none, replies: ok‿blob‿done‿error⟩
`

func testTypedHTTPMessage(t *testing.T) {
	const code = httpOperation + `
⎕ Capture spec ← ⟨received: spec.message.path⟩
⎕ Evaluate line ←
    target ← ⟨id: text, q: text[·]⟩
    ⟨decoded: row⟩ ↞ target std.formats.json.Decode std.text.Utf8 line
    input ← ⟨path: ⟨id: row.id⟩, query: ⟨first: ¯7i32, q: row.q⟩⟩
    result ← ⎕ ⟨exchange: Capture⟩ std.web.api.Call ⟨operation: op, input: input⟩
    result ≡ ⟨invalidInput: ⟨⟩⟩ : "invalid"
    result.received
`
	var inputs, want []string
	test := func(id string, words []string, valid bool) {
		data, err := json.Marshal(map[string]any{"id": id, "q": words})
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, string(data))
		path := "/v1/" + queryPart(id) + "?first=-7"
		for _, w := range words {
			path += "&q=" + queryPart(w)
		}
		if !valid || len(words) > 255 || len(path) > 8192 {
			path = "invalid"
		}
		want = append(want, path)
	}
	for _, id := range []string{"x", "é", "a b", "a%zz", "1+1", "a=b", "A~B", "🙂", strings.Repeat("x", 1024)} {
		for _, n := range []int{0, 1, 6, 7, 8, 15, 64, 255, 256} {
			words := make([]string, n)
			for i := range words {
				words[i] = []string{"a+b c", "", ".", "α", "*", "x&y=1", "%"}[i%7]
			}
			test(id, words, true)
		}
	}
	for _, id := range []string{".", "..", "", "a/b", "a?", "a#", "%2f", "aa%25bb", "a\\b", "\x00", "\x1f", "\x7f", "{x}", strings.Repeat("x", 1025), strings.Repeat(" ", 342)} {
		test(id, []string{}, false)
	}
	prefix := "/v1/x?first=-7&q="
	for _, n := range []int{8191, 8192, 8193} {
		test("x", []string{strings.Repeat("b", n-len(prefix))}, true)
	}
	t.Logf("checking %d typed request targets", len(inputs))
	checkRequestLines(t, code, inputs, want)
}

func testTypedHTTPResponse(t *testing.T) {
	const code = httpOperation + `
⎕ Evaluate line ←
    shape ← ⟨status: ℤ, media: text, body: text⟩
    ⟨decoded: row⟩ ↞ shape std.formats.json.Decode std.text.Utf8 line
    ⎕ Reply spec ←
        Send ← spec.run
        headers ← [⟨name: "Content-Type", value: row.media⟩]
        head ← ⟨status: row.status, headers: headers⟩
        bytes ← std.text.Utf8 row.body
        Step i ←
            i = ≢ bytes : ⟨end: ⟨⟩⟩
            ⟨item: ⟨state: i + 1, value: [bytes[i]]⟩⟩
        source ← std.task.stream.Unfold ⟨initial: 0, step: Step⟩
        ⎕ Send ⟨head: head, body: source⟩
    input ← ⟨path: ⟨id: "A"⟩, query: ⟨first: 0i32, q: 0 ↑ [""]⟩⟩
    result ← ⎕ ⟨exchange: Reply⟩ std.web.api.Call ⟨operation: op, input: input⟩
    ("unexpected" ⍙ result).exists : "unexpected " , std.text.Show result.unexpected.status
    c ← result.received.content
    ("json" ⍙ c).exists : std.text.Show ⊥ c.json.count
    ("bytes" ⍙ c).exists : text ⊥ c.bytes
    ("problem" ⍙ c).exists : c.problem.code
    "none"
`
	var inputs, want []string
	test := func(status int, media, body, out string) {
		data, err := json.Marshal(map[string]any{"status": status, "media": media, "body": body})
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, string(data))
		if out == "" {
			out = "unexpected " + strconv.Itoa(status)
		}
		want = append(want, out)
	}
	for _, n := range []int{-1, 0, 1, 32767, 32768, 65534, 65535, 65536} {
		value := fmt.Sprintf(`{"count":%d}`, n)
		expected := strconv.Itoa(n)
		if n < 0 || n > 65535 {
			expected = ""
		}
		for _, media := range []string{"application/json", "Application/JSON; charset=UTF-8"} {
			test(200, media, value, expected)
		}
		test(200, "application/json; charset=latin1", value, "")
		test(200, "application/octet-stream", value, value)
		test(201, "application/json", value, "")
	}
	for _, body := range []string{`{"COUNT":1}`, `{"count":1,"count":2}`, `{"count":1,"extra":2}`, `{}`, `null`, `{"count":1}{}`} {
		test(200, "application/json", body, "")
	}
	for _, n := range []int{400, 409, 500} {
		expected := ""
		if n == 409 {
			expected = "busy"
		}
		test(409, "application/problem+json", fmt.Sprintf(`{"title":"try later","code":"busy","status":%d}`, n), expected)
	}
	test(204, "", "", "none")
	test(204, "", "x", "")
	test(204, "application/json", "", "")
	t.Logf("checking %d typed replies delivered one byte at a time", len(inputs))
	checkRequestLines(t, code, inputs, want)
}

// Compare the listener's scalar grammar with independent JSON and
// fixed-width conversions. A rejected request must never invoke its action.
func testGatewayFields(t *testing.T) {
	const program = `
none ← ⟨none: ⟨⟩⟩
op ← ⟨name: "bind", method: "GET", path: "/fields/{id}", access: std.auth.public,
      params: ⟨id: i16⟩, query: ⟨n: i32[2], x: f64, live: flag⟩, headers: ⟨tag: u8⟩,
      body: none, replies: [⊂ ⟨status: 204, content: none⟩]⟩
Respond req ←
    (2 ≠ ≢ req.query.n) ∨ req.query.n[0] ≢ 7i32 : std.web.api.Empty 503
    std.web.api.Empty 204
route ← op std.web.api.Get ⟨respond: Respond⟩
⎕ Evaluate line ←
    ⟨decoded: arg⟩ ↞ ⟨path: text, tag: text⟩ std.formats.json.Decode std.text.Utf8 line
    ⎕ Run client ←
        headers ← [⟨name: "tag", value: arg.tag⟩]
        message ← ⟨method: "GET", path: arg.path, headers: headers, body: b""⟩
        ⎕ Status answer ← answer.head.status
        ⎕ client std.http.WithExchange ⟨message: message, run: Status⟩
    ⟨observed: result⟩ ↞ ⎕ std.dev.test.WithGateway ⟨routes: [route], run: Run⟩
    (std.text.Show result.reply) , "|" , std.text.Show ≢ ⍸ result.trace.event = "handler"
`
	var inputs, expected []string
	check := func(id, n, x, live, tag, suffix string, ok bool) {
		path := "/fields/" + queryPart(id) + "?n=7&n=" + queryPart(n) + "&x=" + queryPart(x) + "&live=" + queryPart(live) + suffix
		data, err := json.Marshal(map[string]string{"path": path, "tag": tag})
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, string(data))
		if ok {
			expected = append(expected, "204|1")
		} else {
			expected = append(expected, "400|0")
		}
	}
	words := []string{"0", "-0", "00", "+7", "-7", "7", "42", "1.5", ".5", "1.", "1e2", "1E-2", "1.25e+12", "1e500",
		"0x12", "7_0", "true", "false", "null", "NaN", "Inf", "7e", "-01", "32767", "32768", "-32768", "-32769", "2147483647", "2147483648", "-2147483648", "-2147483649", "255", "256"}
	for _, word := range words {
		intOK := func(bits int) bool {
			v, err := strconv.ParseInt(word, 10, bits)
			return err == nil && strconv.FormatInt(v, 10) == word
		}
		v, err := strconv.ParseUint(word, 10, 8)
		check(word, "3", "1.5", "false", "42", "", intOK(16))
		check("-7", word, "0", "true", "42", "", intOK(32))
		check("8", "2", "3.75", "false", word, "", err == nil && strconv.FormatUint(v, 10) == word)
		var x float64
		check("9", "0", word, "true", "42", "", json.Unmarshal([]byte(word), &x) == nil && word != "null")
	}
	for _, live := range []string{"true", "false", "TRUE", "False", "0", "1", "", "yes", " true", "false "} {
		check("7", "3", "1", live, "42", "", live == "true" || live == "false")
	}
	for _, suffix := range []string{"&x=3", "&n=9", "&live=false", "&y=3"} {
		check("-7", "1", "2", "true", "42", suffix, false)
	}
	t.Logf("%d typed route requests per execution mode", len(inputs))
	checkRequestLines(t, program, inputs, expected)
}
