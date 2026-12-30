package app

import (
	"fmt"
	"strings"
	"testing"
)

// Use complete traces with independently specified dispatches. Each
// possible transport boundary is also tested with a zero-length read
// between fragments, including the middle of CRLF and multibyte text.
func TestEventStreams(t *testing.T) {
	type event struct{ id, name, data string }
	var cases, expected []string
	check := func(wire, id, retry string, events ...event) {
		var want strings.Builder
		fmt.Fprintf(&want, "%x|%s", id, retry)
		for _, e := range events {
			fmt.Fprintf(&want, "|%x,%x,%x", e.id, e.name, e.data)
		}
		for cut := 0; cut <= len(wire); cut++ {
			cases = append(cases, fmt.Sprintf("%d|%x", cut, wire))
			expected = append(expected, want.String())
		}
	}
	for _, eol := range []string{"\n", "\r", "\r\n"} {
		makeWire := func(lines ...string) string { return strings.Join(lines, eol) + eol }
		check(makeWire("\ufeffid: π", "retry: 15", ": ping", "event: msg", "data: 🍎", "data:   second", "", "data", "", "id: pending", "data: skip"), "π", "15",
			event{"π", "msg", "🍎\n  second"}, event{"π", "message", ""})
		check(makeWire("event: dropped", "", "id: a", "", "id: b\x00c", "data: one", "", "event: marked", "event", "data: two", "id", "", "data: three", "", "retry: 0000000000000000000044", "retry: invalid"), "", "44",
			event{"a", "message", "one"}, event{"", "message", "two"}, event{"", "message", "three"})
		check(makeWire("retry: 999999999999999999999999999", "id: 7", "", "retry:", "id: 8"), "7", "9999999999")
		check(makeWire("\ufeff\ufeffdata: x", "datax: x", "data : x", "Data: x", ":", "", "id: 9"), "seed", "-")
		check(makeWire("data: first", "", "data: incomplete"), "seed", "-", event{"seed", "message", "first"})
	}
	check("", "seed", "-")
	check("id: new\r\n\rdata: x\r\r\n\ndata: y\n\nid: not committed", "new", "-", event{"new", "message", "x"}, event{"new", "message", "y"})
	for _, pair := range [][2]string{
		{"\x80", "�"}, {"\xf0\x90", "�"}, {"\xf0\x90\x80X", "�X"},
		{"\xed\xa0\x80", "���"}, {"\xf4\x90\x80\x80", "����"},
		{"\xc0\x80", "��"}, {"\xe0\x80a", "��a"}, {"\xc2é", "�é"},
		{"\xe2\x82\xac\xff\xfe", "€��"}, {"\xff\x00", "�\x00"},
	} {
		check("data: "+pair[0]+"\n\n", "seed", "-", event{"seed", "message", pair[1]})
	}
	t.Logf("checking %d event stream fragments per mode", len(cases))
	checkLineApplication(t, `Hex word ← std.bytes.Hex ⊤ word
Record box ←
    e ← ⊃ box
    (Hex e.id) , "," , (Hex e.name) , "," , Hex e.data
Render events ←
    0 = ≢ events : ""
    "|" , "|" std.text.Join Record¨ events
Delay n ←
    n < 0 : "-"
    std.text.Show n
Evaluate line ←
    parts ← "|" std.text.Split line
    at ← (ℤ std.math.number.Parse parts[0]).number
    wire ← (std.bytes.Unhex parts[1]).bytes
    first ← ((std.web.sse.Start "seed") std.web.sse.Feed at ↑ wire).batch
    empty ← (first.state std.web.sse.Feed b"").batch
    last ← (empty.state std.web.sse.Feed at ↓ wire).batch
    (Hex last.state.lastId) , "|" , (Delay last.state.retry) , Render first.events , empty.events , last.events
`, cases, expected)
}
