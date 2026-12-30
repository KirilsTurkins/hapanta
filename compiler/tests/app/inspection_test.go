package app

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"testing"
	"unicode/utf16"
	"unicode/utf8"
)

func TestInspectResources(t *testing.T) {
	root := t.TempDir()
	dir := directory(t, root, "resources")
	save(t, filepath.Join(dir, "setup λ.json"), "{}")
	save(t, filepath.Join(root, "package.hap"), `⟨name: "demo/app", entry: "app.Main", resources: ⟨installer: "resources/setup λ.json"⟩⟩`)
	out := command{dir: root}.execute(t, tool(t), "inspect", "--resources", ".")
	var paths map[string]string
	if err := json.Unmarshal(out.stdout, &paths); err != nil || len(paths) != 1 || paths["installer"] != "resources/setup λ.json" {
		t.Fatalf("unexpected resource map %s (%v)", out.stdout, err)
	}

	save(t, filepath.Join(root, "package.hap"), `⟨name: "demo/app", entry: "app.Main", resources: ⟨installer: "../outside.json"⟩⟩`)
	bad := command{dir: root, failure: true}.execute(t, tool(t), "inspect", "--resources", ".")
	requireText(t, string(bad.stderr), "expected a relative resource file")
}

type sourceRange struct {
	Line, Column, Width, UTF16Column, UTF16Width int
}
type sourceToken struct {
	sourceRange
	Name, Key                     string
	Kind, SemanticKind, Modifiers int
	Declaration                   bool
}
type sourceCall struct {
	sourceRange
	Caller, Callee string
	Valence        int
}
type sourceSymbol struct {
	sourceToken
	Binding, Signature, Documentation, Role, File, Type, Shape       string
	KnownShape, Form, Shared, Effect                                 bool
	StartLine, StartColumn, EndLine, EndColumn, StartUTF16, EndUTF16 int
}
type sourceReport struct {
	Schema              int
	File                string
	Symbols             []sourceSymbol
	Calls               []sourceCall
	Tokens, References  []sourceToken
	Forms, Dependencies []string
	Aliases             []struct{ Name, Key string }
	Diagnostics         []struct {
		sourceToken
		Stage, File, Message string
	}
}

func readReport(t *testing.T, data string) sourceReport {
	t.Helper()
	var result sourceReport
	if err := json.Unmarshal([]byte(data), &result); err != nil || result.Schema != 1 || result.File == "" {
		t.Fatalf("analysis failed %v\n%s", err, data)
	}
	return result
}
func (d sourceReport) symbol(t *testing.T, line int, name string) sourceSymbol {
	t.Helper()
	for _, s := range d.Symbols {
		if s.File == d.File && s.Name == name && line == s.Line {
			if s.Binding == "" {
				t.Fatalf("missing binding for %+v", s)
			}
			return s
		}
	}
	t.Fatalf("no %s on row %d among %+v", name, line, d.Symbols)
	return sourceSymbol{}
}

func (d sourceReport) uses(t *testing.T, s sourceSymbol, positions ...[2]int) {
	t.Helper()
	var got [][2]int
	for _, u := range d.References {
		if u.Key != s.Binding {
			continue
		}
		if u.Width != utf8.RuneCountInString(s.Name) || u.UTF16Width != len(utf16.Encode([]rune(s.Name))) {
			t.Fatalf("bad reference width: %+v for %+v", u, s)
		}
		got = append(got, [2]int{u.Line, u.Column})
	}
	if !slices.Equal(got, positions) {
		t.Fatalf("occurrences of %s at %s were %v, want %v", s.Name, s.Binding, got, positions)
	}
}

