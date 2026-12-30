package app

import (
	"bufio"
	"bytes"
	"context"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"net/http"
	"os/exec"
	"strings"
	"testing"
	"time"
)

// Encode the test input independently. Include both directions and each
// length class, even where an incorrect encoder could still round trip.
func socketPacket(op byte, data []byte, mask []byte) []byte {
	flag := byte(0)
	if len(mask) != 0 {
		flag = 128
	}
	raw := []byte{op}
	switch {
	case len(data) < 126:
		raw = append(raw, flag|byte(len(data)))
	case len(data) < 65536:
		raw = binary.BigEndian.AppendUint16(append(raw, flag|126), uint16(len(data)))
	default:
		raw = binary.BigEndian.AppendUint64(append(raw, flag|127), uint64(len(data)))
	}
	raw = append(raw, mask...)
	for j, b := range data {
		if len(mask) != 0 {
			b ^= mask[j%4]
		}
		raw = append(raw, b)
	}
	return raw
}

func TestWebSocketPackets(t *testing.T) {
	const code = `Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    masked ← data[0] = 1u8
    wire ← 1 ↓ data
    parsed ← masked std.web.websocket.Read wire , b"tail"
    ¬ ("frame" ⍙ parsed).exists : "error"
    f ← parsed.frame
    parsed.rest ≢ b"tail" : "rest"
    (std.web.websocket.Frame f).bytes ≢ wire : "frame"
    std.bytes.Hex f.payload
`
	var inputs, want []string
	for _, mask := range [][]byte{nil, {0, 0, 0, 0}, {1, 90, 128, 255}} {
		for _, n := range []int{0, 1, 2, 3, 4, 5, 7, 9, 15, 16, 17, 63, 64, 65, 123, 124, 125, 126, 127, 128, 255, 256, 1023, 2048, 8191, 16384, 65535, 65536, 65537} {
			payload := make([]byte, n)
			for j := range payload {
				payload[j] = byte(j*37 + j/29 + 13)
			}
			in := socketPacket(130, payload, mask)
			inputs = append(inputs, fmt.Sprintf("%02x%x", len(mask)/4, in))
			want = append(want, hex.EncodeToString(payload))
		}
	}
	checkLineApplication(t, code, inputs, want)
	t.Logf("%d independent frames in both compiler modes", len(inputs))
}

