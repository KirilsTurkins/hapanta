package app

import (
	"bytes"
	"debug/elf"
	"debug/pe"
	"encoding/binary"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Read only local, compiler-produced PE data. Confirm the adapter is given
// an executable entry with real parameter metadata and a bounded code
// section. A trace line alone would not prove offline machine-code emission.
func checkDeviceModules(t *testing.T, path, target string, want map[uint32]int) map[uint32]int {
	t.Helper()
	exe, err := pe.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer exe.Close()
	le := binary.LittleEndian
	entries := map[uint32]int{}
	for _, section := range exe.Sections {
		if section.Characteristics&pe.IMAGE_SCN_CNT_INITIALIZED_DATA == 0 || section.Characteristics&pe.IMAGE_SCN_MEM_WRITE != 0 {
			continue
		}
		data, err := section.Data()
		if err != nil {
			t.Fatal(err)
		}
		prefix := []byte{0x7f, 'E', 'L', 'F', 2, 1, 1}
		for {
			i := bytes.Index(data, prefix)
			if i < 0 {
				break
			}
			if i < 40 || len(data)-i < 64 {
				t.Fatal("truncated device module")
			}
			h := data[i-40 : i]
			n, arity := int(le.Uint32(h[12:])), le.Uint32(h[20:])
			if le.Uint32(h) != 0x04475048 || n < 64 || n > 65536 || n > len(data)-i || arity < 1 || arity > 8 || h[32] == 0 || h[32] > 32 || h[33] == 0 || h[34] == 0 || h[35] == 0 {
				t.Fatalf("invalid GPU descriptor: %x", h)
			}
			module := bytes.Clone(data[i : i+n])
			switch {
			case target == "NVIDIA sm_75" && le.Uint32(h[4:]) == 75:
				checkTuring(t, module, arity)
			case target == "Intel Xe-LP" && le.Uint32(h[4:]) == 0x10009a60:
				checkXe(t, module, arity)
			default:
				t.Fatalf("unexpected embedded device for %q: %x", target, h)
			}
			entries[arity]++
			data = data[i+n:]
		}
	}
	for arity, expected := range want {
		if entries[arity] != expected {
			t.Fatalf("expected %v embedded kernels, found %v", want, entries)
		}
	}
	return entries
}

func checkTuring(t *testing.T, module []byte, arity uint32) {
	t.Helper()
	le := binary.LittleEndian
	if module[7] != 0x33 || le.Uint16(module[16:]) != uint16(elf.ET_EXEC) || le.Uint16(module[18:]) != 190 ||
		le.Uint32(module[20:]) != 128 || le.Uint32(module[48:]) != 75<<16|0x500|75 {
		t.Fatal("wrong CUBIN architecture or ABI")
	}
	// debug/elf recognizes only EV_CURRENT. Normalize this field
	// in a private copy after checking CUDA's version above.
	le.PutUint32(module[20:], uint32(elf.EV_CURRENT))
	bin, err := elf.NewFile(bytes.NewReader(module))
	if err != nil {
		t.Fatal(err)
	}
	text := bin.Section(".text.hap_map")
	meta := bin.Section(".nv.info.hap_map")
	bank := bin.Section(".nv.constant0.hap_map")
	paramBytes := uint64(20)
	if arity > 1 {
		paramBytes = 8*uint64(arity+1) + 4*uint64(1+arity)
	}
	if arity > 4 || text == nil || text.Info>>24 < 6+2*arity || text.Info>>24 > 14 || text.Size < 128 || text.Size%128 != 0 || text.Offset%128 != 0 || text.Flags&elf.SHF_EXECINSTR == 0 ||
		meta == nil || bank == nil || bank.Size != 0x160+paramBytes {
		t.Fatal("unexpected code alignment or kernel parameter bank")
	}
	code, err := text.Data()
	if err != nil || le.Uint16(code[5*16:]) != 0x094d {
		t.Fatal("missing predicated exit before memory access")
	}
	syms, err := bin.Symbols()
	if err != nil || len(syms) != 3 || syms[2].Name != "hap_map" || syms[2].Size != text.Size {
		t.Fatalf("wrong kernel export: %v %v", syms, err)
	}
	bin.Close()
}

func checkXe(t *testing.T, module []byte, arity uint32) {
	t.Helper()
	bin, err := elf.NewFile(bytes.NewReader(module))
	if err != nil {
		t.Fatal(err)
	}
	defer bin.Close()
	if bin.Type != elf.ET_REL || bin.Machine != 205 || bin.Section(".spv") != nil || bin.Section(".note.intelgt.compat") == nil {
		t.Fatal("wrong native Intel code format or unexpected intermediate code")
	}
	text := bin.Section(".text.hap_map")
	info := bin.Section(".ze_info")
	if text == nil || text.Size < 128 || text.Size%64 != 0 || text.Flags&elf.SHF_EXECINSTR == 0 || info == nil {
		t.Fatal("missing EU instruction section or binding metadata")
	}
	metadata, err := info.Data()
	if err != nil || bytes.Count(metadata, []byte("arg_type: arg_bypointer")) != int(arity)+1 || !bytes.Contains(metadata, []byte("simd_size: 8")) {
		t.Fatal("unexpected surface count or SIMD width")
	}
}

func TestDeviceImage(t *testing.T) {
	dir := t.TempDir()
	src := save(t, filepath.Join(dir, "main.hap"), `
▦ Complement x ← ¬∵ x
▦ a Mix b ← a ⊻∵ b
⎕ Main env ⇐
    copies ← 349569‿349569‿349569
    a ← copies ▽ 3u8‿117u8‿255u8
    b ← 255u8 Mix a
    b ≢ copies ▽ 252u8‿138u8‿0u8 : ⟨status: 1, diagnostic: "bad scalar extension"⟩
    a ≢ Complement b : ⟨status: 1, diagnostic: "bad tail"⟩
    check ← a Mix b
    check ≢ copies ▽ 255u8‿255u8‿255u8 : ⟨status: 1, diagnostic: "bad pair"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(dir, "Large.hir")
	exe := filepath.Join(dir, "Host.exe")
	fallback := filepath.Join(dir, "HostOnly.exe")
	run(t, "pack", src, "--require", "argv", "-o", hir)
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	masked := command{env: []string{"HAPANTA_GPU=off"}}
	build := []string{"build", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "-o"}
	masked.execute(t, tool(t), append(build, fallback)...)
	run(t, append(build, exe)...)
	for _, p := range []string{src, hir} {
		if err := os.Remove(p); err != nil {
			t.Fatal(err)
		}
	}
	checkDeviceModules(t, fallback, "", nil)
	reference := masked.execute(t, fallback, "done")
	requireText(t, string(reference.stdout), "done")
	requireText(t, string(reference.stderr), "CPU fallback")
	result := command{}.execute(t, exe, "done")
	if !bytes.Equal(reference.stdout, result.stdout) {
		t.Fatal("different result from CPU")
	}
	if deviceName(plan) != "" {
		checkDeviceModules(t, exe, deviceName(plan), map[uint32]int{1: 3, 2: 3})
		if strings.Count(string(result.stderr), deviceName(plan)+" executed lanes=1048707") != 3 {
			t.Fatalf("expected three native multi-chunk results: %.1200s", result.stderr)
		}
		t.Log(strings.TrimSpace(string(result.stderr)))
	} else {
		checkDeviceModules(t, exe, "", nil)
		requireText(t, string(result.stderr), "CPU fallback")
	}
}
