package app

import (
	"path/filepath"
	"strings"
	"testing"
)

// Exercise one exported parser over an actual input stream. Use a single
// process for the corpus to cover repeated calls and preserve empty lines.
func checkLineApplication(t *testing.T, evaluate string, cases, expected []string) string {
	t.Helper()
	return checkLineAppCompiler(t, tool(t), evaluate, cases, expected)
}

func checkLineAppCompiler(t *testing.T, exe, evaluate string, cases, expected []string) string {
	t.Helper()
	return checkLineModes(t, exe, evaluate, cases, expected, bothModes)
}

func checkLineModes(t *testing.T, exe, evaluate string, cases, expected []string, modes [][]string) string {
	t.Helper()
	return checkLineProgram(t, exe, evaluate, "Evaluate line.text", cases, expected, modes)
}

// A request evaluator can exercise borrowed sources and exchange adapters.
// Use the same input framing and exact comparisons in both execution modes.
func checkRequestLines(t *testing.T, evaluate string, cases, expected []string) string {
	t.Helper()
	return checkLineProgram(t, tool(t), evaluate, "⎕ Evaluate line.text", cases, expected, bothModes)
}

func checkLineProgram(t *testing.T, exe, evaluate, call string, cases, expected []string, modes [][]string) string {
	t.Helper()
	if len(cases) != len(expected) || len(cases) == 0 {
		t.Fatal("expected one result per input line")
	}
	program := source(t, evaluate+`
⎕ Read lines ←
    ⟨item: line⟩ ↞ ⎕ lines std.task.stream.Next ⟨⟩
    result ← `+call+`
    done ← ⎕ std.io.console.Print result
    ⎕ Read lines
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "cases", run: Read⟩
    ⟨end: ⟨⟩⟩ ≡ reply : 0
    failed ← ⎕ std.io.console.Print reply
    1
`)
	dir := filepath.Dir(program)
	save(t, filepath.Join(dir, "cases"), strings.Join(cases, "\n")+"\n")
	files := "files=read:" + dir
	ir := execute(t, false, exe, "explain", program, "--grant", files, "--ir")
	for _, flags := range modes {
		output := execute(t, false, exe, append([]string{"run", program, "--grant", files}, flags...)...)
		got := strings.Split(strings.TrimSuffix(output, "\n"), "\n")
		if len(got) != len(expected) {
			t.Fatalf("%v returned %d results for %d values", flags, len(got), len(expected))
		}
		for j, v := range got {
			if v != expected[j] {
				t.Fatalf("%v case %d got %q, want %q for %q", flags, j, v, expected[j], cases[j])
			}
		}
	}
	return ir
}
