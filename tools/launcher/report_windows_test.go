package main

import (
	"bytes"
	"encoding/binary"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"unicode/utf16"
)

// Check the full compiler's release entry points in a directory that has
// no local machine receipt, source tree, standard catalog or linker.
func TestOfflineDeveloper(t *testing.T) {
	f := newFixture(t)
	hir := publishFixture(t, "3.2.1")
	dir := t.TempDir()
	stage := func(name string) string {
		return put(t, filepath.Join(dir, name), contents(t, filepath.Join(*toolchain, name)))
	}
	tool := stage("hapanta.exe")
	command(t, tool, f.env, true, "inspect-release", hir, "--json")
	command(t, tool, f.env, true, "check", hir, "--allow-unsigned")
	out := filepath.Join(t.TempDir(), "Demo.exe")
	args := []string{"build", hir, "--allow-unsigned", "--grant", "argv", "-o", out}
	command(t, tool, f.env, false, args...)
	if _, err := os.Lstat(out); !os.IsNotExist(err) {
		t.Fatal("generated an executable without trusted runtime support")
	}
	stage("hapanta-core.hps")
	command(t, tool, f.env, true, args...)
	output := command(t, out, f.env, true)
	if !bytes.Contains(output, []byte("3.2.1")) {
		t.Fatalf("unexpected offline program output %.120s", output)
	}
	stage("hapanta-finalize.exe")
	stage("hapanta-launcher.exe")
	command(t, tool, f.env, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	view := f.invoke(t, "inspect", "", "--allow-unsigned")
	if view.Profile != "core" || view.Version != "3.2.1" {
		t.Fatalf("isolated publisher built the wrong release: %+v", view)
	}
	if entries, err := os.ReadDir(dir); err != nil || len(entries) != 4 {
		t.Fatalf("release compiler requires extra files: %v, %v", entries, err)
	}
}

func checkProjection(t *testing.T, data []byte, project string) {
	t.Helper()
	for _, name := range []string{"privateMatrix", project, filepath.ToSlash(project)} {
		var wide []byte
		for _, c := range utf16.Encode([]rune(name)) {
			wide = binary.LittleEndian.AppendUint16(wide, c)
		}
		if bytes.Contains(data, []byte(name)) || bytes.Contains(data, wide) {
			t.Fatalf("release leaked private name %q", name)
		}
	}
}

// A dependency, a verb-valued argument, and a table that exists only on
// the destination. The shape check must survive both graph projection
// and compilation in a worker that cannot load either package.
func TestInstalledReport(t *testing.T) {
	f := newFixture(t)
	project, app, library := t.TempDir(), "report", "finance"
	for _, dir := range []string{app, library} {
		if err := os.Mkdir(filepath.Join(project, dir), 0700); err != nil {
			t.Fatal(err)
		}
	}
	var sources []string
	source := func(path, text string) string {
		name := put(t, filepath.Join(project, path), []byte(text))
		sources = append(sources, name)
		return name
	}
	source("workspace.hap", `⟨members: "report"‿"finance"⟩`)
	source("finance/package.hap", `⟨name: "acme/finance", needs: ⟨⟩, exposes: ["stats"]⟩`)
	source("finance/stats.hap", `Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]
Totals privateMatrix∷ℤ[row:m,col:n] ⇐ +/@col privateMatrix
`)
	source("report/package.hap", `⟨name: "acme/report", exposes: [],
    needs: ⟨finance: "acme/finance"⟩⟩`)
	entry := source("report/main.hap", `Row line ← ({ℤ std.math.number.Parse ⍵}¨ "," std.text.Split line.text).number
⎕ Read source ← ⎕ source std.task.stream.Collect 3
Report spec ←
    Aggregate ← spec.verb
    spec.enabled : Aggregate spec.table
    0‿0
⎕ Main env ⇐
    ⟨collected: lines⟩ ↞ ⎕ env.files std.io.WithLines ⟨path: "table", run: Read⟩
    labels ← "," std.text.Split lines[0].text
    a ← labels @ [Row lines[1] ⋄ Row lines[2]]
    result ← Report ⟨verb: finance.stats.Totals, enabled: env.argv[0] ≡ "yes", table: a⟩
    _ ← ⎕ std.io.console.Print result
    0
`)
	tool := filepath.Join(*toolchain, "hapanta.exe")
	hir := filepath.Join(t.TempDir(), "Demo.hir")
	command(t, tool, nil, true, "pack", entry, "--require", "files", "--require", "argv", "-o", hir)
	artifact := contents(t, hir)
	checkProjection(t, artifact, project)
	if !bytes.Contains(artifact, []byte("acme/finance/stats")) {
		t.Fatal("package projection lost its identity")
	}
	for _, path := range sources {
		if err := os.Remove(path); err != nil {
			t.Fatal(err)
		}
	}
	command(t, tool, nil, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	if err := os.Remove(hir); err != nil {
		t.Fatal(err)
	}
	dir := filepath.Join(t.TempDir(), "customer data λ")
	if err := os.Mkdir(dir, 0700); err != nil {
		t.Fatal(err)
	}
	data, err := json.Marshal(map[string]string{"files": "read:" + dir, "argv": ""})
	if err != nil {
		t.Fatal(err)
	}
	policy := put(t, filepath.Join(t.TempDir(), "access.json"), data)
	installed := f.invoke(t, "prepare", "", "--allow-unsigned", "--policy", policy)
	if installed.Profile != "files" {
		t.Fatalf("file-backed report selected %q support", installed.Profile)
	}
	checkProjection(t, contents(t, installed.Path), project)
	for _, path := range []string{f.launcher, policy} {
		if err := os.Remove(path); err != nil {
			t.Fatal(err)
		}
	}
	for _, tt := range []struct {
		table, enabled, expected string
		fault                    bool
	}{
		{"row,col\n1,2\n3,4\n", "yes", "[row:2] [3 7]", false},
		{"row,col\n1,2,3\n4,5,6\n", "yes", "[row:2] [6 15]", false},
		{"col,row\n1,2\n3,4\n", "yes", "[row:2] [4 6]", false},
		{"row,item\n1,2\n3,4\n", "no", "[0 0]", false},
		{"row,item\n1,2\n3,4\n", "yes", "missing axis col", true},
	} {
		put(t, filepath.Join(dir, "table"), []byte(tt.table))
		result := strings.TrimSpace(string(command(t, installed.Path, f.env, !tt.fault, tt.enabled)))
		if tt.fault {
			if !strings.Contains(result, tt.expected) || !strings.Contains(result, "site-") || strings.Contains(result, project) || strings.Contains(result, ".hap") {
				t.Fatalf("unexpected public diagnostic %q", result)
			}
		} else if result != tt.expected {
			t.Fatalf("report returned %q, want %q", result, tt.expected)
		}
	}
}
