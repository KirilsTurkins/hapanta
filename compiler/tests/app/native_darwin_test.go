package app

import (
	"bytes"
	"debug/macho"
	"encoding/binary"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

func nativeMachO(t *testing.T, path string, kind macho.Type) *macho.File {
	t.Helper()
	image, err := macho.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { image.Close() })
	cpu := macho.CpuAmd64
	if runtime.GOARCH == "arm64" {
		cpu = macho.CpuArm64
	}
	if image.Cpu != cpu || image.Type != kind || image.Magic != macho.Magic64 || image.ByteOrder != binary.LittleEndian {
		t.Fatalf("unexpected native Mach-O header: %+v", image.FileHeader)
	}
	if image.Section("__text") == nil || image.Symtab == nil {
		t.Fatal("missing code or symbols")
	}
	if kind == macho.TypeExec && image.Flags&macho.FlagPIE == 0 {
		t.Fatal("expected a position-independent application")
	}
	return image
}

func nativeReferences(t *testing.T, path string) (imports []string, calls map[string]int) {
	t.Helper()
	f := nativeMachO(t, path, macho.TypeObj)
	calls = map[string]int{}
	sec := f.Section("__text")
	code, err := sec.Data()
	if err != nil {
		t.Fatal(err)
	}
	for _, rel := range sec.Relocs {
		if !rel.Extern || rel.Len != 2 || uint64(rel.Addr)+4 > uint64(len(code)) || int(rel.Value) >= len(f.Symtab.Syms) {
			t.Fatalf("malformed Mach-O reference at %d", rel.Addr)
		}
		sym := f.Symtab.Syms[rel.Value]
		name := strings.TrimPrefix(sym.Name, "_")
		if strings.HasPrefix(name, "__imp_") {
			t.Fatalf("unexpected Windows import %s", name)
		}
		call, tail := false, false
		if runtime.GOARCH == "arm64" {
			if rel.Type == uint8(macho.ARM64_RELOC_BRANCH26) {
				op := binary.LittleEndian.Uint32(code[rel.Addr:]) >> 26
				call, tail = op == 0x25, op == 5
			}
		} else if rel.Type == uint8(macho.X86_64_RELOC_BRANCH) && rel.Addr > 0 {
			call, tail = code[rel.Addr-1] == 0xe8, code[rel.Addr-1] == 0xe9
		}
		if strings.HasPrefix(name, "hp_posix_") {
			logical, ok := posixImports[name]
			if !ok || !tail || !rel.Pcrel || sym.Sect != 0 {
				t.Fatalf("invalid macOS adapter %q", name)
			}
			imports = append(imports, logical)
		}
		if call {
			calls[name]++
		}
	}
	return imports, calls
}

