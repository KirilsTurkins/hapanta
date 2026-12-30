package app

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"unicode/utf16"
)

// Permission errors must be returned before attempting the unrelated operation.
// Run the resulting programs from outside the source and build directories.
func TestProtocolGrants(t *testing.T) {
	i := installed(t)
	// The protocol port finds the compiler beside its host tool.
	if err := os.WriteFile(filepath.Join(i.work, filepath.Base(tool(t))), read(t, tool(t)), 0700); err != nil {
		t.Fatal(err)
	}
	input := save(t, filepath.Join(i.work, "checked.hap"), "value ← 2\n")
	program := fmt.Sprintf(`⎕ Main env ⇐
    payload ← ⟨paths: [%q], documents: []⟩
    ⟨analysis: result⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect payload
    ⟨failed: noControl⟩ ↞ ⎕ env.analysis std.dev.debug.Control "close"
    ⟨failed: noLaunch⟩ ↞ ⎕ env.analysis std.dev.debug.Prepare ⟨⟩
    ⟨failed: noRead⟩ ↞ ⎕ env.debug std.dev.analysis.Inspect payload
    ⟨failed: noEvents⟩ ↞ ⎕ env.analysis std.dev.debug.Receive ⟨⟩
    ⟨failed: noInput⟩ ↞ ⎕ env.debug std.dev.analysis.Receive ⟨⟩
    ⟨ok: _⟩ ↞ ⎕ env.debug std.dev.debug.Control "close"
    ⟨input: chunk⟩ ↞ ⎕ env.analysis std.dev.analysis.Receive ⟨⟩
    first ← ⎕ std.io.console.Print noControl
    second ← ⎕ std.io.console.Print noLaunch
    third ← ⎕ std.io.console.Print noRead
    rejected ← ⎕ std.io.console.Print (noControl ≡ noEvents) ∧ noRead ≡ noInput
    input ← ⎕ std.io.console.Print (0 < ≢ result) ∧ chunk ≡ b"untouched"
    0
`, filepath.ToSlash(input))
	src := i.write(t, program)
	exe := i.build(t, src, "tools", "--grant", "analysis", "--grant", "debug")
	i.success(t, exe, "untouched", "process supervision requires a debug grant\nprocess supervision requires a debug grant\nsource inspection requires an analysis grant\ntrue\ntrue")
	for _, slot := range []string{"editor", "editor=combined"} {
		requireText(t, reject(t, "check", src, "--grant", slot), "unknown launch slot editor")
	}
	reject(t, "standard", "std.editor")
	reject(t, "source", "std.editor.Receive")
	reject(t, "check", i.write(t, "Read ← std.editor.Receive\n"))
	reject(t, "_inspect", input, src)
	t.Run("batch", checkSourceTransport)
	t.Run("debug", checkDebugRequests)
}

func checkDebugRequests(t *testing.T) {
	i := installed(t)
	src := i.write(t, `⎕ Main env ⇐
    name ← "does-not-exist.hap"
    nul ← text ⊥ [0u8]
    ⟨failed: empty⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨⟩
    ⟨failed: path⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: (name , nul)⟩
    ⟨failed: stdin⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, stdin: nul⟩
    ⟨failed: flagType⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, noDebug: 1⟩
    ⟨failed: args⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, args: "bad"⟩
    ⟨failed: word⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, args: (⊂ "ok")‿(⊂ 0)⟩
    ⟨failed: grant⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, grants: [""]⟩
    ⟨failed: cmd⟩ ↞ ⎕ env.debug std.dev.debug.Control "unknown"
    ⟨failed: start⟩ ↞ ⎕ env.debug std.dev.debug.Control "start"
    ⟨failed: missing⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name⟩
    ⟨failed: dense⟩ ↞ ⎕ env.debug std.dev.debug.Prepare ⟨program: name, args: "a"‿"b", grants: ["argv"]⟩
    ⟨ok: _⟩ ↞ ⎕ env.debug std.dev.debug.Control "close"
    (path ≢ empty) ∨ dense ≢ missing : 1
    printed ← ⎕ std.io.console.Print "\n" std.text.Join empty‿stdin‿flagType‿args‿word‿grant‿cmd‿start‿missing
    0
`)
	const expected = `expected a program path
invalid working directory or input path
expected a noDebug flag
expected a vector of debug arguments
expected debug arguments without NUL
empty program grant
unknown debug command
no debug session
program must be a .hap source file or a Hapanta package directory`
	for k, mode := range bothModes {
		exe := i.build(t, src, fmt.Sprintf("debug%d", k), append([]string{"--grant", "debug"}, mode...)...)
		i.success(t, exe, "", expected)
	}
}

