package app

import (
	"archive/zip"
	"bytes"
	"compress/zlib"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"hash/crc32"
	"io"
	"strings"
	"testing"
)

// Inspect frame boundaries independently of Hapanta. The expected int32
// column, NumPy header and rewritten archive are built by the Go test.
func TestDataEngineering(t *testing.T) {
	env := installed(t)
	examples := guideListings(t, env.libraryGuide("data/engineering.md"))
	for index, flags := range bothModes {
		name := []string{"optimized", "reference"}[index]
		t.Run(name, func(t *testing.T) {
			env.test(t, env.write(t, strings.Join(examples, "\n\n")), 10, flags...)
			exe := env.build(t, "library/tests/fixtures/data/engineering.hap", "engineering"+name, append(flags, "--grant", "argv", "--grant", "stdout")...)
			invoke := func(mode string, data []byte) string {
				t.Helper()
				out, stderr := env.invoke(t, exe, "", 0, mode, hex.EncodeToString(data))
				if stderr != "" {
					t.Fatal(mode, stderr)
				}
				return strings.TrimSpace(out)
			}
			encode := func(mode string) []byte {
				t.Helper()
				data, err := hex.DecodeString(invoke(mode, []byte{0}))
				if err != nil {
					t.Fatal(mode, err)
				}
				return data
			}
			check := func(mode string, data []byte, want bool) {
				t.Helper()
				if got := invoke("read"+mode, data); got != fmt.Sprint(want) {
					t.Fatalf("%s (%d bytes) returned %s, expected %t", mode, len(data), got, want)
				}
			}
			little := binary.LittleEndian
			ids := []byte{1, 0, 0, 0, 2, 0, 0, 0, 3, 0, 0, 0}
			for _, mode := range []string{"arrow", "parquet", "npy", "npz"} {
				data := encode(mode)
				check(mode, data, true)
				check(mode, data[:len(data)-1], false)
				check(mode, []byte{0}, false)
				switch mode {
				case "arrow":
					start := 0
					for _, kind := range []byte{1, 3} {
						if little.Uint32(data[start:]) != 0xffffffff {
							t.Fatal("missing continuation marker")
						}
						n := int(little.Uint32(data[start+4:]))
						if n%8 != 0 {
							t.Fatal("metadata alignment")
						}
						meta := data[start+8 : start+8+n]
						root := int(little.Uint32(meta))
						vt := root - int(int32(little.Uint32(meta[root:])))
						slot := func(i int) int { return root + int(little.Uint16(meta[vt+4+2*i:])) }
						if little.Uint16(meta[slot(0):]) != 4 || meta[slot(1)] != kind {
							t.Fatal("unexpected IPC header")
						}
						body := int(little.Uint64(meta[slot(3):]))
						start += 8 + n
						if kind == 3 && !bytes.HasPrefix(data[start:start+body], ids) {
							t.Fatal("first buffer")
						}
						start += body
					}
					if !bytes.Equal(data[start:], []byte{255, 255, 255, 255, 0, 0, 0, 0}) {
						t.Fatal("end of stream")
					}
					little.PutUint32(data[4:], 0xffffffff)
					check(mode, data, false)
				case "parquet":
					end := len(data) - 8
					footer := end - int(little.Uint32(data[end:]))
					if string(data[:4]) != "PAR1" || string(data[end+4:]) != "PAR1" || footer <= 4 || data[footer] != 0x15 {
						t.Fatal("Parquet framing")
					}
					if !bytes.Contains(data[4:footer], ids) || !bytes.Contains(data[footer:end], []byte("city")) {
						t.Fatal("column or schema missing")
					}
					little.PutUint32(data[end:], 0xffffffff)
					check(mode, data, false)
				case "npy":
					n := 10 + int(little.Uint16(data[8:]))
					if n%64 != 0 || !bytes.Equal(data[n:], ids) {
						t.Fatal("NPY alignment or order")
					}
				case "npz":
					z, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
					if err != nil || len(z.File) != 1 || z.File[0].Name != "ids.npy" {
						t.Fatalf("NPZ directory %v", err)
					}
					f, err := z.File[0].Open()
					if err != nil {
						t.Fatal(err)
					}
					got, err := io.ReadAll(f)
					f.Close()
					if err != nil || !bytes.Equal(got, encode("npy")) {
						t.Fatal("NPZ member or CRC", err)
					}
				}
			}
			check("struct", structIPC(5), true)
			check("struct", structIPC(7), false) // parent null count disagrees
			checkArrowBatches(t, check)
			checkORCRuns(check)
			// The producer uses two pages in one nested, optional int32 chunk.
			valid := nestedParquet(1, 2)
			check("nested", valid, true)
			damaged := bytes.Clone(valid)
			damaged[11] ^= 1 // change the checksum without changing the dictionary
			check("nested", damaged, false)
			check("nested", nestedParquet(2, 2), false) // index 3 in a two-entry dictionary
			check("nested", nestedParquet(1, 3), false) // wrong null count
			checkParquetPages(t, check)
			fortran := "{'descr': '<i4', 'fortran_order': True, 'shape': (2, 3), }"
			fdata := []byte("\x93NUMPY\x01\x00\x76\x00" + fortran + strings.Repeat(" ", 117-len(fortran)) + "\n")
			var plane []byte
			for _, x := range []uint32{1, 4, 2, 5, 3, 6} {
				plane = little.AppendUint32(plane, x)
			}
			check("fortran", append(fdata, plane...), true)
			check("fortran", append(fdata, plane[:23]...), false)
			var mat []byte
			for _, x := range []uint32{20, 2, 3, 1, 2} {
				mat = little.AppendUint32(mat, x)
			}
			mat = append(mat, 'x', 0)
			mat = append(append(mat, plane...), plane...)
			check("complex", mat, true)
			check("complex", mat[:len(mat)-1], false)
			// Level 5 compressed matrix, including a small inline name tag.
			words := func(v ...uint32) []byte {
				var out []byte
				for _, word := range v {
					out = little.AppendUint32(out, word)
				}
				return out
			}
			body := words(6, 8, 12|0x800, 0, 5, 8, 2, 3, 1|1<<16, 'x')
			for i := 0; i < 2; i++ {
				body = append(body, words(5, 24)...)
				body = append(body, plane...)
			}
			var compressed bytes.Buffer
			writer := zlib.NewWriter(&compressed)
			if _, err := writer.Write(append(words(14, uint32(len(body))), body...)); err != nil {
				t.Fatal(err)
			}
			if err := writer.Close(); err != nil {
				t.Fatal(err)
			}
			five := make([]byte, 128)
			copy(five, "MATLAB 5.0 MAT-file")
			copy(five[124:], "\x00\x01IM")
			five = append(five, words(15, uint32(compressed.Len()))...)
			five = append(five, compressed.Bytes()...)
			check("complex", five, true)
			five[len(five)-1] ^= 1
			check("complex", five, false)
			header := "{'descr': '<i4', 'fortran_order': False, 'shape': (3,), }"
			npy := append([]byte("\x93NUMPY\x01\x00\x76\x00"+header+strings.Repeat(" ", 117-len(header))+"\n"), ids...)
			check("npy", npy, true)
			var buf bytes.Buffer
			z := zip.NewWriter(&buf)
			f, err := z.Create("ids.npy")
			if err != nil {
				t.Fatal(err)
			}
			if _, err = f.Write(npy); err != nil {
				t.Fatal(err)
			}
			if err = z.Close(); err != nil {
				t.Fatal(err)
			}
			check("npz", buf.Bytes(), true)
			for _, mode := range []string{"maskarrow", "dictarrow", "maskparquet", "orc", "xlsx", "mat", "hdf5", "netcdf"} {
				data := encode(mode)
				check(mode, data, true)
				check(mode, data[:len(data)-1], false)
			}
			for mode, signature := range map[string]string{"hdf5": "\x89HDF\r\n\x1a\n", "netcdf": "CDF\x01", "orc": "ORC", "xlsx": "PK\x03\x04"} {
				if !bytes.HasPrefix(encode(mode), []byte(signature)) {
					t.Fatal(mode)
				}
			}
			checkHDF5(t, encode("hdf5chunks"), check)
			checkNetCDF(t, encode, check)
			checkMAT(t, encode, check)
			checkNumPy(t, encode("npyrecords"), check)
			checkXLSX(t, encode("xlsxbook"), check)
			if got := encode("mat"); little.Uint32(got) != 20 || little.Uint32(got[22+4:]) != 4 {
				t.Fatal("MAT column order")
			}
		})
	}
}

