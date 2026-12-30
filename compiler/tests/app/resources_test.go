package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestApplicationResources(t *testing.T) {
	env := installed(t)
	app := env.write(t, `
⎕ Main env ⇐
    files ← env.resources
    files.binary ≢ 0u8‿65u8‿255u8‿0u8‿127u8 : ⟨status: 1, diagnostic: "binary changed"⟩
    files.empty ≢ b"" : ⟨status: 2, diagnostic: "empty changed"⟩
    files.lines ≢ b"x=1\r\n" : ⟨status: 3, diagnostic: "newlines changed"⟩
    ⟨status: 0, help: text ⊥ files.label⟩
`)
	binary := save(t, filepath.Join(env.work, "bytes.bin"), "\x00A\xff\x00\x7f")
	empty := save(t, filepath.Join(env.work, "empty"), "")
	lines := save(t, filepath.Join(env.work, "application.properties"), "x=1\r\n")
	label := save(t, filepath.Join(env.work, "data = λ.txt"), "first")
	resources := []string{"--resource", "binary=" + binary, "--resource", "empty=" + empty,
		"--resource", "lines=" + lines, "--resource", "label=" + label}
	env.compiler(t, append([]string{"check", app}, resources...)...)
	first := env.build(t, app, "first", resources...)
	save(t, label, "second")
	second := env.build(t, app, "second", append(resources, "--no-opt", "--grant", "argv")...)
	for _, file := range []string{binary, empty, lines, label} {
		if err := os.Remove(file); err != nil {
			t.Fatal(err)
		}
	}
	env.success(t, first, "", "first")
	env.success(t, second, "", "second")

	script := source(t, "1 + 1")
	for _, tc := range []struct {
		why  string
		args []string
	}{
		{"expected --resource", []string{"run", app, "--resource", "missingname"}},
		{"expected --resource", []string{"run", app, "--resource", "=" + app}},
		{"expected --resource", []string{"run", app, "--resource", "label="}},
		{"invalid resource field name", []string{"run", app, "--resource", "a.b=" + app}},
		{"duplicate resource name", []string{"run", app, "--resource", "a=" + app, "--resource", "a=" + script}},
		{"expected a resource file", []string{"run", app, "--resource", "a=" + binary}},
		{"expected a resource file", []string{"run", app, "--resource", "a=" + env.work}},
		{"resources require an exported", []string{"run", script, "--resource", "a=" + app}},
		{"resources require an exported", []string{"check", script, "--resource", "a=" + app}},
	} {
		if got := reject(t, tc.args...); !strings.Contains(got, tc.why) {
			t.Errorf("%v: expected %q in %q", tc.args, tc.why, got)
		}
	}
	reject(t, "test", app, "--resource", "x="+app)
	reject(t, "build", app, "--resource", "x="+app, "--tests", "-o", filepath.Join(env.work, "bad.exe"))
	reject(t, "kernels", app, "--resource", "x="+app, "-o", filepath.Join(env.work, "bad.obj"))
}