// Compare the source-written encoder with the independent Go framing in
// the CLI tests. Relative paths must use the caller's working directory.
func checkSourceTransport(t *testing.T) {
	i := installed(t)
	host := directory(t, i.work, "tool")
	if err := os.WriteFile(filepath.Join(host, filepath.Base(tool(t))), read(t, tool(t)), 0700); err != nil {
		t.Fatal(err)
	}
	root, lib := "caller λ.hap", "maths.hap"
	overlay := "⍝ 🚀 double\r\nDouble n ⇐ n × 2\r\n"
	saved := "Single n ⇐ n\n"
	save(t, filepath.Join(i.work, root), "answer ← here.maths.Double 21\n")
	save(t, filepath.Join(i.work, lib), saved)
	program := fmt.Sprintf(`⎕ Main env ⇐
    docs ← [⟨path: %q, text: %q⟩ ⋄ ⟨path: "blank.hap", text: ""⟩]
    payload ← ⟨paths: [%q ⋄ %q ⋄ "blank.hap"], documents: docs⟩
    ⟨analysis: result⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect payload
    ⟨failed: empty⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [], documents: []⟩
    ⟨failed: path⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [""], documents: []⟩
    ⟨failed: duplicate⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [%q], documents: (docs , docs)⟩
    ⟨failed: invalid⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [%q], documents: [⟨path: "oops"⟩]⟩
    ok ← (0 < ≢ duplicate) ∧ (0 < ≢ invalid) ∧ (0 < ≢ empty) ∧ 0 < ≢ path
    ¬ ok : 1
    ⟨failed: missing⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: ["bad"]⟩
    ⟨failed: scalar⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: "bad", documents: []⟩
    ⟨failed: form⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: text[1], documents: []⟩
    ⟨failed: rows⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: ["bad"], documents: [3]⟩
    ⟨failed: count⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [513] std.array.Fill "bad", documents: []⟩
    long ← {⍵ , ⍵}⍣14 "🚀"
    ⟨failed: size⟩ ↞ ⎕ env.analysis std.dev.analysis.Inspect ⟨paths: [long], documents: []⟩
    "" ∊ missing‿scalar‿form‿rows‿count‿size : 2
    written ← ⎕ std.io.console.Print text ⊥ result
    0
`, lib, overlay, root, lib, root, root)
	input := i.write(t, program)
	for _, mode := range []string{"optimized", "reference"} {
		args := []string{"--grant", "analysis"}
		if mode == "reference" {
			args = append(args, "--no-opt")
		}
		exe := i.build(t, input, filepath.Join("tool", mode), args...)
		result := command{isolated: true, dir: i.work}.execute(t, exe)
		var reports []sourceReport
		if err := json.Unmarshal(result.stdout, &reports); err != nil || len(reports) != 3 {
			t.Fatalf("%s source transport: %v: %.500s", mode, err, result.stdout)
		}
		for index, name := range []string{root, lib, "blank.hap"} {
			report := reports[index]
			if report.File != filepath.ToSlash(filepath.Join(i.work, name)) || len(report.Diagnostics) > 0 {
				t.Fatalf("%s unexpected report for %s: %s %v", mode, name, report.File, report.Diagnostics)
			}
		}
		if reports[1].symbol(t, 1, "Double").Documentation != "🚀 double" || len(reports[2].Tokens) != 0 {
			t.Fatalf("%s overlay changed", mode)
		}
	}
	if string(read(t, filepath.Join(i.work, lib))) != saved {
		t.Fatal("source inspection wrote an overlay to disk")
	}
}

