package app

import (
	"flag"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"testing"
)

var reference = flag.Bool("reference", false, "run application checks without compiler optimizations")
var libraryArea = flag.String("library-area", "", "standard library test domain, empty for all")

func fixture(t *testing.T, name string) string {
	t.Helper()
	path, err := filepath.Abs(filepath.Join("..", "..", "..", "library", "tests", filepath.FromSlash(name)+".hap"))
	if err != nil {
		t.Fatal(err)
	}
	return path
}

func read(t *testing.T, path string) []byte {
	t.Helper()
	data, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	return data
}

// Every .hap in cases is a self-contained suite. Programs driven by Go
// with special input, grants or timing live under fixtures instead.
func TestStandardCases(t *testing.T) {
	root := filepath.Join(installed(t).root, "library", "tests", "cases")
	area := *libraryArea
	if area != "" && (!filepath.IsLocal(area) || area == "." || filepath.Base(area) != area) {
		t.Fatalf("invalid library area %q", area)
	}
	start := filepath.Join(root, area)
	count := regexp.MustCompile(`(?m)^(\d+) passed$`)
	files, total := 0, 0
	err := filepath.WalkDir(start, func(path string, d fs.DirEntry, err error) error {
		if err != nil || d.IsDir() || filepath.Ext(path) != ".hap" {
			return err
		}
		name, err := filepath.Rel(root, path)
		if err != nil {
			return err
		}
		if filepath.Dir(name) == "." {
			t.Fatalf("place %s under its package family", name)
		}
		files++
		t.Run(filepath.ToSlash(strings.TrimSuffix(name, ".hap")), func(t *testing.T) {
			args := []string{"test", path}
			if *reference {
				args = append(args, "--no-opt")
			}
			stdout := run(t, args...)
			matches := count.FindAllStringSubmatch(stdout, -1)
			if len(matches) != 1 {
				t.Fatalf("missing test summary\n%s", stdout)
			}
			n, err := strconv.Atoi(matches[0][1])
			if err != nil || n == 0 || n != strings.Count(stdout, "PASS  ") {
				t.Fatalf("test count mismatch\n%s", stdout)
			}
			total += n
			t.Log(matches[0][0])
		})
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	if files == 0 {
		t.Fatalf("empty standard library case directory %s", start)
	}
	t.Logf("%d standard library cases in %s", total, start)
}
