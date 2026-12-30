package app

import (
	"bytes"
	"compress/gzip"
	"encoding/binary"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"sync/atomic"
	"testing"
)

func TestConnectRPC(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			var count atomic.Int32
			peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				phase := count.Add(1)
				if r.URL.Path != "/example.v1.Greeter/Say" {
					t.Errorf("path %q", r.URL.Path)
				}
				if phase != 2 && (r.Method != "POST" || r.Header.Get("Connect-Protocol-Version") != "1") {
					t.Errorf("method %q headers %v", r.Method, r.Header)
				}
				data, e := io.ReadAll(io.LimitReader(r.Body, 1<<20))
				if e != nil {
					t.Error(e)
					return
				}
				inflate := func(data []byte) []byte {
					gz, e := gzip.NewReader(bytes.NewReader(data))
					if e != nil {
						t.Error(e)
						return nil
					}
					defer gz.Close()
					v, e := io.ReadAll(io.LimitReader(gz, 1<<20))
					if e != nil {
						t.Error(e)
					}
					return v
				}
				send := func(flag byte, s string) {
					msg := []byte(s)
					if flag&1 != 0 {
						var b bytes.Buffer
						g := gzip.NewWriter(&b)
						g.Write(msg)
						if e := g.Close(); e != nil {
							t.Error(e)
						}
						msg = b.Bytes()
					}
					w.Write(binary.BigEndian.AppendUint32([]byte{flag}, uint32(len(msg))))
					w.Write(msg)
				}
				take := func(flags byte, expected string) {
					if len(data) < 5 || data[0] != flags || uint64(binary.BigEndian.Uint32(data[1:])) > uint64(len(data)-5) {
						t.Errorf("malformed frame %x", data)
						return
					}
					end := 5 + binary.BigEndian.Uint32(data[1:])
					raw := data[5:end]
					data = data[end:]
					if flags&1 != 0 {
						raw = inflate(raw)
					}
					if string(raw) != expected {
						t.Errorf("frame %q, want %q", raw, expected)
					}
				}
				if phase > 2 {
					if r.Header.Get("Content-Type") != "application/connect+proto" || r.Header.Get("Connect-Accept-Encoding") != "gzip" {
						t.Errorf("stream headers %v", r.Header)
					}
					w.Header().Set("Content-Type", "application/connect+proto")
				}
				switch phase {
				case 1:
					if r.Header.Get("Connect-Timeout-Ms") != "2000" || r.Header.Get("Content-Encoding") != "gzip" || r.Header.Get("Content-Type") != "application/json" || string(inflate(data)) != "{\"q\":\"one\"}" {
						t.Errorf("unary %v %x", r.Header, data)
					}
					w.Header().Set("Content-Type", "application/json; charset=utf-8")
					w.Header().Set("Trailer-Trace", "done")
					io.WriteString(w, "{\"answer\":1}")
				case 2:
					if r.Method != "GET" || r.URL.RawQuery != "connect=v1&base64=1&encoding=proto&message=Cg" || len(data) > 0 {
						t.Errorf("GET %s %s %x", r.Method, r.URL, data)
					}
					w.Header().Set("Content-Type", "application/json")
					w.WriteHeader(404)
					io.WriteString(w, "{\"code\":\"not_found\",\"details\":[{\"type\":\"example.Msg\",\"value\":\"dGVzdA\",\"debug\":{}}]}")
				case 3:
					take(0, "go")
					w.Header().Set("Connect-Content-Encoding", "gzip")
					send(1, "first")
					send(0, "second")
					send(3, "{\"metadata\":{\"x-tag\":[\"one\",\"two\"]}}")
				case 4:
					if r.Header.Get("Connect-Content-Encoding") != "gzip" {
						t.Errorf("stream coding %v", r.Header)
					}
					take(1, "left")
					take(1, "right")
					send(0, "joined")
					send(2, "{}")
				case 5:
					take(0, "go")
					send(0, "incomplete") // Missing EndStreamResponse.
				default:
					t.Error("unexpected Connect retry")
				}
				if phase > 2 && len(data) > 0 {
					t.Errorf("trailing request bytes %x", data)
				}
			}))
			peer.TLS = config.Clone()
			peer.StartTLS()
			defer peer.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "connect.hap")
			flags := append([]string{"--grant", "exchange=" + peer.URL + ";trust=" + root}, mode...)
			exe := i.build(t, src, "connect", flags...)
			out, err := i.invoke(t, exe, "", 0)
			if strings.TrimSpace(out) != "connected" || err != "" {
				t.Fatalf("out %q, err %q", out, err)
			}
			if got := count.Load(); got != 5 {
				t.Errorf("requests %d", got)
			}
		})
	}
}
