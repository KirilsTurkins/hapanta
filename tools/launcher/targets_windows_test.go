package main

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
)

// Use the same startup event as the real launcher. This also covers a
// machine losing the second target while the first one is unchanged.
func TestDeviceAdmission(t *testing.T) {
	if *toolchain == "" {
		t.Skip("requires -toolchain")
	}
	dir := t.TempDir()
	tool := filepath.Join(*toolchain, "hapanta.exe")
	src := put(t, filepath.Join(dir, "main.hap"), []byte(`⎕ Main env ⇐
    a ← 1‿3
    b ← 2
    c ← 3
    d ← 4
    e ← 5
    pair ← ▦(a × b)
    total ← ▦(a + b + c + d + e)
    pair ≢ 2‿6 : ⟨status: 1, diagnostic: "pair"⟩
    total ≢ 15‿17 : ⟨status: 2, diagnostic: "total"⟩
    ⟨status: 0⟩
`))
	hir := filepath.Join(dir, "Admission.hir")
	command(t, tool, nil, true, "pack", src, "-o", hir)
	plan := command(t, tool, nil, true, "explain", hir, "--allow-unsigned")
	nvidia := bytes.Contains(plan, []byte("NVIDIA sm_75 SASS"))
	intel := bytes.Contains(plan, []byte("Intel Xe-LP EU ISA"))
	if !bytes.Contains(plan, []byte("GPU")) {
		t.Fatal("no device alternatives in the plan")
	}
	build := func(mode string) *os.File {
		t.Helper()
		image := filepath.Join(dir, mode+".exe")
		command(t, tool, nil, true, "build", hir, "--allow-unsigned", "--deployment", mode, "-o", image)
		file, err := os.Open(image)
		if err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { file.Close() })
		return file
	}
	desktop, managed := build("desktop"), build("managed")
	run := func(t *testing.T, image *os.File, monitor, mismatch bool) {
		t.Helper()
		child, err := startApplication(image, "test", nil, monitor)
		if err != nil {
			t.Fatal(err)
		}
		code, changed, err := child.wait()
		expected := 0
		if mismatch {
			expected = deviceMismatch
		}
		if err != nil || code != expected || changed != mismatch {
			t.Fatalf("%s, monitor=%v, expected mismatch=%v, got exit %d, signalled=%v, err=%v",
				filepath.Base(image.Name()), monitor, mismatch, code, changed, err)
		}
	}
	run(t, desktop, true, false)
	t.Run("missing", func(t *testing.T) {
		t.Setenv("HAPANTA_GPU", "off")
		run(t, desktop, true, nvidia || intel)
		run(t, desktop, false, false)
		// Even a monitor supplied by the test cannot turn on a desktop
		// startup scan in a managed generation.
		run(t, managed, true, false)
	})
	if nvidia && intel {
		t.Run("secondary", func(t *testing.T) {
			t.Setenv("HAPANTA_GPU", "nvidia")
			run(t, desktop, true, true)
			run(t, desktop, false, false)
			run(t, managed, false, false)
		})
	}
}
