package app

import (
	"encoding/json"
	"fmt"
	"net/url"
	"reflect"
	"strings"
	"testing"
)

const checkedProjection = `none ← ⟨none: ⟨⟩⟩
ticket ← ⟨title: text, entries: (⟨active: flag, amount: f64⟩)[2,·], extra: f32[0]⟩
ok ← ⊂ ⟨status: 200, content: ⟨json: ticket⟩⟩
raw ← ⊂ ⟨status: 200, content: ⟨bytes: "application/octet-stream"⟩⟩
empty ← ⊂ ⟨status: 204, content: none⟩
problem ← ⊂ ⟨status: 418, content: ⟨problem: ⟨⟩⟩⟩
reader ← std.auth.Require "items.read"
selected ← std.auth.For ⟨right: "view", resource: _.path.id⟩
policy ← std.auth.All std.auth.signedIn‿(std.auth.Any reader‿selected)‿(std.auth.Require "post")
op ← ⟨
    name: "create \"β\"", method: "POST", path: "/nodes/{id}", access: policy,
    params: ⟨id: i32⟩, query: ⟨tags: text[·], ids: i32[2], empty: flag[0]⟩,
    headers: ⟨trace: text⟩, body: ⟨json: ticket⟩, replies: problem‿ok‿empty‿raw
⟩
Never _ ← ↯ "contract reflection ran the handler"
route ← op std.web.api.Post ⟨respond: Never⟩
ToText result ←
    ⟨document: bytes⟩ ↞ result
    ⟨decoded: doc⟩ ↞ std.text.FromUtf8 bytes
    doc
⎕ std.io.console.Print ToText std.web.api.OpenApi std.web.api.Describe "/v1" std.web.api.Group [route]
⎕ std.io.console.Print ToText std.web.api.OpenApi []
`

func TestContractProjection(t *testing.T) {
	t.Run("document", testPublishedContract)
	t.Run("client", testProjectedClient)
	t.Run("unsupported", testUnsupportedContract)
	t.Run("nesting", testNestedContract)
	t.Run("templates", testRouteTemplates)
}

func testPublishedContract(t *testing.T) {
	env := installed(t)
	src := env.write(t, checkedProjection)
	var previous string
	for i, opts := range bothModes {
		exe := env.build(t, src, fmt.Sprintf("document%d", i), opts...)
		out, diagnostic := env.invoke(t, exe, "", 0)
		if diagnostic != "" || (i > 0 && out != previous) {
			t.Fatalf("changed document or diagnostics %q %q", out, diagnostic)
		}
		previous = out
	}
	docs := strings.Split(strings.TrimSpace(previous), "\n")
	if len(docs) != 2 {
		t.Fatal(previous)
	}
	var empty struct{ Paths map[string]any }
	if err := json.Unmarshal([]byte(docs[1]), &empty); err != nil || empty.Paths == nil || len(empty.Paths) != 0 {
		t.Fatal(docs[1])
	}
	var doc struct {
		Paths map[string]map[string]json.RawMessage
	}
	if err := json.Unmarshal([]byte(docs[0]), &doc); err != nil {
		t.Fatalf("%v\n%s", err, docs[0])
	}
	var op struct {
		OperationID string
		Parameters  []struct {
			Name, In string
			Required bool
			Schema   json.RawMessage
		}
		Responses map[string]struct {
			Content map[string]struct{ Schema json.RawMessage }
		}
		RequestBody struct {
			Content map[string]struct{ Schema json.RawMessage }
		}
		Access   json.RawMessage `json:"x-hapanta-access"`
		Security []map[string][]string
	}
	if err := json.Unmarshal(doc.Paths["/v1/nodes/{id}"]["post"], &op); err != nil {
		t.Fatal(err)
	}
	if op.OperationID != "create \"β\"" || len(op.Security) != 1 || op.Security[0]["session"] == nil {
		t.Fatal(docs[0])
	}
	check := func(actual json.RawMessage, want string) {
		t.Helper()
		var a, b any
		if json.Unmarshal(actual, &a) != nil || json.Unmarshal([]byte(want), &b) != nil || !reflect.DeepEqual(a, b) {
			t.Fatalf("got %s, expected %s", actual, want)
		}
	}
	check(op.Access, `{"all":[{"signedIn":true},{"any":[{"require":"items.read"},{"right":"view","resource":"path.id"}]},{"require":"post"}]}`)
	expected := []string{"path.id true", "query.empty false", "query.ids true", "query.tags false", "header.trace true"}
	var got []string
	for _, p := range op.Parameters {
		got = append(got, fmt.Sprintf("%s.%s %t", p.In, p.Name, p.Required))
	}
	if !reflect.DeepEqual(got, expected) {
		t.Fatal(got)
	}
	check(op.Parameters[0].Schema, `{"type":"integer","format":"int32","minimum":-2147483648,"maximum":2147483647}`)
	check(op.Parameters[3].Schema, `{"type":"array","items":{"type":"string"}}`)
	const ticket = `{"type":"object","additionalProperties":false,"required":["entries","extra","title"],"properties":{
        "entries":{"type":"array","minItems":2,"maxItems":2,"items":{"type":"array","items":{
            "type":"object","additionalProperties":false,"required":["active","amount"],
            "properties":{"active":{"type":"boolean"},"amount":{"type":"number","format":"double"}}
        }}},"extra":{"type":"array","minItems":0,"maxItems":0,"items":{"type":"number","format":"float"}},
        "title":{"type":"string"}}}`
	check(op.RequestBody.Content["application/json"].Schema, ticket)
	check(op.Responses["200"].Content["application/json"].Schema, ticket)
	check(op.Responses["200"].Content["application/octet-stream"].Schema, `{"type":"string","format":"binary"}`)
	check(op.Responses["418"].Content["application/problem+json"].Schema, `{"type":"object","additionalProperties":false,"required":["status","code","title"],"properties":{"status":{"const":418},"code":{"type":"string"},"title":{"type":"string"}}}`)
	if len(op.Responses) != 3 || op.Responses["204"].Content != nil {
		t.Fatal(docs[0])
	}
}

