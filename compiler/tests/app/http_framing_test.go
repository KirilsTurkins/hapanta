package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

func TestHTTPFraming(t *testing.T) {
	var lines, want []string
	check := func(command string, data []byte, expected string) {
		lines = append(lines, command+hex.EncodeToString(data))
		want = append(want, expected)
	}

	// Distinguish frame sizes from payload requirements. Short control
	// frames must reach a protocol error without reading a partial ID.
	for n := 0; n <= 12; n++ {
		data := bytes.Repeat([]byte{1}, n)
		for _, id := range []uint32{0, 1, 1<<31 - 1} {
			for _, kind := range []byte{2, 3, 4, 5, 6, 7, 8, 16, 255} {
				valid := map[byte]bool{2: id != 0 && n == 5, 3: id != 0 && n == 4, 4: id == 0 && n%6 == 0,
					5: id != 0 && n >= 4, 6: id == 0 && n == 8, 7: id == 0 && n >= 8, 8: n == 4,
					16: id == 0 && n >= 4, 255: true}
				wire := streamFrame(kind, 0, id, data)
				result := "!"
				if valid[kind] {
					result = hex.EncodeToString(wire)
				}
				check("F", wire, result)
			}
		}
		check("F", streamFrame(8, 0, 1, make([]byte, n)), "!")
		check("F", streamFrame(16, 0, 0, make([]byte, n)), "!")
	}
	options := func(fields ...uint32) []byte {
		var b []byte
		for i := 0; i < len(fields); i += 2 {
			b = binary.BigEndian.AppendUint16(b, uint16(fields[i]))
			b = binary.BigEndian.AppendUint32(b, fields[i+1])
		}
		return b
	}
	for _, id := range []uint32{1, 2, 3, 4, 5, 6, 8, 9, 65535} {
		for _, n := range []uint32{0, 1, 2, 16383, 16384, 16777215, 16777216, 1<<31 - 1, 1 << 31, 1<<32 - 1} {
			good := true
			switch id {
			case 2, 8, 9:
				good = n < 2
			case 4:
				good = n < 1<<31
			case 5:
				good = n >= 16384 && n <= 16777215
			}
			result := "!"
			if good {
				result = "ok"
			}
			check("S", options(id, n), result)
		}
	}
	check("S", options(8, 0, 8, 1, 7, 2, 4, 1, 4, 7), "ok")
	check("S", options(8, 1, 9, 0, 8, 0), "!")
	check("S", options(4, 1<<31, 4, 1), "!")
	check("S", options(9, 1, 9, 0), "!")
	// A settings identifier and its value have independent QUIC widths.
	for _, a := range []int{1, 2, 4, 8} {
		for _, b := range []int{1, 2, 4, 8} {
			var body []byte
			var values []string
			for i, n := range []int{0, 1, 63, 64, 16383, 16384, 1<<30 - 1, 1 << 30, 1<<62 - 1} {
				id := 32 + i
				body = httpInteger(body, id, a)
				body = httpInteger(body, n, b)
				values = append(values, fmt.Sprintf("%d=%d", id, n))
				check("Q", body, strings.Join(values, ","))
				check("Q", body[:len(body)-1], "!")
			}
			check("Q", append(bytes.Clone(body), 32, 0), "!")
		}
	}
	check("Q", nil, "empty")
	check("Q", []byte{8, 1}, "8=1")
	for _, id := range []byte{2, 3, 4, 5, 8} {
		check("Q", []byte{id, 2}, "!")
	}
	var large []byte
	for i := 32; i <= 4096+32; i++ {
		large = httpInteger(large, i, 2)
		large = append(large, 0)
		if i == 4096+31 {
			check("L", large, "4096")
		}
	}
	check("L", large, "limit")
	checkLineApplication(t, `v2 ← std.http.v2.Start ⟨⟩
v3 ← std.http.v3.Start ⟨control: true⟩
Pair item ← "=" std.text.Join (std.text.Show item.id)‿(std.text.Show item.value)
Evaluate line ←
    raw ← std.text.Utf8 line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex text ⊥ 1 ↓ raw
    c ← raw[0]
    Frame _ ←
        parsed ← std.http.v2.Read data
        parsed ≡ ⟨protocolError: ⟨⟩⟩ : "!"
        std.bytes.Hex (std.http.v2.Frame parsed.frame).bytes
    c = 70u8 : Frame 0
    Settings _ ←
        frame ← ⟨type: 4, flags: 0, stream: 0, payload: data⟩
        sent ← std.http.v2.Preface frame
        received ← v2 std.http.v2.Receive frame
        ("bytes" ⍙ sent).exists ≠ ("state" ⍙ received).exists : "mismatch"
        ("state" ⍙ received).exists : "ok"
        "!"
    c = 83u8 : Settings 0
    result ← v3 std.http.v3.Receive ⟨type: 4, payload: data⟩
    ("limit" ⍙ result).exists : "limit"
    ¬ ("state" ⍙ result).exists : "!"
    s ← result.state.settings
    c = 76u8 : std.text.Show ≢ s
    (≢ s) = 0 : "empty"
    "," std.text.Join Pair¨ s
`, lines, want)
	t.Logf("verified %d HTTP/2 frames, settings and HTTP/3 integer combinations", len(lines))
}
