package app

import (
	"archive/tar"
	"archive/zip"
	"bytes"
	"compress/bzip2"
	"compress/flate"
	"compress/gzip"
	"compress/zlib"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"hash/crc32"
	"hash/crc64"
	"io"
	"strings"
	"testing"
)

// Exercise both directions independently of the library's round trips.
func TestArchivesAndCompression(t *testing.T) {
	t.Run("cpio", testCPIO)
	env := installed(t)
	listings := guideListings(t, env.libraryGuide("compression/codecs.md"))
	examples := env.write(t, strings.Join(listings, "\n\n"))
	for _, mode := range bothModes {
		env.test(t, examples, len(listings), mode...)
	}
	const name = "α/example.txt"
	const payload = "hello hello hello hello!"
	var input bytes.Buffer
	tw := tar.NewWriter(&input)
	if err := tw.WriteHeader(&tar.Header{Name: name, Size: int64(len(payload)), Mode: 0644, Format: tar.FormatPAX}); err != nil {
		t.Fatal(err)
	}
	if _, err := io.WriteString(tw, payload); err != nil {
		t.Fatal(err)
	}
	if err := tw.Close(); err != nil {
		t.Fatal(err)
	}
	src := env.write(t, `Stream name ←
    options ← ⟨mode: "encode", wire: "native", codec: name, block: 12, limit: 24⟩
    encoder ← (std.compress.Start options).state
    a ← (encoder std.compress.Feed b"hello hello ").step
    b ← (a.state std.compress.Feed b"hello hello!").step
    a.bytes , b.bytes , (std.compress.Finish b.state).bytes
⎕ Main env ⇐
    data ← b"hello hello hello hello!"
    files ← [⊂ ⟨path: "α/example.txt", bytes: data⟩]
    input ← (std.bytes.Unhex env.argv[0]).bytes
    files ≢ (24 std.io.tar.Extract input).entries : 1
    ¬ ("limit" ⍙ 23 std.io.tar.Extract input).exists : 2
    ¬ ("invalid" ⍙ 24 std.io.tar.Extract 512 ↑ input).exists : 3
    ¬ ("invalid" ⍙ 24 std.compress.snappy.DecodeWithin 1u8‿1u8‿0u8).exists : 4
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.io.archive.Create64 files).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.io.tar.Create files).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex std.compress.bzip2.Encode data
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex Stream "deflate"
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex Stream "gzip"
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex Stream "zlib"
    0
`)
	for i, mode := range bothModes {
		exe := env.build(t, src, fmt.Sprintf("containers%d", i), append([]string{"--grant", "argv", "--grant", "stdout"}, mode...)...)
		stdout, stderr := env.invoke(t, exe, "", 0, hex.EncodeToString(input.Bytes()))
		lines := strings.Fields(stdout)
		if stderr != "" || len(lines) != 6 {
			t.Fatalf("got %d streams, stderr %q", len(lines), stderr)
		}
		read := func(index int) *bytes.Reader {
			raw, err := hex.DecodeString(lines[index])
			if err != nil {
				t.Fatal(err)
			}
			return bytes.NewReader(raw)
		}
		check := func(r io.Reader) {
			t.Helper()
			data, err := io.ReadAll(io.LimitReader(r, int64(len(payload)+1)))
			if err != nil || string(data) != payload {
				t.Fatalf("got %q, error %v", data, err)
			}
		}
		raw := read(0)
		zr, err := zip.NewReader(raw, raw.Size())
		if err != nil {
			t.Fatal(err)
		}
		if len(zr.File) != 1 || zr.File[0].Name != name || zr.File[0].ReaderVersion != 45 {
			t.Fatal("unexpected ZIP64 directory")
		}
		f, err := zr.File[0].Open()
		if err != nil {
			t.Fatal(err)
		}
		check(f)
		if err = f.Close(); err != nil {
			t.Fatal(err)
		}
		tr := tar.NewReader(read(1))
		hdr, err := tr.Next()
		if err != nil || hdr.Name != name || hdr.Format != tar.FormatPAX {
			t.Fatalf("tar header %v, error %v", hdr, err)
		}
		check(tr)
		if _, err = tr.Next(); err != io.EOF {
			t.Fatalf("tar end %v", err)
		}
		check(bzip2.NewReader(read(2)))
		deflated := flate.NewReader(read(3))
		gz, err := gzip.NewReader(read(4))
		if err != nil {
			t.Fatal(err)
		}
		zl, err := zlib.NewReader(read(5))
		if err != nil {
			t.Fatal(err)
		}
		for _, reader := range []io.ReadCloser{deflated, gz, zl} {
			check(reader)
			if err := reader.Close(); err != nil {
				t.Fatal(err)
			}
		}
	}
}

