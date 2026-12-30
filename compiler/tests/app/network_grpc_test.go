package app

import (
	"bytes"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"sync/atomic"
	"testing"
	"time"
)

// Write HTTP/2 heads, DATA and trailers separately. The exchange in
// Chat blocks if the client waits for half-close before it can read.
func serveGRPCStream(w http.ResponseWriter, r *http.Request) error {
	if r.ProtoMajor != 2 || r.Method != "POST" || r.Host != "localhost" ||
		r.Header.Get("Content-Type") != "application/grpc" || r.Header.Get("Te") != "trailers" ||
		r.Header.Get("Grpc-Timeout") != "20000m" || r.Header.Get("Grpc-Accept-Encoding") != "gzip" || r.Header.Get("X-Origin") != "test" {
		return fmt.Errorf("invalid request %s %s %s %v", r.Proto, r.Host, r.Method, r.Header)
	}
	method, ok := strings.CutPrefix(r.URL.Path, "/demo.Streams/")
	if !ok {
		return fmt.Errorf("unknown path")
	}
	take := func(flags byte, want []byte) error {
		data, err := protocolRPCRead(r.Body, flags)
		if err != nil {
			return err
		}
		if !bytes.Equal(data, want) {
			return fmt.Errorf("unexpected request length %d, want %d", len(data), len(want))
		}
		return nil
	}
	send := func(data []byte) error {
		if _, err := w.Write(data); err != nil {
			return err
		}
		w.(http.Flusher).Flush()
		return nil
	}
	w.Header().Set("Content-Type", "application/grpc+proto; charset=utf-8")
	switch method {
	case "Chat":
		if r.Header.Get("Grpc-Encoding") != "gzip" {
			return fmt.Errorf("missing gzip")
		}
		if err := take(1, []byte("one")); err != nil {
			return err
		}
		w.Header().Set("Grpc-Encoding", "gzip")
		w.Header().Set("X-Chat", "yes")
		w.Header().Set("Trailer", "Grpc-Status, X-End")
		frame := protocolRPCFrame(1, []byte("first"))
		for _, piece := range [][]byte{frame[:2], frame[2:5], frame[5:]} {
			if err := send(piece); err != nil {
				return err
			}
		}
		if err := take(0, []byte("two")); err != nil {
			return err
		}
	case "Upload":
		if err := take(0, bytes.Repeat([]byte{1}, 70000)); err != nil {
			return err
		}
		if err := take(0, nil); err != nil {
			return err
		}
	case "Cancel":
		if err := take(0, nil); err != nil {
			return err
		}
		if err := send(protocolRPCFrame(0, nil)); err != nil {
			return err
		}
		select {
		case <-r.Context().Done():
			return nil
		case <-time.After(5 * time.Second):
			return fmt.Errorf("HTTP/2 request was left open")
		}
	default:
		if err := take(0, nil); err != nil {
			return err
		}
	}
	if data, err := io.ReadAll(io.LimitReader(r.Body, 1)); err != nil || len(data) != 0 {
		return fmt.Errorf("expected END_STREAM, got %x %v", data, err)
	}
	if method != "Chat" && r.Header.Get("Grpc-Encoding") != "" {
		return fmt.Errorf("unexpected gzip")
	}
	var data []byte
	switch method {
	case "Chat":
		data = protocolRPCFrame(0, []byte("second"))
	case "Upload":
		data = protocolRPCFrame(0, bytes.Repeat([]byte{2}, 71000))
	case "List", "Extra":
		data = append(protocolRPCFrame(0, nil), protocolRPCFrame(0, []byte("last"))...)
	case "Denied":
		w.Header().Set("Grpc-Status", "7")
		w.Header().Set("Grpc-Message", "no%20access%20%E2%98%95")
		w.Header().Set("Grpc-Status-Details-Bin", telemetryRetryInfo(7))
		w.WriteHeader(200)
		return nil
	case "Empty":
		w.Header().Set("Grpc-Status", "0")
		w.WriteHeader(200)
		return nil
	case "Status":
		w.WriteHeader(200)
		return nil
	case "Partial":
		data = []byte{0, 0, 0, 0, 1}
	case "Expansion":
		w.Header().Set("Grpc-Encoding", "gzip")
		data = protocolRPCFrame(1, bytes.Repeat([]byte("x"), 4096))
	case "Coding":
		w.Header().Set("Grpc-Encoding", "made-up")
		w.WriteHeader(200)
		return nil
	case "Missing":
		w.WriteHeader(404)
		return nil
	default:
		return fmt.Errorf("unknown method")
	}
	if method != "Chat" {
		w.Header().Set("Trailer", "Grpc-Status, X-End")
	}
	if _, err := w.Write(data); err != nil {
		return err
	}
	w.Header().Set("Grpc-Status", "0")
	w.Header().Set("X-End", "yes")
	return nil
}

func checkGRPCStreams(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			cfg, root := protocolTLS(t, i.work)
			var calls atomic.Int32
			s := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				calls.Add(1)
				if err := serveGRPCStream(w, r); err != nil {
					t.Errorf("%s: %v", r.URL.Path, err)
				}
			}))
			s.TLS = cfg
			s.EnableHTTP2 = true
			s.Config.ReadTimeout = 25 * time.Second
			s.Config.WriteTimeout = 25 * time.Second
			s.StartTLS()
			defer s.Close()
			grant := "secure=connect:" + s.Listener.Addr().String() + ";trust=" + root + ";ms=25000;bytes=2097152"
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "grpc.hap")
			exe := i.build(t, src, "grpc", append([]string{"--grant", grant}, mode...)...)
			defer func() {
				if got := calls.Load(); got != 12 {
					t.Errorf("%d of 12 HTTP/2 calls", got)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}
