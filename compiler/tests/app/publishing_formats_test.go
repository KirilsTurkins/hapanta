package app

import (
	"archive/zip"
	"bytes"
	"encoding/asn1"
	"encoding/binary"
	"encoding/hex"
	"encoding/xml"
	"fmt"
	"io"
	"strconv"
	"strings"
	"testing"
)

// Inspect the public writers with independent readers. A matching reader
// and writer can otherwise agree on a broken offset or a missing namespace.
func TestPublishingFormats(t *testing.T) {
	env := installed(t)
	t.Run("wire boundaries", checkFormatBoundaries)
	for _, listing := range guideListings(t, env.libraryGuide("formats/publishing.md")) {
		path := env.write(t, listing)
		for _, mode := range bothModes {
			env.test(t, path, 1, mode...)
		}
	}
	program := source(t, `⎕ Main env ⇐
    lines ← "A & B"‿"<second>"
    book ← ⟨title: "Example", paragraphs: lines, identifier: "urn:example:2", language: "en", modified: "2025-02-01T12:00:00Z"⟩
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.docx.Encode lines).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.pptx.Encode lines).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.odt.Encode lines).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.ods.Encode [lines]).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.odp.Encode lines).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.epub.Encode book).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.pdf.Encode ["test (x)"]).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.asn1.Encode ⟨tag: 2, body: 0u8‿128u8⟩).bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.capnp.Encode b"abcdefgh").bytes
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.WriteLine std.bytes.Hex (std.formats.sbe.Encode ⟨template: 257, schema: 12, version: 2, block: b"A"⟩).bytes
    0
`)
	rejected := env.write(t, `"Reject invalid boundaries at the public interface" ⊨
    (std.formats.sbe.Decode b"") ≡ ⟨invalid: ⟨⟩⟩
    (std.formats.capnp.Encode b"ignored") ≡ ⟨invalid: ⟨⟩⟩
    ("invalid" ⍙ "der" std.formats.asn1.Decode 2u8‿129u8‿1u8‿1u8).exists
    ("malformed" ⍙ std.formats.jsonc.Parse b"[0,/*x*/]").exists
    (std.formats.pdf.Encode ["line\nbreak"]) ≡ ⟨invalid: ⟨⟩⟩
    ("invalid" ⍙ std.formats.dotenv.Parse "BAD-NAME=1").exists
`)
	for _, mode := range bothModes {
		env.test(t, rejected, 1, mode...)
		output := strings.Fields(run(t, append([]string{"run", program, "--grant", "stdout"}, mode...)...))
		if len(output) != 10 {
			t.Fatalf("expected ten streams, got %d", len(output))
		}
		data := make([][]byte, len(output))
		for i, s := range output {
			value, err := hex.DecodeString(s)
			if err != nil {
				t.Fatal(err)
			}
			data[i] = value
		}
		for i, main := range []string{"word/document.xml", "ppt/slides/slide1.xml", "content.xml", "content.xml", "content.xml", "EPUB/chapter.xhtml"} {
			names := checkPublication(t, data[i], main)
			if i == 1 && (!names["ppt/slides/slide2.xml"] || !names["ppt/theme/theme1.xml"] || !names["ppt/slideMasters/slideMaster1.xml"]) {
				t.Fatal("missing presentation parts")
			}
			if i == 5 && (!names["EPUB/nav.xhtml"] || !names["META-INF/container.xml"] || !names["EPUB/book.opf"]) {
				t.Fatal("missing EPUB navigation or manifest")
			}
		}
		checkPDFOffsets(t, data[6])
		var value int
		if rest, err := asn1.Unmarshal(data[7], &value); err != nil || len(rest) != 0 || value != 128 {
			t.Fatalf("DER integer %x", data[7])
		}
		le := binary.LittleEndian
		if p := data[8]; len(p) != 24 || le.Uint32(p) != 0 || le.Uint32(p[4:]) != 2 || le.Uint64(p[8:]) != 1<<32 || string(p[16:]) != "abcdefgh" {
			t.Fatalf("root struct %x", p)
		}
		if p := data[9]; len(p) != 9 || le.Uint16(p) != 1 || le.Uint16(p[2:]) != 257 || le.Uint16(p[4:]) != 12 || le.Uint16(p[6:]) != 2 || p[8] != 'A' {
			t.Fatalf("message header %x", p)
		}
	}
}