// Construct an independent XZ stream with one stored LZMA2 block.
// The bytes before its CRC64 use four-byte alignment. The index
// describes the unpadded size and the footer points back to the index.
func TestXzChecks(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	check := func(b []byte) []byte {
		return binary.LittleEndian.AppendUint32(b, crc32.ChecksumIEEE(b))
	}
	pad := func(b []byte) []byte {
		for len(b)%4 != 0 {
			b = append(b, 0)
		}
		return b
	}
	for _, n := range []int{1, 2, 3, 4, 117, 128, 257} {
		raw := make([]byte, n)
		for j := range raw {
			raw[j] = byte(j*37 + n)
		}
		wire := append([]byte("\xfd7zXZ\x00"), check([]byte{0, 4})...)
		wire = append(wire, check([]byte{2, 0, 33, 1, 0, 0, 0, 0})...)
		wire = append(wire, 1, byte((n-1)>>8), byte(n-1))
		wire = pad(append(append(wire, raw...), 0))
		offset := len(wire)
		wire = binary.LittleEndian.AppendUint64(wire, crc64.Checksum(raw, crc64.MakeTable(crc64.ECMA)))
		index := binary.AppendUvarint([]byte{0, 1}, uint64(12+4+n+8))
		index = pad(binary.AppendUvarint(index, uint64(n)))
		wire = append(wire, check(index)...)
		footer := binary.LittleEndian.AppendUint32(nil, uint32(len(index)/4))
		footer = append(footer, 0, 4)
		wire = binary.LittleEndian.AppendUint32(wire, crc32.ChecksumIEEE(footer))
		wire = append(append(wire, footer...), 'Y', 'Z')
		fmt.Fprintf(&cases, "\n\"CRC64 and alignment for %d uncompressed bytes\" ⊨\n", n)
		fmt.Fprintf(&cases, "    wire ← (std.bytes.Unhex %q).bytes\n", hex.EncodeToString(wire))
		fmt.Fprintf(&cases, "    (std.bytes.Hex (%d std.compress.xz.DecodeWithin wire).bytes) ≡ %q\n", n, hex.EncodeToString(raw))
		fmt.Fprintf(&cases, "    (\"limit\" ⍙ %d std.compress.xz.DecodeWithin wire).exists\n", n-1)
		wire[offset] ^= 0x80
		fmt.Fprintf(&cases, "    (\"invalid\" ⍙ %d std.compress.xz.DecodeWithin (std.bytes.Unhex %q).bytes).exists\n", n, hex.EncodeToString(wire))
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, 7, mode...)
	}
}

// Construct SVR4 newc and crc records independently. The trailer starts on
// the same four-byte boundary as a file, with zero mode and zero payload.
func testCPIO(t *testing.T) {
	env := installed(t)
	type item struct {
		name string
		data []byte
	}
	inputs := []item{{"image/β", bytes.Repeat([]byte{0, 255, 1, 128}, 128)}, {"x", nil}, {"empty.dat", []byte("ab")}}
	archive := func(entries []item, crc, upper bool) []byte {
		var out bytes.Buffer
		align := func() {
			for out.Len()%4 != 0 {
				out.WriteByte(0)
			}
		}
		emit := func(id, mode int, e item) {
			magic := "070701"
			var sum uint32
			if crc {
				magic = "070702"
				for _, b := range e.data {
					sum += uint32(b)
				}
			}
			out.WriteString(magic)
			spec := "%08x"
			if upper {
				spec = "%08X"
			}
			for _, field := range []int{id, mode, 0, 0, 1, 0, len(e.data), 0, 0, 0, 0, len(e.name) + 1, int(sum)} {
				fmt.Fprintf(&out, spec, field)
			}
			out.WriteString(e.name)
			out.WriteByte(0)
			align()
			out.Write(e.data)
			align()
		}
		for i, e := range entries {
			emit(i+1, 0100644, e)
		}
		emit(0, 0, item{name: "TRAILER!!!"})
		return out.Bytes()
	}
	var cases strings.Builder
	fmt.Fprintf(&cases, `data ← (std.bytes.Unhex "%x").bytes
items ← [⊂ ⟨path: "image/β", bytes: data⟩ ⋄ ⊂ ⟨path: "x", bytes: b""⟩ ⋄ ⊂ ⟨path: "empty.dat", bytes: b"ab"⟩]

`, inputs[0].data)
	count := 0
	for _, crc := range []bool{false, true} {
		verb := "Create"
		if crc {
			verb = "CreateCrc"
		}
		want := archive(inputs, crc, false)
		upper := archive(inputs, crc, true)
		fmt.Fprintf(&cases, `"%s emits aligned fields and accepts either case" ⊨
    wire ← (std.bytes.Unhex "%x").bytes
    alternate ← (std.bytes.Unhex "%x").bytes
    (std.io.cpio.%s items).bytes ≡ wire
    (514 std.io.cpio.Extract alternate).entries ≡ items
    (513 std.io.cpio.Extract wire) ≡ ⟨limit: ⟨⟩⟩

`, verb, want, upper, verb)
		count++
		// A punctuation sibling sorts between a file and its would-be
		// directory without delimiter-aware ordering.
		for j, names := range [][]string{{"doc/a", "doc+", "doc"}, {"a", "A+", "A/b"}, {"README", "readme"}} {
			var invalid []item
			for _, name := range names {
				invalid = append(invalid, item{name: name})
			}
			fmt.Fprintf(&cases, "\"%s collision %d\" ⊨\n    (0 std.io.cpio.Extract (std.bytes.Unhex \"%x\").bytes) ≡ ⟨invalid: ⟨⟩⟩\n\n", verb, j, archive(invalid, crc, false))
			count++
		}
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
}
