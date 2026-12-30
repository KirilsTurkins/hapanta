package app

import (
	"bytes"
	"encoding/json"
	"fmt"
	"maps"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

func application(t *testing.T, name string, grants ...string) output {
	t.Helper()
	return launch(t, name, nil, nil, grants...)
}

func launch(t *testing.T, name string, input []byte, argv []string, grants ...string) output {
	t.Helper()
	args := []string{"run", fixture(t, name)}
	for _, grant := range grants {
		args = append(args, "--grant", grant)
	}
	if len(argv) > 0 {
		args = append(append(args, "--"), argv...)
	}
	return command{stdin: input}.execute(t, tool(t), args...)
}

func TestTerminal(t *testing.T) {
	t.Run("devices", func(t *testing.T) {
		reply := launch(t, "fixtures/system/launch", nil, []string{"alpha", "β"}, "argv", "clock", "timer")
		if !bytes.Contains(reply.stdout, []byte("β")) {
			t.Fatal("Unicode argument missing")
		}
		payload := make([]byte, 256*257)
		for i := range payload {
			payload[i] = byte(i)
		}
		reply = launch(t, "fixtures/system/devices", payload, nil, "stdin", "stdout", "picker", "clipboard")
		if !bytes.Equal(payload, reply.stdout) {
			t.Fatalf("binary echo mismatch in %d bytes", len(reply.stdout))
		}
		application(t, "cases/application/startup", "lifecycle")
		application(t, "cases/network/addresses", "resolver=localhost")
	})
	t.Run("diagnostics", testObservations)
	t.Run("observation bounds", testObservationBounds)
	t.Run("identity grant", testIdentityGrant)
	t.Run("entropy", testEntropyBounds)
	t.Run("schema", testContract)
}

// Exercise the exact bounds without printing the bytes or assuming anything
// about their contents.
func testEntropyBounds(t *testing.T) {
	i := installed(t)
	src := i.write(t, `⎕ Main env ⇐
    ⟨bytes: zero⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 0
    ⟨bytes: full⟩ ↞ ⎕ env.entropy std.crypto.entropy.Bytes 65536
    above ← ⎕ env.entropy std.crypto.entropy.Bytes 65537
    huge ← ⎕ env.entropy std.crypto.entropy.Bytes 340282366920938463463374607431768211456
    below ← ⎕ env.entropy std.crypto.entropy.Bytes ¯1
    limit ← ⟨limit: ⟨⟩⟩
    zero ≢ b"" : 1
    u8[65536] ≢ ∷ full : 2
    above ≢ limit : 3
    huge ≢ limit : 4
    below ≢ limit : 5
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, src, fmt.Sprintf("entropy%d", k), append([]string{"--grant", "entropy"}, mode...)...)
		i.success(t, exe, "", "")
	}
}

func testObservations(t *testing.T) {
	log := application(t, "cases/application/telemetry", "logger", "meter", "tracer", "entropy", "vault=hapanta-test-unused").stderr
	type event struct {
		Name, Kind, Outcome string
		Labels              map[string]string
		Span                struct{ Span string }
	}
	var entries []event
	for _, raw := range bytes.Split(bytes.TrimSpace(log), []byte{'\n'}) {
		var item event
		if err := json.Unmarshal(raw, &item); err != nil {
			t.Fatal(err)
		}
		entries = append(entries, item)
	}
	if len(entries) != 5 || entries[0].Name != "test.started" || entries[1].Kind != "count" ||
		entries[2].Kind != "observation" || entries[3].Outcome != "finished" || len(entries[3].Span.Span) != 16 ||
		!maps.Equal(entries[4].Labels, map[string]string{"method": "GET"}) {
		t.Fatalf("unexpected diagnostics\n%s", log)
	}
}

func testContract(t *testing.T) {
	type response struct{ Content map[string]json.RawMessage }
	type operation struct{ Responses map[string]response }
	var doc struct {
		OpenAPI string
		Paths   map[string]map[string]operation
	}
	data := application(t, "cases/web/contracts").stdout
	if err := json.Unmarshal(data, &doc); err != nil {
		t.Fatal(err)
	}
	formats := doc.Paths["/tickets/{id}"]["put"].Responses["422"].Content
	if doc.OpenAPI != "3.1.1" || len(formats) != 2 || formats["application/json"] == nil ||
		formats["application/problem+json"] == nil {
		t.Fatalf("unexpected response schema\n%s", data)
	}
}

func directory(t *testing.T, root, name string) string {
	t.Helper()
	path := filepath.Join(root, name)
	if err := os.MkdirAll(path, 0700); err != nil {
		t.Fatal(err)
	}
	return path
}

func TestRootedFiles(t *testing.T) {
	t.Run("traversal", testDirectoryTraversal)
	dir := directory(t, t.TempDir(), "platform λ")
	root := directory(t, dir, "root")
	nested := directory(t, root, "nested")
	other := directory(t, dir, "other")
	target := save(t, filepath.Join(nested, "document"), "old")
	beyond := save(t, filepath.Join(other, "test"), "out of scope")
	save(t, filepath.Join(root, "badbytes"), "a\n\xc0\x80")
	if runtime.GOOS == "windows" {
		// A junction is available on an ordinary Windows account. Avoid
		// interpolation in the shell even when a temporary path is unusual.
		shell := command{env: []string{"HAPANTA_LINK=" + filepath.Join(root, "outside"), "HAPANTA_TARGET=" + other}}
		shell.execute(t, "powershell.exe", "-NoProfile", "-NonInteractive", "-Command",
			"$ErrorActionPreference='Stop'; New-Item -ItemType Junction -Path $env:HAPANTA_LINK -Target $env:HAPANTA_TARGET | Out-Null")
	} else if err := os.Symlink(other, filepath.Join(root, "outside")); err != nil {
		t.Fatal(err)
	}
	application(t, "fixtures/system/files", "files=rw:"+root)
	t.Run("entries", func(t *testing.T) {
		i := installed(t)
		directory(t, root, "empty")
		names := directory(t, root, "names")
		// U+E000 precedes supplementary scalars in scalar order, but follows
		// their leading surrogates in the native Windows code unit order.
		for _, name := range []string{"𐐀", "λ", "\ue000", "Z", "😀", "a"} {
			save(t, filepath.Join(names, name), "")
		}
		code := i.write(t, `⎕ Main env ⇐
    files ← env.files
    ⟨relative: names⟩ ↞ std.io.path.Relative "names"
    ⟨relative: empty⟩ ↞ std.io.path.Relative "empty"
    ⟨relative: link⟩ ↞ std.io.path.Relative "outside"
    ⟨relative: missing⟩ ↞ std.io.path.Relative "never-created"
    ⟨listed: entries⟩ ↞ ⎕ files std.io.fs.List names
    ⟨listed: none⟩ ↞ ⎕ files std.io.fs.List empty
    ⟨metadata: folder⟩ ↞ ⎕ files std.io.fs.Metadata ⟨⟩
    ⟨metadata: junction⟩ ↞ ⎕ files std.io.fs.Metadata link
    denied ← ⎕ files std.io.fs.List link
    unavailable ← ⎕ files std.io.fs.Metadata missing
    ⟨walked: all⟩ ↞ ⎕ files std.io.fs.Walk ⟨⟩
    ⟨matched: links⟩ ↞ ⎕ files std.io.fs.Glob "outside/**"
    ¬ "outside" ∊ all : 16
    "outside/test" ∊ all : 17
    links ≢ ["outside"] : 18
    entries ≢ "Z"‿"a"‿"λ"‿""‿"𐐀"‿"😀" : 10
    none ≢ ([] ∷ text[0]) : 11
    (folder.kind ≢ "directory") ∨ folder.size ≢ ⟨unknown: ⟨⟩⟩ : 12
    (junction.kind ≢ "link") ∨ junction.size ≢ ⟨unknown: ⟨⟩⟩ : 13
    denied ≢ ⟨listFailed: "unavailable"⟩ : 14
    unavailable ≢ ⟨inspectFailed: "unavailable"⟩ : 15
    0
`)
		for _, mode := range []string{"optimized", "reference"} {
			flags := []string{"--grant", "files=read:" + root}
			if mode == "reference" {
				flags = append(flags, "--no-opt")
			}
			i.success(t, i.build(t, code, mode, flags...), "", "")
		}
	})
	files, err := os.ReadDir(nested)
	if err != nil {
		t.Fatal(err)
	}
	if string(read(t, target)) != "α\nlast" || len(files) != 1 || files[0].Name() != "document" {
		t.Fatal("unexpected file publication or temporary artifact")
	}
	if string(read(t, beyond)) != "out of scope" {
		t.Fatal("operation escaped the granted root")
	}
}

func TestStorage(t *testing.T) {
	dir := directory(t, t.TempDir(), "platform λ")
	live := filepath.Join(dir, "live.hapdb")
	backup := filepath.Join(dir, "backup.hapdb")
	restored := filepath.Join(dir, "restored.hapdb")
	application(t, "fixtures/storage/sql", "database=sql::memory:")
	application(t, "cases/storage/database", "database="+live, "migrate="+live, "snapshot="+backup, "recovery="+restored)
	for _, path := range []string{live, backup, restored} {
		if !bytes.HasPrefix(read(t, path), []byte("Hapanta Data 1\r\n")) {
			t.Fatalf("bad storage header in %s", path)
		}
	}
	application(t, "cases/application/jobs", "database="+live, "queue="+live, "operator="+live)
	store := filepath.Join(dir, "journal.hapdb")
	for _, op := range []struct{ prefix, expected string }{{"init:", "created"}, {"", "reopened"}} {
		result := application(t, "cases/storage/journal", "journal="+op.prefix+store)
		if strings.TrimSpace(string(result.stdout)) != op.expected {
			t.Fatalf("journal returned %q", result.stdout)
		}
	}
}

// Each metric fixes its label keys. Reordering those keys must not consume
// a second slot, even when the last free slot has already been used.
func testObservationBounds(t *testing.T) {
	env := installed(t)
	src := env.write(t, `⎕ Main env ⇐
    details ← ⟨message: "two\nlines λ", quote: "\"\\", value: ¯9i32, equal: false⟩
    event ← ⟨name: "batch.done", level: "info", fields: details, ignored: "do not log"⟩
    accepted ← ⟨accepted: ⟨⟩⟩
    first ← ⎕ env.logger std.telemetry.log.Emit event
    first ≢ accepted : 1
    sample ← ⟨name: "batch", unit: "calls", value: 1⟩
    ⎕ Publish keys ← ⎕ env.meter std.telemetry.metric.Count sample ∪ ⟨labels: keys⟩
    ⎕ Loop i ←
        i = 256 : true
        reply ← ⎕ Publish ⟨status: std.text.Show i, method: "PUT"⟩
        reply ≢ accepted : false
        ⎕ Loop i + 1
    full ← ⎕ Loop 0
    ¬ full : 2
    repeated ← ⎕ Publish ⟨method: "PUT", status: "255"⟩
    repeated ≢ accepted : 3
    above ← ⎕ Publish ⟨method: "PUT", status: "256"⟩
    above ≢ ⟨rejected: ⟨⟩⟩ : 4
    0
`)
	for k, mode := range bothModes {
		exe := env.build(t, src, fmt.Sprintf("observe%d", k), append([]string{"--grant", "logger", "--grant", "meter"}, mode...)...)
		out, stderr := env.invoke(t, exe, "", 0)
		lines := strings.Split(strings.TrimSpace(stderr), "\n")
		if out != "" || len(lines) != 258 || strings.Contains(stderr, "do not log") {
			t.Fatalf("unexpected diagnostics, %d lines", len(lines))
		}
		var event struct {
			Fields struct {
				Message, Quote string
				Value          int
				Equal          *bool
			}
		}
		if err := json.Unmarshal([]byte(lines[0]), &event); err != nil {
			t.Fatal(err)
		}
		f := event.Fields
		if f.Message != "two\nlines λ" || f.Quote != "\"\\" || f.Value != -9 || f.Equal == nil || *f.Equal {
			t.Fatal("scalar fields did not survive JSON escaping")
		}
		for i, s := range lines[1:] {
			var m struct {
				Metric, Kind, Unit string
				Value              int
				Labels             map[string]string
			}
			if err := json.Unmarshal([]byte(s), &m); err != nil {
				t.Fatal(err)
			}
			if m.Metric != "batch" || m.Kind != "count" || m.Unit != "calls" || m.Value != 1 || !maps.Equal(m.Labels, map[string]string{"method": "PUT", "status": fmt.Sprint(min(255, i))}) {
				t.Fatalf("unexpected metric at index %d", i)
			}
		}
	}
}