func TestSourceInspection(t *testing.T) {
	i := installed(t)
	src := i.write(t, `base ← 7
Outer n∷ℤ ←
    Read _ ← base + n
    base ← n + 1
    Use k ← base + Read k
    Use n
copy ← base
item ← ⟨base: copy⟩
view ← item.base
Choose x∷ℤ ← x + 1
Choose x∷text ← x
answer ← Choose base
Down n ←
    n = 0 : n
    Down n - 1
`)
	d := readReport(t, run(t, "inspect", src))
	if len(d.Diagnostics) != 0 {
		t.Fatal(d.Diagnostics)
	}
	if len(d.Forms) != 16 || !slices.Contains(d.Forms, "ℤ") {
		t.Fatal(d.Forms)
	}
	base := d.symbol(t, 0, "base")
	d.uses(t, base, [2]int{0, 0}, [2]int{2, 13}, [2]int{6, 7}, [2]int{11, 16})
	d.uses(t, d.symbol(t, 3, "base"), [2]int{3, 4}, [2]int{4, 12})
	d.uses(t, d.symbol(t, 1, "n"), [2]int{1, 6}, [2]int{2, 20}, [2]int{3, 11}, [2]int{5, 8})
	d.uses(t, d.symbol(t, 6, "copy"), [2]int{6, 0}, [2]int{7, 14})
	d.uses(t, d.symbol(t, 12, "Down"), [2]int{12, 0}, [2]int{14, 4})
	a, b := d.symbol(t, 9, "Choose"), d.symbol(t, 10, "Choose")
	if a.Binding != b.Binding || a.Signature == b.Signature {
		t.Fatal(a, b)
	}
	d.uses(t, a, [2]int{9, 0}, [2]int{10, 0}, [2]int{11, 9})
	if base.Type != "ℤ" || !base.KnownShape || base.Shape != "" || base.Key != "" || base.Shared {
		t.Fatal(base)
	}
	outer := d.symbol(t, 1, "Outer")
	if outer.EndLine != 5 || outer.EndColumn != 9 || outer.Role != "equation" {
		t.Fatal(outer)
	}
	if tok := d.Tokens[0]; tok.Modifiers&1 == 0 {
		t.Fatalf("declaration flag: %+v", tok)
	}
	// A JSON result is available even when a compilation would reject the input.
	for _, bad := range []struct {
		source, stage string
		col, width    int
	}{
		{"⍝ gone\r\nvalue ← Unknown 3", "checking", 8, 7},
		{"value ← std.text.NoSuch 3", "resolution", 17, 6},
		{"value ← \"🚀\" , Missing 3", "checking", 14, 7},
		{"value ← 1 * 2", "syntax", 10, 1},
		{"value ← ⟨name: \"🚀\" , \"done\"⟩", "syntax", 19, 1},
		{"value ← ⟨name: \"a\" , (Name 0)⟩", "syntax", 19, 1},
	} {
		file := i.write(t, bad.source)
		rejected := reject(t, "check", file)
		row := readReport(t, run(t, "inspect", file))
		if len(row.Diagnostics) != 1 {
			t.Errorf("%q: %+v", bad.source, row.Diagnostics)
			continue
		}
		fault := row.Diagnostics[0]
		if fault.Stage != bad.stage || fault.Column != bad.col || fault.Width != bad.width || !strings.Contains(rejected, fault.Message) {
			t.Errorf("%q: %+v vs %s", bad.source, fault, rejected)
		}
		if strings.Contains(bad.source, "🚀") && fault.UTF16Column != fault.Column+1 {
			t.Error(fault)
		}
	}
}

