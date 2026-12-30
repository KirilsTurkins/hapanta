package app

import (
	"bytes"
	"compress/gzip"
	"encoding/base64"
	"encoding/binary"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"sync/atomic"
	"testing"
	"time"
)

// Encode the five-byte RPC prefix independently of the HTTP/2 framing.
// The server deliberately fragments one prefix and coalesces other messages.
func protocolRPCFrame(flags byte, body []byte) []byte {
	if flags&1 != 0 {
		var buf bytes.Buffer
		z := gzip.NewWriter(&buf)
		z.Write(body)
		z.Close()
		body = buf.Bytes()
	}
	return append(binary.BigEndian.AppendUint32([]byte{flags}, uint32(len(body))), body...)
}
func protocolRPCRead(r io.Reader, want byte) ([]byte, error) {
	var head [5]byte
	if _, err := io.ReadFull(r, head[:]); err != nil {
		return nil, err
	}
	n := binary.BigEndian.Uint32(head[1:])
	if n > 131072 || head[0] != want {
		return nil, fmt.Errorf("flags %d size %d", head[0], n)
	}
	b := make([]byte, n)
	if _, err := io.ReadFull(r, b); err != nil {
		return nil, err
	}
	if want == 0 {
		return b, nil
	}
	z, err := gzip.NewReader(bytes.NewReader(b))
	if err != nil {
		return nil, err
	}
	defer z.Close()
	return io.ReadAll(io.LimitReader(z, 131072))
}

func serveConnectStream(w http.ResponseWriter, r *http.Request, phase int32) error {
	if r.URL.Path != "/example.v1.Greeter/Say" || r.Header.Get("Connect-Protocol-Version") != "1" || r.Header.Get("Content-Type") != "application/connect+proto" || r.Header.Get("Connect-Timeout-Ms") != "20000" || r.Header.Get("Connect-Accept-Encoding") != "gzip" {
		return fmt.Errorf("invalid Connect request %s %v", r.URL.Path, r.Header)
	}
	w.Header().Set("Content-Type", "application/connect+proto")
	take := func(flags byte, expected []byte) error {
		data, err := protocolRPCRead(r.Body, flags)
		if err != nil {
			return err
		}
		if !bytes.Equal(data, expected) {
			return fmt.Errorf("unexpected request length %d", len(data))
		}
		return nil
	}
	finish := func() error {
		b, err := io.ReadAll(io.LimitReader(r.Body, 1))
		if err != nil {
			return err
		}
		if len(b) != 0 {
			return fmt.Errorf("extra request bytes")
		}
		return nil
	}
	send := func(bytes []byte) error {
		_, err := w.Write(bytes)
		if err == nil {
			w.(http.Flusher).Flush()
		}
		return err
	}
	switch phase {
	case 1:
		if r.Header.Get("Connect-Content-Encoding") != "gzip" {
			return fmt.Errorf("missing gzip")
		}
		if err := take(1, []byte("one")); err != nil {
			return err
		}
		w.Header().Set("Connect-Content-Encoding", "gzip")
		a := protocolRPCFrame(1, []byte("first"))
		if err := send(a[:2]); err != nil {
			return err
		}
		if err := send(a[2:]); err != nil {
			return err
		}
		if err := take(1, []byte("two")); err != nil {
			return err
		}
		if err := finish(); err != nil {
			return err
		}
		b := protocolRPCFrame(0, []byte("second"))
		end := protocolRPCFrame(3, []byte(`{"metadata":{"x-value":["one","two"]}}`))
		return send(append(b, end...))
	case 2:
		if err := take(0, bytes.Repeat([]byte{1}, 70000)); err != nil {
			return err
		}
		if err := finish(); err != nil {
			return err
		}
		return send(append(protocolRPCFrame(0, bytes.Repeat([]byte{2}, 71000)), protocolRPCFrame(2, []byte("{}"))...))
	}
	// A server-streaming method requires exactly one request, including
	// the case of an empty Protobuf input.
	if err := take(0, nil); err != nil {
		return err
	}
	if err := finish(); err != nil {
		return err
	}
	switch phase {
	case 3:
		return send(protocolRPCFrame(2, []byte(`{"error":{"code":"unavailable"}}`)))
	case 4:
		return send(append(protocolRPCFrame(2, []byte("{}")), 0))
	case 5:
		return send([]byte{0, 0, 0, 0, 1})
	case 6:
		w.Header().Set("Content-Type", "application/json")
		w.WriteHeader(404)
		return send([]byte(`{"code":"not_found"}`))
	}
	return fmt.Errorf("unexpected Connect call %d", phase)
}

