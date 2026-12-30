package app

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
)

// The release contains neither machine-specific code for the publisher's
// GPU nor a dependency on the development installation. Inspect the actual
// generated image as well as running a checked graphics workload twice.
func TestDeviceRasterBundle(t *testing.T) {
	project, portable := t.TempDir(), t.TempDir()
	src := save(t, filepath.Join(project, "main.hap"), renderCase())
	hir := filepath.Join(project, "Scene.hir")
	command{env: []string{"HAPANTA_GPU=off"}}.execute(t, tool(t), "pack", src, "--require", "argv", "-o", hir)
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	name := deviceName(plan)
	exe := filepath.Join(portable, "Scene.exe")
	run(t, "bundle", hir, "--allow-unsigned", "-o", exe)
	before := read(t, exe)
	for _, file := range []string{src, hir} {
		if err := os.Remove(file); err != nil {
			t.Fatal(err)
		}
	}
	cache := filepath.Join(portable, "native")
	args := []string{"--hapanta", "run", "--quiet", "--allow-unsigned", "--root", cache}
	start := command{isolated: true, dir: portable}
	first := start.execute(t, exe, append(args, "--grant", "argv", "--", "first")...)
	requireText(t, string(first.stdout), "first")
	native := filepath.Join(cache, "Scene.exe")
	modules := checkDeviceModules(t, native, name, nil)
	if name != "" && (modules[1] == 0 || modules[3] == 0 || modules[4] == 0) {
		t.Fatalf("incomplete native graphics code on %s: %v", name, modules)
	}
	unchanged, err := os.Stat(native)
	if err != nil {
		t.Fatal(err)
	}
	blocked := save(t, filepath.Join(portable, "blocked"), "file")
	start.env = []string{"TEMP=" + blocked, "TMP=" + blocked}
	next := start.execute(t, exe, append(args, "--", "cached")...)
	requireText(t, string(next.stdout), "cached")
	current, err := os.Stat(native)
	if err != nil || !os.SameFile(unchanged, current) || !bytes.Equal(before, read(t, exe)) {
		t.Fatalf("cache miss or download changed: %v", err)
	}
	t.Logf("source-free raster app on %q, native module counts by input count %v", name, modules)
}
