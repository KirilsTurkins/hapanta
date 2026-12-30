package app

import (
	"bytes"
	"debug/pe"
	"encoding/binary"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const coordinateMap = `Plane samples ←
    x ← samples.x
    y ← samples.y
    dx ← samples.dx
    dy ← samples.dy
    ▦((dx × y) - dy × x)
`

func TestDeviceRegions(t *testing.T) {
	src := source(t, coordinateMap+`
"One region may use several variables and repeated scalar inputs" ⊨
    x ← ¯1‿0‿1
    y ← 1‿3‿5
    k ← 7
    z ← Plane ⟨x: x, y: y, dx: 3, dy: ¯4⟩
    ¯1‿9‿19 ≡ z
    7‿7‿7 ≡ ▦(k ⌈ x ⌊ y ⌊ z)
    1‿7‿13 ≡ ▦(x + y + y + x + 1)
    1‿¯2‿¯5 ≡ ▦(k - 3 × y - x)

"Extra region inputs preserve agreement, lookup order and scalar extension" ⊨
    a ← [1f32‿2f32 ⋄ 3f32‿4f32]@[row,col]
    b ← 2f32
    c ← 3f32
    d ← 0.5f32
    [0.5f32‿2.5f32 ⋄ 4.5f32‿6.5f32]@[row,col] ≡ ▦((a × b) - c × d)
    u ← 15u8
    v ← 192u8
    w ← 48u8
    255u8 ≡ ▦(255u8 ⌊ (u ∨∵ v) ∨∵ w)
`)
	plan := run(t, "explain", src, "--tests", "--ir")
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	reference := cpu.execute(t, tool(t), "test", src, "--gpu-probe")
	requireText(t, string(reference.stdout), "2 passed")
	for _, opt := range bothModes {
		result := command{}.execute(t, tool(t), append([]string{"test", src, "--gpu-probe"}, opt...)...)
		if !bytes.Equal(result.stdout, reference.stdout) {
			t.Fatalf("different region result %.512s / %.512s", result.stdout, reference.stdout)
		}
		if name := deviceName(plan); name != "" {
			requireText(t, plan, "4 inputs", "3 inputs")
			trace := string(result.stderr)
			requireText(t, trace, name+" executed lanes=3 arity=4", name+" executed lanes=4 arity=4", name+" executed lanes=1 arity=3")
			excludeText(t, trace, "CPU fallback")
			t.Log(strings.TrimSpace(trace))
		}
	}
	bad := source(t, coordinateMap+"x ← Plane ⟨x: 1‿2, y: 1‿2‿3, dx: 3, dy: ¯4⟩\n")
	for _, cmd := range []command{cpu, {}} {
		cmd.failure = true
		result := cmd.execute(t, tool(t), "run", bad, "--gpu-probe")
		requireText(t, string(result.stderr), "frames do not agree")
		excludeText(t, string(result.stderr), " executed lanes=")
	}
}

func TestDeviceRegionRelease(t *testing.T) {
	dir := t.TempDir()
	entry := save(t, filepath.Join(dir, "main.hap"), coordinateMap+`
⎕ Main env ⇐
    a ← ¯1‿0‿1
    b ← 1‿3‿5
    c ← 3
    d ← ¯4
    e ← 11
    f ← 5
    g ← 9
    h ← 1
    j ← 8
    v ← Plane ⟨x: a, y: b, dx: c, dy: d⟩
    v ≢ ¯1‿9‿19 : ⟨status: 1, diagnostic: "bad coordinates"⟩
    r ← ▦(a + b + c + d + e + f + g + h)
    r ≢ 25‿28‿31 : ⟨status: 1, diagnostic: "eight sources"⟩
    q ← ▦(a + b + c + d + e + f + g + h + j)
    q ≢ 33‿36‿39 : ⟨status: 1, diagnostic: "nine sources"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(dir, "Coordinates.hir")
	run(t, "pack", entry, "--require", "argv", "-o", hir)
	if err := os.Remove(entry); err != nil {
		t.Fatal(err)
	}
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	exe := filepath.Join(dir, "Coordinates.exe")
	run(t, "build", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "-o", exe)
	result := command{}.execute(t, exe, "passed")
	requireText(t, string(result.stdout), "passed")
	trace := string(result.stderr)
	var standard, extended uint32 = 1, 1
	nvidia := strings.Contains(plan, "NVIDIA sm_75 SASS")
	intel := strings.Contains(plan, "Intel Xe-LP EU ISA")
	if nvidia {
		standard = 75
		requireText(t, trace, "NVIDIA sm_75 executed lanes=3 arity=4")
	} else if intel {
		standard = 0x10009a60
		requireText(t, trace, "Intel Xe-LP executed lanes=3 arity=4")
	} else {
		requireText(t, trace, "CPU fallback lanes=3 arity=4")
	}
	if intel {
		extended = 0x10009a60
		requireText(t, trace, "Intel Xe-LP executed lanes=3 arity=8")
	} else {
		requireText(t, plan, "CPU fallback (GPU input or register limit)")
		requireText(t, trace, "CPU fallback lanes=3 arity=8")
	}
	if nvidia && intel {
		// Changing visibility after compilation must still produce the
		// same values. Losing one adapter never invalidates the other.
		only := command{env: []string{"HAPANTA_GPU=nvidia"}}
		fewer := only.execute(t, exe, "also")
		requireText(t, string(fewer.stdout), "also")
		requireText(t, string(fewer.stderr), "NVIDIA sm_75 executed lanes=3 arity=4", "CPU fallback lanes=3 arity=8")
		excludeText(t, string(fewer.stderr), "Intel Xe-LP executed")
	}
	// Finalizing HIR issues a fresh machine receipt. Read the descriptor
	// from the generated application's constant section.
	image, err := pe.Open(exe)
	if err != nil {
		t.Fatal(err)
	}
	defer image.Close()
	section := image.Section(".hdata")
	if section == nil {
		t.Fatal("no application data")
	}
	data, err := section.Data()
	if err != nil {
		t.Fatal(err)
	}
	start := bytes.Index(data, []byte("HAP7"))
	if start < 0 || start+44 > len(data) || data[start+4] != 1 ||
		binary.LittleEndian.Uint32(data[start+36:]) != standard || binary.LittleEndian.Uint32(data[start+40:]) != extended {
		t.Fatalf("inconsistent launch requirements for targets %x / %x", standard, extended)
	}
	excludeText(t, trace, "arity=9", "NVIDIA sm_75 executed lanes=3 arity=8")
	t.Log(strings.TrimSpace(trace))
}
