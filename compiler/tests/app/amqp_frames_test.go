package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"testing"
)

// Use the wire type constructors directly for both versions. Size and
// count are deliberately independent, including when a tail follows.
func TestAMQPFrames(t *testing.T) {
	const program = `Evaluate line ←
    packet ← (std.bytes.Unhex line).bytes
    data ← 1 ↓ packet
    Reject parsed ←
        ("incomplete" ⍙ parsed).exists : "short"
        ("limit" ⍙ parsed).exists : "limit"
        "bad"
    Table _ ←
        parsed ← std.net.amqp091.Fields data
        ¬ ("table" ⍙ parsed).exists : Reject parsed
        table ← parsed.table
        b ← (std.net.amqp091.Table table.items).bytes
        ((std.text.Show ≢ table.items) , " " , std.bytes.Hex b) , "/" , std.bytes.Hex table.rest
    116u8 = packet[0] : Table 0
    parsed ← std.net.amqp.Decode data
    ¬ ("field" ⍙ parsed).exists : Reject parsed
    item ← parsed.field.item
    b ← (std.net.amqp.Encode item).bytes
    ((std.text.Show ≢ item.value) , " " , std.bytes.Hex b) , "/" , std.bytes.Hex parsed.field.rest
`
	var inputs, expected []string
	check := func(kind string, raw []byte, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(kind))+hex.EncodeToString(raw))
		expected = append(expected, want)
	}
	valid := func(kind string, n int, raw []byte) {
		check(kind, append(bytes.Clone(raw), 0xff), fmt.Sprintf("%d %x/ff", n, raw))
		for _, k := range []int{1, 2, len(raw) - 1} {
			check(kind, raw[:k], "short")
		}
	}
	array := func(code byte, width, n int) []byte {
		var raw []byte
		if n < 256 && n*width < 254 {
			raw = []byte{0xe0, byte(2 + n*width), byte(n), code}
		} else {
			raw = binary.BigEndian.AppendUint32([]byte{0xf0}, uint32(5+n*width))
			raw = append(binary.BigEndian.AppendUint32(raw, uint32(n)), code)
		}
		for i := 0; i < n*width; i++ {
			raw = append(raw, byte(i*191+128))
		}
		return raw
	}
	for i, code := range []byte{0x50, 0x51, 0x60, 0x61, 0x70, 0x71, 0x80, 0x81, 0x83} {
		width := []int{1, 1, 2, 2, 4, 4, 8, 8, 8}[i]
		for _, n := range []int{0, 1, 2, 253 / width, 254/width + 1, 256} {
			raw := array(code, width, n)
			valid("a", n, raw)
			if raw[0] == 0xe0 {
				raw[2]++
			} else {
				raw[8]++
			}
			check("a", raw, "bad")
		}
	}
	for _, raw := range [][]byte{{0xe0, 2, 0, 0x40}, {0xe0, 3, 0, 0x80, 0}, {0xc1, 3, 2, 0x40, 0x40}, {0xc1, 5, 4, 0x43, 0x40, 0x43, 0x40}, {0xe0, 3, 10, 0x42, 1}} {
		check("a", raw, "bad")
	}
	check("a", []byte{0xf0, 0, 0, 0, 5, 0, 1, 0, 1, 0x41}, "limit")
	field := func(key string, value ...byte) []byte {
		return append(append([]byte{byte(len(key))}, key...), value...)
	}
	table := func(rows []byte) []byte {
		return append(binary.BigEndian.AppendUint32(nil, uint32(len(rows))), rows...)
	}
	var rows []byte
	valid("t", 0, table(nil))
	for i := 0; i < 257; i++ {
		rows = append(rows, field(fmt.Sprintf("x-f%d", i), 's', byte(i), byte(i-1))...)
		switch i {
		case 0, 62, 63, 64, 256:
			valid("t", i+1, table(rows))
		}
	}
	nested := field("x-nested", append([]byte{'F'}, table(rows)...)...)
	valid("t", 1, table(nested))
	check("t", table(append(rows, field("x-f45", 'V')...)), "bad")
	for _, r := range [][]byte{field("a", 't', 2), field("a", 's', 2), field("", 'V'), field("7abc", 'V'), field("a", 'F', 0, 0, 0, 9), {2, 'a'}} {
		check("t", append(table(r), 0, 0, 0, 0, 0, 0, 0, 0, 0), "bad")
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d independent AMQP vectors", len(inputs))
}
