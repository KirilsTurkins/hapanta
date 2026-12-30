package app

import (
	"encoding/json"
	"fmt"
	"io/fs"
	"path/filepath"
	"strings"
	"testing"
	"unicode/utf16"
)

// Inspect the actual protocol packages in one snapshot. Both the importer's
// and the defining document's view of a binding must survive the round trip.
func readToolReports(t *testing.T, env installation) []sourceReport {
	var paths []string
	// Shared protocol routines live in the active standard edition. Use
	// the same absolute source paths that both tools actually import.
	for _, dir := range []string{
		filepath.Join(env.root, "tools", "lsp"),
		filepath.Join(env.root, "tools", "dap"),
		filepath.Join(filepath.Dir(tool(t)), "standard", "packages", "development", "protocols"),
	} {
		before := len(paths)
		err := filepath.WalkDir(dir, func(path string, entry fs.DirEntry, err error) error {
			if err != nil {
				return err
			}
			name := entry.Name()
			if entry.IsDir() {
				if name == "tests" || name == ".hapanta" {
					return filepath.SkipDir
				}
				return nil
			}
			switch name {
			case "package.hap", "workspace.hap", "checks.hap", "tests.hap":
				return nil
			}
			if filepath.Ext(name) == ".hap" {
				paths = append(paths, path)
			}
			return nil
		})
		if err != nil {
			t.Fatal(err)
		}
		if len(paths) == before {
			t.Fatalf("no Hapanta sources for %s", dir)
		}
	}
	var request strings.Builder
	fmt.Fprintf(&request, "%d\n", len(paths))
	for _, p := range paths {
		fmt.Fprintf(&request, "%d\n%s", len(p), p)
	}
	snapshot := save(t, filepath.Join(env.work, "tools.bin"), request.String())
	data := run(t, "inspect", "--batch", snapshot)
	var reports []sourceReport
	if err := json.Unmarshal([]byte(data), &reports); err != nil || len(reports) != len(paths) {
		t.Fatalf("tool snapshot has %d reports, want %d: %v", len(reports), len(paths), err)
	}
	for i, d := range reports {
		if d.File != filepath.ToSlash(paths[i]) || len(d.Diagnostics) != 0 {
			t.Fatalf("%s produced %s: %+v", paths[i], d.File, d.Diagnostics)
		}
	}
	return reports
}

// Compare the source spelling with the declaration or its exact public
// alias. A qualified module name may differ from its source file stem.
func sourceSpelling(doc sourceReport, sym sourceSymbol, whole []rune, start, end int) bool {
	if start < 0 || end <= start || end > len(whole) {
		return false
	}
	word := string(whole[start:end])
	if word == sym.Name {
		return true
	}
	for _, alias := range doc.Aliases {
		if alias.Key == sym.Binding && alias.Name[strings.LastIndexByte(alias.Name, '.')+1:] == word &&
			strings.HasSuffix(string(whole[:end]), alias.Name) {
			return true
		}
	}
	return false
}

