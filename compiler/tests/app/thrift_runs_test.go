package app

import (
	"encoding/binary"
	"encoding/hex"
	"math/rand"
	"testing"
)

// Use Go's independent signed varint encoding and big endian integer writer.
// Feed raw integers to the writer, and external wire bytes to the reader.
func TestThriftRuns(t *testing.T) {
	const program = `Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    mode ← ⊥ data[0]
    type ← ("i16"‿"i32"‿"i64")[⊥ data[1]]
    raw ← 2 ↓ data
    compact ← 1 = 2 ∣ mode
    Encode _ ←
        values ← ⊥ (i64 std.bytes.UnpackBig raw).read
        items ← {⊂ ⍵}¨ values
        fields ← [⊂ ⟨id: 1, type: "list", value: ⟨type: type, items: items⟩⟩]
        compact : std.formats.thrift.EncodeCompact fields
        std.formats.thrift.Encode fields
    Write _ ←
        result ← "bytes" ⍙ Encode 0
        ¬ result.exists : "bad"
        std.bytes.Hex result.value
    mode < 2 : Write 0
    Decode _ ←
        compact : std.formats.thrift.DecodeCompact raw
        std.formats.thrift.Decode raw
    result ← "fields" ⍙ Decode 0
    ¬ result.exists : "bad"
    fields ← result.value
    1 ≠ ≢ fields : "bad"
    field ← ⊃ fields[0]
    (field.id ≠ 1) ∨ (field.type ≢ "list") ∨ field.value.type ≢ type : "bad"
    vals ← {⊃ ⍵}¨ field.value.items
    std.bytes.Hex std.bytes.PackBig (i64 ⍕ vals).packed
`
	random := rand.New(rand.NewSource(71))
	var in, out []string
	check := func(mode, k int, input []byte, want string) {
		data := append([]byte{byte(mode), byte(k)}, input...)
		in = append(in, hex.EncodeToString(data))
		out = append(out, want)
	}
	for k, bits := range []int{16, 32, 64} {
		for _, n := range []int{1, 3, 4, 5, 14, 15, 127, 128, 255, 256, 1025} {
			var unpacked []byte
			tag := byte(4 + k)
			compact := []byte{0x19}
			if n < 15 {
				compact = append(compact, byte(16*n)|tag)
			} else {
				compact = binary.AppendUvarint(append(compact, 0xf0|tag), uint64(n))
			}
			plain := binary.BigEndian.AppendUint32([]byte{15, 0, 1, byte(6 + 2*k)}, uint32(n))
			for i := 0; i < n; i++ {
				x := int64(random.Uint64()) >> (64 - bits)
				switch i {
				case 0:
					x = -1 << (bits - 1)
				case 1:
					x = (int64(1) << (bits - 1)) - 1
				case 2:
					x = 0
				case 3:
					x = -1
				}
				unpacked = binary.BigEndian.AppendUint64(unpacked, uint64(x))
				compact = binary.AppendVarint(compact, x)
				plain = append(plain, unpacked[len(unpacked)-bits/8:]...)
			}
			for mode, data := range [][]byte{append(plain, 0), append(compact, 0)} {
				check(mode, k, unpacked, hex.EncodeToString(data))
				check(mode+2, k, data, hex.EncodeToString(unpacked))
				check(mode+2, k, data[:len(data)-1], "bad")
			}
		}
		// Six values. Insert a zero terminal group or an over-wide one
		// after a valid prefix, and finish with three valid groups.
		for _, value := range [][]byte{{128, 0}, {128, 128, 128, 128, 128, 128, 128, 128, 128, 2}} {
			prefix := []byte{0x19, 0x64 + byte(k), 0, 1}
			check(3, k, append(append(prefix, value...), 0, 0, 0, 0), "bad")
		}
		if bits < 64 {
			raw := make([]byte, 32)
			binary.BigEndian.PutUint64(raw[24:], uint64(1)<<(bits-1))
			for mode := 0; mode < 2; mode++ {
				check(mode, k, raw, "bad")
			}
		}
	}
	checkLineApplication(t, program, in, out)
	t.Logf("verified %d independent Thrift runs", len(in))
}
