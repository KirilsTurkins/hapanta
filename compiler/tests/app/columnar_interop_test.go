package app

import (
	"bytes"
	"encoding/binary"
	"testing"
)

// Build a complete single-leaf Compact Protocol file. The page boundaries,
// list levels and residuals below are supplied independently of the library.
func parquetLeaf(code, rows, entries byte, list bool, body []byte) []byte {
	footer := []byte{0x15, 2, 0x19, 0x2c, 0x48, 1, 'r', 0x15, 2, 0}
	path := []byte{0x18, 1, 'x'}
	field := byte('x')
	if list {
		footer[3] = 0x4c
		footer = append(footer, 0x35, 2, 0x18, 1, 'x', 0x15, 2, 0x15, 6, 0)
		footer = append(footer, 0x35, 4, 0x18, 1, 'l', 0x15, 2, 0)
		path = []byte{0x38, 1, 'x', 1, 'l', 1, 'e'}
		field = 'e'
	}
	nullable := byte(0)
	if list {
		nullable = 2
	}
	footer = append(footer, 0x15, 2*code, 0x25, nullable, 0x18, 1, field)
	if code == 6 {
		footer = append(footer, 0x25, 0)
	}
	footer = append(footer, 0, 0x16, 2*rows, 0x19, 0x1c, 0x19, 0x1c, 0x26, 0, 0x1c,
		0x15, 2*code, 0x19, 0x65, 0, 6, 10, 12, 14, 18, 0x19)
	footer = append(footer, path...)
	footer = append(footer, 0x15, 0, 0x16, 2*entries)
	for range 2 {
		footer = binary.AppendVarint(append(footer, 0x16), int64(len(body)))
	}
	footer = append(footer, 0x26, 8, 0, 0)
	footer = binary.AppendVarint(append(footer, 0x16), int64(len(body)))
	footer = append(footer, 0x16, 2*rows, 0, 0)
	file := append(append([]byte("PAR1"), body...), footer...)
	return append(binary.LittleEndian.AppendUint32(file, uint32(len(footer))), "PAR1"...)
}

func parquetPage(n, encoding byte, data []byte) []byte {
	size := byte(2 * len(data))
	page := []byte{0x15, 0, 0x15, size, 0x15, size, 0x2c, 0x15, 2 * n, 0x15, 2 * encoding, 0x15, 6, 0x15, 6, 0, 0}
	return append(page, data...)
}

func checkParquetPages(t *testing.T, check func(string, []byte, bool)) {
	t.Helper()
	// The second page continues a list from page one. The remaining
	// rows contain a missing list, an empty list and a singleton.
	rows := func(first, next, defs byte) []byte {
		a := parquetPage(1, 0, []byte{2, 0, 0, 0, 3, first, 3, 0, 0, 0, 3, 3, 0, 7, 0, 0, 0})
		b := parquetPage(4, 0, []byte{2, 0, 0, 0, 3, next, 3, 0, 0, 0, 3, defs, 0, 9, 0, 0, 0})
		return parquetLeaf(1, 4, 5, true, append(a, b...))
	}
	check("list", rows(0, 1, 0xd2), true)
	for _, f := range [][]byte{rows(1, 0, 0xd2), rows(0, 4, 0xd2), rows(0, 0, 0xd2), rows(0, 1, 0xd1)} {
		check("invalid", f, true)
	}

	// 128 entries per block with four mini-blocks. The first minimum
	// delta is 1 and the residuals are 0, 1 and 2. Unused widths and
	// unused packed bits are deliberately nonzero.
	body := []byte{128, 1, 4, 4, 20, 2, 2, 80, 255, 33, 0x24, 255, 255, 255, 255, 255, 255, 255}
	deltas := func(data []byte) []byte { return parquetLeaf(1, 4, 4, false, parquetPage(4, 5, data)) }
	check("delta", deltas(body), true)
	for _, pos := range []int{1, 2, 3, 6} {
		corrupt := bytes.Clone(body)
		corrupt[pos] = 33
		check("invalid", deltas(corrupt), true)
	}
	check("invalid", deltas(body[:len(body)-1]), true)
	check("invalid", deltas(append(bytes.Clone(body), 0)), true)

	// A byte prefix ending halfway through a Unicode scalar is legal.
	prefix := []byte{128, 1, 4, 2, 0, 2, 0, 0, 0, 0}
	suffix := []byte{128, 1, 4, 2, 4, 1, 0, 0, 0, 0, 0xc3, 0xa9, 0xaa}
	strings := func() []byte {
		return parquetLeaf(6, 2, 2, false, parquetPage(2, 7, append(bytes.Clone(prefix), suffix...)))
	}
	check("prefix", strings(), true)
	prefix[5] = 6
	check("invalid", strings(), true) // prefix longer than preceding word
	prefix[5], suffix[12] = 2, 0xff
	check("invalid", strings(), true)
	split := []byte{10, 11, 13, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0}
	check("delta", parquetLeaf(1, 4, 4, false, parquetPage(4, 9, split)), true)
	check("invalid", parquetLeaf(1, 4, 4, false, parquetPage(4, 9, split[:15])), true)
}

