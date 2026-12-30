package app

import (
	"crypto/hmac"
	"crypto/sha256"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
	"unicode/utf16"
)

// Independently sign the exact request seen by the TLS peer.
func providerAuthorization(host string) string {
	const names = "host;x-amz-content-sha256;x-amz-date"
	const date = "20260101T000000Z"
	const scope = "20260101/us-east-1/s3/aws4_request"
	digest := fmt.Sprintf("%x", sha256.Sum256([]byte("hello")))
	canonical := "PUT\n/a/b%20c%2B\n\nhost:" + host + "\nx-amz-content-sha256:" + digest + "\nx-amz-date:" + date + "\n\n" + names + "\n" + digest
	input := fmt.Sprintf("AWS4-HMAC-SHA256\n%s\n%s\n%x", date, scope, sha256.Sum256([]byte(canonical)))
	key := []byte("AWS4example")
	for _, part := range append(strings.Split(scope, "/"), input) {
		h := hmac.New(sha256.New, key)
		h.Write([]byte(part))
		key = h.Sum(nil)
	}
	return fmt.Sprintf("AWS4-HMAC-SHA256 Credential=TEST/%s, SignedHeaders=%s, Signature=%x", scope, names, key)
}

func TestInfrastructureProviders(t *testing.T) {
	i := installed(t)
	// Cross the packet boundary in the middle of the UTF-16 surrogate pair.
	sql := strings.Repeat("x", 240) + "🦆"
	raw := []byte{22, 0, 0, 0, 18, 0, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0}
	for _, u := range utf16.Encode([]rune(sql)) {
		raw = binary.LittleEndian.AppendUint16(raw, u)
	}
	packet := append([]byte{1, 0, 2, 0, 0, 0, 1, 0}, raw[:504]...)
	packet = append(packet, 1, 1, 0, 10, 0, 0, 2, 0)
	packet = append(packet, raw[504:]...)
	doc := []byte{13, 0, 0, 0, 16, 'o', 'k', 0, 1, 0, 0, 0, 0}
	msg := []byte{34, 0, 0, 0, 1, 0, 0, 0, 42, 0, 0, 0, 221, 7, 0, 0, 0, 0, 0, 0, 0}
	msg = append(msg, doc...)
	src := fmt.Sprintf(`
"TDS segments count encoded bytes" ⊨
    batch ← ⟨packetSize: 512⟩ std.storage.mssql.Query %q
    batch.plan.bytes ≡ (std.bytes.Unhex "%x").bytes
"OP_MSG matches responseTo before decoding the document" ⊨
    reply ← (std.bytes.Unhex "%x").bytes
    field ← ⊃ (42 std.storage.mongodb.Read reply).frame.fields[0]
    field.key ≡ "ok"
    field.value = 1
    ⟨mismatch: 42⟩ ≡ 41 std.storage.mongodb.Read reply
    ⟨incomplete: ⟨⟩⟩ ≡ 42 std.storage.mongodb.Read ¯1 ↓ reply
"gRPC rejects excess announced lengths before buffering" ⊨
    ⟨limit: "message"⟩ ≡ std.rpc.grpc.Read 0u8‿1u8‿0u8‿0u8‿1u8
`, sql, packet, msg)
	file := i.write(t, src)
	for _, mode := range bothModes {
		i.test(t, file, 3, mode...)
	}
	config, trust := protocolTLS(t, i.work)
	peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		data, err := io.ReadAll(r.Body)
		if err != nil {
			t.Error(err)
			return
		}
		switch r.URL.Path {
		case "/rpc", "/graph":
			var body map[string]any
			if r.Method != "POST" || r.Header.Get("Content-Type") != "application/json" || json.Unmarshal(data, &body) != nil {
				t.Error("expected JSON POST")
			}
			w.Header().Set("Content-Type", "application/json")
			if r.URL.Path == "/rpc" {
				if body["id"] != float64(7) || body["method"] != "echo" || body["jsonrpc"] != "2.0" {
					t.Error("bad JSON-RPC call")
				}
				io.WriteString(w, `{"jsonrpc":"2.0","id":7,"result":42}`)
			} else {
				if body["query"] != "{ a }" {
					t.Error("bad GraphQL document")
				}
				io.WriteString(w, `{"data":null,"errors":[{"message":"missing"}]}`)
			}
		case "/stream":
			if r.Method != "GET" || r.Header.Get("Last-Event-ID") != "5" || r.Header.Get("Accept") != "text/event-stream" {
				t.Error("bad event request")
			}
			w.Header().Set("Content-Type", "text/event-stream; charset=utf-8")
			for _, chunk := range []string{"id: 6\r", "\nretry: 10\ndata: \xc3", "\xa9\ndata: ok\n\n"} {
				io.WriteString(w, chunk)
				w.(http.Flusher).Flush()
			}
		case "/wrong":
			w.Header().Set("Content-Type", "text/plain")
		case "/stop":
			w.WriteHeader(204)
		case "/a/b c+":
			if r.Method != "PUT" || r.RequestURI != "/a/b%20c%2B" || string(data) != "hello" ||
				r.Header.Get("Authorization") != providerAuthorization(r.Host) ||
				r.Header.Get("X-Amz-Date") != "20260101T000000Z" ||
				r.Header.Get("X-Amz-Content-Sha256") != fmt.Sprintf("%x", sha256.Sum256(data)) {
				t.Error("S3 request did not match canonical signature or payload")
			}
			io.WriteString(w, "stored")
		default:
			t.Errorf("unexpected path %q", r.URL.Path)
			w.WriteHeader(404)
		}
	}))
	peer.TLS = config
	peer.StartTLS()
	defer peer.Close()
	child := i.build(t, i.write(t, `
⎕ Main env ⇐
    env.argv ≢ "-safe"‿"-json"‿"-readonly"‿"a file.db"‿"SELECT 42 AS a" : 1
    ⟨written: n⟩ ↞ ⎕ env.stdout std.io.Write b"[{\"a\":42}]"
    0
`), "query child", "--grant", "argv", "--grant", "stdout")
	listener, err := net.Listen("tcp", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	defer listener.Close()
	network := "network=connect:" + listener.Addr().String() + ";ms=8000"
	for n, mode := range bothModes {
		args := append([]string{"--grant", network, "--grant", "exchange=" + peer.URL + ";trust=" + trust, "--grant", "argv", "--grant", "spawn=" + child}, mode...)
		exe := i.build(t, "library/tests/fixtures/network/providers.hap", fmt.Sprintf("providers%d", n), args...)
		done := make(chan error, 1)
		go func() { done <- receiveProviderMessages(listener) }()
		i.invoke(t, exe, "", 0, strings.TrimPrefix(peer.URL, "https://"))
		if err := <-done; err != nil {
			t.Fatal(err)
		}
	}
}

// The fixtures act as finite connections and close after their replies.
func receiveProviderMessages(listener net.Listener) error {
	exchange := func(hello, want, reply string) error {
		conn, err := listener.Accept()
		if err != nil {
			return err
		}
		defer conn.Close()
		if err := conn.SetDeadline(time.Now().Add(8 * time.Second)); err != nil {
			return err
		}
		if hello != "" {
			if _, err := io.WriteString(conn, hello); err != nil {
				return err
			}
		}
		buf := make([]byte, len(want))
		if _, err := io.ReadFull(conn, buf); err != nil {
			return err
		}
		if string(buf) != want {
			return fmt.Errorf("unexpected publication %x", buf)
		}
		_, err = io.WriteString(conn, reply)
		return err
	}
	if err := exchange("INFO {}\r\n", "CONNECT {\"verbose\":true}\r\nPUB jobs 2\r\n\x00\xff\r\n", "+OK\r\n+OK\r\n"); err != nil {
		return err
	}
	return exchange("", "*3\r\n$7\r\nPUBLISH\r\n$4\r\njobs\r\n$2\r\n\x00\xff\r\n", ":1\r\n")
}
