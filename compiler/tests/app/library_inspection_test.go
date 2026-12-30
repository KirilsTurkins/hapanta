package app

import (
	"encoding/json"
	"fmt"
	"path/filepath"
	"slices"
	"strings"
	"testing"
)

// A standard module, a package-local file and a peer export have
// different imports. Check two source trees in the same immutable snapshot.
func TestLibraryInspection(t *testing.T) {
	env := installed(t)
	source := filepath.Join(env.root, "library")
	staged := filepath.Join(filepath.Dir(tool(t)), "standard")
	file := func(root, path string) string { return filepath.Join(root, filepath.FromSlash(path)) }
	field := func(x string) string { return fmt.Sprintf("%d\n%s", len(x), x) }
	inspect := func(paths []string, documents map[string]string) []sourceReport {
		t.Helper()
		var input strings.Builder
		fmt.Fprintln(&input, len(paths))
		for _, name := range paths {
			input.WriteString(field(name))
		}
		for name, body := range documents {
			input.WriteString(field(name) + field(body))
		}
		request := save(t, filepath.Join(env.work, "snapshot"), input.String())
		var out []sourceReport
		if err := json.Unmarshal([]byte(run(t, "inspect", "--batch", request)), &out); err != nil || len(out) != len(paths) {
			t.Fatalf("got %d reports for %d files: %v", len(out), len(paths), err)
		}
		return out
	}

	t.Run("protocol groups", func(t *testing.T) {
		path := env.write(t, `Cookie ← std.http.cookie.Parse
Reply ← std.mail.smtp.Reply
Method ← std.http.Method
"Grouped reads preserve public identity" ⊨
    (Cookie "a=1; a=2").cookies.value ≡ "1"‿"2"
    (Reply b"250 OK\r\n").reply.lines ≡ ["OK"]
    (Method "GET").safe
`)
		env.test(t, path, 1)
		report := readReport(t, run(t, "inspect", path))
		if len(report.Diagnostics) != 0 {
			t.Fatal(report.Diagnostics)
		}
		keys := map[string]string{}
		for _, alias := range report.Aliases {
			keys[alias.Name] = alias.Key
		}
		for path, suffix := range map[string]string{
			"std.http.cookie.Parse": "/web/http/state/cookie.hap",
			"std.mail.smtp.Reply":   "/messaging/mail/clients/smtp.hap",
			"std.http.Method":       "/web/http/core/http.hap",
		} {
			if keys[path] == "" {
				t.Fatalf("no source for %s", path)
			}
			requireText(t, filepath.ToSlash(run(t, "source", path, "--path")), suffix)
		}
		for name, suggestion := range map[string]string{
			"std.cookie.Parse":       "std.http.cookie.Parse",
			"std.smtp.Reply":         "std.mail.smtp.Reply",
			"std.json.Parse":         "std.formats.json.Parse",
			"std.http1.ParseRequest": "std.http.v1.ParseRequest",
		} {
			if _, ok := keys[name]; ok {
				t.Fatalf("exposed private source stem %s", name)
			}
			requireText(t, reject(t, "source", name), "unknown", "Use "+suggestion)
			requireText(t, reject(t, "check", env.write(t, "Read ← "+name+"\n")), "unsupported standard", "Use "+suggestion)
		}
		excludeText(t, reject(t, "source", "std.json.Unknown"), "Use ")
		requireText(t, reject(t, "source", "std.formats.json.Unknown"), "hapanta standard std.formats.json")
		requireText(t, reject(t, "source", "std.formats"), "hapanta standard --modules std.formats")
	})

	t.Run("binary modules", func(t *testing.T) {
		// Tagged codecs must coexist with the base CBOR parser and address module.
		path := env.write(t, `Item ← std.cbor.Parse
Address ← std.net.ip.Decode
Array ← std.cbor.array.Decode
Day ← std.cbor.date.Decode
Clock ← std.cbor.time.Decode
Network ← std.cbor.ip.Decode
Identifier ← std.cbor.oid.Decode
Stored ← std.cbor.storage.Decode
Pattern ← std.text.iregexp.Valid
`)
		report := readReport(t, run(t, "inspect", path))
		if len(report.Diagnostics) != 0 {
			t.Fatal(report.Diagnostics)
		}
		keys := map[string]string{}
		for _, alias := range report.Aliases {
			keys[alias.Name] = alias.Key
		}
		seen := map[string]bool{keys["std.net.ip.Decode"]: true}
		for _, leaf := range []string{"array", "date", "time", "ip", "oid", "storage"} {
			name := "std.cbor." + leaf + ".Decode"
			if keys[name] == "" || seen[keys[name]] {
				t.Fatalf("missing or ambiguous definition for %s", name)
			}
			seen[keys[name]] = true
			requireText(t, filepath.ToSlash(run(t, "source", name, "--path")), "/formats/cbor/tags/cbor"+leaf+".hap")
		}
		requireText(t, filepath.ToSlash(run(t, "source", "std.text.iregexp.Valid", "--path")), "/text/patterns/iregexp.hap")
	})

	t.Run("geospatial modules", func(t *testing.T) {
		// Qualified geospatial spellings must keep distinct definitions
		// even when the ordinary JSON and URI parsers are in scope.
		path := env.write(t, `Document ← std.formats.json.Parse
Geometry ← std.geo.json.Parse
Stream ← std.geo.sequence.Parse
Address ← std.uri.Parse
Location ← std.geo.uri.Parse
`)
		report := readReport(t, run(t, "inspect", path))
		if len(report.Diagnostics) != 0 {
			t.Fatal(report.Diagnostics)
		}
		keys := map[string]string{}
		for _, alias := range report.Aliases {
			keys[alias.Name] = alias.Key
		}
		for _, leaf := range []string{"json", "uri", "sequence"} {
			name := "std.geo." + leaf + ".Parse"
			if keys[name] == "" || keys[name] == keys[map[string]string{"json": "std.formats.json.Parse", "uri": "std.uri.Parse"}[leaf]] {
				t.Fatalf("missing or ambiguous definition for %s", name)
			}
			source := run(t, "source", name, "--path")
			requireText(t, filepath.ToSlash(source), "/formats/geo/geo"+leaf+".hap")
		}
	})

	const launch = "packages/development/protocols/analysis.hap"
	const query = "packages/storage/relational/query.hap"
	const fields = "packages/core/records/fields.hap"
	const note = "Local unsaved selector documentation."
	selectors := file(source, fields)
	saved := string(read(t, selectors))
	edited := strings.Replace(saved, "Path field ⇐", "⍝ "+note+"\nPath field ⇐", 1)
	paths := []string{file(source, launch), file(source, query), file(staged, query),
		file(source, "packages/storage/relational/schema.hap"), file(source, "packages/storage/relational/db.hap")}
	reports := inspect(paths, map[string]string{selectors: edited})
	for n, report := range reports {
		if report.File != filepath.ToSlash(paths[n]) || len(report.Diagnostics) != 0 {
			t.Fatalf("%s: %v", report.File, report.Diagnostics)
		}
	}
	depends := func(report sourceReport, path string) {
		t.Helper()
		if !slices.Contains(report.Dependencies, filepath.ToSlash(path)) {
			t.Fatalf("%s missing dependency %s", report.File, path)
		}
	}
	manifest := file(source, "packages/development/protocols/package.hap")
	depends(reports[0], manifest)
	depends(reports[0], file(source, "packages/workspace.hap"))
	depends(reports[0], file(source, "packages/text/unicode/package.hap"))
	depends(reports[0], file(source, "packages/text/unicode/text.hap"))
	depends(reports[3], selectors)
	depends(reports[4], file(source, query))
	for n, root := range []string{source, staged} {
		report := reports[n+1]
		helper := file(root, fields)
		depends(report, helper)
		depends(report, file(root, "packages/core/records/package.hap"))
		found := false
		for _, symbol := range report.Symbols {
			if symbol.File == filepath.ToSlash(helper) && symbol.Name == "Path" {
				found = true
				if strings.Contains(symbol.Documentation, note) != (root == source) {
					t.Fatalf("overlay mixed library roots at %s", helper)
				}
			}
		}
		if !found {
			t.Fatalf("missing shared path definition in %s", report.File)
		}
	}

	// Completion may offer a private import before the last name parses.
	// Neither probes nor real references can expose native calls here.
	pending := inspect(paths[1:3], map[string]string{
		paths[1]: "unfinished ← records.fields.\n",
		paths[2]: "Read ← native.analysis.Batch\n",
	})
	offered := false
	for _, alias := range pending[0].Aliases {
		if alias.Name == "records.fields.Path" && alias.Key != "" {
			offered = true
		}
	}
	if !offered {
		t.Fatalf("private helper completion missing: %v", pending[0].Aliases)
	}
	if d := pending[1].Diagnostics; len(d) == 0 || !strings.Contains(d[0].Message, "native.analysis.Batch") {
		t.Fatalf("private helper accepted a native call: %v", d)
	}

	// Equal-size edits to package-local declarations also invalidate the
	// checkout. The installed edition and the disk copy must stay intact.
	api := filepath.Join(filepath.Dir(manifest), "public.def")
	declaration := string(read(t, api))
	changed := strings.Replace(declaration, "analysis", "anasysis", 1)
	if changed == declaration {
		t.Fatal("missing analysis declaration")
	}
	stale := inspect(paths[:1], map[string]string{api: changed})[0]
	if len(stale.Diagnostics) != 1 || !strings.Contains(stale.Diagnostics[0].Message, "rebuild the toolchain") {
		t.Fatalf("unrecognized edition overlay: %v", stale.Diagnostics)
	}
	if string(read(t, api)) != declaration {
		t.Fatal("modified package declarations")
	}

	// The overlay belongs to this query. It must not be bypassed by a disk
	// read of the owner's manifest or by a previously cached success.
	wrong := strings.Replace(string(read(t, manifest)), "hapanta/development/protocols", "example/launch", 1)
	invalid := inspect(paths[:1], map[string]string{manifest: wrong})[0]
	if len(invalid.Diagnostics) != 1 || invalid.Diagnostics[0].Stage != "resolution" ||
		!strings.Contains(invalid.Diagnostics[0].Message, "expected installed hapanta/development/protocols") {
		t.Fatalf("manifest overlay was ignored: %v", invalid.Diagnostics)
	}
	if string(read(t, selectors)) != saved {
		t.Fatal("modified shared source")
	}

	// An ordinary package cannot borrow library privileges with a matching
	// filename or manifest. Compilation also keeps the installed root even
	// when inspection recognizes the checkout.
	dir := directory(t, env.work, filepath.Join("library", "packages", "development", "protocols"))
	save(t, filepath.Join(dir, "package.hap"), string(read(t, manifest)))
	lookalike := save(t, filepath.Join(dir, "analysis.hap"), "Read ⇐ native.analysis.Batch\n")
	bad := readReport(t, run(t, "inspect", lookalike))
	if len(bad.Diagnostics) == 0 || !strings.Contains(bad.Diagnostics[0].Message, "native.analysis.Batch") {
		t.Fatalf("private operation visible in an application: %v", bad.Diagnostics)
	}
	// An equal-size change is still a different provider vocabulary.
	common := directory(t, env.work, "common")
	body := read(t, filepath.Join(env.root, "common", "providers.def"))
	body[0] ^= 1
	save(t, filepath.Join(common, "providers.def"), string(body))
	mismatch := readReport(t, run(t, "inspect", lookalike))
	if d := mismatch.Diagnostics; len(d) != 1 || !strings.Contains(d[0].Message, "rebuild the toolchain") {
		t.Fatalf("mismatched library catalog: %v", d)
	}
	for _, path := range []string{lookalike, paths[0]} {
		requireText(t, reject(t, "check", path), "native.analysis.Batch")
	}
}