// Consume the actual exporter output and let an independent URI parser
// check the method, path and repeated wire values seen by the transport.
func testProjectedClient(t *testing.T) {
	env := installed(t)
	prefix, _, _ := strings.Cut(checkedProjection, "ToText result")
	src := env.write(t, prefix+`
⎕ Send req ← req
⎕ Main _ ←
    ⟨document: bytes⟩ ↞ std.web.api.OpenApi std.web.api.Describe "/v1" std.web.api.Group [route]
    ⟨client: c⟩ ↞ ⟨send: Send⟩ std.web.openapi.Client bytes
    Call ← c.call
    input ← ⟨id: op.name, params: ⟨id: "42"⟩, query: ⟨tags: "a+b"‿"β /c", ids: "1"‿"2"⟩, body: b"{}"⟩
    sent ← ⎕ Call input
    missing ← ⎕ Call input ∪ ⟨query: ⟨tags: ["first"]⟩⟩
    missing ≢ ⟨invalid: ⟨⟩⟩ : ↯ "required ids reached transport"
    sent.body ≢ input.body : ↯ "transport lost body"
    ⎕ std.io.console.Print sent.method , " " , sent.path
⎕ Main ⟨⟩
`)
	for i, opts := range bothModes {
		exe := env.build(t, src, fmt.Sprintf("client%d", i), opts...)
		out, diagnostics := env.invoke(t, exe, "", 0)
		method, target, _ := strings.Cut(strings.TrimSpace(out), " ")
		uri, err := url.ParseRequestURI(target)
		if diagnostics != "" || err != nil || method != "POST" || uri.EscapedPath() != "/v1/nodes/42" {
			t.Fatalf("request %q, diagnostic %q, error %v", out, diagnostics, err)
		}
		q, err := url.ParseQuery(uri.RawQuery)
		want := url.Values{"ids": {"1", "2"}, "tags": {"a+b", "β /c"}}
		if err != nil || !reflect.DeepEqual(q, want) {
			t.Fatalf("query %q, got %v, want %v, error %v", uri.RawQuery, q, want, err)
		}
	}
}

const draftContract = `
Reply target ← ⊂ ⟨status: 200, content: ⟨json: target⟩⟩
name Action target ←
    path ← "/" , name
    ⟨name: name, method: "GET", path: path, access: std.auth.public, params: ⟨⟩, query: ⟨⟩, headers: ⟨⟩, body: ⟨none: ⟨⟩⟩, replies: [Reply target]⟩
`

func testUnsupportedContract(t *testing.T) {
	body := draftContract + `
dynamic ← ⊂ ("a" Action text) ∪ ⟨replies: []⟩
bad ← ⊂ "b" Action ⟨items: (⟨key: ℤ⟩)[·]⟩
ok ← ⊂ "c" Action text
duplicate ← ⊂ ("d" Action text) ∪ ⟨name: "c"⟩
named ← ⊂ "e" Action ⟨records: text[row:n]⟩
repeated ← ⊂ ("f" Action text) ∪ ⟨headers: ⟨trace: text[·]⟩⟩
overlap ← ⊂ ("g" Action text) ∪ ⟨path: "/c"⟩
exact ← ⊂ ("h" Action text) ∪ ⟨query: ⟨n: ℤ⟩⟩
wrong ← ⊂ "i" Action (⟨label: text⟩ ∪ ⟨selected: flag⟩)
fixed ← std.auth.For ⟨right: "read", resource: ⟨fixed: "private identifier"⟩⟩
policy ← std.auth.All std.auth.signedIn‿(std.auth.Any std.auth.public‿fixed)
hidden ← ⊂ ("j" Action text) ∪ ⟨access: policy⟩
errors ← (std.web.api.OpenApi dynamic‿bad‿ok‿duplicate‿named‿repeated‿overlap‿exact‿wrong‿hidden).unsupported
⎕ std.io.console.Print errors.position ≡ 0‿1‿3‿4‿5‿6‿7‿8‿9
⎕ std.io.console.Print errors.field ≡ "replies"‿"replies.200.items.key"‿"name"‿"replies.200.records"‿"headers.trace"‿"operation"‿"query.n"‿"replies.200"‿"access"
⎕ std.io.console.Print errors[1].reason ≡ "unbounded integer requires an adapter"
⎕ std.io.console.Print errors[3].reason ≡ "named or shared dimension requires an adapter"
⎕ std.io.console.Print errors[7].reason ≡ "unsupported public form"
⎕ std.io.console.Print errors[8].reason ≡ "fixed resource requires a public adapter"
`
	verifyCells(t, body, 6)
}