// Build Compact Thrift directly. Each byte slice below is a complete page
// including its header. V2 stores definition levels outside compression.
// The second page falls back to PLAIN and uses an RLE definition run.
func nestedParquet(width, nulls byte) []byte {
	dict := []byte{0x15, 4, 0x15, 16, 0x15, 16, 0x4c, 0x15, 4, 0x15, 0, 0, 0, 7, 0, 0, 0, 9, 0, 0, 0}
	// CRC is a signed Compact Thrift i32 over the stored dictionary body.
	checksum := crc32.ChecksumIEEE(dict[len(dict)-8:])
	prefix := binary.AppendVarint(append(bytes.Clone(dict[:6]), 0x15), int64(int32(checksum)))
	dict = append(append(prefix, 0x3c), dict[7:]...)
	packed := byte(2)
	if width == 2 {
		packed = 12
	}
	size := 5 + width
	page := []byte{0x15, 6, 0x15, 2 * size, 0x15, 2 * size, 0x5c,
		0x15, 8, 0x15, 2 * nulls, 0x15, 8, 0x15, 16, 0x15, 6, 0x15, 0, 0x12, 0, 0,
		3, 0x86, 0, width, 3, packed}
	if width == 2 {
		page = append(page, 0)
	}
	plain := []byte{0x15, 0, 0x15, 28, 0x15, 28, 0x2c, 0x15, 4, 0x15, 0, 0x15, 6, 0x15, 6, 0, 0,
		2, 0, 0, 0, 4, 2, 42, 0, 0, 0, 42, 0, 0, 0}
	body := append(append(dict, page...), plain...)
	footer := []byte{0x15, 4, 0x19, 0x3c, 0x48, 1, 'r', 0x15, 2, 0,
		0x35, 2, 0x18, 1, 's', 0x15, 2, 0,
		0x15, 2, 0x25, 2, 0x18, 2, 'i', 'd', 0,
		0x16, 12, 0x19, 0x1c, 0x19, 0x1c, 0x26, 0, 0x1c,
		0x15, 2, 0x19, 0x35, 0, 6, 16, 0x19, 0x28, 1, 's', 2, 'i', 'd',
		0x15, 0, 0x16, 12}
	for _, field := range []byte{0x16, 0x16} {
		footer = binary.AppendVarint(append(footer, field), int64(len(body)))
	}
	footer = append(footer, 0x26, byte(2*(4+len(dict))), 0x26, 8, 0, 0)
	footer = binary.AppendVarint(append(footer, 0x16), int64(len(body)))
	footer = append(footer, 0x16, 12, 0, 0)
	file := append(append([]byte("PAR1"), body...), footer...)
	return append(binary.LittleEndian.AppendUint32(file, uint32(len(footer))), "PAR1"...)
}

