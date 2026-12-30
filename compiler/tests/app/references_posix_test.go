//go:build linux || darwin

package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// These are the logical names from the signed standard edition. The
// import thunks target the same host service on both POSIX platforms.
var posixImports = map[string]string{
	"hp_posix_wall":      "GetSystemTimePreciseAsFileTime",
	"hp_posix_counter":   "QueryPerformanceCounter",
	"hp_posix_frequency": "QueryPerformanceFrequency",
	"hp_posix_read":      "ReadFile",
	"hp_posix_write":     "WriteFile",
	"hp_posix_flush":     "FlushFileBuffers",
	"hp_posix_close":     "CloseHandle",
}

func checkReplacementTarget(t *testing.T, exe, target string) {
	t.Helper()
	// Refuse a linked target or parent. Neither the old contents nor
	// an object outside the granted tree may be replaced or removed.
	outside := t.TempDir()
	dest := save(t, filepath.Join(outside, filepath.Base(target)), "outside")
	for _, name := range []string{target, filepath.Dir(target)} {
		if err := os.Rename(name, name+".orig"); err != nil {
			t.Fatal(err)
		}
		link := dest
		if name != target {
			link = outside
		}
		if err := os.Symlink(link, name); err != nil {
			t.Fatal(err)
		}
		if got := strings.TrimSpace(execute(t, false, exe, "publish")); got != "⟨openFailed: unavailable⟩" {
			t.Fatalf("replacement through link %s: %s", name, got)
		}
		if string(read(t, dest)) != "outside" {
			t.Fatal("changed file outside grant")
		}
		if found, err := os.Readlink(name); err != nil || found != link {
			t.Fatal("changed symlink")
		}
		if err := os.Remove(name); err != nil {
			t.Fatal(err)
		}
		if err := os.Rename(name+".orig", name); err != nil {
			t.Fatal(err)
		}
	}
}

func TestPosixUnavailableProvider(t *testing.T) {
	env := installed(t)
	src := env.write(t, "⎕ Main env ⇐ 0\n")
	const grant = "camera"
	env.compiler(t, "check", src, "--grant", grant)
	app := filepath.Join(env.work, "unavailable")
	obj := app + ".o"
	for _, path := range []string{app, obj} {
		save(t, path, "previous")
	}
	message := reject(t, "build", src, "--grant", grant, "--force", "--object", obj, "-o", app)
	requireText(t, message, "no runtime provider for grant 'camera'")
	excludeText(t, message, "undefined reference", "Undefined symbols", "native link failed")
	for _, path := range []string{app, obj} {
		if string(read(t, path)) != "previous" {
			t.Fatalf("unavailable provider replaced %s", path)
		}
	}
}
