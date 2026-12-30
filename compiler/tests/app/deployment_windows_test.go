package app

import (
	"bytes"
	"debug/pe"
	"encoding/binary"
	"fmt"
	"math/bits"
	"path/filepath"
	"strings"
	"syscall"
	"testing"
	"unsafe"
)

// Exercise the local profile check in a dedicated subtest. Only this test
// process and its child inherit the temporary mask.
func bindTestCPU(t *testing.T, cpu int) func() {
	t.Helper()
	k := syscall.NewLazyDLL("kernel32.dll")
	process, err := syscall.GetCurrentProcess()
	if err != nil {
		t.Fatal(err)
	}
	var mask, system uintptr
	if ok, _, err := k.NewProc("GetProcessAffinityMask").Call(uintptr(process), uintptr(unsafe.Pointer(&mask)), uintptr(unsafe.Pointer(&system))); ok == 0 {
		t.Fatal(err)
	}
	selected := mask & -mask
	if cpu < 0 {
		if bits.OnesCount64(uint64(mask)) < 2 {
			t.Skip("only one logical CPU available")
		}
	} else {
		selected = uintptr(1) << cpu
		if mask&selected == 0 {
			t.Fatalf("logical CPU %d is outside allowed mask %x", cpu, mask)
		}
	}
	set := k.NewProc("SetProcessAffinityMask")
	if ok, _, err := set.Call(uintptr(process), selected); ok == 0 {
		t.Fatal(err)
	}
	return func() {
		if ok, _, err := set.Call(uintptr(process), mask); ok == 0 {
			t.Errorf("restoring process mask: %v", err)
		}
	}
}

func (i installation) changeAffinity(t *testing.T, exe string) {
	t.Helper()
	defer bindTestCPU(t, -1)()
	out, diagnostic := i.invoke(t, exe, "", 3)
	if out != "" {
		t.Fatal(out)
	}
	requireText(t, diagnostic, "Execution domain changed")
}

func inspectProgram(t *testing.T, obj, exe string) {
	f, err := pe.Open(obj)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	if f.Machine != pe.IMAGE_FILE_MACHINE_AMD64 {
		t.Fatalf("machine %x", f.Machine)
	}
	for _, section := range []string{".text", ".rdata", ".pdata", ".xdata"} {
		if s := f.Section(section); s == nil || s.Size == 0 {
			t.Fatalf("missing or empty %s", section)
		}
	}
	const (
		addr32nb = 3
		rel32    = 4
	)
	hasReloc := func(section string, kind uint16) bool {
		for _, r := range f.Section(section).Relocs {
			if int(r.SymbolTableIndex) >= len(f.COFFSymbols) {
				t.Fatalf("invalid relocation in %s", section)
			}
			if r.Type == kind {
				return true
			}
		}
		return false
	}
	if !hasReloc(".text", rel32) || !hasReloc(".pdata", addr32nb) {
		t.Fatal("missing code or unwind relocation")
	}
	found := map[string]bool{}
	for _, s := range f.Symbols {
		found[s.Name] = true
	}
	if !found["hp_call"] || !found["hapanta_entry"] {
		t.Fatal("missing runtime call or program entry")
	}
	binary, err := pe.Open(exe)
	if err != nil {
		t.Fatal(err)
	}
	defer binary.Close()
	names, err := binary.ImportedSymbols()
	if err != nil {
		t.Fatal(err)
	}
	imports := strings.ToUpper(strings.Join(names, "\n"))
	requireText(t, imports, ":KERNEL32.DLL", ":CRYPT32.DLL")
	excludeText(t, imports, ":VCRUNTIME", ":MSVCP")
}

