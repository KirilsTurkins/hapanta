package app

import (
	"bufio"
	"bytes"
	"compress/flate"
	"crypto/tls"
	"encoding/hex"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

// Use independent consumers so a matching encoder and decoder error cannot
// make a round trip pass. No internet access or external test service is needed.
func TestStandardWebInterop(t *testing.T) {
	env := installed(t)
	exe := env.build(t, "library/tests/fixtures/web/protocols.hap", "web", "--grant", "stdout", "--grant", "argv")
	out, stderr := env.invoke(t, exe, "", 0)
	lines := strings.Fields(out)
	if len(lines) != 3 || stderr != "" {
		t.Fatalf("unexpected output %q, stderr %q", out, stderr)
	}
	wire := func(i int) []byte {
		t.Helper()
		b, err := hex.DecodeString(lines[i])
		if err != nil {
			t.Fatal(err)
		}
		return b
	}
	const body = "Hapanta over HTTP"
	t.Run("multipart", func(t *testing.T) {
		r, err := http.ReadRequest(bufio.NewReader(bytes.NewReader(wire(0))))
		if err != nil {
			t.Fatal(err)
		}
		defer r.Body.Close()
		if err := r.ParseMultipartForm(1024); err != nil {
			t.Fatal(err)
		}
		defer r.MultipartForm.RemoveAll()
		if r.Host != "example.org" || r.URL.Path != "/form" || r.FormValue("note") != body {
			t.Fatalf("unexpected request %s %s %q", r.Host, r.URL, r.Form)
		}
	})
	t.Run("h2", func(t *testing.T) {
		got := make(chan string, 1)
		server := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			data, err := io.ReadAll(r.Body)
			if err != nil {
				t.Error(err)
			}
			w.WriteHeader(http.StatusCreated)
			_, _ = w.Write([]byte("received"))
			got <- strings.Join([]string{r.Proto, r.Method, r.Host, r.URL.Path, r.Header.Get("X-Example"), string(data)}, " ")
		}))
		server.EnableHTTP2 = true
		server.StartTLS()
		defer server.Close()
		cfg := server.Client().Transport.(*http.Transport).TLSClientConfig.Clone()
		cfg.NextProtos = []string{"h2"}
		conn, err := tls.Dial("tcp", server.Listener.Addr().String(), cfg)
		if err != nil {
			t.Fatal(err)
		}
		defer conn.Close()
		if conn.ConnectionState().NegotiatedProtocol != "h2" {
			t.Fatal("server did not select HTTP/2")
		}
		if err := conn.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
			t.Fatal(err)
		}
		if _, err := conn.Write(wire(1)); err != nil {
			t.Fatal(err)
		}
		select {
		case request := <-got:
			if request != "HTTP/2.0 POST example.org /h2 wire "+body {
				t.Fatalf("unexpected request %q", request)
			}
		case <-time.After(10 * time.Second):
			t.Fatal("HTTP/2 request was not delivered")
		}
		// Supply the actual server frames to Hapanta, including the Go HPACK
		// encoder's field block. Stop at the response stream's END_STREAM.
		var response bytes.Buffer
		for {
			var h [9]byte
			if _, err := io.ReadFull(conn, h[:]); err != nil {
				t.Fatal(err)
			}
			n := int(h[0])<<16 | int(h[1])<<8 | int(h[2])
			if n+response.Len() > 8192 {
				t.Fatal("unexpected response size")
			}
			response.Write(h[:])
			if _, err := io.CopyN(&response, conn, int64(n)); err != nil {
				t.Fatal(err)
			}
			if h[3] == 0 && h[4]&1 != 0 {
				break
			}
		}
		reply, stderr := env.invoke(t, exe, "", 0, hex.EncodeToString(response.Bytes()))
		if strings.TrimSpace(reply) != "201 received" || stderr != "" {
			t.Fatalf("unexpected response %q, stderr %q", reply, stderr)
		}
	})
	t.Run("permessage-deflate", func(t *testing.T) {
		// Restore the empty stored block and terminate the raw stream.
		compressed := append(wire(2), 0, 0, 255, 255, 1, 0, 0, 255, 255)
		reader := flate.NewReader(bytes.NewReader(compressed))
		defer reader.Close()
		data, err := io.ReadAll(reader)
		if err != nil || string(data) != body {
			t.Fatalf("inflated %q, error %v", data, err)
		}
	})
}
