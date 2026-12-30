package app

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"testing"
)

// Enumerate all leading octets using the ranges in RFC 7983 section 7.
func TestRealtimeMux(t *testing.T) {
	var inputs, expected []string
	for i := 0; i <= 255; i++ {
		kind := "unknown"
		switch {
		case i < 4:
			kind = "stun"
		case i >= 16 && i <= 19:
			kind = "zrtp"
		case i >= 20 && i <= 63:
			kind = "dtls"
		case i >= 64 && i <= 79:
			kind = "turn"
		case i >= 128 && i <= 191:
			kind = "rtp-or-rtcp"
		}
		inputs = append(inputs, fmt.Sprintf("%02x00ff", i))
		expected = append(expected, kind)
	}
	checkLineApplication(t, `Evaluate line ← std.realtime.webrtc.Classify (std.bytes.Unhex line).bytes
`, inputs, expected)
}

// Construct OPEN records directly from the RFC 8832 layout. Reliable
// receivers ignore the reliability parameter and writers normalize it.
func TestRealtimeOpen(t *testing.T) {
	var inputs, expected []string
	check := func(raw []byte, want string) {
		inputs = append(inputs, hex.EncodeToString(raw))
		expected = append(expected, want)
	}
	for i := 0; i <= 255; i++ {
		label, protocol := []byte("λ📦"), []byte("rtc")
		header := make([]byte, 12)
		header[0], header[1] = 3, byte(i)
		binary.BigEndian.PutUint16(header[2:], 65535)
		binary.BigEndian.PutUint32(header[4:], 4294967295)
		binary.BigEndian.PutUint16(header[8:], uint16(len(label)))
		binary.BigEndian.PutUint16(header[10:], uint16(len(protocol)))
		wire := append(append(header, label...), protocol...)
		want := "bad"
		switch i {
		case 0, 128:
			canonical := append([]byte(nil), wire...)
			binary.BigEndian.PutUint32(canonical[4:], 0)
			want = hex.EncodeToString(canonical)
		case 1, 2, 129, 130:
			want = hex.EncodeToString(wire)
		}
		check(wire, want)
		if i == 1 {
			for j := 1; j < len(wire); j++ {
				check(wire[:j], "bad")
			}
			check(append(wire, 0), "bad")
		}
	}
	checkLineApplication(t, `Evaluate line ←
    reply ← std.realtime.dcep.Parse (std.bytes.Unhex line).bytes
    ¬ ("open" ⍙ reply).exists : "bad"
    std.bytes.Hex (std.realtime.dcep.Open reply.open).bytes
`, inputs, expected)
}