// A struct with a nullable int32 child. The two masks hide different rows.
// Build the IPC field tree and buffer coordinates independently of the writer.
func structIPC(parent byte) []byte {
	le := binary.LittleEndian
	var m []byte
	word := func(at, n int) { le.PutUint32(m[at:], uint32(n)) }
	long := func(at, n int) { le.PutUint64(m[at:], uint64(n)) }
	table := func(at, size int, slots ...int) {
		word(at, 16)
		for i, v := range append([]int{4 + 2*len(slots), size}, slots...) {
			le.PutUint16(m[at-16+2*i:], uint16(v))
		}
	}
	message := func(tag byte, n, body int) {
		m = make([]byte, n)
		word(0, 24)
		table(24, 24, 4, 6, 16, 8)
		m[28], m[30] = 4, tag
		long(32, body)
		word(40, 24)
	}
	var stream []byte
	frame := func() {
		stream = le.AppendUint32(stream, 0xffffffff)
		stream = le.AppendUint32(stream, uint32(len(m)))
		stream = append(stream, m...)
	}
	message(1, 232, 0)
	table(64, 8, 0, 4)
	word(68, 4)
	word(72, 1)
	word(76, 20)
	table(96, 24, 4, 8, 9, 12, 0, 20)
	word(100, 20)
	m[104], m[105] = 1, 13
	word(108, 36)
	word(116, 32)
	word(120, 1)
	m[124] = 's'
	table(144, 4)
	word(148, 1)
	word(152, 24)
	table(176, 16, 4, 8, 9, 12)
	word(180, 12)
	m[184], m[185] = 1, 2
	word(188, 28)
	word(192, 2)
	copy(m[196:], "id")
	table(216, 16, 4, 8)
	word(220, 32)
	m[224] = 1
	frame()
	message(3, 184, 32)
	table(64, 24, 8, 4, 16)
	word(68, 24)
	long(72, 3)
	word(80, 52)
	word(92, 2)
	for i, v := range []int{3, 1, 3, 1} {
		long(96+8*i, v)
	}
	word(132, 3)
	for i, v := range []int{0, 1, 8, 1, 16, 12} {
		long(136+8*i, v)
	}
	frame()
	m = make([]byte, 32)
	m[0], m[8] = parent, 3
	word(16, 7)
	word(20, 9)
	word(24, 11)
	stream = append(stream, m...)
	m = nil
	frame()
	return stream
}
