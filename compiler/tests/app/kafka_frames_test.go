package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"hash/crc32"
	"testing"
)

// Build Kafka magic-2 batches independently. A one-literal Snappy block
// and an uncompressed LZ4 block require no external codec or broker.
func TestKafkaFrames(t *testing.T) {
	const program = `Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    Publish _ ←
        rec ← ⟨timestamp: 1000, key: ⟨⟩, value: b"a"⟩
        wire ← (std.net.kafka.Batch ⟨records: [⊂ rec], compression: 2⟩).bytes
        std.bytes.Hex 61 ↓ wire
    data ≡ [0u8] : Publish 0
    parsed ← std.net.kafka.Records data
    ("unsupported" ⍙ parsed).exists : "unsupported"
    ("limit" ⍙ parsed).exists : "limit"
    ("incomplete" ⍙ parsed).exists : "incomplete"
    ¬ ("batch" ⍙ parsed).exists : "invalid"
    batch ← parsed.batch
    0 = ≢ batch.records : "empty"
    r ← ⊃ batch.records[0]
    (std.text.Show r.offset) , " " , (std.text.Show r.timestamp) , " " , (std.bytes.Hex r.value) , " " , std.bytes.Hex batch.rest
`
	var inputs, expected []string
	check := func(raw []byte, want string) {
		inputs = append(inputs, hex.EncodeToString(raw))
		expected = append(expected, want)
	}
	record := []byte{14, 0, 0, 0, 1, 2, 'a', 0}
	snappy := []byte{0x82, 'S', 'N', 'A', 'P', 'P', 'Y', 0, 0, 0, 0, 1, 0, 0, 0, 1}
	block := func(raw []byte) []byte {
		return append([]byte{0, 0, 0, byte(2 + len(raw)), byte(len(raw)), byte((len(raw) - 1) << 2)}, raw...)
	}
	compressed := bytes.Join([][]byte{snappy, block(record)}, nil)
	lz4 := bytes.Join([][]byte{{4, 0x22, 0x4d, 0x18, 0x60, 0x40, 0x82, 8, 0, 0, 0x80}, record, {0, 0, 0, 0}}, nil)
	table := crc32.MakeTable(crc32.Castagnoli)
	seal := func(raw []byte) []byte {
		binary.BigEndian.PutUint32(raw[17:], crc32.Checksum(raw[21:], table))
		return raw
	}
	frame := func(codec uint16, records []byte) []byte {
		raw := make([]byte, 61+len(records))
		binary.BigEndian.PutUint64(raw, 41)
		binary.BigEndian.PutUint32(raw[8:], uint32(len(raw)-12))
		raw[16] = 2
		binary.BigEndian.PutUint16(raw[21:], codec)
		binary.BigEndian.PutUint64(raw[27:], 1000)
		binary.BigEndian.PutUint64(raw[35:], 1000)
		for i := 43; i < 57; i++ {
			raw[i] = 255
		}
		binary.BigEndian.PutUint32(raw[57:], 1)
		copy(raw[61:], records)
		return seal(raw)
	}
	// A nonempty sentinel keeps an empty line out of the input reader.
	check([]byte{0}, hex.EncodeToString(compressed))
	for _, pair := range []struct {
		codec   uint16
		payload []byte
	}{
		{0, record}, {2, compressed}, {3, lz4}, {2, bytes.Join([][]byte{snappy, block(record[:3]), block(record[3:])}, nil)},
	} {
		raw := frame(pair.codec, pair.payload)
		check(append(raw, 0x99), "41 1000 61 99")
		check(raw[:len(raw)-1], "incomplete")
		raw[len(raw)-1] ^= 1
		check(raw, "invalid")
	}
	for i := 0; i < len(compressed); i++ {
		check(frame(2, compressed[:i]), "invalid")
	}
	for _, i := range []int{0, 6, 8, 11, 15, 16, 19} {
		wire := frame(2, compressed)
		wire[61+i] ^= 1
		check(seal(wire), "invalid")
	}
	for _, i := range []int{0, 23, 57} {
		raw := frame(0, record)
		raw[i] = 0x80
		check(seal(raw), "invalid")
	}
	raw := frame(2, append(append([]byte{}, snappy...), 0, 0, 0, 4, 0x80, 0x80, 0x80, 8))
	check(raw, "limit")
	check(frame(5, record), "unsupported")
	check(frame(128, record), "invalid")
	raw = frame(0, nil)
	raw[60] = 0
	check(seal(raw), "empty")
	raw = frame(8, record)
	binary.BigEndian.PutUint64(raw[35:], 1010)
	check(append(seal(raw), 0x99), "41 1010 61 99")
	raw = frame(0, record)
	raw[26] = 5
	raw[64] = 6
	check(append(seal(raw), 0x99), "44 1000 61 99")
	raw[64] = 12
	check(seal(raw), "invalid")
	checkLineApplication(t, program, inputs, expected)
	t.Logf("verified %d independent Kafka batches", len(inputs))
}
