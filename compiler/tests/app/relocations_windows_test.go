package app

import (
	"debug/pe"
	"strings"
	"syscall"
	"testing"
)

func nativeReferences(t *testing.T, path string) (imports []string, calls map[string]int) {
	t.Helper()
	calls = map[string]int{}
	f, err := pe.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	if f.Machine != pe.IMAGE_FILE_MACHINE_AMD64 {
		t.Fatalf("unexpected COFF machine %x", f.Machine)
	}
	for _, section := range f.Sections {
		var code []byte
		if section.Name == ".text" {
			code, err = section.Data()
			if err != nil {
				t.Fatal(err)
			}
		}
		for _, relocation := range section.Relocs {
			if int(relocation.SymbolTableIndex) >= len(f.COFFSymbols) {
				t.Fatal("relocation outside symbol table")
			}
			symbol := f.COFFSymbols[relocation.SymbolTableIndex]
			name, err := symbol.FullName(f.StringTable)
			if err != nil {
				t.Fatal(err)
			}
			if strings.HasPrefix(name, "__imp_") {
				if symbol.SectionNumber != 0 || section.Name != ".text" || relocation.Type != 4 {
					t.Fatalf("invalid Win64 import %s from %s", name, section.Name)
				}
				imports = append(imports, strings.TrimPrefix(name, "__imp_"))
			}
			if code != nil && relocation.Type == 4 && relocation.VirtualAddress > 0 && int(relocation.VirtualAddress)+4 <= len(code) && code[relocation.VirtualAddress-1] == 0xe8 {
				calls[name]++
			}
		}
	}
	return imports, calls
}

func checkReplacementTarget(t *testing.T, exe, target string) {
	t.Helper()
	// Keep the destination open without delete sharing. A publication
	// failure must retain the old bytes and dispose of the stage.
	name, err := syscall.UTF16PtrFromString(target)
	if err != nil {
		t.Fatal(err)
	}
	handle, err := syscall.CreateFile(name, syscall.GENERIC_READ, syscall.FILE_SHARE_READ|syscall.FILE_SHARE_WRITE, nil, syscall.OPEN_EXISTING, 0, 0)
	if err != nil {
		t.Fatal(err)
	}
	func() {
		defer syscall.CloseHandle(handle)
		if reply := strings.TrimSpace(execute(t, false, exe, "publish")); reply != "⟨replaceFailed: unavailable⟩" {
			t.Errorf("locked destination: %s", reply)
		}
	}()
}