func checkToolSources(t *testing.T) {
	reports := readToolReports(t, installed(t))
	// An overload group has one binding but a separate range, signature
	// and comment block for each equation.
	type declaration struct {
		binding string
		sourceRange
	}
	declarations := map[declaration]sourceSymbol{}
	files := map[string]bool{}
	for _, d := range reports {
		files[d.File] = true
		for _, s := range d.Symbols {
			if s.File == d.File && s.Shared {
				declarations[declaration{s.Binding, s.sourceRange}] = s
			}
		}
	}
	var uses, calls, imported int
	for _, d := range reports {
		lines := strings.Split(strings.TrimPrefix(strings.ReplaceAll(string(read(t, d.File)), "\r\n", "\n"), "\ufeff"), "\n")
		byKey := map[string]sourceSymbol{}
		for _, sym := range d.Symbols {
			if sym.File != d.File && files[sym.File] && sym.Role != "module" {
				decl, ok := declarations[declaration{sym.Binding, sym.sourceRange}]
				if !ok || decl.Name != sym.Name || decl.File != sym.File || decl.Signature != sym.Signature ||
					decl.Documentation != sym.Documentation {
					t.Fatalf("%s has a stale import of %s from %s", d.File, sym.Name, sym.File)
				}
			}
			byKey[sym.Binding] = sym
		}
		resolved := map[[2]int]sourceToken{}
		for _, r := range d.References {
			whole := []rune(lines[r.Line])
			sym, ok := byKey[r.Key]
			end := r.Column + r.Width
			if !ok || !sourceSpelling(d, sym, whole, r.Column, end) ||
				len(utf16.Encode(whole[:r.Column])) != r.UTF16Column || len(utf16.Encode(whole[r.Column:end])) != r.UTF16Width {
				t.Fatalf("%s:%d:%d invalid range for %q in %q", d.File, r.Line+1, r.Column+1, sym.Name, lines[r.Line])
			}
			resolved[[2]int{r.Line, r.Column}] = r
			uses++
		}
		for _, c := range d.Calls {
			caller, callee := byKey[c.Caller], byKey[c.Callee]
			use := resolved[[2]int{c.Line, c.Column}]
			if caller.File != d.File || caller.Role != "equation" || callee.Role != "equation" ||
				use.Key != c.Callee || use.sourceRange != c.sourceRange || use.Declaration || c.Valence < 1 || c.Valence > 2 {
				t.Fatalf("%s:%d:%d invalid call %s -> %s", d.File, c.Line+1, c.Column+1, caller.Name, callee.Name)
			}
			if callee.File != d.File && files[callee.File] {
				imported++
			}
			calls++
		}
	}
	if imported == 0 {
		t.Fatal("no calls across protocol modules")
	}
	t.Logf("%d modules, %d references, %d direct calls, %d across tool modules", len(reports), uses, calls, imported)
}

// An equation in a debug build and the same equation in a source query must
// have one declaration location, even when it lives in an imported package.
func checkToolCheckpoints(t *testing.T) {
	env := installed(t)
	type location struct {
		file         string
		line, column int
	}
	owners := map[location]sourceSymbol{}
	for _, d := range readToolReports(t, env) {
		for _, s := range d.Symbols {
			if s.File == d.File && s.Role == "equation" {
				owners[location{s.File, s.Line + 1, s.UTF16Column + 1}] = s
			}
		}
	}
	for _, target := range []struct{ tool, grant string }{{"lsp", "analysis"}, {"dap", "debug"}} {
		t.Run(target.tool, func(t *testing.T) {
			src := filepath.Join(env.root, "tools", target.tool, "main.hap")
			name := filepath.Join(env.work, target.tool+".map")
			env.build(t, src, target.tool+"-debug", "--debug", "--debug-map", name, "--grant", "stdout", "--grant", target.grant)
			var points []checkpoint
			if err := json.Unmarshal(read(t, name), &points); err != nil {
				t.Fatal(err)
			}
			entries := map[location]int{}
			modules := map[string]string{}
			for _, p := range points {
				if f := modules[p.Module]; p.Module == "" || f != "" && f != p.File {
					t.Fatalf("inconsistent module at %+v", p)
				}
				modules[p.Module] = p.File
				if p.DeclarationLine == 0 {
					if p.Entry || p.DeclarationColumn != 0 {
						t.Fatalf("invalid top-level point %+v", p)
					}
					continue
				}
				loc := location{p.File, p.DeclarationLine, p.DeclarationColumn}
				s, ok := owners[loc]
				if !ok || s.Name != p.Name || p.Line < s.StartLine+1 || p.EndLine > s.EndLine+1 ||
					p.Line == s.StartLine+1 && p.Column < s.StartUTF16+1 ||
					p.EndLine == s.EndLine+1 && p.EndColumn > s.EndUTF16+1 {
					t.Fatalf("unmatched point %+v for %q at %+v", p, s.Name, loc)
				}
				count := entries[loc]
				if p.Entry {
					count++
				}
				entries[loc] = count
			}
			for at, n := range entries {
				if n != 1 {
					t.Fatalf("%d entries for %s at %+v", n, owners[at].Name, at)
				}
			}
			if len(entries) == 0 || len(modules) < 2 {
				t.Fatal("missing source coverage")
			}
			t.Logf("%d checkpoints in %d modules, %d equation entries", len(points), len(modules), len(entries))
		})
	}
}
