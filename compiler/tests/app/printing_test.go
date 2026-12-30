package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
)

// Use an independent wire image so matching encoder and decoder bugs fail.
func TestIPPInterop(t *testing.T) {
	i := installed(t)
	config, trust := protocolTLS(t, i.work)
	const language = "\x01\x47\x00\x12attributes-charset\x00\x05utf-8" +
		"\x48\x00\x1battributes-natural-language\x00\x02en"
	const response = "\x01\x01\x00\x00\x00\x00\x00\x4d" + language +
		"\x02\x21\x00\x06job-id\x00\x04\x00\x00\x00\x2a" +
		"\x23\x00\x09job-state\x00\x04\x00\x00\x00\x03\x03"
	handler := http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		scheme := "ipp"
		if r.TLS != nil {
			scheme = "ipps"
		}
		target := scheme + "://" + r.Host + r.URL.Path
		data, err := io.ReadAll(r.Body)
		prefix := "\x01\x01\x00\x02\x00\x00\x00\x4d" + language + "\x45\x00\x0bprinter-uri"
		want := binary.BigEndian.AppendUint16([]byte(prefix), uint16(len(target)))
		want = append(want, target+"\x03hello"...)
		if err != nil || r.Method != "POST" || r.Header.Get("Content-Type") != "application/ipp" || !bytes.Equal(data, want) {
			t.Errorf("wrong IPP request %s %s, %x", r.Method, r.URL.Path, data)
			w.WriteHeader(400)
			return
		}
		w.Header().Set("Content-Type", "application/ipp")
		reply := []byte(response)
		switch r.URL.Path {
		case "/print", "/limit":
		case "/mismatch":
			reply[7]++
		case "/plain":
			w.Header().Set("Content-Type", "text/plain")
		case "/fail":
			w.WriteHeader(503)
			return
		default:
			t.Error("unexpected printer destination")
			w.WriteHeader(404)
			return
		}
		w.Write(reply[:7])
		w.(http.Flusher).Flush()
		w.Write(reply[7:])
	})
	for _, tls := range []bool{false, true} {
		server := httptest.NewUnstartedServer(handler)
		if tls {
			server.TLS = config
			server.StartTLS()
		} else {
			server.Start()
		}
		defer server.Close()
		grant := "exchange=" + server.URL
		if tls {
			grant += ";trust=" + trust
		}
		for n, mode := range bothModes {
			args := append([]string{"--grant", "argv", "--grant", grant}, mode...)
			exe := i.build(t, "library/tests/fixtures/network/printing.hap", fmt.Sprintf("ipp%t%d", tls, n), args...)
			out, stderr := i.invoke(t, exe, "", 0, strings.Replace(server.URL, "http", "ipp", 1))
			if out != "" || stderr != "" {
				t.Fatalf("unexpected printer output %q %q", out, stderr)
			}
		}
	}
}

// Test each cap on the encoded form. Echo the original octets to
// detect accidental changes to additional values or the document tail.
func TestIPPGroups(t *testing.T) {
	const code = `Evaluate line ←
    wire ← (std.bytes.Unhex line).bytes
    result ← std.net.ipp.Decode wire
    ("invalid" ⍙ result).exists : "invalid"
    std.bytes.Hex (std.net.ipp.Encode result.message).bytes
`
	var rows, want []string
	check := func(body string, valid bool) {
		frame := fmt.Sprintf("%x", "\x01\x01\x00\x02\x00\x00\x00\x01"+body+"\x03\xff\x00\x03\n")
		rows = append(rows, frame)
		if valid {
			want = append(want, frame)
		} else {
			want = append(want, "invalid")
		}
	}
	attr := func(name string) string {
		return "\x21" + string([]byte{0, byte(len(name))}) + name + "\x00\x04\x00\x00\x00\x01"
	}
	for _, n := range []int{1, 2, 63, 192, 257, 1023, 1024, 1025} {
		check(strings.Repeat("\x01", n), n <= 1024)
		check("\x01"+attr("a")+strings.Repeat(attr(""), n-1), n <= 1024)
		var s strings.Builder
		s.WriteByte(1)
		for k := 0; k < n; k++ {
			s.WriteString(attr(fmt.Sprintf("a-%d", k)))
		}
		check(s.String(), n <= 1024)
	}
	for _, n := range []int{1, 2, 8, 15, 16, 17} {
		begin := "\x01\x34\x00\x01a\x00\x00"
		nest := "\x4a\x00\x00\x00\x01b\x34\x00\x00\x00\x00"
		end := "\x37\x00\x00\x00\x00"
		check(begin+strings.Repeat(nest, n-1)+strings.Repeat(end, n), n <= 16)
	}
	for _, bad := range []string{attr("a") + attr("a"), attr("a") + attr("b") + attr("a"), attr(""), attr("A")} {
		check("\x01"+bad, false)
	}
	check("\x01\x7f\x00\x01a\x00\x04\x40\x00\x01\x02", true)
	check("\x01\x7f\x00\x01a\x00\x04\x80\x00\x01\x02", false)
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d independent IPP group, depth and extension cases", len(rows))
}
