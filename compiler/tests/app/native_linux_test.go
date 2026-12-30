package app

import (
	"bytes"
	"debug/elf"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
)

func nativeELF(t *testing.T, path string, kind elf.Type) *elf.File {
	t.Helper()
	f, err := elf.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { f.Close() })
	if f.Type != kind || f.Class != elf.ELFCLASS64 || f.Machine != elf.EM_X86_64 || f.Data != elf.ELFDATA2LSB {
		t.Fatalf("unexpected object format for %s: %+v", path, f.FileHeader)
	}
	for _, segment := range f.Progs {
		if (segment.Type == elf.PT_GNU_STACK && segment.Flags&elf.PF_X != 0) ||
			(segment.Type == elf.PT_LOAD && segment.Flags&(elf.PF_W|elf.PF_X) == elf.PF_W|elf.PF_X) {
			t.Fatalf("unexpected executable mapping in %s: %+v", path, segment.ProgHeader)
		}
	}
	return f
}

func TestLinuxNative(t *testing.T) {
	env := installed(t)
	requireText(t, env.compiler(t, "--version"), "linux-x64 ELF64")
	requireText(t, env.compiler(t, "host"), "Eligible logical CPUs", "AVX2=", "FMA=")
	// Shell punctuation and Unicode are ordinary path bytes. Exercise
	// both cross-package compilation and the OS link stage here.
	dir := directory(t, env.work, "command λ $(false)")
	app := filepath.Join(dir, "command")
	obj := filepath.Join(dir, "command.o")
	project := filepath.Join(env.root, "tools", "starters", "templates", "cli")
	plan := env.compiler(t, "build", project, "--verbose", "--object", obj, "-o", app)
	requireText(t, plan, "Linux x86-64 ELF64", "Local machine only")
	object := nativeELF(t, obj, elf.ET_REL)
	for _, name := range []string{".text", ".symtab", ".rela.text", ".eh_frame", ".rela.eh_frame", ".note.GNU-stack"} {
		if object.Section(name) == nil {
			t.Errorf("missing ELF section %s", name)
		}
	}
	symbols, err := object.Symbols()
	if err != nil {
		t.Fatal(err)
	}
	found := map[string]bool{}
	for _, s := range symbols {
		if s.Section != elf.SHN_UNDEF && elf.ST_BIND(s.Info) == elf.STB_GLOBAL {
			found[s.Name] = true
		}
	}
	if !found["hapanta_entry"] || !found["hapanta_requirements"] {
		t.Fatal("missing application or admission entry")
	}
	nativeELF(t, app, elf.ET_DYN)
	checkVersion := func(exe string) {
		t.Helper()
		res := command{}.execute(t, exe, "--version")
		if strings.TrimSpace(string(res.stdout)) != "1" || len(res.stderr) != 0 {
			t.Fatalf("unexpected CLI output: %q, %q", res.stdout, res.stderr)
		}
	}
	checkVersion(app)
	original := read(t, app)
	requireText(t, reject(t, "build", project, "-o", app), "exists")
	bad := env.write(t, "Missing x ← undefined\n")
	reject(t, "build", bad, "--force", "-o", app)
	if !bytes.Equal(original, read(t, app)) {
		t.Fatal("failed build replaced a working program")
	}
	reject(t, "build", project, "--force", "-o", bad)
	reject(t, "build", project, "--generic", "-o", app)
	// A linked ELF keeps working far from the compiler, source and archives.
	copy := filepath.Join(t.TempDir(), "standalone")
	if err := os.WriteFile(copy, original, 0700); err != nil {
		t.Fatal(err)
	}
	checkVersion(copy)
	checkLinuxAffinity(t, copy)
}

func checkLinuxAffinity(t *testing.T, app string) {
	t.Helper()
	status, err := os.ReadFile("/proc/self/status")
	if err != nil {
		t.Fatal(err)
	}
	for _, line := range strings.Split(string(status), "\n") {
		if !strings.HasPrefix(line, "Cpus_allowed_list:") {
			continue
		}
		set := strings.TrimSpace(strings.TrimPrefix(line, "Cpus_allowed_list:"))
		if !strings.ContainsAny(set, "-,") {
			t.Log("single CPU allocation, no smaller affinity available")
			return
		}
		first := strings.FieldsFunc(set, func(r rune) bool { return r == '-' || r == ',' })[0]
		taskset, err := exec.LookPath("taskset")
		if err != nil {
			t.Fatal(err)
		}
		got := command{exit: 3}.execute(t, taskset, "--cpu-list", first, app)
		requireText(t, string(got.stderr), "Execution domain changed")
		if len(got.stdout) != 0 {
			t.Fatal("user entry ran under a changed CPU allocation")
		}
		return
	}
	t.Fatal("missing CPU affinity status")
}

func TestLinuxEmbedding(t *testing.T) {
	env := installed(t)
	input := filepath.Join(env.root, "compiler", "tests", "machine", "embedding")
	cxx, err := exec.LookPath("g++")
	if err != nil {
		t.Fatal(err)
	}
	for _, mode := range []string{"host", "scalar"} {
		t.Run(mode, func(t *testing.T) {
			obj := filepath.Join(env.work, mode+".o")
			exe := filepath.Join(env.work, mode)
			args := []string{"kernels", filepath.Join(input, "geometry.hap"), "-o", obj}
			if mode == "scalar" {
				args = append(args, "--scalar", "--no-opt")
			}
			env.compiler(t, args...)
			nativeELF(t, obj, elf.ET_REL)
			execute(t, false, cxx, "-std=c++20", "-O2", "-I"+filepath.Join(env.root, "include"),
				filepath.Join(input, "host.cpp"), obj, "-o", exe)
			env.success(t, exe, "", "5\n13\n17\nOverflow at index 1")
		})
	}
}

func TestLinuxMarkedComputation(t *testing.T) {
	env := installed(t)
	plan := env.test(t, "compiler/tests/regression/device.hap", 1)
	requireText(t, plan, "CPU fallback")
}