// Minimal wire fixture for google.rpc.Status with a RetryInfo detail.
// A two second delay and one nanosecond must round up to 2001 ms.
func telemetryRetryInfo(code byte) string {
	field := func(tag byte, b []byte) []byte { return append([]byte{tag, byte(len(b))}, b...) }
	name := field(10, []byte("type.googleapis.com/google.rpc.RetryInfo"))
	delay := field(10, []byte{8, 2, 16, 1})
	detail := append(name, field(18, delay)...)
	status := append([]byte{8, code}, field(26, detail)...)
	return base64.RawStdEncoding.EncodeToString(status)
}

func serveCollectorRPC(w http.ResponseWriter, r *http.Request, phase int32) error {
	if r.Header.Get("Content-Type") != "application/grpc" || r.Header.Get("Te") != "trailers" || r.Header.Get("Grpc-Timeout") != "20000m" || r.Header.Get("Grpc-Accept-Encoding") != "gzip" || r.Header.Get("X-Origin") != "test" {
		return fmt.Errorf("invalid OTLP headers %v", r.Header)
	}
	var compressed byte
	if phase == 7 {
		compressed = 1
		if r.Header.Get("Grpc-Encoding") != "gzip" {
			return fmt.Errorf("no message compression")
		}
	}
	data, err := protocolRPCRead(r.Body, compressed)
	if err != nil {
		return err
	}
	if b, err := io.ReadAll(r.Body); err != nil || len(b) != 0 {
		return fmt.Errorf("request framing: %x %v", b, err)
	}
	item := observeField(data, 1, 2, 2)
	path := "/opentelemetry.proto.collector."
	w.Header().Set("Content-Type", "application/grpc+proto")
	var body []byte
	switch phase {
	case 7:
		path += "trace.v1.TraceService/Export"
		if string(observeField(item, 5)) != "work" {
			return fmt.Errorf("trace %x", data)
		}
		w.Header().Set("Grpc-Encoding", "gzip")
		body = protocolRPCFrame(1, nil)
	case 8:
		path += "logs.v1.LogsService/Export"
		if string(observeField(item, 5, 1)) != "hello" {
			return fmt.Errorf("logs %x", data)
		}
		// partial_success { rejected_log_records: 1 error_message: "quota" }
		body = protocolRPCFrame(0, append([]byte{10, 9, 8, 1, 18, 5}, "quota"...))
	default:
		path += "metrics.v1.MetricsService/Export"
		if string(observeField(item, 1)) != "size" {
			return fmt.Errorf("metric %x", data)
		}
	}
	if r.URL.Path != path {
		return fmt.Errorf("path %q, want %q", r.URL.Path, path)
	}
	switch phase {
	case 7, 8:
		w.Header().Add("Trailer", "Grpc-Status")
		if _, err := w.Write(body); err != nil {
			return err
		}
		w.Header().Set("Grpc-Status", "0")
	case 9, 10, 11:
		w.Header().Set("Grpc-Status", "8")
		w.Header().Set("Grpc-Message", "please%20wait")
		if phase == 9 {
			w.Header().Set("Grpc-Status-Details-Bin", telemetryRetryInfo(8))
		}
		if phase == 11 {
			w.Header().Set("Grpc-Status-Details-Bin", telemetryRetryInfo(14))
		}
		w.WriteHeader(200)
	case 12:
		// A successful HTTP status must not conceal omitted grpc-status.
		_, err = w.Write(protocolRPCFrame(0, nil))
	default:
		return fmt.Errorf("unexpected export")
	}
	return err
}

func TestProtocolRPCStreams(t *testing.T) {
	t.Run("grpc", checkGRPCStreams)
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			cfg, root := protocolTLS(t, i.work)
			var calls atomic.Int32
			s := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				phase := calls.Add(1)
				var err error
				switch {
				case r.ProtoMajor != 2 || r.Method != "POST" || r.Host != "localhost":
					err = fmt.Errorf("HTTP/2 request expected: %q %q %q", r.Proto, r.Method, r.Host)
				case phase <= 6:
					err = serveConnectStream(w, r, phase)
				default:
					err = serveCollectorRPC(w, r, phase)
				}
				if err != nil {
					t.Errorf("phase %d: %v", phase, err)
				}
			}))
			s.TLS = cfg
			s.EnableHTTP2 = true
			s.Config.ReadTimeout = 25 * time.Second
			s.Config.WriteTimeout = 25 * time.Second
			s.StartTLS()
			defer s.Close()
			grant := "secure=connect:" + s.Listener.Addr().String() + ";trust=" + root + ";ms=25000;bytes=2097152"
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "rpc-stream.hap")
			exe := i.build(t, src, "rpc-stream", append([]string{"--grant", grant}, mode...)...)
			defer func() {
				if got := calls.Load(); got != 12 {
					t.Errorf("%d of 12 HTTP/2 calls", got)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}