func TestDarwinNative(t *testing.T) {
	env := installed(t)
	arch, tag := "x86-64", "x64"
	if runtime.GOARCH == "arm64" {
		arch, tag = "arm64", "arm64"
	}
	requireText(t, env.compiler(t, "--version"), "macos-"+tag+" Mach-O")
	host := env.compiler(t, "host")
	requireText(t, host, "Eligible logical CPUs", "Page bytes")
	if runtime.GOARCH == "arm64" {
		requireText(t, host, "NEON=1")
	} else {
		requireText(t, host, "AVX2=")
	}
	dir := directory(t, env.work, "invoice λ $(false)")
	app := filepath.Join(dir, "main")
	obj := app + ".o"
	src := env.write(t, "Double n ⇐ n + n\n⎕ std.io.console.Print Double +/ 10‿11\n")
	plan := env.compiler(t, "build", src, "--verbose", "--object", obj, "-o", app)
	requireText(t, plan, "macOS "+arch+" Mach-O", "Local machine only")
	f := nativeMachO(t, obj, macho.TypeObj)
	if f.Section("__compact_unwind") == nil || f.Section("__const") == nil || len(f.Section("__text").Relocs) == 0 {
		t.Fatal("expected traced calls, immutable data and unwind entries")
	}
	if runtime.GOARCH == "amd64" {
		if f.Section("__eh_frame") == nil {
			t.Fatal("missing x64 DWARF frames")
		}
		table, err := f.Section("__compact_unwind").Data()
		if err != nil || len(table)%32 != 0 {
			t.Fatalf("malformed compact unwind records: %v", err)
		}
		small := false
		for len(table) != 0 {
			encoding := binary.LittleEndian.Uint32(table[12:])
			small = small || (encoding>>24 == 2 && encoding&0x00ff0000 != 0)
			table = table[32:]
		}
		if !small {
			t.Fatal("missing Intel compact stack adjustment")
		}
	}
	defs := map[string]bool{}
	for _, sym := range f.Symtab.Syms {
		if sym.Sect != 0 && sym.Type&1 == 1 {
			defs[sym.Name] = true
		}
	}
	if !defs["_hapanta_entry"] || !defs["_hapanta_requirements"] {
		t.Fatal("missing program or admission entry")
	}
	nativeMachO(t, app, macho.TypeExec)
	env.success(t, app, "", "42")
	original := read(t, app)
	requireText(t, reject(t, "build", src, "-o", app), "exists")
	reject(t, "build", src, "--generic", "-o", app)
	reject(t, "build", src, "--force", "-o", src)
	bad := env.write(t, "Broken n ⇐ undefined\n")
	reject(t, "build", bad, "--force", "-o", app)
	if !bytes.Equal(original, read(t, app)) {
		t.Fatal("failed build changed existing output")
	}
	standalone := filepath.Join(t.TempDir(), "standalone")
	if err := os.WriteFile(standalone, original, 0700); err != nil {
		t.Fatal(err)
	}
	env.success(t, standalone, "", "42")
}

func TestDarwinEmbedding(t *testing.T) {
	env := installed(t)
	base := filepath.Join(env.root, "compiler", "tests", "machine", "embedding")
	for _, mode := range []string{"host", "scalar"} {
		t.Run(mode, func(t *testing.T) {
			exe := filepath.Join(env.work, mode)
			obj := exe + ".o"
			args := []string{"kernels", filepath.Join(base, "geometry.hap"), "-o", obj, "--verbose"}
			if mode == "scalar" {
				args = append(args, "--scalar", "--no-opt")
			}
			plan := env.compiler(t, args...)
			if runtime.GOARCH == "arm64" {
				if mode == "host" {
					requireText(t, plan, "generated NEON kernels=5", "f32 map NEON lanes=4", "f64 map NEON lanes=2",
						"f32 moving sum NEON lanes=4", "f64 moving sum NEON lanes=2")
				} else {
					requireText(t, plan, "generated NEON kernels=0", "f32 map scalar lanes=1", "f64 map scalar lanes=1")
					requireText(t, plan, "f32 moving sum scalar lanes=1", "f64 moving sum scalar lanes=1")
					excludeText(t, plan, "map NEON", "sum NEON")
				}
			}
			nativeMachO(t, obj, macho.TypeObj)
			execute(t, false, "/usr/bin/c++", "-std=c++20", "-O2", "-I"+filepath.Join(env.root, "include"),
				filepath.Join(base, "host.cpp"), obj, "-o", exe)
			env.success(t, exe, "", "5\n13\n17\nOverflow at index 1")
		})
	}
}

func TestDarwinPrograms(t *testing.T) {
	// Each program contains its own result assertions. Instruction-level
	// expectations for the x64 optimization passes live in TestPrograms.
	env := installed(t)
	for _, app := range applications {
		t.Run(app.path, func(t *testing.T) {
			plan := env.test(t, app.path, app.assertions)
			switch app.path {
			case "compiler/tests/regression/windows.hap":
				requireText(t, plan, "f32 dynamic moving sum NEON", "f64 dynamic moving sum NEON")
			case "compiler/tests/regression/broadcast.hap":
				// A reduction without a specialized ARM loop must not
				// disable independent vector maps or scalar normalization.
				requireText(t, plan, "f32 map NEON lanes=4")
				excludeText(t, plan, "ARM64 ordinary calls")
			}
		})
	}
}

func TestDarwinMarkedComputation(t *testing.T) {
	env := installed(t)
	requireText(t, env.test(t, "compiler/tests/regression/device.hap", 1), "CPU fallback")
}
