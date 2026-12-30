package app

import (
	"bytes"
	"compress/gzip"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"sync/atomic"
	"testing"
)

// Follow a field path without using a generated collector or schema bindings.
func observeField(data []byte, path ...uint64) []byte {
	if len(path) == 0 {
		return data
	}
	for len(data) > 0 {
		tag, n := binary.Uvarint(data)
		if n <= 0 || tag < 8 {
			return nil
		}
		data = data[n:]
		width := uint64(0)
		switch tag & 7 {
		case 0:
			_, n = binary.Uvarint(data)
			if n <= 0 {
				return nil
			}
			width = uint64(n)
		case 1:
			width = 8
		case 2:
			width, n = binary.Uvarint(data)
			if n <= 0 {
				return nil
			}
			data = data[n:]
		case 5:
			width = 4
		default:
			return nil
		}
		if width > uint64(len(data)) {
			return nil
		}
		if tag>>3 == path[0] {
			return observeField(data[:width], path[1:]...)
		}
		data = data[width:]
	}
	return nil
}

func TestObservability(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			var count atomic.Int32
			peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				phase := count.Add(1)
				w.Header().Set("Content-Type", "application/x-protobuf")
				if r.Method != "POST" || r.Header.Get("Accept-Encoding") != "gzip" {
					t.Errorf("OTLP request %q %v", r.Method, r.Header)
				}
				var body io.Reader = r.Body
				if phase == 1 {
					if r.Header.Get("Content-Encoding") != "gzip" {
						t.Error("missing gzip")
					}
					reader, e := gzip.NewReader(body)
					if e != nil {
						t.Error(e)
						w.WriteHeader(400)
						return
					}
					defer reader.Close()
					body = reader
				}
				data, e := io.ReadAll(io.LimitReader(body, 1024*1024))
				if e != nil {
					t.Error(e)
					return
				}
				media := r.Header.Get("Content-Type")
				if phase != 2 && media != "application/x-protobuf" {
					t.Errorf("binary media %q", media)
				}
				switch phase {
				case 1:
					span := observeField(data, 1, 2, 2)
					id := []byte{1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16}
					if r.URL.Path != "/v1/traces" || !bytes.Equal(observeField(span, 1), id) || !bytes.Equal(observeField(span, 2), id[:8]) || string(observeField(span, 5)) != "work" || !bytes.Equal(observeField(span, 8), []byte{9, 0, 0, 0, 0, 0, 0, 0}) {
						t.Errorf("trace %q %x", r.URL.Path, data)
					}
					w.Header().Set("Content-Encoding", "gzip")
					z := gzip.NewWriter(w)
					z.Write([]byte{16, 1}) // unknown proto3 field must be skipped
					if e = z.Close(); e != nil {
						t.Error(e)
					}
				case 2:
					w.Header().Set("Content-Type", "application/json")
					var logs struct {
						ResourceLogs []struct {
							ScopeLogs []struct {
								LogRecords []struct {
									TimeUnixNano   string
									SeverityNumber int
									Body           struct{ StringValue string }
									Attributes     []struct {
										Key   string
										Value struct{ IntValue string }
									}
								}
							}
						}
					}
					if r.URL.Path != "/v1/logs" || media != "application/json" || json.Unmarshal(data, &logs) != nil || len(logs.ResourceLogs) != 1 || len(logs.ResourceLogs[0].ScopeLogs) != 1 || len(logs.ResourceLogs[0].ScopeLogs[0].LogRecords) != 1 {
						t.Errorf("log request %q %s", r.URL.Path, data)
					} else {
						record := logs.ResourceLogs[0].ScopeLogs[0].LogRecords[0]
						if record.TimeUnixNano != "12" || record.SeverityNumber != 13 || record.Body.StringValue != "hello" || len(record.Attributes) != 1 || record.Attributes[0].Key != "attempt" || record.Attributes[0].Value.IntValue != "2" {
							t.Errorf("log record %s", data)
						}
					}
					io.WriteString(w, "{\"partialSuccess\":{\"rejectedLogRecords\":\"1\",\"errorMessage\":\"quota\"}}")
				case 3, 4:
					metric := observeField(data, 1, 2, 2)
					negative := observeField(metric, 5, 1, 6)
					if r.URL.Path != "/v1/metrics" || string(observeField(metric, 1)) != "size" || len(negative) != 8 || int64(binary.LittleEndian.Uint64(negative)) != -9 {
						t.Errorf("metric %q %x", r.URL.Path, data)
					}
					if phase == 3 {
						w.Header().Set("Retry-After", "5")
						w.WriteHeader(503)
					} else {
						w.Write([]byte{10, 8, 1})
					}
				default:
					t.Error("unexpected collector retry")
				}
			}))
			peer.TLS = config.Clone()
			peer.StartTLS()
			defer peer.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "observability.hap")
			flags := append([]string{"--grant", "exchange=" + peer.URL + ";trust=" + root}, mode...)
			exe := i.build(t, src, "observability", flags...)
			out, err := i.invoke(t, exe, "", 0)
			want := "# TYPE request_seconds histogram\nrequest_seconds_bucket{le=\"1\"} 1\nrequest_seconds_bucket{le=\"3\"} 4\nrequest_seconds_bucket{le=\"+Inf\"} 4\nrequest_seconds_sum 9\nrequest_seconds_count 4"
			if strings.TrimSpace(out) != want || err != "" {
				t.Fatalf("out %q, err %q", out, err)
			}
			if got := count.Load(); got != 4 {
				t.Errorf("requests %d", got)
			}
		})
	}
}

// Content codings reach the consumer only if both the exchange and
// request opt in. Even then the allowed coding must be unique.
func TestProtocolExchangeOptions(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			var count atomic.Int32
			peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				count.Add(1)
				if r.Method != "GET" {
					t.Errorf("unexpected method %s", r.Method)
				}
				switch r.URL.Path {
				case "/strict", "/unsolicited":
					w.Header().Set("Content-Encoding", "gzip")
				case "/other":
					w.Header().Set("Content-Encoding", "deflate")
				case "/duplicate":
					w.Header().Add("Content-Encoding", "gzip")
					w.Header().Add("Content-Encoding", "gzip")
				default:
					t.Errorf("invalid request reached network for %q", r.RequestURI)
				}
				w.WriteHeader(200)
			}))
			peer.TLS = config.Clone()
			peer.StartTLS()
			defer peer.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "exchange-options.hap")
			flags := append([]string{"--grant", "exchange=" + peer.URL + ";trust=" + root}, mode...)
			exe := i.build(t, src, "exchange-options", flags...)
			out, err := i.invoke(t, exe, "", 0)
			if out != "" || err != "" || count.Load() != 4 {
				t.Fatalf("out %q, err %q, calls %d", out, err, count.Load())
			}
		})
	}
}
