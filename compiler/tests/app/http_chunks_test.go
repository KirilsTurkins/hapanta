package app

import (
	"bytes"
	"encoding/hex"
	"fmt"
	"net/http/httputil"
	"strings"
	"testing"
)

// Stream the request body through Go's chunk writer. Include arbitrary
// octets, embedded CRLF, repeated widths, changing widths and pipelining.
func TestHTTPChunks(t *testing.T) {
	const program = `head ← b"POST / HTTP/1.1\r\nHost: test\r\nTransfer-Encoding: chunked\r\n\r\n"
Evaluate line ←
    bytes ← (std.bytes.Unhex line).bytes
    parsed ← std.http.v1.ParseRequest head , bytes
    ("incomplete" ⍙ parsed).exists : "incomplete"
    ("limit" ⍙ parsed).exists : "limit"
    ("invalid" ⍙ parsed).exists : "invalid"
    ¬ ("request" ⍙ parsed).exists : "malformed"
    r ← parsed.request
    (std.bytes.Hex r.body) , "|" , (std.text.Show ≢ r.trailers) , "|" , std.bytes.Hex r.rest
`
	var inputs, expected []string
	check := func(raw []byte, want string) {
		inputs = append(inputs, hex.EncodeToString(raw))
		expected = append(expected, want)
	}
	for _, n := range []int{1, 2, 3, 4, 5, 7, 15, 16, 30, 31, 32, 63, 64, 127, 254, 255, 256, 257, 511, 512, 1025} {
		for _, change := range []int{-1, 0, n / 2, n - 1} {
			var out, body bytes.Buffer
			chunks := httputil.NewChunkedWriter(&out)
			for i := 0; i < n; i++ {
				width := 7
				if i == change {
					width = 19
				}
				data := make([]byte, width)
				for j := range data {
					data[j] = byte(i*53 + j*19)
				}
				data[1], data[2] = '\r', '\n'
				body.Write(data)
				if _, err := chunks.Write(data); err != nil {
					t.Fatal(err)
				}
			}
			if err := chunks.Close(); err != nil {
				t.Fatal(err)
			}
			out.WriteString("Check: ok\r\n\r\nGET /")
			check(out.Bytes(), fmt.Sprintf("%x|1|474554202f", body.Bytes()))
		}
	}
	for _, at := range []int{0, 1, 2, 3, 5, 6, 9, 15, 16, 31, 47, 63, 64, 127, 128, 255, 256, 257, 511} {
		const unit = "1\r\nx\r\n"
		raw := []byte(strings.Repeat(unit, 512) + "0\r\n\r\n")
		for _, p := range []int{0, 1, 2, 4, 5} {
			where := at*len(unit) + p
			old := raw[where]
			raw[where] = 'z'
			check(raw, "invalid")
			raw[where] = old
		}
	}
	for i := 0; i < 32; i++ {
		raw := strings.Repeat("3\r\nabc\r\n", i)
		check([]byte(raw+"0\r\n\r\n"), strings.Repeat("616263", i)+"|0|")
		check([]byte(raw+"4\r\nabc"), "incomplete")
		check([]byte(raw+"0\r\nX: v\r\n"), "incomplete")
		check([]byte(raw+"0\r\nContent-Length: 3\r\n\r\n"), "invalid")
	}
	checkLineApplication(t, program, inputs, expected)
}
