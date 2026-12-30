package app

import (
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strings"
	"testing"
)

// Each listing is a separate file. An expected failure must have the stated
// cause, so a syntax error cannot accidentally satisfy a runtime example.
func TestSpecification(t *testing.T) {
	dir := filepath.Join("..", "..", "..", "docs", "specification")
	chapters, err := filepath.Glob(filepath.Join(dir, "[0-9][0-9]-*.md"))
	if err != nil || len(chapters) == 0 {
		t.Fatalf("no specification chapters in %s (%v)", dir, err)
	}
	for _, chapter := range chapters {
		testListings(t, chapter)
	}
}

func testListings(t *testing.T, chapter string) {
	t.Helper()
	fences := regexp.MustCompile("(?ms)^```hapanta([^\\n]*)\\n(.*?)^```$")
	body := strings.ReplaceAll(string(read(t, chapter)), "\r\n", "\n")
	type example struct {
		name, mode, program, path string
	}
	var cases []example
	var workspace string
	roots := 0
	// Stage all named files before running a root. A negative example can
	// import a sibling, including one printed later in the chapter.
	for n, match := range fences.FindAllStringSubmatch(body, -1) {
		ex := example{name: fmt.Sprintf("%02d", n+1), mode: strings.TrimSpace(match[1]), program: match[2]}
		kind, path, named := strings.Cut(ex.mode, " ")
		if named && (kind == "file" || kind == "reject" || kind == "fault") {
			if !filepath.IsLocal(path) || filepath.Ext(path) != ".hap" {
				t.Fatalf("invalid example file %q", path)
			}
			if workspace == "" {
				workspace = t.TempDir()
			}
			ex.path = filepath.Join(workspace, path)
			if err := os.MkdirAll(filepath.Dir(ex.path), 0700); err != nil {
				t.Fatal(err)
			}
			if _, err := os.Stat(ex.path); !os.IsNotExist(err) {
				t.Fatalf("duplicate or inaccessible example file %q", path)
			}
			save(t, ex.path, ex.program)
			ex.mode = kind
			if kind == "file" {
				if filepath.Base(path) != "tests.hap" {
					continue
				}
				ex.mode = ""
			}
			ex.name = "workspace/" + filepath.ToSlash(path)
			roots++
		}
		cases = append(cases, ex)
	}
	if workspace != "" && roots == 0 {
		t.Fatalf("%s has a workspace but no suite or named failure", chapter)
	}
	for _, ex := range cases {
		t.Run(filepath.Base(chapter)+"/"+ex.name, func(t *testing.T) {
			file, mode, program := ex.path, ex.mode, ex.program
			if file == "" {
				file = source(t, program)
			}
			for _, options := range bothModes {
				args := append([]string{file}, options...)
				switch mode {
				case "run":
					first, _, _ := strings.Cut(program, "\n")
					want, ok := strings.CutPrefix(first, "⍝ ")
					if !ok || want == "" {
						t.Fatal("expected program output in the first comment")
					}
					out := run(t, append([]string{"run"}, args...)...)
					if strings.TrimSpace(out) != want {
						t.Fatalf("got %q, want %q", out, want)
					}
				case "":
					out := run(t, append([]string{"test"}, args...)...)
					if !strings.Contains(out, "PASS  ") {
						t.Fatalf("no assertions ran in %s\n%s", file, out)
					}
				case "reject", "fault", "test-fault":
					first, _, _ := strings.Cut(program, "\n")
					reason, ok := strings.CutPrefix(first, "⍝ ")
					if !ok || reason == "" {
						t.Fatal("expected a diagnostic fragment in the first comment")
					}
					action := "check"
					if mode != "reject" {
						run(t, append([]string{"check"}, args...)...)
						action = "run"
						if mode == "test-fault" {
							action = "test"
						}
					}
					requireText(t, reject(t, append([]string{action}, args...)...), reason)
				case "check", "kernels":
					if mode == "kernels" {
						args = append(args, "-o", filepath.Join(t.TempDir(), "sample.obj"))
					}
					run(t, append([]string{mode}, args...)...)
				default:
					t.Fatalf("unknown example mode %q", mode)
				}
			}
		})
	}
}
