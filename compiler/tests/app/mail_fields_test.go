package app

import (
	"bufio"
	"bytes"
	"encoding/hex"
	"fmt"
	"io"
	"mime/quotedprintable"
	"net/textproto"
	"strings"
	"testing"
)

// Compute the expected octets independently. Go's MIME decoder
// checks the expected wire form, including soft breaks and padding.
func TestMailFields(t *testing.T) {
	const program = `Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    raw ← 1 ↓ data
    Bytes result ←
        found ← "bytes" ⍙ result
        ¬ found.exists : "bad"
        "ok" , std.bytes.Hex found.value
    data[0] = 1u8 : Bytes "quoted-printable" std.mail.mime.Encode raw
    data[0] = 2u8 : Bytes "quoted-printable" std.mail.mime.Decode raw
    Address _ ←
        parsed ← "address" ⍙ std.mail.Address text ⊥ raw
        ¬ parsed.exists : "bad"
        parsed.value.address
    data[0] = 3u8 : Address 0
    data[0] = 5u8 : Bytes std.mail.smtp.Data raw
    Imap _ ←
        found ← "ranges" ⍙ std.mail.imap.Sequence text ⊥ raw
        ¬ found.exists : "bad"
        ranges ← found.value
        Pair item ← (std.text.Show item.first) , ":" , std.text.Show item.last
        "," std.text.Join Pair¨ ranges
    data[0] = 6u8 : Imap 0
    Pop _ ←
        found ← "reply" ⍙ true std.mail.pop3.Read raw
        ¬ found.exists : "bad"
        (std.bytes.Hex found.value.body) , ":" , std.bytes.Hex found.value.rest
    data[0] = 7u8 : Pop 0
    fields ← "fields" ⍙ std.mail.Fields raw
    ¬ fields.exists : "bad"
    "ok" , std.text.Show ≢ fields.value
`
	var inputs, expected []string
	check := func(cmd byte, raw []byte, want string) {
		inputs = append(inputs, hex.EncodeToString(append([]byte{cmd}, raw...)))
		expected = append(expected, want)
	}
	enc := func(data []byte) []byte {
		var buf bytes.Buffer
		column := 0
		for i := 0; i < len(data); i++ {
			b := data[i]
			if b == '\r' && i+1 < len(data) && data[i+1] == '\n' {
				buf.WriteString("\r\n")
				i++
				column = 0
				continue
			}
			width := 1
			if b < 33 || b == '=' || b > 126 {
				width = 3
			}
			if column+width > 75 {
				buf.WriteString("=\r\n")
				column = 0
			}
			if width == 3 {
				fmt.Fprintf(&buf, "=%02X", b)
			} else {
				buf.WriteByte(b)
			}
			column += width
		}
		return buf.Bytes()
	}
	for n := 0; n <= 151; n++ {
		safe := bytes.Repeat([]byte("X"), n)
		raw := append(safe, ' ', 0, '=', '\r', '\n', '\n', '\r', 255, byte(n))
		wire := enc(raw)
		decoded, err := io.ReadAll(quotedprintable.NewReader(bytes.NewReader(wire)))
		if err != nil || !bytes.Equal(decoded, raw) {
			t.Fatalf("independent input %d rejected: %v", n, err)
		}
		check(1, raw, "ok"+hex.EncodeToString(wire))
		check(2, wire, "ok"+hex.EncodeToString(raw))
	}
	for _, wire := range []string{"a=20b\t \r\nc", "=af=Ff", "=\r\n", "a=3D=20=\r\nb", "", strings.Repeat("x", 76)} {
		b, err := io.ReadAll(quotedprintable.NewReader(strings.NewReader(wire)))
		if err != nil {
			t.Fatal(err)
		}
		check(2, []byte(wire), "ok"+hex.EncodeToString(b))
	}
	for _, wire := range []string{"a=", "=A", "=xx", "a\nb", "x\ry", "a\x00", strings.Repeat("x", 77)} {
		check(2, []byte(wire), "bad")
	}
	for _, v := range [][2]string{{"A (hello) <foo@example.net>", "foo@example.net"}, {`"a@b"@example.org`, `"a@b"@example.org`}, {"vi(x)ctim@example.net", "bad"}, {"a@[d][e]", "bad"}, {"a@b (bad", "bad"}, {"al@example.org\r\nTo: b@company.net", "bad"}} {
		check(3, []byte(v[0]), v[1])
	}
	for _, n := range []int{1, 2, 127, 128, 255, 256, 512, 1024} {
		check(4, []byte(strings.TrimSuffix(strings.Repeat("X: α\r\n\tz\r\n", n), "\r\n")), fmt.Sprintf("ok%d", n))
	}
	for _, v := range []string{": hi", " x: y", "x: a\n b", "x: \xff", "x: " + strings.Repeat("a", 996)} {
		check(4, []byte(v), "bad")
	}
	check(4, []byte("x: "+strings.Repeat("a", 995)), "ok1")
	for _, n := range []int{0, 1, 2, 63, 255, 997} {
		for _, raw := range []string{"", ".", "a.", "..", "one\r\n.", ".one\r\n..two\r\n"} {
			data := []byte(raw + strings.Repeat("x", n))
			// The empty message has no physical lines. DotWriter adds
			// a blank line on Close even when there were no writes.
			if len(data) == 0 {
				check(5, data, "ok2e0d0a")
				check(7, []byte("+OK\r\n.\r\nA"), ":41")
				continue
			}
			if len(raw) == 2 && n == 997 {
				check(5, data, "bad")
				continue
			}
			var buf bytes.Buffer
			w := bufio.NewWriter(&buf)
			dot := textproto.NewWriter(w).DotWriter()
			if _, err := dot.Write(data); err != nil {
				t.Fatal(err)
			}
			if err := dot.Close(); err != nil {
				t.Fatal(err)
			}
			if err := w.Flush(); err != nil {
				t.Fatal(err)
			}
			check(5, data, "ok"+hex.EncodeToString(buf.Bytes()))
			payload := data
			if len(data) > 0 && !bytes.HasSuffix(data, []byte("\r\n")) {
				payload = append(payload, '\r', '\n')
			}
			check(7, []byte("+OK\r\n"+buf.String()+"A"), hex.EncodeToString(payload)+":41")
		}
	}
	for _, s := range []string{"1,", "1:2:3", "00", "1*", "4294967296", "-1", ":2", "*,*:", ",2"} {
		check(6, []byte(s), "bad")
	}
	var ids, endpoints []string
	for i := 1; i <= 128; i++ {
		var a, b string
		switch i % 3 {
		case 0:
			a = fmt.Sprintf("%d:*", i)
			b = fmt.Sprintf("%d:0", i)
		case 1:
			a = fmt.Sprint(i)
			b = fmt.Sprintf("%d:%d", i, i)
		default:
			a = fmt.Sprintf("4294967295:%d", i)
			b = a
		}
		ids = append(ids, a)
		endpoints = append(endpoints, b)
		if i <= 8 || i%16 == 0 {
			check(6, []byte(strings.Join(ids, ",")), strings.Join(endpoints, ","))
		}
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d mail field and transfer vectors", len(inputs))
}