// A real loopback gateway exercises the same codec through its host I/O
// boundary. The first client frame travels in the HTTP upgrade write.
func TestGatewayWebSocket(t *testing.T) {
	const src = `⎕ Echo session ←
    ⟨message: message⟩ ↞ ⎕ session std.web.server.Receive ⟨⟩
    _ ← ⎕ session std.web.server.Send message
    ⎕ session std.web.server.Close "done"

⎕ Main env ⇐
    route ← "/socket" std.web.server.Socket ⟨access: std.auth.public, run: Echo⟩
    _ ← ⎕ env.gateway std.web.server.Run [route]
    0
`
	mask := []byte{0x37, 0xfa, 0x21, 0x3d}
	send := func(op byte, p []byte) []byte { return socketPacket(op, p, mask) }
	reply := func(op byte, p []byte) []byte { return socketPacket(op, p, nil) }
	closed := func(code uint16, reason string) []byte {
		return reply(136, append(binary.BigEndian.AppendUint16(nil, code), reason...))
	}
	done := closed(1000, "done")
	protocol := closed(1002, "invalid frame")
	text := []byte("€ on 🌍")
	many := bytes.Repeat([]byte{0, 30, 127, 128, 175, 255}, 11000)
	fragments := bytes.Join([][]byte{send(1, text[:1]), send(137, []byte("ping")), send(138, nil), send(0, text[1:8]), send(128, text[8:])}, nil)
	tests := []struct {
		name            string
		input, expected []byte
	}{
		{"fragment", fragments, bytes.Join([][]byte{reply(138, []byte("ping")), reply(129, text), done}, nil)},
		{"binary", send(130, many), append(reply(130, many), done...)},
		{"empty", send(130, nil), append(reply(130, nil), done...)},
		{"close", send(136, []byte{3, 232, 'x'}), closed(1000, "x")},
		{"emptyClose", send(136, nil), reply(136, nil)},
		{"orphan", send(128, nil), protocol},
		{"unmasked", reply(129, nil), protocol},
		{"status", send(136, []byte{3, 237}), protocol},
		{"invalidText", send(129, []byte{255}), closed(1007, "UTF-8")},
		{"invalidReason", send(136, []byte{3, 232, 255}), closed(1007, "UTF-8")},
		{"compressed", send(194, nil), protocol},
		{"nonminimal", []byte{130, 254, 0, 5}, protocol},
		{"budget", []byte{130, 255, 0, 0, 0, 0, 0, 1, 0x11, 0x71}, closed(1009, "message limit")},
	}
	for k, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", k), func(t *testing.T) {
			i := installed(t)
			grant := fmt.Sprintf("gateway=http://127.0.0.1:0;bytes=70000;announce=1;requests=%d;ms=30000", len(tests)+3)
			exe := i.build(t, i.write(t, src), "gateway", append([]string{"--grant", grant}, mode...)...)
			ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
			defer cancel()
			cmd := exec.CommandContext(ctx, exe)
			var diagnostics bytes.Buffer
			cmd.Stderr = &diagnostics
			stdout, err := cmd.StdoutPipe()
			if err != nil {
				t.Fatal(err)
			}
			if err = cmd.Start(); err != nil {
				t.Fatal(err)
			}
			defer func() {
				if cmd.ProcessState == nil {
					cancel()
					cmd.Wait()
				}
				if t.Failed() {
					t.Log(diagnostics.String())
				}
			}()
			lines := bufio.NewReader(stdout)
			line, err := lines.ReadString('\n')
			origin := strings.TrimSpace(line)
			if err != nil || !strings.HasPrefix(origin, "http://127.0.0.1:") {
				t.Fatalf("gateway readiness %q %v", line, err)
			}
			authority := strings.TrimPrefix(origin, "http://")
			head := fmt.Sprintf("GET /socket HTTP/1.1\r\nHost: %s\r\nOrigin: %s\r\nConnection: keep-alive, Upgrade\r\nUpgrade: websocket\r\nSec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n", authority, origin)
			exchange := func(name, headers string, status int, input, expected []byte) {
				t.Helper()
				c, err := net.DialTimeout("tcp", authority, 5*time.Second)
				if err != nil {
					t.Fatalf("%s: %v", name, err)
				}
				defer c.Close()
				if err := c.SetDeadline(time.Now().Add(25 * time.Second)); err != nil {
					t.Fatal(err)
				}
				if _, err = c.Write(append([]byte(headers), input...)); err != nil {
					t.Fatalf("%s: %v", name, err)
				}
				buf := bufio.NewReader(c)
				res, err := http.ReadResponse(buf, nil)
				if err != nil {
					t.Fatalf("%s: %v", name, err)
				}
				defer res.Body.Close()
				if res.StatusCode != status {
					t.Fatalf("%s got %s", name, res.Status)
				}
				if status != 101 {
					return
				}
				if res.Header.Get("Sec-WebSocket-Accept") != "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=" {
					t.Fatalf("%s response %v", name, res.Header)
				}
				out, err := io.ReadAll(io.LimitReader(buf, int64(len(expected)+1)))
				if err != nil || !bytes.Equal(out, expected) {
					t.Fatalf("%s got %d bytes %x, want %d %x (%v)", name, len(out), out[:min(55, len(out))], len(expected), expected[:min(55, len(expected))], err)
				}
			}
			exchange("origin", strings.Replace(head, origin, "https://other.invalid", 1), 403, nil, nil)
			exchange("key", strings.Replace(head, "ZQ==", "ZQ=!", 1), 400, nil, nil)
			exchange("connection", strings.Replace(head, "keep-alive", "bad token", 1), 400, nil, nil)
			for _, tc := range tests {
				exchange(tc.name, head, 101, tc.input, tc.expected)
			}
			if _, err := io.ReadAll(lines); err != nil {
				t.Fatal(err)
			}
			if err := cmd.Wait(); err != nil {
				t.Fatal(err)
			}
		})
	}
}
