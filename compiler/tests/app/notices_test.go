package app

import (
	"bytes"
	"path/filepath"
	"strings"
	"testing"
	"unicode/utf8"
)

func testComponentNotices(t *testing.T) {
	root := installed(t).root
	standard := filepath.Join(filepath.Dir(tool(t)), "standard")
	sameFileContents(t, filepath.Join(standard, "LICENSE"), filepath.Join(root, "LICENSE"))
	sameFileContents(t, filepath.Join(root, "LICENSE"), filepath.Join(root, "LICENSES", "Apache-2.0.txt"))
	sameFileContents(t, filepath.Join(root, "docs", "LICENSE"), filepath.Join(root, "LICENSES", "CC-BY-4.0.txt"))

	// Discover license texts independently of the packaging manifest. A new
	// notice must ship both with its component and in the standalone file.
	files, err := filepath.Glob(filepath.Join(root, "LICENSES", "*.txt"))
	if err != nil || len(files) == 0 {
		t.Fatalf("cannot enumerate notices: %v", err)
	}
	for _, path := range []string{"text/unicode/UNICODE-LICENSE.txt", "text/codecs/INDEX-LICENSE.txt"} {
		files = append(files, filepath.Join(root, "library", "packages", path))
	}
	all := read(t, filepath.Join(standard, "NOTICE.txt"))
	if !utf8.Valid(all) || len(all) > 262144 {
		t.Fatal("component notices are invalid UTF-8 or exceed the launcher limit")
	}
	for _, path := range files {
		rel := filepath.ToSlash(relativeFile(t, root, path))
		sameFileContents(t, path, filepath.Join(standard, strings.TrimPrefix(rel, "library/")))
		body := bytes.ReplaceAll(read(t, path), []byte("\r\n"), []byte("\n"))
		header := []byte("----- " + rel + " -----\n\n")
		if len(body) == 0 || bytes.Count(all, header) != 1 || !bytes.Contains(all, append(header, body...)) {
			t.Errorf("missing, changed or repeated notice for %s", rel)
		}
	}
	requireText(t, string(all), "resources/app-icon.svg", "No trademark license")
	for _, kind := range []string{"backend", "cli", "desktop"} {
		starter := filepath.Join(standard, "..", "tools", "starters", "templates", kind)
		sameFileContents(t, filepath.Join(root, "assets", "hapanta-icon.svg"),
			filepath.Join(starter, "resources", "app-icon.svg"))
	}
}