type checkpoint struct {
	File, Module, Name                                                         string
	Site, Line, Column, EndLine, EndColumn, DeclarationLine, DeclarationColumn int
	Entry                                                                      bool
}

func TestCheckpointMap(t *testing.T) {
	t.Run("tool_sources", checkToolCheckpoints)
	i := installed(t)
	const head = "Label n ⇐ "
	const body = "\"🚀\" , std.text.Show n"
	src := i.write(t, head+body+"  ⍝ Note\r\n"+`State n ←
    item ← ⟨field: n,
            more: n⟩
    item
⎕ Main _ ⇐
    out ← ⎕ std.io.console.Print Label (State 10).field
    0
`)
	target := filepath.Join(i.work, "map.json")
	exe := i.build(t, src, "sites", "--debug", "--debug-map", target)
	i.success(t, exe, "", "🚀10")
	var points []checkpoint
	if err := json.Unmarshal(read(t, target), &points); err != nil {
		t.Fatal(err)
	}
	if len(points) != 5 {
		t.Fatalf("expected one point per executable statement, got %+v", points)
	}
	seen := map[int]bool{}
	for n, p := range points {
		if seen[p.Site] || p.Site < 1 || p.Site > len(points) || p.File != filepath.ToSlash(src) || !strings.HasSuffix(p.Module, "/case") {
			t.Fatalf("invalid site %+v", p)
		}
		seen[p.Site] = true
		if p.Entry != (n == 0 || n == 1 || n == 3) {
			t.Fatalf("entry %+v", p)
		}
		if p.EndLine < p.Line || p.EndLine == p.Line && p.EndColumn <= p.Column {
			t.Fatalf("range %+v", p)
		}
	}
	width := func(s string) int { return len(utf16.Encode([]rune(s))) }
	if p := points[0]; p.Name != "Label" || p.Column != 1+width(head) || p.EndColumn != 1+width(head+body) || p.Line != 1 || p.EndLine != 1 || p.DeclarationLine != 1 || p.DeclarationColumn != 1 {
		t.Fatal(p)
	}
	if p := points[1]; p.Name != "State" || p.Line != 3 || p.EndLine != 4 || p.EndColumn != 21 || p.DeclarationLine != 2 {
		t.Fatal(p)
	}
	if p := points[3]; p.Name != "Main" || p.DeclarationColumn != 3 || p.DeclarationLine != 6 {
		t.Fatal(p)
	}
	requireText(t, reject(t, "build", src, "--debug-map", target), "hapanta")
}

func TestCheckpointPublication(t *testing.T) {
	i := installed(t)
	src := i.write(t, "⎕ Main _ ⇐\n    answer ← 21\n    printed ← ⎕ std.io.console.Print answer + answer\n    0\n")
	target := filepath.Join(i.work, "map.json")
	// The driver should reject all conflicting destinations before publishing
	// any output. Windows also folds the case of both names.
	program, object := filepath.Join(i.work, "stage"), filepath.Join(i.work, "kept.o")
	if runtime.GOOS == "windows" {
		program += ".exe"
		object = filepath.Join(i.work, "kept.obj")
	}
	conflict := object
	if runtime.GOOS == "windows" {
		conflict = strings.ToUpper(object)
	}
	sourceData := string(read(t, src))
	args := []string{"build", src, "--debug", "--object", object, "-o", program, "--debug-map"}
	for _, path := range []string{src, program, conflict} {
		requireText(t, reject(t, append(args, path, "--force")...), "checkpoint map conflicts")
	}
	save(t, target, "existing metadata")
	requireText(t, reject(t, append(args, target)...), "--force")
	if string(read(t, target)) != "existing metadata" || string(read(t, src)) != sourceData {
		t.Fatal("overwrote a protected input")
	}
	for _, path := range []string{program, object} {
		if _, err := os.Stat(path); !os.IsNotExist(err) {
			t.Fatal("published partial output", path)
		}
	}
	i.compiler(t, append(args, target, "--force")...)
	var replaced []struct{ Site int }
	if err := json.Unmarshal(read(t, target), &replaced); err != nil || len(replaced) != 3 || replaced[0].Site == 0 {
		t.Fatal("map replacement", err)
	}
	i.success(t, program, "", "42")
}
