package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestDiscardLint(t *testing.T) {
	env := installed(t)
	source := `Require true ← ⟨⟩
Area sides ⇐
    valid ← Require ∧/ sides > 0
    ×/ sides
`
	env.write(t, source)
	lint := func(exit int) string {
		t.Helper()
		cmd := command{dir: env.work, isolated: true, exit: exit, silentExit: true}
		out := cmd.execute(t, tool(t), "lint", "--compact", "--only=H101", "case.hap")
		if len(out.stderr) != 0 {
			t.Fatalf("unexpected lint error: %s", out.stderr)
		}
		return string(out.stdout)
	}
	requireText(t, lint(1), "case.hap:3:5: warning [H101]", "Unused 'valid'", "_ ← expression")
	env.write(t, strings.Replace(source, "valid ←", "_ ←", 1))
	if result := lint(0); result != "" {
		t.Fatalf("discard still reported as a binding: %s", result)
	}
}

func TestDiscard(t *testing.T) {
	env := installed(t)
	input := env.write(t, `Require true ← ⟨⟩
Require false ← ↯ "discard check rejected"
Check ok ←
    _ ← Require ok
    _ ← Require true
    42
⎕ Main env ⇐
    _ ← std.io.console.Print 99
    _ ← ⎕ std.io.console.Print 1
    answer ← Check env.argv[0] ≡ "pass"
    _ ← ⎕ std.io.console.Print answer
    0
`)
	report := readReport(t, run(t, "inspect", input))
	if len(report.Diagnostics) != 0 {
		t.Fatal(report.Diagnostics)
	}
	for _, symbol := range report.Symbols {
		if symbol.Name == "_" {
			t.Fatal("discard must not introduce a binding", symbol)
		}
	}
	for k, mode := range bothModes {
		exe := env.build(t, input, fmt.Sprintf("discard%d", k), append([]string{"--grant", "argv"}, mode...)...)
		out, err := env.invoke(t, exe, "", 0, "pass")
		if strings.TrimSpace(out) != "1\n42" || err != "" {
			t.Fatalf("discard reordered or performed a request: %q, %q", out, err)
		}
		out, err = env.invoke(t, exe, "", 1, "fail")
		if strings.TrimSpace(out) != "1" {
			t.Fatalf("request ran after failure: %q", out)
		}
		requireText(t, err, "discard check rejected")
	}
	requireText(t, reject(t, "check", env.write(t, "_ ⇐ 7\n")), "a discard cannot be shared")
	requireText(t, reject(t, "check", env.write(t, "F x ←\n    _ ← x\n")), "equation needs a final value")
	reject(t, "check", env.write(t, "F x ←\n    _ ← ⎕ std.io.console.Print x\n    x\n"))
}
