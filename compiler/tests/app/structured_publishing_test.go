package app

import (
	"bytes"
	"compress/zlib"
	"encoding/binary"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// Check the resulting file formats independently of the library readers.
func TestStructuredDocuments(t *testing.T) {
	env := installed(t)
	transform := env.write(t, `"Measured paragraphs can be read from an edited Markdown tree" ⊨
    Number x ← std.text.format.Integer ⟨value: x, radix: 10, width: 0⟩
    (Number¨ ⍳ 0) ≡ 0 ↑ [""]
    (Number¨ ¯120‿80‿8420) ≡ "-120"‿"80"‿"8420"
    input ← "Ü\n=\n\n[Chapter][id]\n\n[id]: other.md"
    tree ← (std.formats.markdown.Parse input).document
    label ← std.formats.markdown.Headings tree
    label.slug ≡ ["ü"]
    link ← (std.formats.markdown.Links tree)[0]
    link.href ≡ "other.md"
    target ← text ⊥ (std.text.Scalars input)[link.hrefStart…link.hrefStop]
    target ≡ link.href
    title ← (⊃ tree.blocks[0]) ∪ ⟨title: "Missing"⟩
    changed ← ⟨blocks: ([⊂ title] , 1 ↓ tree.blocks)⟩
    (std.formats.markdown.Write changed).source ≡ "Missing\n=\n\n[Chapter][id]\n\n[id]: other.md"
    run ← ⊂ ⟨text: "aa bb", advances: 3‿3‿1‿5‿5, height: 7⟩
    m ← (std.text.layout.Measure [run]).measured
    (m std.text.layout.Wrap ⟨width: 9⟩).tooWide.at = 3
    rows ← (m std.text.layout.Wrap ⟨width: 10⟩).lines
    rows.width ≡ 6‿10
    parts ← {⊂ ⟨height: ⍵⟩}¨ rows.height
    page ← std.graphics.layout.Paginate ⟨height: 7, blocks: parts⟩
    page.pages.starts ≡ 0‿1
    (std.graphics.layout.Paginate ⟨height: 6, blocks: parts⟩).tooTall = 0
    (std.array.Concat (⊂ 6‿7)‿(⊂ [8])) ≡ 6‿7‿8
    (⟨⟩ std.io.path.Resolve "one/../..") ≡ ⟨outside: 7⟩
`)
	for _, mode := range bothModes {
		env.test(t, transform, 1, mode...)
	}

	t.Run("embedded TrueType", func(t *testing.T) {
		var font []byte
		for _, name := range []string{"DejaVuSans.ttf", "arial.ttf"} {
			data, err := os.ReadFile(filepath.Join(os.Getenv("SystemRoot"), "Fonts", name))
			if os.IsNotExist(err) {
				continue
			}
			if err != nil {
				t.Fatal(err)
			}
			font = data
			break
		}
		if len(font) == 0 {
			t.Skip("no installed DejaVu Sans or Arial face")
		}
		var previous, original []byte
		for i, mode := range bothModes {
			dir := t.TempDir()
			if err := os.WriteFile(filepath.Join(dir, "face.ttf"), font, 0600); err != nil {
				t.Fatal(err)
			}
			options := append([]string{"--force", "--grant", "files=manage:" + dir}, mode...)
			for _, fixture := range []string{"media/fontsubset", "formats/documents"} {
				exe := env.build(t, "library/tests/fixtures/"+fixture+".hap", fmt.Sprintf("%s%d", filepath.Base(fixture), i), options...)
				env.success(t, exe, "", "")
			}
			subset := read(t, filepath.Join(dir, "subset.ttf"))
			checkTrueTypeSubset(t, subset)
			data := read(t, filepath.Join(dir, "book.pdf"))
			if i > 0 && !bytes.Equal(previous, data) {
				t.Fatal("reference and optimized document bytes differ")
			}
			previous = data
			checkStructuredPDF(t, data)
			full := read(t, filepath.Join(dir, "full.pdf"))
			if i > 0 && !bytes.Equal(original, full) {
				t.Fatal("reference and optimized full-font documents differ")
			}
			original = full
			length := []byte(fmt.Sprintf("/Length1 %d", len(font)))
			if bytes.Count(full, font) != 1 || !bytes.Contains(full, length) ||
				bytes.Contains(full, []byte("/FlateDecode")) || !bytes.Contains(full, []byte("beginbfchar")) {
				t.Fatal("expected one intact font program and uncompressed character map")
			}
		}
	})
}

// The checkSumAdjustment word is zero for the directory checksum, but
// included in the independent checksum of the entire font program.
func checkTrueTypeSubset(t *testing.T, data []byte) {
	t.Helper()
	sum := func(b []byte) uint32 {
		var v uint32
		for len(b) >= 4 {
			v += binary.BigEndian.Uint32(b)
			b = b[4:]
		}
		return v
	}
	if len(data) < 12 || len(data)%4 != 0 || sum(data) != 0xb1b0afba {
		t.Fatal("invalid subset checksum or padding")
	}
	count := int(binary.BigEndian.Uint16(data[4:]))
	if count < 7 || 12+16*count > len(data) {
		t.Fatal("invalid font directory")
	}
	last := ""
	for j := 0; j < count; j++ {
		p := data[12+16*j:]
		tag := string(p[:4])
		value := binary.BigEndian.Uint32(p[4:])
		start := int(binary.BigEndian.Uint32(p[8:]))
		length := int(binary.BigEndian.Uint32(p[12:]))
		end := start + (length+3)&^3
		if tag <= last || start%4 != 0 || end > len(data) || start < 12+16*count {
			t.Fatalf("bad entry %s %d %d", tag, start, end)
		}
		last = tag
		got := sum(data[start:end])
		if tag == "head" {
			if length < 54 {
				t.Fatal("short head table")
			}
			got -= binary.BigEndian.Uint32(data[start+8:])
		}
		if value != got {
			t.Fatalf("%s checksum %08x, got %08x", tag, value, got)
		}
	}
}

func checkStructuredPDF(t *testing.T, data []byte) {
	t.Helper()
	s := string(data)
	for _, token := range []string{"%PDF-1.7", "/Count 2 /Kids", "/MediaBox [0 0 360 300]", "/Subtype /Image", "/Dest /next", "/S /URI", "/Dest /last", "/ToUnicode ", "/CIDToGIDMap ", "/Title <FEFF00480065006c006c006f002003bb>", "/Keywords <FEFF"} {
		if !strings.Contains(s, token) {
			t.Fatalf("document missing %q", token)
		}
	}
	last := strings.LastIndex(s, "startxref\n")
	if last < 0 || !strings.HasSuffix(s, "\n%%EOF\n") {
		t.Fatal("no trailer")
	}
	ref, err := strconv.Atoi(strings.TrimSuffix(s[last+len("startxref\n"):], "\n%%EOF\n"))
	if err != nil || ref < 0 || ref >= last {
		t.Fatalf("bad startxref %d", ref)
	}
	rows := strings.Split(s[ref:last], "\n")
	var count int
	if len(rows) < 3 || rows[0] != "xref" || rows[2] != "0000000000 65535 f " {
		t.Fatal("bad xref")
	}
	if _, err := fmt.Sscanf(rows[1], "0 %d", &count); err != nil || count < 10 || len(rows) <= count+2 || rows[count+2] != "trailer" {
		t.Fatal("bad object count")
	}
	streams := 0
	var commands strings.Builder
	var program, image bool
	for i := 1; i < count; i++ {
		row := rows[i+2]
		if len(row) != 19 || row[10:] != " 00000 n " {
			t.Fatalf("bad xref row %d", i)
		}
		offset, err := strconv.Atoi(row[:10])
		if err != nil || offset <= 0 || offset >= ref || !strings.HasPrefix(s[offset:], fmt.Sprintf("%d 0 obj\n", i)) {
			t.Fatalf("bad offset for object %d", i)
		}
		obj, _, ok := strings.Cut(s[offset:], "\nendobj\n")
		if !ok {
			t.Fatalf("bad object %d", i)
		}
		header, payload, ok := strings.Cut(obj, "\nstream\n")
		if !ok {
			continue
		}
		streams++
		_, value, ok := strings.Cut(header, "/Length ")
		var length int
		if _, err := fmt.Sscanf(value, "%d", &length); !ok || err != nil || length < 0 || length >= len(payload) || payload[length:] != "\nendstream" || !strings.Contains(header, "/Filter /FlateDecode") {
			t.Fatalf("bad stream header or length in %d", i)
		}
		r, err := zlib.NewReader(strings.NewReader(payload[:length]))
		if err != nil {
			t.Fatal(err)
		}
		raw, err := io.ReadAll(r)
		r.Close()
		if err != nil {
			t.Fatal(err)
		}
		switch {
		case strings.Contains(header, "/Length1 "):
			checkTrueTypeSubset(t, raw)
			program = true
		case strings.Contains(header, "/Subtype /Image"):
			image = bytes.Equal(raw, []byte{255, 80, 0, 0, 160, 200})
		default:
			commands.Write(raw)
		}
	}
	if !program || !image || streams != 6 {
		t.Fatalf("unexpected resource streams %d, font=%v image=%v", streams, program, image)
	}
	for _, token := range []string{"beginbfchar", "<03bb>", "<00e9>", "/Im0 Do", " re f", " l S", " c ", " h B", " Tf ", " Tj "} {
		if !strings.Contains(commands.String(), token) {
			t.Fatalf("missing content %q", token)
		}
	}
}