// Build a stream and a file from the same two independent record batches.
// The file uses a separate footer directory and schema. The second batch
// contains a stored LZ4 frame and two literal buffers with length -1.
func checkArrowBatches(t *testing.T, check func(string, []byte, bool)) {
	t.Helper()
	le := binary.LittleEndian
	plain := structIPC(5)
	// Sliced arrays can retain the original validity storage and trailing
	// values in the physical allocation. Only three rows are observable.
	sliced := append([]byte(nil), plain...)
	le.PutUint64(sliced[248+144:], 8)
	le.PutUint64(sliced[248+160:], 8)
	le.PutUint64(sliced[248+176:], 16)
	sliced[432+1], sliced[432+9], sliced[432+31] = 255, 255, 42
	check("struct", sliced, true)
	le.PutUint64(sliced[248+176:], 11)
	check("badipc", sliced, true)
	schema := plain[:240:240]
	first := plain[240:464:464]
	second := make([]byte, 8+208+72)
	meta, body := second[8:216], second[216:]
	le.PutUint32(second, 0xffffffff)
	le.PutUint32(second[4:], uint32(len(meta)))
	copy(meta, first[8:192])
	le.PutUint64(meta[32:], uint64(len(body)))
	le.PutUint16(meta[48:], 12)
	le.PutUint16(meta[58:], 20)
	le.PutUint32(meta[84:], 116)
	le.PutUint16(meta[184:], 4)
	le.PutUint16(meta[186:], 8)
	le.PutUint32(meta[200:], 16)
	for i, v := range []uint64{0, 9, 16, 9, 32, 35} {
		le.PutUint64(meta[136+8*i:], v)
	}
	le.PutUint64(body, ^uint64(0))
	le.PutUint64(body[16:], ^uint64(0))
	body[8], body[24] = 5, 3
	le.PutUint64(body[32:], 12)
	copy(body[40:], []byte{4, 34, 77, 24, 96, 64, 130, 12, 0, 0, 128})
	le.PutUint32(body[51:], 12)
	le.PutUint32(body[55:], 13)
	le.PutUint32(body[59:], 14)
	stream := append(append(append(schema, first...), second...), plain[464:]...)
	check("batches", stream, true)
	damaged := append([]byte(nil), stream...)
	damaged[464+216+46] ^= 1 // frame descriptor checksum
	check("badipc", damaged, true)
	damaged = append([]byte(nil), stream...)
	damaged[464+216+32] = 13 // announced raw size
	check("badipc", damaged, true)

	file := append([]byte("ARROW1\x00\x00"), stream...)
	footer := make([]byte, 288)
	le.PutUint32(footer, 24)
	for i, v := range []uint16{12, 24, 4, 8, 0, 16} {
		le.PutUint16(footer[8+2*i:], v)
	}
	le.PutUint32(footer[24:], 16)
	le.PutUint16(footer[28:], 4)
	le.PutUint32(footer[32:], 32)
	le.PutUint32(footer[40:], 196)
	copy(footer[48:], schema[8+48:])
	le.PutUint32(footer[236:], 2)
	for i, entry := range [][3]uint64{{248, 192, 32}, {472, 216, 72}} {
		at := 240 + 24*i
		le.PutUint64(footer[at:], entry[0])
		le.PutUint32(footer[at+8:], uint32(entry[1]))
		le.PutUint64(footer[at+16:], entry[2])
	}
	start := len(file)
	file = append(file, footer...)
	file = le.AppendUint32(file, uint32(len(footer)))
	file = append(file, "ARROW1"...)
	check("batches", file, true)
	le.PutUint64(file[start+264:], 248) // overlapping record blocks
	check("badipc", file, true)
}

// Encode the metadata of a single-stripe file independently. Both row
// indexes address values inside the same RLEv2 stream.
func orcIntegers(data []byte) []byte {
	num := func(id, n int) []byte {
		buf := binary.AppendUvarint(nil, uint64(id<<3))
		return binary.AppendUvarint(buf, uint64(n))
	}
	blob := func(id int, p []byte) []byte {
		buf := binary.AppendUvarint(nil, uint64(id<<3|2))
		return append(binary.AppendUvarint(buf, uint64(len(p))), p...)
	}
	join := func(p ...[]byte) []byte { return bytes.Join(p, nil) }
	stream := func(kind, n int) []byte {
		return blob(1, join(num(1, kind), num(2, 1), num(3, n)))
	}
	index := join(blob(1, blob(1, []byte{0, 0})), blob(1, blob(1, []byte{6, 2})))
	stripe := join(stream(6, len(index)), stream(1, len(data)), blob(2, num(1, 0)), blob(2, num(1, 2)))
	info := join(num(1, 3), num(2, len(index)), num(3, len(data)), num(4, len(stripe)), num(5, 18))
	root := join(num(1, 12), blob(2, []byte{1}), blob(3, []byte("x")))
	body := join(index, data, stripe)
	footer := join(num(1, 3), num(2, len(body)), blob(3, info), blob(4, root), blob(4, num(1, 4)), num(6, 18), num(8, 10))
	post := join(num(1, len(footer)), num(2, 0), blob(4, []byte{0, 12}), num(5, 0), blob(8000, []byte("ORC")))
	return join([]byte("ORC"), body, footer, post, []byte{byte(len(post))})
}

func checkORCRuns(check func(string, []byte, bool)) {
	runs := []byte{
		0x02, 0x05, // five copies of -3
		0x46, 0x02, 0x24, 0x60, // signed four-bit literals
		0xc6, 0x04, 0x14, 0x02, 0x23, 0x40, // variable deltas
		0x82, 0x04, 0x03, 0x21, 0x85, 0x1b, 0x40, 0x8c, // negative base, gap two
	}
	check("orcruns", orcIntegers(runs), true)
	check("orcseek", orcIntegers(runs), true)
	check("badrc", orcIntegers(runs[:len(runs)-1]), true)
	runs[len(runs)-5] = 0x41 // three gap bits
	runs[len(runs)-1] = 0xfe // gap seven exceeds five items
	check("badrc", orcIntegers(runs), true)
}