func TestSourceSnapshot(t *testing.T) {
	i := installed(t)
	src := i.write(t, "result ← here.extra.Add 21\n")
	file := filepath.Join(i.work, "extra.hap")
	missing := readReport(t, run(t, "inspect", src))
	if len(missing.Diagnostics) == 0 || !slices.Contains(missing.Dependencies, filepath.ToSlash(file)) {
		t.Fatal(missing)
	}
	saved := "Double x ⇐ x × 2\n"
	save(t, file, saved)
	text := "⍝ Arithmetic 🚀.\r\n\r\n⍝ New definition.\r\nAdd x ⇐ x + 1\r\nSub x ⇐ x - 1\r\nprivate ← 10\r\n"
	part := func(s string) string { return fmt.Sprintf("%d\n%s", len(s), s) }
	data := part(file) + part(text)
	overlay := filepath.Join(i.work, "snapshot")
	roots := "2\n" + part(src) + part(file)
	save(t, overlay, roots+data)
	var reports []sourceReport
	output := run(t, "inspect", "--batch", overlay)
	if err := json.Unmarshal([]byte(output), &reports); err != nil || len(reports) != 2 {
		t.Fatalf("snapshot reports: %v: %s", err, output)
	}
	d := reports[0]
	if len(d.Diagnostics) != 0 {
		t.Fatal(d.Diagnostics)
	}
	var names []string
	var add sourceSymbol
	for _, s := range d.Symbols {
		if s.File != filepath.ToSlash(file) {
			continue
		}
		names = append(names, s.Name)
		if s.Name == "Add" {
			add = s
		}
	}
	if !slices.Equal(names, []string{"extra", "Add", "Sub"}) || add.Documentation != "New definition." || !add.Shared {
		t.Fatal(names, add)
	}
	d.uses(t, add, [2]int{0, 20})
	lib := reports[1]
	if dev := lib.symbol(t, 3, "Add"); dev.Binding != add.Binding {
		t.Fatal(dev, add)
	}
	if original, err := os.ReadFile(file); err != nil || string(original) != saved {
		t.Fatal("analysis touched a source file")
	}
	for _, bad := range []string{"-2\n", "99\nshort", data + data} {
		reject(t, "inspect", "--batch", save(t, overlay, roots+bad))
	}
}

// A broken line may be discarded, but its original bytes must never leak
// through the documentation attached to the next valid declaration.
func TestInspectionRecovery(t *testing.T) {
	env := installed(t)
	for _, bad := range []string{"\xc0\x80", "\xe2", "\x80", "\xed\xa0\x80", "\x00"} {
		input := "⍝ invalid " + bad + "\r\nKeep n ⇐ n\r\n⍝ valid 🚀\r\nafter ← Keep 1\r\n"
		src := env.write(t, input)
		raw := run(t, "inspect", src)
		if !utf8.ValidString(raw) {
			t.Fatalf("inspection returned invalid UTF-8 for %x", bad)
		}
		report := readReport(t, raw)
		if len(report.Diagnostics) != 1 || report.Diagnostics[0].Stage != "syntax" || report.Diagnostics[0].Line != 0 {
			t.Fatalf("wrong diagnostic for %x: %+v", bad, report.Diagnostics)
		}
		keep := report.symbol(t, 1, "Keep")
		if keep.Documentation != "" || report.symbol(t, 3, "after").Documentation != "valid 🚀" {
			t.Fatalf("invalid comment accepted or valid comment lost for %x", bad)
		}
		report.uses(t, keep, [2]int{1, 0}, [2]int{3, 8})
	}
}

