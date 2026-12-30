package app

import (
	"bytes"
	"encoding/hex"
	"fmt"
	"testing"
)

// Fingerprints cover name ":" value LF in the published index order.
// Keeping only the digests avoids a second copy of both static tables.
func TestHeaderTables(t *testing.T) {
	var lines, want []string
	check := func(command string, data []byte, expected string) {
		lines = append(lines, command+hex.EncodeToString(data))
		want = append(want, expected)
	}
	var hp []byte
	for i := 1; i <= 61; i++ {
		hp = append(hp, 128+byte(i))
	}
	check("H", hp, "c635ddf1c51720960d92548d07c814f87e1dafa7949986a432132809f96d363b")
	qp := []byte{0, 0}
	for i := 0; i <= 98; i++ {
		if i < 63 {
			qp = append(qp, 192+byte(i))
		} else {
			qp = append(qp, 255, byte(i-63))
		}
	}
	check("Q", qp, "fb22f617c7d170efea8ae3b304ee7efa10df35af342657e487ce1d93130ed325")
	for _, data := range [][]byte{{0x80}, {0xbe}, {0xff}, {0x82, 32}, {0x41, 0x81, 0xff}, {0x40, 1, 'x', 1, 255}} {
		check("H", data, "!")
	}
	for _, data := range [][]byte{nil, {0}, {0, 128}, {0, 0, 255}, {0, 0, 255, 36}, {0, 0, 128}, {1, 0}, {5, 0}} {
		check("Q", data, "!")
	}
	// A GET field costs 42 bytes in either format, independent of wire size.
	for _, n := range []int{1, 62, 63, 64, 126, 127, 128, 1560, 1561, 2048, 2049} {
		expected := fmt.Sprint(n)
		if n > 65536/42 {
			expected = "limit"
		}
		check("h", bytes.Repeat([]byte{130}, n), expected)
		check("q", append([]byte{0, 0}, bytes.Repeat([]byte{209}, n)...), expected)
	}
	// The encoder stream sets capacity 68 and inserts 34-byte entries.
	// The encoded Required Insert Count wraps every four insertions.
	stream := []byte{63, 37}
	for i := 1; i <= 72; i++ {
		value := byte(32 + i)
		stream = append(stream, 65, 'x', 1, value)
		prefix := byte(i%4 + 1)
		reference := func(section []byte, expected string) {
			check("D", append(bytes.Clone(section), stream...), expected)
		}
		got := fmt.Sprintf("%02x:ff811f", value)
		reference([]byte{prefix, 0, 128}, got)
		reference([]byte{prefix, 128, 16}, got)
		reference([]byte{prefix, 0, 129}, "!")
		reference([]byte{byte((i+1)%4 + 1), 0, 128}, "blocked")
		if i >= 2 {
			reference([]byte{byte((i-1)%4 + 1), 0, 128}, fmt.Sprintf("%02x:ff811f", value-1))
		}
	}
	checkLineApplication(t, `hp ← std.http.hpack.Start 68
qp ← std.http.qpack.Start 68
Format f ← ":" std.text.Join f.name‿f.value
Digest fields ←
    data ← ("\n" std.text.Join Format¨ fields) ∷ text
    std.bytes.Hex ("sha256" std.bytes.hash.Sum (std.text.Utf8 data) , b"\n").digest
Evaluate line ←
    raw ← std.text.Utf8 line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex text ⊥ 1 ↓ raw
    c ← raw[0]
    Read _ ←
        c ∊ 72u8‿104u8 : hp std.http.hpack.Decode data
        c ≠ 68u8 : qp std.http.qpack.Decode ⟨stream: 0, bytes: data⟩
        inserted ← qp std.http.qpack.Receive 3 ↓ data
        inserted.state std.http.qpack.Decode ⟨stream: 4096, bytes: 3 ↑ data⟩
    result ← Read ⟨⟩
    ("limit" ⍙ result).exists : "limit"
    ("blocked" ⍙ result).exists : "blocked"
    ¬ ("fields" ⍙ result).exists : "!"
    c ∊ 104u8‿113u8 : std.text.Show ≢ result.fields
    c ≠ 68u8 : Digest result.fields
    value ← std.bytes.Hex std.text.Utf8 result.fields[0].value
    ":" std.text.Join value‿(std.bytes.Hex result.feedback)
`, lines, want)
	t.Logf("verified %d sections including all 160 static entries and 18 count wraps", len(lines))
}
