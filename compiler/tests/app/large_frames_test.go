package app

import (
	"bytes"
	"debug/pe"
	"encoding/binary"
	"fmt"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func TestLargeFrames(t *testing.T) {
	t.Run("probe", testStackProbe)
	t.Run("text", testTextLiterals)
}

func testStackProbe(t *testing.T) {
	const n = 1377
	var sourceCode strings.Builder
	sourceCode.WriteString(`Make bias ←
    left Wide right ←
`)
	values := make([]string, n)
	for i := range values {
		values[i] = "v" + strconv.Itoa(i)
		fmt.Fprintf(&sourceCode, "        %s ← bias + left + %d\n", values[i], i)
	}
	sourceCode.WriteString(`        right ≡ "fault" : left ÷ 0
        data ← ` + strings.Join(values, "‿") + `
        +/ data
    Wide
⎕ Main env ⇐
    Wide ← Make 31
    show ← ⎕ std.io.console.Print 2 Wide env.argv[0]
    0
`)
	app := source(t, sourceCode.String())
	var failures []string
	for _, mode := range bothModes {
		dir := t.TempDir()
		obj, exe := filepath.Join(dir, "main.obj"), filepath.Join(dir, "main.exe")
		run(t, append([]string{"build", app, "-o", exe, "--object", obj, "--grant", "argv"}, mode...)...)
		checkProbe(t, obj, n*8)
		checkLines(t, execute(t, false, exe, "ok"), []string{strconv.Itoa(n*33 + n*(n-1)/2)})
		failure := execute(t, true, exe, "fault")
		requireText(t, failure, "division by zero")
		failures = append(failures, failure)
	}
	if failures[0] != failures[1] {
		t.Fatalf("different sites across stack probes: %q", failures)
	}
	// The static CRT probe is outside the runtime archive. Verify that
	// bundle includes it even without the developer's link libraries.
	dir := t.TempDir()
	hir, bundle := filepath.Join(dir, "Probe.hir"), filepath.Join(dir, "Probe.exe")
	run(t, "pack", app, "-o", hir, "--require", "argv")
	run(t, "bundle", hir, "-o", bundle, "--allow-unsigned")
	// The distributed Probe.exe stays immutable. Give its native
	// generation a separate root, even though it shares the file name.
	root := t.TempDir()
	before := read(t, bundle)
	execute(t, false, bundle, "--hapanta", "prepare", "--quiet", "--allow-unsigned", "--root", root, "--grant", "argv")
	if !bytes.Equal(before, read(t, bundle)) {
		t.Fatal("preparation changed the distributed launcher")
	}
	native := filepath.Join(root, "Probe.exe")
	checkLines(t, execute(t, false, native, "ok"), []string{strconv.Itoa(n*33 + n*(n-1)/2)})
	requireText(t, execute(t, true, native, "fault"), "division by zero", "site-")
}

func checkProbe(t *testing.T, obj string, minimum uint32) {
	t.Helper()
	f, err := pe.Open(obj)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	section := f.Section(".text")
	code, err := section.Data()
	if err != nil {
		t.Fatal(err)
	}
	info, err := f.Section(".xdata").Data()
	if err != nil {
		t.Fatal(err)
	}
	for _, r := range section.Relocs {
		name, err := f.COFFSymbols[r.SymbolTableIndex].FullName(f.StringTable)
		if err != nil {
			t.Fatal(err)
		}
		if name != "__chkstk" {
			continue
		}
		pos := int(r.VirtualAddress)
		if pos < 6 || pos+7 > len(code) || code[pos-6] != 0xb8 || code[pos-1] != 0xe8 || !bytes.Equal(code[pos+4:pos+7], []byte{0x48, 0x29, 0xc4}) {
			t.Fatal("incorrect x64 probe sequence")
		}
		size := binary.LittleEndian.Uint32(code[pos-5:])
		if size < minimum || size%16 != 8 {
			t.Fatalf("unexpected allocation %d", size)
		}
		unwind := []byte{1, 13, 2, 0, 13, 1, byte(size / 8), byte(size / 2048)}
		if !bytes.Contains(info, unwind) {
			t.Fatalf("unwind data does not describe the %d byte frame", size)
		}
		return
	}
	t.Fatal("missing probe relocation")
}

func testTextLiterals(t *testing.T) {
	words := make([]string, 1700)
	for i := range words {
		words[i] = strconv.Quote(fmt.Sprintf("word 😀.%d λ Ä\t", i))
	}
	app := source(t, `terms ← `+strings.Join(words, "‿")+`
matrix ← [["" ⋄ "λ"] ⋄ ["🙂" ⋄ "a\nb"]]
chars ← 'a'‿'β'‿'🙂'
"Length-delimited UTF-8 literal cells" ⊨
    (∷ terms) ≡ text[1700]
    terms[0] ≡ `+words[0]+`
    terms[1059] ≡ `+words[1059]+`
    terms[¯1] ≡ `+words[1699]+`
    (∷ matrix) ≡ text[2,2]
    matrix[0][0] ≡ ""
    matrix[1][1] ≡ "a\nb"
    matrix[1][0] ≡ "🙂"
    (∷ chars) ≡ char[3]
    chars[0] ≡ 'a'
    chars[2] ≡ '🙂'
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	if n := strings.Count(ir, "hp_array_literal "); n < 3 {
		t.Fatalf("packed %d literal arrays", n)
	}
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "1 passed")
	}
}
