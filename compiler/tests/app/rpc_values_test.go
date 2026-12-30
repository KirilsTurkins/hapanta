package app

import (
	"encoding/hex"
	"encoding/json"
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Use ordinary JSON and explicit XML payloads. Each input exercises just
// one direction, so a matching bug in the other cannot hide a wire error.
func TestRPCValues(t *testing.T) {
	const program = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    fixed ← 9007199254740993
    Label result ←
        ("result" ⍙ result).exists : "ok"
        ("fault" ⍙ result).exists : "fault"
        ("mismatch" ⍙ result).exists : "mismatch"
        ("unsupported" ⍙ result).exists : "unsupported"
        "bad"
    raw[0] = 123u8 : Label fixed std.rpc.jsonrpc.Reply raw
    raw[0] = 60u8 : Label std.rpc.xmlrpc.Reply raw
    opt ← ⟨path: "/rpc"⟩
    raw[0] = 1u8 : std.bytes.Hex (opt std.rpc.xmlrpc.Request ⟨method: "sample", params: [⊂ ¯1 ⋄ ⊂ 1.0f64 ⋄ ⊂ 0.000000001f64 ⋄ ⊂ ¯3.5f64 ⋄ ⊂ 1000000000000000000000000.0f64]⟩).request.body
    std.bytes.Hex (opt std.rpc.xmlrpc.Request ⟨method: "sample", params: [⊂ "A&B" ⋄ ⊂ false ⋄ ⊂ (0u8‿255u8)]⟩).request.body
`
	var inputs, expected []string
	hexOf := func(s string) string { return hex.EncodeToString([]byte(s)) }
	check := func(raw, want string) { inputs = append(inputs, hexOf(raw)); expected = append(expected, want) }
	call := func(args ...string) string {
		var buf strings.Builder
		buf.WriteString("<methodCall><methodName>sample</methodName><params>")
		for _, value := range args {
			buf.WriteString("<param><value>" + value + "</value></param>")
		}
		buf.WriteString("</params></methodCall>")
		return buf.String()
	}
	check("\x01", hexOf(call("<int>-1</int>", "<double>1.0</double>", "<double>0.000000001</double>", "<double>-3.5</double>", "<double>1000000000000000000000000.0</double>")))
	check("\x02", hexOf(call("<string>A&amp;B</string>", "<boolean>0</boolean>", "<base64>AP8=</base64>")))
	response := func(body string) string {
		return "<methodResponse><params><param><value>" + body + "</value></param></params></methodResponse>"
	}
	for _, v := range []string{"", "word", "<int>-2147483648</int>", "<i4>+0002147483647</i4>", "<double>-.5</double>", "<double>+1.</double>", "<double>-0.0</double>", "<array><data/></array>", "<struct/>", "<boolean>0</boolean>", "<base64>AA\nE=</base64>"} {
		check(response(v), "ok")
	}
	for _, v := range []string{"<int>2147483648</int>", "<int>--3</int>", "<i4>-2147483649</i4>", "<int> 1</int>", "<double>1.2e3</double>", "<double>2</double>", "<double>.</double>", "<double>3.1.4</double>", "<double>NaN</double>", "<boolean>01</boolean>", "<base64>!</base64>", "x<int>1</int>", "<int>1</int>x", "<int>1</int><int>1</int>", "<array>bad<data/></array>", "<struct>bad</struct>", "<struct><member><name>x</name><value>1</value></member><member><name>x</name><value>2</value></member></struct>"} {
		check(response(v), "bad")
	}
	for _, n := range []int{1, 2, 63, 64, 65, 191, 257} {
		var fields strings.Builder
		for i := 0; i < n; i++ {
			fmt.Fprintf(&fields, "<member><name>a%d</name><value>%d</value></member>", i, i)
		}
		check(response("<struct>"+fields.String()+"</struct>"), "ok")
	}
	const id int64 = 9007199254740993
	for i := -32; i < 33; i++ {
		var number any = id + int64(i)
		if i%2 == 0 && i != 0 {
			number = strconv.FormatInt(id+int64(i), 10)
		}
		msg, e := json.Marshal(map[string]any{"jsonrpc": "2.0", "id": number, "result": []any{nil, true, "data"}})
		if e != nil {
			t.Fatal(e)
		}
		want := "mismatch"
		if i == 0 {
			want = "ok"
		}
		check(string(msg), want)
	}
	prefix := `{"jsonrpc":"2.0","id":9007199254740993,`
	check(prefix+`"error":{"code":-32700,"message":"parse error"}}`, "fault")
	for _, tail := range []string{`"result":true,"error":null`, `"result":1,"id":1`, `"error":{"code":1,"code":2,"message":"m"}`, `"error":{"message":"m","code":false}`, `"error":{"code":7}`} {
		check(prefix+tail+"}", "bad")
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d independent JSON and XML RPC vectors", len(inputs))
}
