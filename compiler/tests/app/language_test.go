package app

import (
	"encoding/json"
	"path/filepath"
	"slices"
	"strings"
	"testing"
)

type glyphHelp struct{ Spelling, Reading, Example, Unicode string }

func TestLanguageInfo(t *testing.T) {
	env := installed(t)
	version := strings.TrimSpace(string(read(t, filepath.Join(env.root, "VERSION.txt"))))
	requireText(t, run(t, "--version"), "Hapanta "+version+"  ")
	front := string(read(t, filepath.Join(env.root, "docs", "specification", "README.md")))
	// The publisher's documentation audit checks the resolved edition.
	requireText(t, front, "**Language [revision](../../VERSION.txt) · ")
	var data struct {
		Schema                            int
		Version                           string
		Forms, TokenTypes, TokenModifiers []string
		Glyphs                            []glyphHelp
		GlyphSource                       string
	}
	if err := json.Unmarshal([]byte(run(t, "inspect", "--language")), &data); err != nil || data.Schema != 1 {
		t.Fatalf("language metadata %v", err)
	}
	if data.Version != version {
		t.Fatalf("language report version %q, want %q", data.Version, version)
	}
	if !slices.Equal(data.TokenTypes, strings.Fields("variable function keyword comment string number operator parameter type namespace property")) ||
		!slices.Equal(data.TokenModifiers, strings.Fields("declaration readonly defaultLibrary")) || !slices.Contains(data.Forms, "f64") {
		t.Fatal(data)
	}
	requireText(t, data.GlyphSource, "Kirils Turkins", "Hapanta "+version+" Glyph index", "CC BY 4.0", "MIT-0")
	doc := string(read(t, filepath.Join(env.root, "docs", "specification", "30-glyphs.md")))
	heading, _, _ := strings.Cut(doc, "## Reading compounds")
	var expected []glyphHelp
	for _, line := range strings.Split(heading, "\n") {
		if strings.HasPrefix(line, "| `") {
			cells := strings.Split(strings.TrimSpace(line), " | ")
			expected = append(expected, glyphHelp{
				strings.Trim(cells[0], "| `"), cells[1], strings.Trim(cells[3], "`"), strings.Trim(cells[4], " |"),
			})
		}
	}
	if len(expected) < 100 || len(data.Glyphs) != len(expected) {
		t.Fatalf("expected %d glyphs, got %d", len(expected), len(data.Glyphs))
	}
	for i, g := range expected {
		if data.Glyphs[i] != g {
			t.Fatalf("index %d: %+v vs %+v", i, data.Glyphs[i], g)
		}
	}
	src := env.write(t, "answer ← (+/₂ 1‿2‿3) ⍝ comment\n")
	var report struct {
		Tokens []struct{ Name, Glyph string }
		Glyphs []glyphHelp
	}
	if err := json.Unmarshal([]byte(run(t, "inspect", src)), &report); err != nil {
		t.Fatal(err)
	}
	var names []string
	for _, item := range report.Tokens {
		if item.Glyph != "" {
			names = append(names, item.Glyph)
		}
	}
	if !slices.Equal(names, strings.Fields("← () + /₂ /₂ ‿ ‿ () ⍝")) || len(report.Glyphs) != 6 {
		t.Fatal(names, report.Glyphs)
	}
}

func TestSourceDimensions(t *testing.T) {
	env := installed(t)
	signature := "a∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b"
	src := env.write(t, signature+"\nExtent a∷ℤ[row:r,col:c] ← r‿c\n")
	doc := readReport(t, run(t, "inspect", src))
	if len(doc.Diagnostics) > 0 {
		t.Fatal(doc.Diagnostics)
	}
	for _, input := range []struct{ name, kind, form string }{{"a", "f32", "[row:m,k:n]"}, {"b", "f32", "[k:n,col:p]"}, {"n", "ℤ", ""}} {
		symbol := doc.symbol(t, 0, input.name)
		if symbol.Type != input.kind || !symbol.KnownShape || symbol.Shape != input.form {
			t.Fatal(symbol)
		}
	}
	columns := func(word string) int { return len([]rune(strings.Split(signature, word)[0])) }
	n := doc.symbol(t, 0, "n")
	if n.Role != "dimension" {
		t.Fatal(n)
	}
	doc.uses(t, n, [2]int{0, columns("n]")}, [2]int{0, columns("n,")})
	doc.uses(t, doc.symbol(t, 1, "r"), [2]int{1, 15}, [2]int{1, 26})
	doc.uses(t, doc.symbol(t, 1, "c"), [2]int{1, 21}, [2]int{1, 28})
}

