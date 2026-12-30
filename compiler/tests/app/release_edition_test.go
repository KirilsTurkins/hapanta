package app

import (
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Put every public entry point in a real equation. No synthetic adapter,
// private catalog or installed source is available to the release reader.
// The equations stay uncalled. Their effects must still be checked.
func TestReleaseEdition(t *testing.T) {
	isolated := filepath.Join(t.TempDir(), executableName("hapanta"))
	if err := os.WriteFile(isolated, read(t, tool(t)), 0700); err != nil {
		t.Fatal(err)
	}
	rows := strings.Split(strings.TrimSpace(run(t, "standard")), "\n")
	const size = 160
	for lo := 0; lo < len(rows); lo += size {
		hi := min(lo+size, len(rows))
		t.Run(fmt.Sprintf("%04d-%04d", lo+1, hi), func(t *testing.T) {
			var sourceText strings.Builder
			for i, line := range rows[lo:hi] {
				f := strings.Fields(line)
				if len(f) != 7 {
					t.Fatalf("unrecognized standard row %q", line)
				}
				op := "←"
				if f[4] != "pure" {
					sourceText.WriteString("⎕ ")
					op = "← ⎕"
				}
				fmt.Fprintf(&sourceText, "Exercise%d value %s ", i, op)
				switch f[3] {
				case "value":
					fmt.Fprintln(&sourceText, f[0])
				case "monad":
					fmt.Fprintf(&sourceText, "%s value\n", f[0])
				case "dyad":
					fmt.Fprintf(&sourceText, "value %s value\n", f[0])
				default:
					t.Fatalf("unexpected standard valence %s", f[3])
				}
			}
			path := source(t, sourceText.String()+"0\n")
			hir := filepath.Join(t.TempDir(), "Edition.hir")
			run(t, "pack", path, "-o", hir)
			if err := os.Remove(path); err != nil {
				t.Fatal(err)
			}
			out := execute(t, false, isolated, "inspect-release", hir, "--json")
			var report struct {
				Sites, Slots, Links int
				Modules             []struct{ Module string }
			}
			if err := json.Unmarshal([]byte(out), &report); err != nil {
				t.Fatal(err)
			}
			if report.Slots < hi-lo || report.Links < hi-lo || report.Sites < hi-lo || len(report.Modules) == 0 {
				t.Fatalf("missing release equations in batch %d to %d", lo+1, hi)
			}
			t.Logf("%d members, %d modules, %d sites, %d binding events", hi-lo, len(report.Modules), report.Sites, report.Links)
		})
	}
}