func checkPublication(t *testing.T, data []byte, main string) map[string]bool {
	t.Helper()
	r, err := zip.NewReader(bytes.NewReader(data), int64(len(data)))
	if err != nil {
		t.Fatal(err)
	}
	seen := map[string]bool{}
	for i, f := range r.File {
		if seen[f.Name] {
			t.Fatalf("duplicate %q", f.Name)
		}
		seen[f.Name] = true
		in, err := f.Open()
		if err != nil {
			t.Fatal(err)
		}
		body, err := io.ReadAll(in)
		in.Close()
		if err != nil {
			t.Fatal(err)
		}
		if f.Name == "mimetype" {
			offset, err := f.DataOffset()
			if err != nil || i != 0 || f.Method != zip.Store || offset != 38 {
				t.Fatalf("mimetype offset %d, method %d", offset, f.Method)
			}
			if main == "EPUB/chapter.xhtml" && string(body) != "application/epub+zip" {
				t.Fatal("wrong media type")
			}
			continue
		}
		var root struct{ XMLName xml.Name }
		if err := xml.Unmarshal(body, &root); err != nil || root.XMLName.Space == "" {
			t.Fatalf("%s root %v, %v", f.Name, root.XMLName, err)
		}
		if f.Name == main && !bytes.Contains(body, []byte("A &amp; B")) {
			t.Fatalf("literal text lost in %s", main)
		}
	}
	if !seen[main] {
		t.Fatalf("missing %s", main)
	}
	if (main == "content.xml" || main == "EPUB/chapter.xhtml") && !seen["mimetype"] {
		t.Fatal("missing mimetype")
	}
	return seen
}

func checkPDFOffsets(t *testing.T, data []byte) {
	t.Helper()
	doc := string(data)
	_, tail, ok := strings.Cut(doc, "startxref\n")
	fields := strings.Fields(tail)
	if !ok || len(fields) != 2 || fields[1] != "%%EOF" {
		t.Fatal("missing PDF trailer")
	}
	offset, err := strconv.Atoi(fields[0])
	if err != nil || offset < 0 || offset >= len(doc) {
		t.Fatalf("xref offset %d", offset)
	}
	lines := strings.Split(doc[offset:], "\n")
	if len(lines) < 9 || lines[0] != "xref" || lines[1] != "0 6" {
		t.Fatal("invalid cross-reference table")
	}
	for id := 1; id <= 5; id++ {
		row := lines[id+2]
		if len(row) != 19 {
			t.Fatal("wrong xref entry width")
		}
		at, err := strconv.Atoi(row[:10])
		if err != nil || at < 0 || at >= offset || !strings.HasPrefix(doc[at:], fmt.Sprintf("%d 0 obj\n", id)) {
			t.Fatalf("object %d has offset %d", id, at)
		}
	}
}

// Derive the expected bytes without either Hapanta codec. A zero-run
// count excludes the word represented by its tag.
func checkFormatBoundaries(t *testing.T) {
	env := installed(t)
	var cases strings.Builder
	count := 0
	for _, words := range []int{1, 2, 255, 256, 257, 511, 512, 513} {
		var packed []byte
		for left := words; left > 0; left -= 256 {
			packed = append(packed, 0, byte(min(left, 256)-1))
		}
		fmt.Fprintf(&cases, `"Pack %d zero words" ⊨
    input ← [%d] ▽ [0u8]
    expected ← (std.bytes.Unhex "%x").bytes
    expected ≡ (std.formats.capnp.Pack input).bytes
    input ≡ (std.formats.capnp.Unpack expected).bytes

`, words, words*8, packed)
		count++
	}
	for _, size := range []int{0, 1, 256, 65534} {
		var header []byte
		for _, field := range []uint16{uint16(size), 65534, 256, 0} {
			header = binary.LittleEndian.AppendUint16(header, field)
		}
		fmt.Fprintf(&cases, `"SBE block length %d" ⊨
    body ← [%d] ▽ [33u8]
    expected ← ((std.bytes.Unhex "%x").bytes) , body
    record ← ⟨template: 65534, schema: 256, version: 0, block: body⟩
    expected ≡ (std.formats.sbe.Encode record).bytes
    record ≡ (std.formats.sbe.Decode expected).message
    ("invalid" ⍙ std.formats.sbe.Decode ¯1 ↓ expected).exists

`, size, size, header)
		count++
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
}
