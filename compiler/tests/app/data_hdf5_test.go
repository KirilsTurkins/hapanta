package app

import (
	"bytes"
	"compress/zlib"
	"encoding/base64"
	"encoding/binary"
	"io"
	"testing"
)

// Build a classic B-tree with one compressed row and one stored row.
// Both rows use big-endian i32, unlike the library's little-endian writer.
func hdf5Tree(t *testing.T) ([]byte, int, int) {
	t.Helper()
	const dataset, tree, first = 224, 512, 3184
	b := make([]byte, first)
	le := binary.LittleEndian
	copy(b, "\x89HDF\r\n\x1a\n")
	b[13], b[14], b[16], b[18] = 8, 8, 4, 16
	le.PutUint64(b[32:], ^uint64(0))
	le.PutUint64(b[48:], ^uint64(0))
	le.PutUint64(b[64:], 96)
	header := func(off int, count uint16) func(uint16, []byte) int {
		b[off] = 1
		le.PutUint16(b[off+2:], count)
		le.PutUint32(b[off+4:], 1)
		pos := off + 16
		return func(tag uint16, data []byte) int {
			n := (len(data) + 7) &^ 7
			le.PutUint16(b[pos:], tag)
			le.PutUint16(b[pos+2:], uint16(n))
			start := pos + 8
			copy(b[start:], data)
			pos = start + n
			le.PutUint32(b[off+8:], uint32(pos-off-16))
			return start
		}
	}
	group := header(96, 2)
	group(2, append([]byte{0, 0}, bytes.Repeat([]byte{255}, 16)...))
	link := group(6, []byte{1, 0, 1, 'x', dataset, 0, 0, 0, 0, 0, 0, 0})
	add := header(dataset, 4)
	shape := make([]byte, 24)
	shape[0], shape[1], shape[8], shape[16] = 1, 2, 2, 3
	add(1, shape)
	add(3, []byte{16, 9, 0, 0, 4, 0, 0, 0, 0, 0, 32, 0})
	add(11, []byte{2, 1, 1, 0, 1, 0, 1, 0, 6, 0, 0, 0})
	layout := make([]byte, 23)
	layout[0], layout[1], layout[2], layout[11], layout[15], layout[19] = 3, 2, 3, 1, 3, 4
	le.PutUint64(layout[3:], tree)
	add(8, layout)
	copy(b[tree:], "TREE")
	b[tree+4], b[tree+6] = 1, 2
	copy(b[tree+8:], bytes.Repeat([]byte{255}, 16))
	for j := 0; j < 2; j++ {
		p := tree + 24 + j*40
		row := make([]byte, 12)
		for k := 0; k < 3; k++ {
			binary.BigEndian.PutUint32(row[4*k:], uint32(3*j+k+1))
		}
		if j == 0 {
			var buf bytes.Buffer
			w := zlib.NewWriter(&buf)
			if _, err := w.Write(row); err != nil {
				t.Fatal(err)
			}
			if err := w.Close(); err != nil {
				t.Fatal(err)
			}
			row = buf.Bytes()
		}
		le.PutUint32(b[p:], uint32(len(row)))
		b[p+4], b[p+8] = byte(j), byte(j)
		le.PutUint64(b[p+32:], uint64(len(b)))
		b = append(b, row...)
	}
	b[tree+24+80+8] = 2
	le.PutUint64(b[40:], uint64(len(b)))
	return b, link, tree
}

func checkHDF5(t *testing.T, data []byte, check func(string, []byte, bool)) {
	t.Helper()
	check("hdf5", data, true)
	le := binary.LittleEndian
	at := bytes.Index(data, []byte("FAHD"))
	if at < 0 || at+28 > len(data) || data[at+5] != 1 || data[at+6] != 14 || le.Uint64(data[at+8:]) != 4 {
		t.Fatal("expected a four-entry filtered fixed array")
	}
	pos := int(le.Uint64(data[at+16:]))
	if pos < 0 || pos+74 > len(data) || string(data[pos:pos+4]) != "FADB" || le.Uint64(data[pos+6:]) != uint64(at) {
		t.Fatal("bad fixed array data block")
	}
	for i, want := range [][2]byte{{1, 2}, {3, 0}, {4, 5}, {6, 0}} {
		e := data[pos+14+i*14:]
		start, n := int(le.Uint64(e)), int(le.Uint16(e[8:]))
		if n < 5 || start < 0 || start > len(data)-n || le.Uint32(e[10:]) != 0 {
			t.Fatal("chunk bounds or mask", i)
		}
		packed := data[start : start+n-4]
		var a, b uint32
		for j := 0; j < len(packed); j += 2 {
			v := uint32(packed[j])
			if j+1 < len(packed) {
				v |= uint32(packed[j+1]) << 8
			}
			a = (a + v) % 65535
			b = (b + a) % 65535
		}
		if binary.BigEndian.Uint32(data[start+n-4:]) != a<<16|b {
			t.Fatal("Fletcher32", i)
		}
		r, err := zlib.NewReader(bytes.NewReader(packed))
		if err != nil {
			t.Fatal(err)
		}
		raw, err := io.ReadAll(io.LimitReader(r, 9))
		if err != nil {
			t.Fatal(err)
		}
		if err = r.Close(); err != nil {
			t.Fatal(err)
		}
		if !bytes.Equal(raw, []byte{want[0], want[1], 0, 0, 0, 0, 0, 0}) {
			t.Fatalf("shuffle or padding of chunk %d: %x", i, raw)
		}
	}
	for _, i := range []int{at + 25, pos + 14, len(data) - 1} {
		damaged := bytes.Clone(data)
		damaged[i] ^= 1
		check("badhdf5", damaged, true)
	}
	checkHDF5Indexes(t, check)
	classic, link, tree := hdf5Tree(t)
	check("hdf5", classic, true)
	for off, value := range map[int]byte{
		link + 4:            96, // cycle back to the root
		tree + 5:            1,  // a leaf cannot become its own parent
		tree + 24 + 4:       2,  // skip an undeclared filter
		tree + 24 + 40 + 8:  0,  // two physical chunks at the same origin
		tree + 24 + 40 + 16: 1,  // unaligned second-axis coordinate
		len(classic) - 13:   classic[len(classic)-13] ^ 1,
	} {
		damaged := bytes.Clone(classic)
		damaged[off] = value
		check("badhdf5", damaged, true)
	}
}

