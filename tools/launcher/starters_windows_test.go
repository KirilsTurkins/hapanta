package main

import (
	"encoding/json"
	"path/filepath"
	"strings"
	"testing"
)

// Exercise the actual generated packages. Only the bundle and the
// destination operator's own files survive the publisher subtest.
func installStarter(t *testing.T, name string, roles map[string]string) (*fixture, response) {
	t.Helper()
	f := fixtureFor(t, "Sample")
	if !t.Run("publish", func(t *testing.T) {
		tool := filepath.Join(*toolchain, "hapanta.exe")
		work := t.TempDir()
		src := filepath.Join(work, "example")
		command(t, tool, nil, true, "new", name, src)
		hir := filepath.Join(work, "Sample.hir")
		command(t, tool, nil, true, "pack", src, "--project-roles", "-o", hir)
		command(t, tool, nil, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	}) {
		t.FailNow()
	}
	info := f.invoke(t, "inspect", "", "--allow-unsigned")
	m := info.Description
	if m == nil || !m.Entry || len(m.Required) != len(roles) || len(m.Optional)+len(m.External) != 0 {
		t.Fatalf("unexpected launch contract: %+v", m)
	}
	for _, role := range m.Required {
		if _, ok := roles[role]; !ok {
			t.Fatalf("unexpected role %q", role)
		}
	}
	data, err := json.Marshal(roles)
	if err != nil {
		t.Fatal(err)
	}
	policy := put(t, filepath.Join(t.TempDir(), "local.json"), data)
	active := f.invoke(t, "prepare", "", "--allow-unsigned", "--policy", policy)
	if active.Identity != info.Identity || active.Native == nil || active.Path == "" {
		t.Fatal("the installed starter did not match the inspected release")
	}
	return f, active
}

func TestInstalledStarters(t *testing.T) {
	t.Run("cli", func(t *testing.T) {
		f, r := installStarter(t, "cli", map[string]string{"argv": "", "stdout": "", "terminal": ""})
		help := command(t, r.Path, f.env, true, "--help")
		if !strings.Contains(string(help), "--version") {
			t.Fatalf("unexpected help: %.1024s", help)
		}
		f.invoke(t, "uninstall", "", "--allow-unsigned")
	})
	t.Run("desktop", func(t *testing.T) {
		f, _ := installStarter(t, "desktop", map[string]string{"window": "hidden"})
		f.invoke(t, "uninstall", "", "--allow-unsigned")
	})
	t.Run("backend", func(t *testing.T) {
		state := t.TempDir()
		roles := map[string]string{
			"gateway":  "https://localhost:0;cert=development",
			"identity": "development:" + put(t, filepath.Join(state, "accounts.json"), []byte(`{"accounts":[],"rights":[]}`)),
			"database": filepath.Join(state, "data.hapdb"),
			"logger":   "",
		}
		f, _ := installStarter(t, "backend", roles)
		f.invoke(t, "uninstall", "", "--allow-unsigned")
	})
}
