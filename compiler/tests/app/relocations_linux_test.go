package app

import (
	"debug/elf"
	"encoding/binary"
	"strings"
	"testing"
)

// Use the same logical imports as the portable standard edition. The
// native destinations must be ordinary PC-relative Linux provider calls.
func nativeReferences(t *testing.T, path string) (imports []string, calls map[string]int) {
	t.Helper()
	calls = map[string]int{}
	f := nativeELF(t, path, elf.ET_REL)
	syms, e := f.Symbols()
	if e != nil {
		t.Fatal(e)
	}
	for _, sym := range syms {
		if strings.HasPrefix(sym.Name, "__imp_") {
			t.Fatalf("Windows import in ELF output %q", sym.Name)
		}
	}
	section, rel := f.Section(".text"), f.Section(".rela.text")
	if section == nil || rel == nil || rel.Entsize != 24 || rel.Size%24 != 0 {
		t.Fatal("missing or malformed ELF code relocations")
	}
	code, e := section.Data()
	if e != nil {
		t.Fatal(e)
	}
	data, e := rel.Data()
	if e != nil {
		t.Fatal(e)
	}
	for len(data) > 0 {
		off := binary.LittleEndian.Uint64(data)
		info := binary.LittleEndian.Uint64(data[8:])
		index := elf.R_SYM64(info)
		if index == 0 || uint64(index) > uint64(len(syms)) || off == 0 || off > uint64(len(code)) || uint64(len(code))-off < 4 || elf.R_X86_64(elf.R_TYPE64(info)) != elf.R_X86_64_PC32 {
			t.Fatalf("invalid ELF code relocation at %d", off)
		}
		sym := syms[index-1]
		if strings.HasPrefix(sym.Name, "hp_posix_") {
			op, ok := posixImports[sym.Name]
			if !ok || sym.Section != elf.SHN_UNDEF || code[off-1] != 0xe9 || int64(binary.LittleEndian.Uint64(data[16:])) != -4 {
				t.Fatalf("invalid Linux import %s", sym.Name)
			}
			imports = append(imports, op)
		}
		if code[off-1] == 0xe8 {
			calls[sym.Name]++
		}
		data = data[24:]
	}
	return imports, calls
}