// Two independent HDF5 1.10-format vectors, produced by HDF5 2.0.0.
// Both store x = [[1,2,3],[4,5,6]] as little-endian i32, chunks (1,1).
// The first has two unlimited dimensions. The second grows across
// columns and has nine int8 attributes m0 through m8 with values 0..8.
// The outer zlib encoding only compacts unused file space for the test.
func checkHDF5Indexes(t *testing.T, check func(string, []byte, bool)) {
	t.Helper()
	for _, v := range []struct {
		mode   string
		parts  []string
		packed string
	}{
		{"hdf5", []string{"BTHD", "BTLF"},
			"eNrr9HBx4+WS4mLm4GCAgf9QwCAB4RtAxR07O9n9PVyCmBgqmISQFcIAFxMDIwMDGw8DkGKs2Awzz4OBaiDzp0wN" +
				"2AlACxhVGBiYmBgZmaByzGjOhwFmHgZGAaDvWMCyCgysQFcyc3OIA0WYGJgZGRlZWBmA0ika+xmhJixmGAogoif1" +
				"olOIhwsDF8j5oLhK0WAQgMixASEEPJ/Q/oFhFIyCUTAKRsEoQAWgKo8JWnmCKkhWcOUxCkbBKBgFo2AUjILhDJxC" +
				"fNwgHUhsgIUDs7UAAhxo4rAuOA8HqjoYEEATh9EiaOIwc15L9neNxs0oGAWjYBSMglFAKwAAGnk/MA=="},
		{"hdf5dense", []string{"EAHD", "EAIB", "EADB", "FRHP", "BTHD", "BTLF", "FHDB"},
			"eNrr9HBx4+WS4mLm4GCAgf9QIMED4RtAxc1LJmj5e7gEMTFUMAkhK4QBLiYGRgYGNqA2RgbGis0w8zwYqAYyf8rU" +
				"gJ0AtIBRhYGBiYmRkQkqxwylmdC8wczDwCgA9B0LWFSBgRXoSmZuDjGgCBMDMyMjIwuLAguLANd+Rog+USGQ0pVQ" +
				"Y6xhxvYxDDKwn99awNXRw4WBgUOBRYCFC10e6h2GaVCaDUqLQOnNrBBaO9x0qaujixPQREaEblh6EOFADU16ATeN" +
				"1xzIvnEL8ghg4ABHrwADRlJ9Co2tRFhssaDRUMBJZNiyIOmEBIoGkJaAuyhEOyzeKQQY9hyg5CYIFEnR2MwMswNm" +
				"iwKztZ9bMCiGYO5jRIsbhH0BDBVAO2Ayd6GRJc2ASvPs3N7uFOLjBrRXDMSXBQUBA4MygxcTQxeSAPOS83IMR5AE" +
				"PG58mge0AyHwIvHDQoaHSAJlnVNXMRgjCcR1c11myEUS0D8cdoXhH5JAwY605wzLkQR+x6T97ijccY9hFNAOuDp6" +
				"IudVaJrkgdIsUFoASrMzDUz+HWhQ9likzy042BVeJDAC86A0OND6e7PcRpMRoiBiglaeoBKPFVpRuHkAKwRYHQgG" +
				"2YxBN5iB6nhA6nINwAmMEZoCmSD1L0zSEEOSESFphCHJhJA0xpBkRkiaYEiyICRNMSRZEZJmGJJsCElzDEl2hKQF" +
				"hiTHaKIZBcMeAAAjSuwB"},
	} {
		packed, err := base64.StdEncoding.DecodeString(v.packed)
		if err != nil {
			t.Fatal(err)
		}
		r, err := zlib.NewReader(bytes.NewReader(packed))
		if err != nil {
			t.Fatal(err)
		}
		file, err := io.ReadAll(io.LimitReader(r, 8192))
		if err != nil {
			t.Fatal(err)
		}
		if err = r.Close(); err != nil {
			t.Fatal(err)
		}
		check(v.mode, file, true)
		for _, tag := range v.parts {
			off := bytes.Index(file, []byte(tag))
			if off < 0 {
				t.Fatalf("missing %s in %s", tag, v.mode)
			}
			bad := bytes.Clone(file)
			bad[off+10] ^= 1
			check("badhdf5", bad, true)
		}
	}
}