func testNestedContract(t *testing.T) {
	body := draftContract + `
Wrap item ← ⟨child: item⟩
ok ← ⊂ "deep" Action Wrap⍣63 text
rejected ← ⊂ "limit" Action Wrap⍣64 text
⎕ std.io.console.Print ("document" ⍙ std.web.api.OpenApi [ok]).exists
⎕ std.io.console.Print (std.web.api.OpenApi [rejected]).unsupported[0].field ≡ "operation"
`
	verifyCells(t, body, 2)
}

// Compare the grouped route index with a small independent pairwise
// search. Rejected declarations never shadow an otherwise valid path.
func testRouteTemplates(t *testing.T) {
	const program = `
Never _ ← ↯ "inspecting a route executed its responder"
reply ← ⊂ ⟨status: 200, content: ⟨json: text⟩⟩
Evaluate line ←
    ⟨decoded: specs⟩ ↞ (⟨method: text, path: text⟩)[·] std.formats.json.Decode std.text.Utf8 line
    Item i ←
        handler ← ⟨access: std.auth.public, respond: Never⟩
        route ← specs[i].path std.web.api.Get handler
        op ← ⊃ (std.web.api.Describe [route])[0]
        ⊂ op ∪ ⟨method: specs[i].method, name: std.text.Show i, replies: [reply]⟩
    result ← std.web.api.OpenApi Item¨ ⍳ ≢ specs
    ("document" ⍙ result).exists : "ok"
    Error e ← (std.text.Show e.position) , "=" , e.field
    "," std.text.Join Error¨ result.unsupported
`
	type declaration struct {
		Method string `json:"method"`
		Path   string `json:"path"`
	}
	parts := func(s string) []string {
		if s == "/" {
			return nil
		}
		fields := strings.Split(s[1:], "/")
		for i, field := range fields {
			if field[0] == '{' {
				fields[i] = "{}"
			} else {
				value, err := url.PathUnescape(field)
				if err != nil {
					t.Fatal(err)
				}
				fields[i] = value
			}
		}
		return fields
	}
	overlaps := func(a, b []string) bool {
		if len(a) != len(b) {
			return false
		}
		for i, left := range a {
			if right := b[i]; left != right && left != "{}" && right != "{}" {
				return false
			}
		}
		return true
	}
	patterns := []string{"/x/a", "/{x}/a", "/y/{x}", "/x/{p}", "/x/%61", "/{a}/b", "/{x}/{y}", "/", "/{id}", "/z", "/y/c/z", "/{x}/c/{z}", "/%79/{id}/z", "/a/c/z", "/x/{id}/a"}
	var inputs, expected []string
	var total int
	check := func(ops []declaration) {
		templates := map[string]string{}
		index := map[string][][]string{}
		var issues []string
	next:
		for i, d := range ops {
			path := parts(d.Path)
			for _, p := range index[d.Method] {
				if overlaps(path, p) {
					issues = append(issues, fmt.Sprintf("%d=operation", i))
					continue next
				}
			}
			index[d.Method] = append(index[d.Method], path)
			key := strings.Join(path, "/")
			if first, ok := templates[key]; ok && first != d.Path {
				issues = append(issues, fmt.Sprintf("%d=path", i))
				continue
			}
			templates[key] = d.Path
		}
		answer := "ok"
		if len(issues) > 0 {
			answer = strings.Join(issues, ",")
		}
		data, err := json.Marshal(ops)
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, string(data))
		expected = append(expected, answer)
		total += len(ops)
	}
	for i, p := range patterns {
		for _, q := range patterns {
			check([]declaration{{"GET", p}, {"GET", q}, {"DELETE", q}, {"GET", patterns[(i+2)%len(patterns)]}})
		}
	}
	check([]declaration{{"GET", "/"}, {"DELETE", "/"}})
	check([]declaration{{"GET", "/x/a"}, {"GET", "/{x}/a"}, {"GET", "/y/a"}})
	t.Logf("%d route sets, %d operations in each execution mode", len(inputs), total)
	checkLineApplication(t, program, inputs, expected)
}