func TestInvalidSourceBatch(t *testing.T) {
	env := installed(t)
	main := env.write(t, "valid ← 1\n")
	missing := filepath.Join(env.work, "missing.hap")
	field := func(x string) string { return fmt.Sprintf("%d\n%s", len(x), x) }
	roots := "2\n" + field(main) + field(missing)
	file := filepath.Join(env.work, "bad-request.bin")
	for _, malformed := range []string{
		roots,
		roots + field(missing) + "3\nxx",
		roots + field(missing) + "008388609\n",
		roots + field(missing) + field("") + field(missing) + field(""),
		roots + field(missing) + field("") + "01\n",
		"4294967295\n",
	} {
		out := command{failure: true}.execute(t, tool(t), "inspect", "--batch", save(t, file, malformed))
		if len(out.stdout) != 0 {
			t.Errorf("error %s produced partial reports %q", out.stderr, out.stdout)
		}
	}
	// Windows identities fold casing. Linux permits distinct sources
	// whose filenames differ only in case.
	other := filepath.Join(env.work, "Missing.hap")
	pair := "2\n" + field(missing) + field(other) + field(missing) + field("x ← 1") + field(other) + field("y ← 2")
	if runtime.GOOS == "windows" {
		requireText(t, reject(t, "inspect", "--batch", save(t, file, pair)), "duplicate source overlay")
	} else {
		var separate []sourceReport
		report := run(t, "inspect", "--batch", save(t, file, pair))
		if err := json.Unmarshal([]byte(report), &separate); err != nil || len(separate) != 2 || separate[0].File == separate[1].File {
			t.Fatalf("case-sensitive overlay paths were merged: %v %s", err, report)
		}
	}
	// A genuinely empty buffer is distinct from a missing root.
	var reports []sourceReport
	data := run(t, "inspect", "--batch", save(t, file, roots+field(missing)+field("")))
	if err := json.Unmarshal([]byte(data), &reports); err != nil || len(reports) != 2 || len(reports[1].Diagnostics) != 0 || len(reports[1].Tokens) != 0 {
		t.Fatalf("empty document failed %v: %s", err, data)
	}
}

// Multiple importers share one immutable group of overlays, with independent
// diagnostics and dependency lists. The order follows the requested roots.
func TestSourceBatch(t *testing.T) {
	env := installed(t)
	main := env.write(t, "saved ← 0\n")
	lib := filepath.Join(env.work, "tools.hap")
	other := filepath.Join(env.work, "unrelated 🚀.hap")
	contents := "Double x ⇐ x × 2\r\n"
	body := "base ← 9\r\nunfinished ← (1 +\r\nvalue ← here.tools.Double base\r\ninvalid ←\r\ncopy ← value\r\n"
	field := func(x string) string { return fmt.Sprintf("%d\n%s", len(x), x) }
	payload := field(main) + field(body) + field(lib) + field(contents) + field(other) + field("separate ← 3\n")
	roots := "3\n" + field(other) + field(main) + field(lib)
	file := filepath.Join(env.work, "request.bin")
	var reports []sourceReport
	data := run(t, "inspect", "--batch", save(t, file, roots+payload))
	if err := json.Unmarshal([]byte(data), &reports); err != nil || len(reports) != 3 {
		t.Fatalf("batch response %v: %s", err, data)
	}
	for i, want := range []string{other, main, lib} {
		if reports[i].Schema != 1 || reports[i].File != filepath.ToSlash(want) {
			t.Fatal(reports[i])
		}
	}
	if len(reports[0].Diagnostics)+len(reports[2].Diagnostics) != 0 || slices.Contains(reports[2].Dependencies, filepath.ToSlash(main)) {
		t.Fatal("cross-document invalidation", reports)
	}
	app := reports[1]
	if len(app.Diagnostics) != 2 || app.Diagnostics[0].Line != 1 || app.Diagnostics[1].Line != 3 || !slices.Contains(app.Dependencies, filepath.ToSlash(lib)) {
		t.Fatal(app.Diagnostics, app.Dependencies)
	}
	app.uses(t, app.symbol(t, 0, "base"), [2]int{0, 0}, [2]int{2, 26})
	app.uses(t, app.symbol(t, 2, "value"), [2]int{2, 0}, [2]int{4, 7})
	app.uses(t, reports[2].symbol(t, 0, "Double"), [2]int{2, 19})
	if string(read(t, main)) != "saved ← 0\n" {
		t.Fatal("modified original")
	}
	for _, path := range []string{lib, other} {
		if _, err := os.Stat(path); !os.IsNotExist(err) {
			t.Fatal("created virtual file", path)
		}
	}
	for _, invalid := range []string{"", "0\n", "513\n", "000000000001\n", "1\n32769\n", "1\n0\n", "1\n" + field("x\x00y"), roots + field(main) + "8388609\n", roots + payload + field(main) + field("x")} {
		reject(t, "inspect", "--batch", save(t, file, invalid))
	}
}