func TestSourceInterfaces(t *testing.T) {
	env := installed(t)
	main := directory(t, env.work, "caller")
	dep := directory(t, env.work, "library")
	save(t, filepath.Join(env.work, "workspace.hap"), `⟨members: "caller"‿"library"⟩`)
	save(t, filepath.Join(main, "package.hap"), `⟨name: "view/app", needs: ⟨calc: "view/math"⟩, exposes: []⟩`)
	packageInfo := `⟨name: "view/math", needs: ⟨⟩, exposes: ["visible"]⟩`
	manifest := save(t, filepath.Join(dep, "package.hap"), packageInfo)
	save(t, filepath.Join(main, "helper.hap"), "Open x ⇐ x\nsecret ← 3\n")
	save(t, filepath.Join(dep, "visible.hap"), "Power n ⇐ n × n\nhelper ← 4\n")
	hidden := save(t, filepath.Join(dep, "hidden.hap"), "Secret n ⇐ n\n")
	incomplete := func(text string) sourceReport {
		path := save(t, filepath.Join(main, "app.hap"), text)
		reject(t, "check", path)
		doc := readReport(t, run(t, "inspect", path))
		if len(doc.Diagnostics) == 0 {
			t.Fatal("missing error", doc)
		}
		return doc
	}
	names := func(doc sourceReport) []string {
		var all []string
		for _, entry := range doc.Aliases {
			all = append(all, entry.Name)
		}
		return all
	}
	// A qualified prefix alone must be sufficient to offer the interface.
	source := "a ← here.helper.\nb ← calc.visible.\nc ← calc.hidden.\n"
	d := incomplete(source)
	if got := names(d); !slices.Equal(got, []string{"calc.visible", "calc.visible.Power", "here.helper", "here.helper.Open"}) {
		t.Fatal(got, d.Diagnostics)
	}
	if slices.Contains(d.Dependencies, filepath.ToSlash(hidden)) {
		t.Fatal("probed private file")
	}
	for _, symbol := range d.Symbols {
		if symbol.Name == "Secret" || symbol.Name == "secret" || symbol.Name == "helper" && symbol.Role != "module" {
			t.Fatal("exposed private declaration", symbol)
		}
	}
	d = incomplete("x ← calc.hidden.Secret 4\n")
	if len(d.Aliases) != 0 || !strings.Contains(d.Diagnostics[0].Message, "private") {
		t.Fatal(d.Diagnostics, d.Aliases)
	}
	save(t, manifest, strings.Replace(packageInfo, "view/math", "view/other", 1))
	if got := names(incomplete("a ← calc.visible.\n")); len(got) != 0 {
		t.Fatal("ignored package identity mismatch", got)
	}
}

func TestSourceCalls(t *testing.T) {
	t.Run("tool_sources", checkToolSources)
	env := installed(t)
	save(t, filepath.Join(env.work, "tools.hap"), "Double x ⇐ x × 2\n")
	src := env.write(t, `a Plus b ← a + b
Compute n ←
    Read x ← here.tools.Double x
    x ← Read n
    x Plus Read n
Down x ←
    x = 0 : Compute 1
    Down x - 1
Bundle _ ← ⟨run: Compute⟩
value ← Down 2
`)
	data := run(t, "inspect", src)
	doc := readReport(t, data)
	if len(doc.Diagnostics) > 0 {
		t.Fatal(doc.Diagnostics)
	}

	key := func(name string) string {
		for _, sym := range doc.Symbols {
			if sym.Name == name && sym.Role == "equation" {
				return sym.Binding
			}
		}
		t.Fatalf("unbound %s", name)
		return ""
	}
	compute, read, down := key("Compute"), key("Read"), key("Down")
	call := func(from, to string, line, col, width, valence int) sourceCall {
		at := sourceRange{Line: line, Column: col, Width: width, UTF16Column: col, UTF16Width: width}
		return sourceCall{at, from, to, valence}
	}
	expected := []sourceCall{
		call(read, key("Double"), 2, 24, 6, 1),
		call(compute, read, 3, 8, 4, 1),
		call(compute, key("Plus"), 4, 6, 4, 2),
		call(compute, read, 4, 11, 4, 1),
		call(down, compute, 6, 12, 7, 1),
		call(down, down, 7, 4, 4, 1),
	}
	if !slices.Equal(doc.Calls, expected) {
		t.Fatalf("direct calls were %+v, want %+v", doc.Calls, expected)
	}
}
