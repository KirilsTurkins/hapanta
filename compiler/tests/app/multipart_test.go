package app

import (
	"bytes"
	"encoding/hex"
	"fmt"
	"mime/multipart"
	"net/textproto"
	"strings"
	"testing"
)

// Use the Go standard library as an independent producer. Compare
// complete bodies, including CRLF before and after every binary part.
func TestMultipart(t *testing.T) {
	var lines, want []string
	check := func(cmd string, data []byte, expected string) {
		lines = append(lines, cmd+hex.EncodeToString(data))
		want = append(want, expected)
	}
	const token = "test-frame"
	var all []byte
	for i := 0; i < 256; i++ {
		all = append(all, byte(i))
	}
	for _, mail := range []bool{false, true} {
		command := "F"
		if mail {
			command = "M"
		}
		for _, n := range []int{1, 2, 3, 7, 32, 63, 128} {
			var out bytes.Buffer
			w := multipart.NewWriter(&out)
			if err := w.SetBoundary(token); err != nil {
				t.Fatal(err)
			}
			for i := 0; i < n; i++ {
				headers := textproto.MIMEHeader{}
				if mail {
					headers.Set("Content-Transfer-Encoding", "binary")
				} else {
					headers.Set("Content-Disposition", `form-data; name="file"; filename="a\";b.dat"`)
				}
				headers.Set("Content-Type", "application/octet-stream")
				p, err := w.CreatePart(headers)
				if err != nil {
					t.Fatal(err)
				}
				if i%3 != 0 || n == 1 {
					if _, err = p.Write(all[:256-i]); err != nil {
						t.Fatal(err)
					}
					_, _ = p.Write([]byte("\r\n"))
				}
			}
			if err := w.Close(); err != nil {
				t.Fatal(err)
			}
			wire := out.Bytes()
			expected := hex.EncodeToString(wire)
			if mail {
				// Mail field names are normalized to lowercase on input.
				fixed := bytes.ReplaceAll(wire, []byte("Content-Transfer-Encoding:"), []byte("content-transfer-encoding:"))
				fixed = bytes.ReplaceAll(fixed, []byte("Content-Type:"), []byte("content-type:"))
				expected = hex.EncodeToString(fixed)
			}
			check(command, wire, expected)
			padded := bytes.ReplaceAll(wire, []byte("--test-frame\r\n"), []byte("--test-frame\t \r\n"))
			padded = bytes.ReplaceAll(padded, []byte("--test-frame--\r\n"), []byte("--test-frame--  \t\r\n"))
			check(command, []byte("preamble\r\n"+string(padded)+"epilogue"), expected)
			check(command, wire[:len(wire)-2], expected)
			for i := 3; i <= 14; i++ {
				check(command, wire[:len(wire)-i], "!")
			}
		}
		check(command, []byte("--test-frame--"), "!")
		check(command, []byte("preamble\r\n--test-frame\r\nx\r\n--test-frame--"), "!")
		check(command, []byte("--test-frame\r\n--test-frame--"), "!")
		check(command, []byte("--test-frame \t"), "!")
	}
	for _, name := range []string{"", "x", "x/y", "Grüße", "☃ 東京", `a\"b`, `a\\b`, strings.Repeat("a", 4096)} {
		data := []byte("--test-frame\r\nContent-Disposition: form-data; name=\"" + name + "\"\r\n\r\n\r\n--test-frame--\r\n")
		check("F", data, hex.EncodeToString(data))
	}
	for _, name := range []string{`name=a;name=b`, `name="x"; filename*=UTF-8''x`, `filename="x"`, `name="missing`, `name="x"; filename=a; filename=b`} {
		check("F", []byte("--test-frame\r\nContent-Disposition: form-data; "+name+"\r\n\r\n\r\n--test-frame--\r\n"), "!")
	}
	checkLineApplication(t, `Evaluate line ←
    raw ← std.text.Utf8 line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex text ⊥ 1 ↓ raw
    mail ← raw[0] = 77u8
    Read _ ←
        mail : "test-frame" std.mail.mime.Parts data
        "test-frame" std.http.multipart.Parse data
    result ← Read ⟨⟩
    ¬ ("parts" ⍙ result).exists : "!"
    Write _ ←
        mail : "test-frame" std.mail.mime.Multipart result.parts
        "test-frame" std.http.multipart.Write result.parts
    encoded ← Write ⟨⟩
    ¬ ("bytes" ⍙ encoded).exists : "!writer"
    std.bytes.Hex encoded.bytes
`, lines, want)
	t.Logf("checked %d multipart entities with independent MIME and form-data headers", len(lines))
}

func TestProblemDetails(t *testing.T) {
	var lines, want []string
	member := func(k string, n int) {
		lines = append(lines, fmt.Sprintf(`{"title":null,"detail":{},"status":%s,"extra":[false]}`, k))
		want = append(want, fmt.Sprint(n))
	}
	for _, n := range []int{99, 100, 103, 199, 200, 302, 404, 429, 500, 599, 600} {
		expected := n
		if n < 100 || n > 599 {
			expected = 0
		}
		for _, form := range []string{"%d", "%d00e-2", "%d.0000", "%d.0e+0"} {
			member(fmt.Sprintf(form, n), expected)
		}
		member(fmt.Sprintf("%d.00000000000000001", n), 0)
	}
	for _, raw := range []string{"-100", "true", "null", "0", "0e0", "{}", "[]", `"404"`, "1e99999", "-1e-9999"} {
		member(raw, 0)
	}
	member("4.04E+2", 404)
	checkLineApplication(t, `Evaluate line ←
    ⟨problem: p⟩ ↞ std.http.problem.Parse std.text.Utf8 line
    p.type ≢ "about:blank" : "missing default"
    (p.title ≢ "") ∨ p.detail ≢ "" : "bad string"
    ⟨found: extra⟩ ↞ p.document std.formats.json.At "extra"
    "array" ≢ std.formats.json.Kind extra : "lost extension"
    std.text.Show p.status
`, lines, want)
	t.Logf("verified %d exact status numbers and invalid members", len(lines))
}
