//go:build linux || darwin

package app

import (
	"os"
	"path/filepath"
	"testing"
)

// A consumer receives a HIR, a matching compiler and the support
// archives. No standard/ tree or application sources are in its root.
func TestPosixRelease(t *testing.T) {
	env := installed(t)
	dir := directory(t, env.work, "consumer λ")
	compiler := tool(t)
	for _, file := range []string{"hapanta", "libhap_core.a", "libhap_shapes.a"} {
		src := filepath.Join(filepath.Dir(compiler), file)
		if err := os.WriteFile(filepath.Join(dir, file), read(t, src), 0700); err != nil {
			t.Fatal(err)
		}
	}
	input := env.write(t, "⎕ std.io.console.Print +/ 10‿11‿21\n")
	release := filepath.Join(dir, "count.hir")
	env.compiler(t, "pack", input, "-o", release, "--id", "count")
	if err := os.Remove(input); err != nil {
		t.Fatal(err)
	}
	invoke := func(exit int, args ...string) output {
		t.Helper()
		return command{dir: dir, isolated: true, exit: exit}.execute(t, filepath.Join(dir, "hapanta"), args...)
	}
	requireText(t, string(invoke(0, "inspect-release", "count.hir", "--json").stdout), "count")
	requireText(t, string(invoke(1, "build", "count.hir", "-o", "count").stderr), "--allow-unsigned")
	if _, e := os.Stat(filepath.Join(dir, "count")); !os.IsNotExist(e) {
		t.Fatal("failed admission published an executable")
	}
	requireText(t, string(invoke(0, "check", "count.hir", "--allow-unsigned").stdout), "Verified count")
	invoke(0, "build", "count.hir", "--allow-unsigned", "-o", "count")
	env.success(t, filepath.Join(dir, "count"), "", "42")
	original := read(t, release)
	original[len(original)-1] ^= 1
	if err := os.WriteFile(release, original, 0600); err != nil {
		t.Fatal(err)
	}
	invoke(1, "build", "count.hir", "--allow-unsigned", "--force", "-o", "count")
	env.success(t, filepath.Join(dir, "count"), "", "42")
}