func testLocalProfiles(t *testing.T) {
	i := installed(t)
	src := i.write(t, "x ← ⎕ std.io.console.ReadI32 ⟨⟩\n⎕ std.io.console.Print +/ x × x\n")
	receipt := read(t, filepath.Join(filepath.Dir(tool(t)), "hapanta.local"))
	if len(receipt) == 0 {
		t.Fatal("missing local receipt")
	}
	var mask uint64
	for index, flags := range cpuModes {
		name := fmt.Sprintf("profile%d", index)
		object := filepath.Join(i.work, name+".obj")
		exe := i.build(t, src, name, append([]string{"--object", object}, flags...)...)
		i.success(t, exe, "4 5\n", "41")
		for _, path := range []string{object, exe} {
			data := read(t, path)
			at := bytes.Index(data, receipt)
			if at < 44 || string(data[at-44:at-40]) != "HAP7" ||
				int(binary.LittleEndian.Uint32(data[at-28:at-24])) != len(receipt) {
				t.Fatalf("missing local profile in %s", path)
			}
			current := binary.LittleEndian.Uint64(data[at-36 : at-28])
			if current == 0 || (mask != 0 && mask != current) {
				t.Fatalf("inconsistent affinity in %s", path)
			}
			mask = current
		}
		t.Run(name, func(t *testing.T) { i.changeAffinity(t, exe) })
	}
	for _, mode := range []string{"--generic", "--portable"} {
		_, msg := i.invoke(t, tool(t), "", 2, "build", src, mode, "-o", filepath.Join(i.work, mode+".exe"))
		requireText(t, msg, "target this machine")
	}
}

