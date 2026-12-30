package qualification

import (
	"os"
	"path/filepath"
	"testing"
	"testing/fstest"

	"hapanta.local/checks/tools/launcher/support"
)

func TestSupportDigest(t *testing.T) {
	input := fstest.MapFS{
		"standard/packages/workspace.hap":           {Data: []byte("a")},
		"standard/packages/math/functions/math.hap": {Data: []byte("math")},
		"standard/packages/core/records/fields.hap": {Data: []byte("fields")},
	}
	for _, name := range support.Archives {
		input[name] = &fstest.MapFile{Data: []byte(name)}
	}
	read := func() string {
		t.Helper()
		s, err := supportDigest(input)
		if err != nil {
			t.Fatal(err)
		}
		return s
	}
	first := read()
	if len(first) != 64 || read() != first {
		t.Fatal("unstable support hash")
	}
	for name, file := range input {
		data := file.Data
		file.Data = []byte("changed")
		if read() == first {
			t.Fatal("file was not covered", name)
		}
		file.Data = data
	}
	for _, name := range []string{"hapanta.local", "standard/README.md", "tools/starters/templates/cli/main.hap", "standard/native/example.cpp", "tools/accounts/main.hap", "unrelated.hap"} {
		input[name] = &fstest.MapFile{Data: []byte("other")}
	}
	if read() != first {
		t.Fatal("unrelated inputs changed the digest")
	}
	input["standard/packages/core/records/path.hap"] = input["standard/packages/core/records/fields.hap"]
	delete(input, "standard/packages/core/records/fields.hap")
	if read() == first {
		t.Fatal("library rename was not covered")
	}
	delete(input, "hapanta-full.hps")
	if read() != "" {
		t.Fatal("assumed installation layout")
	}
}

func TestCompilerChangedDuringBuild(t *testing.T) {
	dir := t.TempDir()
	write := func(name, content string) string {
		t.Helper()
		path := filepath.Join(dir, name)
		if err := os.WriteFile(path, []byte(content), 0600); err != nil {
			t.Fatal(err)
		}
		return path
	}
	path := write("driver", "fixture")
	for _, name := range support.Archives {
		write(name, name)
	}
	id, err := identifyCompiler(path)
	if err != nil || id.verify(path) != nil || id.support == "" {
		t.Fatal(id, err)
	}
	write("hapanta-core.hps", "other")
	if id.verify(path) == nil {
		t.Fatal("runtime replacement went unnoticed")
	}
	write("hapanta-core.hps", "hapanta-core.hps")
	write("driver", "updated")
	if id.verify(path) == nil {
		t.Fatal("compiler replacement went unnoticed")
	}
}
