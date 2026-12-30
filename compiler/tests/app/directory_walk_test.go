package app

import (
	"fmt"
	"io/fs"
	"os"
	"path"
	"path/filepath"
	"strings"
	"testing"
)

// Enumerate how many complete segments each ** can consume. Ordinary
// component patterns use the Go library's scalar-aware wildcard matcher.
func matchesTreePattern(t *testing.T, pattern, parts []string) bool {
	if len(pattern) == 0 {
		return len(parts) == 0
	}
	if pattern[0] == "**" {
		for i := 0; i <= len(parts); i++ {
			if matchesTreePattern(t, pattern[1:], parts[i:]) {
				return true
			}
		}
		return false
	}
	if len(parts) == 0 {
		return false
	}
	ok, err := path.Match(pattern[0], parts[0])
	if err != nil {
		t.Fatal(err)
	}
	return ok && matchesTreePattern(t, pattern[1:], parts[1:])
}

func testDirectoryTraversal(t *testing.T) {
	env := installed(t)
	root := t.TempDir()
	for _, dir := range []string{"", "a", "a/b", "a/b/c", "a/bb", "z", "z/b", "λ/𐐀"} {
		base := filepath.Join(root, filepath.FromSlash(dir))
		if err := os.MkdirAll(base, 0700); err != nil {
			t.Fatal(err)
		}
		for _, name := range []string{".dot", "a.txt", "aa.txt", "β.txt", "😀.txt", "last"} {
			save(t, filepath.Join(base, name), "")
		}
	}
	directory(t, root, "empty")
	var entries []string
	err := fs.WalkDir(os.DirFS(root), ".", func(name string, _ fs.DirEntry, err error) error {
		if err == nil && name != "." {
			entries = append(entries, name)
		}
		return err
	})
	if err != nil {
		t.Fatal(err)
	}
	var src strings.Builder
	fmt.Fprintf(&src, `⎕ Main env ⇐
    files ← env.files
    ⟨walked: entries⟩ ↞ ⎕ files std.io.fs.Walk ⟨⟩
    %q ≢ "|" std.text.Join entries : 1
    ⟨walked: empty⟩ ↞ ⎕ files std.io.fs.Walk "empty"
    empty ≢ ([] ∷ text[0]) : 2
    ⟨limit: _⟩ ↞ ⎕ files std.io.fs.Glob (128 std.text.Repeat "a/") , "b"
    ⟨limit: _⟩ ↞ ⎕ files std.io.fs.Glob 4097 std.text.Repeat "a"
`, strings.Join(entries, "|"))
	patterns := []string{"*", "**", "a", "?", "?.txt", "**/*.txt", "*/β.txt", "λ/**/?.txt",
		"*/**/b", "a/**", "**/**", "**/**/a/**/**", "a/*/**", "**/b/**", "**/??.txt",
		"a/**/b/**/c/?*", "a/b/*", "a/*/c", "a/**/c/**", "a/**/b*/*", "a/**/missing",
		"**/a.txt/**", "**/empty/*", "?/𐐀/**", "a*/**/l*t", "**/?.txt/**/absent", "**/.dot"}
	for i, pat := range patterns {
		var want []string
		for _, name := range entries {
			if matchesTreePattern(t, strings.Split(pat, "/"), strings.Split(name, "/")) {
				want = append(want, name)
			}
		}
		fmt.Fprintf(&src, "    ⟨matched: m%d⟩ ↞ ⎕ files std.io.fs.Glob %q\n    %q ≢ \"|\" std.text.Join m%d : %d\n", i, pat, strings.Join(want, "|"), i, i+10)
	}
	src.WriteString("    0\n")
	program := env.write(t, src.String())
	for i, mode := range bothModes {
		exe := env.build(t, program, fmt.Sprintf("walk%d", i), append(mode, "--grant", "files=read:"+root)...)
		env.success(t, exe, "", "")
	}
	t.Logf("%d paths in depth-first order, %d glob patterns in both modes", len(entries), len(patterns))
}