func TestDeployment(t *testing.T) {
	i := installed(t)
	version := strings.TrimSpace(string(read(t, filepath.Join(i.root, "VERSION.txt"))))
	requireText(t, i.compiler(t, "--version"), "Hapanta "+version+"  windows-x64 COFF")
	const probe = "compiler/tests/regression/storage.hap"
	plan := i.compiler(t, "explain", probe, "--tests", "--ir")
	requireText(t, plan, "Local machine only", "instruction ceiling=host")
	t.Run("local profiles", testLocalProfiles)
	t.Run("inspect", func(t *testing.T) {
		src := i.write(t, `Read item ← item.amount
⎕ std.io.console.Print Read ⟨amount: "hidden payload"⟩
`)
		combined := i.compiler(t, "explain", src, "--ir-before", "--ir")
		requireText(t, combined, "Verified functions before whole-program optimization", "hp_field %3 _ \"amount\"", "End of input functions", "Local machine only")
		excludeText(t, combined, "hidden payload")
		reject(t, "build", src, "--ir-before")
	})
	requireText(t, plan, "hp_retire", "kernel $", "function hapanta_entry")
	for _, op := range []string{"left_map_i32", "left_map_f64", "both_map_f32", "three_map_f32", "three_left_map_f64", "three_last_map_f32", "project_map_f32", "project_three_map_uniform_f64"} {
		requireText(t, plan, "hp_reuse_"+op)
	}
	retained := i.compiler(t, "explain", probe, "--tests", "--keep-temporaries", "--ir")
	excludeText(t, retained, "hp_retire")
	requireText(t, retained, "guarded buffer reuse")
	telemetry := i.compiler(t, "explain", "compiler/tests/regression/telemetry/main.hap", "--ir")
	requireText(t, telemetry, "fused pairwise sum")
	excludeText(t, telemetry, `  "SquaredGap"`, "hp_specialize")
	reads := i.build(t, i.write(t, `unused ← ⎕ std.io.console.ReadI32 ⟨⟩
next ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print next`), "keep requests")
	i.success(t, reads, "1\n2\n", "[2]")
	i.fails(t, reads, "bad\n2\n", "invalid numeric input bad")

	const src = "compiler/tests/regression/group.hap"
	obj := filepath.Join(i.work, "test.obj")
	exe := i.build(t, src, "group with spaces", "--tests", "--object", obj)
	other := directory(t, i.work, "elsewhere")
	moved := save(t, filepath.Join(other, "グループ.exe"), string(read(t, exe)))
	o := command{isolated: true, dir: other}.execute(t, moved)
	requireText(t, string(o.stdout), "PASS  Grouping", "1 passed")
	t.Run("execution domain", func(t *testing.T) { i.changeAffinity(t, moved) })

	local := save(t, filepath.Join(other, "hapanta.exe"), string(read(t, tool(t))))
	receipt := filepath.Join(other, "hapanta.local")
	for _, invalid := range []string{"", "invalid local receipt"} {
		if invalid != "" {
			save(t, receipt, invalid)
		}
		_, err := i.invoke(t, local, "", 1, "explain", src, "--tests")
		requireText(t, err, "missing or foreign local receipt")
	}
	save(t, receipt, string(read(t, filepath.Join(filepath.Dir(tool(t)), "hapanta.local"))))
	out, _ := i.invoke(t, local, "", 0, "explain", src, "--tests")
	requireText(t, out, "1 tests")
	inspectProgram(t, obj, exe)
	again := filepath.Join(i.work, "repeat.obj")
	i.build(t, src, "repeat", "--tests", "--object", again)
	if !bytes.Equal(read(t, obj), read(t, again)) {
		t.Fatal("application object changed between identical builds")
	}

	wrong := strings.ReplaceAll(string(read(t, filepath.Join(i.root, src))), "8i32", "7i32")
	out, err := i.invoke(t, tool(t), "", 1, "test", i.write(t, wrong))
	requireText(t, err, "FAIL  Grouping", "failed assertion")
	excludeText(t, out, "PASS")
	_, err = i.invoke(t, tool(t), "", 1, "build", src, "-o", exe)
	requireText(t, err, "exists")
	if !bytes.Equal(read(t, exe), read(t, moved)) {
		t.Fatal("existing application was overwritten")
	}

	i.invoke(t, tool(t), "", 1, "run", i.write(t, "⎕ std.io.console.Print ⎕ std.app.process.Arguments ⟨⟩"))
	args := i.write(t, "args ← ⎕ std.app.process.Arguments ⟨⟩\n⎕ std.io.console.Print args")
	out = i.compiler(t, "run", args, "--", "a b", `quote"`, `test\`, "λ")
	if strings.TrimSpace(out) != `[a b quote" test\ λ]` {
		t.Fatalf("argument quoting: %q", out)
	}
	t.Run("telemetry", testTelemetry)
}

func testTelemetry(t *testing.T) {
	i := installed(t)
	const src = "compiler/tests/regression/telemetry/batches.hap"
	plan := i.compiler(t, "explain", src, "--ir")
	checkPlan(t, plan, exactly(2, "hp_bitmap_build_"), exactly(2, "hp_bitmap_sum"), exactly(1, "hp_bitmap_and"), contains("hp_bitmap_count"))
	reports := []string{i.build(t, src, "report"), i.build(t, src, "reference report", "--no-opt")}
	for _, tc := range []struct{ data, expected string }{
		{"1 3 2 4 5\n0 1.5 0 2.5 3\n", "⟨batches: 3, items: 12, seconds: 7⟩"},
		{"1 0\n3\n", "⟨mismatch: [2 1]⟩"},
		{"\n\n", "⟨batches: 0, items: 0, seconds: 0⟩"},
	} {
		for _, exe := range reports {
			i.success(t, exe, tc.data, tc.expected)
		}
	}
	const bad = "1 2147483647 2\n0 1 1\n"
	_, a := i.invoke(t, reports[0], bad, 1)
	_, b := i.invoke(t, reports[1], bad, 1)
	if a != b {
		t.Fatalf("mismatched overflow diagnostics\n%s\n%s", a, b)
	}
	requireText(t, a, "i32 overflow at index 1")
	leaders := i.build(t, "compiler/tests/regression/telemetry/leaders.hap", "leaders")
	for _, tc := range []struct{ data, expected string }{
		{"\n", "[]"},
		{"  \t3  7\t7 -2 \n", "[1 2 0 3]"},
		{"33 8 33 4 25 15 0 0 -12 30 55 60\n", "[11 10 0 2 9 4 5 1 3 6]"},
	} {
		i.success(t, leaders, tc.data, tc.expected)
	}
	for _, token := range []string{"bad", "3.5", "9e2", "2147483648", "-2147483649"} {
		i.fails(t, leaders, "0  "+token+"\t17\n", "invalid numeric input "+token)
	}
}
