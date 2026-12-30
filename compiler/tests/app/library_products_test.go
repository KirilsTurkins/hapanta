package app

import (
	"bytes"
	"crypto/sha256"
	"debug/elf"
	"debug/macho"
	"debug/pe"
	"encoding/binary"
	"runtime"
	"testing"
)

// Use the decoded instruction bytes and relocation records. Source paths
// and per-install metadata are outside both, and can affect file offsets.
func libraryCode(t *testing.T, data []byte, object bool) (code, fixups []byte) {
	t.Helper()
	readSection := func(b []byte, err error) []byte {
		t.Helper()
		if err != nil || len(b) == 0 {
			t.Fatalf("missing code or relocations: %v", err)
		}
		return b
	}
	records := func(relocations any) []byte {
		t.Helper()
		var b bytes.Buffer
		if err := binary.Write(&b, binary.LittleEndian, relocations); err != nil {
			t.Fatal(err)
		}
		return b.Bytes()
	}
	input := bytes.NewReader(data)
	switch runtime.GOOS {
	case "linux":
		f, err := elf.NewFile(input)
		if err != nil {
			t.Fatal(err)
		}
		text := f.Section(".text")
		if text == nil {
			t.Fatal("missing ELF .text")
		}
		code = readSection(text.Data())
		if object {
			rel := f.Section(".rela.text")
			if rel == nil || rel.Entsize != 24 || rel.Size%rel.Entsize != 0 {
				t.Fatal("missing or malformed ELF .rela.text")
			}
			fixups = readSection(rel.Data())
		}
	case "darwin":
		f, err := macho.NewFile(input)
		if err != nil {
			t.Fatal(err)
		}
		text := f.Section("__text")
		if text == nil {
			t.Fatal("missing Mach-O __text")
		}
		code = readSection(text.Data())
		if object {
			fixups = records(text.Relocs)
		}
	case "windows":
		f, err := pe.NewFile(input)
		if err != nil {
			t.Fatal(err)
		}
		text := f.Section(".text")
		if text == nil {
			t.Fatal("missing COFF .text")
		}
		code = readSection(text.Data())
		if object {
			fixups = records(text.Relocs)
		}
	default:
		t.Fatalf("unknown image format for %s", runtime.GOOS)
	}
	if object && len(fixups) == 0 {
		t.Fatal("no code relocations")
	}
	return
}

func compareLibraryCode(t *testing.T, first, second []byte, object bool) {
	t.Helper()
	a, r := libraryCode(t, first, object)
	b, s := libraryCode(t, second, object)
	if !bytes.Equal(a, b) {
		t.Fatalf("native instructions differ: %x / %x", sha256.Sum256(a), sha256.Sum256(b))
	}
	if !bytes.Equal(r, s) {
		t.Fatalf("code relocations differ: %x / %x", sha256.Sum256(r), sha256.Sum256(s))
	}
	t.Logf("identical native instructions (%d bytes) and fixups (%d bytes)", len(a), len(r))
}
