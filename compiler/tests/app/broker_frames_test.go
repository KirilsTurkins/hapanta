package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Use known wire frames and format the expected wire bytes independently
// from each decoder. In particular, embedded NUL must survive STOMP.
func TestBrokerFrames(t *testing.T) {
	const program = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    data ← 1 ↓ raw
    Encode result ←
        ("bytes" ⍙ result).exists : std.bytes.Hex result.bytes
        ("limit" ⍙ result).exists : "limit"
        "invalid"
    Stomp _ ←
        h ← ⟨name: "destination", value: "queue"⟩‿⟨name: "field", value: text ⊥ data⟩
        frame ← ⟨command: "SEND", headers: h, body: 0u8‿255u8⟩
        encoded ← std.net.stomp.Write frame
        ¬ ("bytes" ⍙ encoded).exists : Encode encoded
        r ← (std.net.stomp.Read encoded.bytes).frame
        (frame.body ≢ r.body) ∨ (h ≢ 2 ↑ r.headers) : "mismatch"
        Encode encoded
    Nats _ ←
        result ← std.net.nats.Read data
        ("incomplete" ⍙ result).exists : "incomplete"
        ¬ ("frame" ⍙ result).exists : "invalid"
        frame ← result.frame
        std.bytes.Hex frame.headers , frame.payload , frame.rest
    Zmtp _ ←
        encoded ← 4 std.net.zmq.Write data
        ¬ ("bytes" ⍙ encoded).exists : Encode encoded
        frame ← (std.net.zmq.Read encoded.bytes).frame
        bytes ← std.text.Utf8 frame.command
        (1 ↓ data) ≢ (bytes , frame.payload) : "mismatch"
        Encode encoded
    Mqtt _ ←
        r ← std.net.mqtt.Read data
        ("incomplete" ⍙ r).exists : "incomplete"
        ¬ ("frame" ⍙ r).exists : "invalid"
        Encode std.net.mqtt.Write r.frame
    raw[0] = 83u8 : Stomp 0
    raw[0] = 78u8 : Nats 0
    raw[0] = 90u8 : Zmtp 0
    Mqtt 0
`
	var inputs, expected []string
	hx := func(s string) string { return hex.EncodeToString([]byte(s)) }
	add := func(kind, data, want string) {
		inputs = append(inputs, hx(kind+data))
		expected = append(expected, want)
	}
	esc := strings.NewReplacer("\\", "\\\\", ":", "\\c", "\r", "\\r", "\n", "\\n")
	for _, word := range []string{"", "no escapes", "::::", "\\\r\n", "a\\c:b", "ä:界\n\\", strings.Repeat("\\", 129), strings.Repeat(":", 4093)} {
		add("S", word, hx("SEND\ndestination:queue\nfield:"+esc.Replace(word)+"\ncontent-length:2\n\n\x00\xff\x00"))
	}
	add("S", strings.Repeat(":", 4094), "limit")
	add("S", "a\x00b", "invalid")
	for _, header := range []string{"NATS/1.0\r\n\r\n", "NATS/1.0 503 No Responders\r\n\r\n", "NATS/1.0\r\nX: a\r\nX: b\r\n\r\n", "NATS/1.1\r\n\r\n", "NATS/1.0\r\n\r\n\r\n", "NATS/1.0\r\nno-colon\r\n\r\n", "NATS/1.0\r\nX: \x00\r\n\r\n", "NATS/1.0 5xx\r\n\r\n"} {
		body := "\xff\x00\r\n"
		cmd := fmt.Sprintf("hmsg subject 1 %d %d\r\n", len(header), len(header)+len(body))
		want := "invalid"
		if header == "NATS/1.0\r\n\r\n" || strings.Contains(header, "503") || strings.Contains(header, "X: a") {
			want = hx(header + body + "piNG\r\n")
			add("N", cmd+header+body+"\r", "incomplete")
		}
		add("N", cmd+header+body+"\r\npiNG\r\n", want)
	}
	for i := 0; i <= 255; i++ {
		name := string([]byte{1, byte(i)})
		want := "invalid"
		if ('a' <= i && i <= 'z') || ('A' <= i && i <= 'Z') {
			want = hx("\x04\x02" + name)
		}
		add("Z", name, want)
	}
	for n := 0; n <= 19; n++ {
		body := "\x04PING" + strings.Repeat("\x00", n)
		want := "invalid"
		if n >= 2 && n <= 18 {
			want = hx(string([]byte{4, byte(len(body))}) + body)
		}
		add("Z", body, want)
	}
	for opts := 0; opts < 256; opts++ {
		packet := "\x82\x07\x00\x01\x00\x00\x01#" + string([]byte{byte(opts)})
		want := "invalid"
		if opts < 48 && opts&3 != 3 {
			want = hx(packet)
		}
		add("M", packet, want)
	}
	for _, n := range []int{0, 1, 122, 123, 124, 127, 128, 255, 256, 16379, 16380} {
		body := "\x00\x01a\x00" + strings.Repeat("x", n)
		v := len(body)
		wire := "\x30"
		for v >= 128 {
			wire += string([]byte{byte(v) | 128})
			v >>= 7
		}
		wire += string([]byte{byte(v)}) + body
		add("M", wire, hx(wire))
		add("M", wire[:len(wire)-1], "incomplete")
	}
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d STOMP, NATS, ZMTP and MQTT frames", len(inputs))
}
