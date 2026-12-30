//go:build linux || darwin

package app

import (
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"syscall"
	"testing"
	"time"
)

// Inspect names without opening data handles. A reader of the FIFO would
// block because there is no writer. A walk through either link is an error.
func TestPosixDirectories(t *testing.T) {
	env := installed(t)
	root := t.TempDir()
	tree := directory(t, root, "tree")
	hidden := save(t, filepath.Join(tree, ".hidden"), "α")
	moment := time.Unix(1700000000, 0)
	if err := os.Chtimes(hidden, moment, moment); err != nil {
		t.Fatal(err)
	}
	if err := os.Chmod(hidden, 0444); err != nil {
		t.Fatal(err)
	}
	child := directory(t, tree, "child")
	save(t, filepath.Join(child, "λ.hap"), "")
	if err := syscall.Mkfifo(filepath.Join(tree, "pipe"), 0600); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink(child, filepath.Join(tree, "alias")); err != nil {
		t.Fatal(err)
	}
	if err := os.Symlink("missing", filepath.Join(tree, "dangling")); err != nil {
		t.Fatal(err)
	}
	many := directory(t, root, "many")
	for n := 0; n < 301; n++ {
		save(t, filepath.Join(many, fmt.Sprintf("item%03d", n)), "")
	}
	bad := directory(t, root, "invalid")
	save(t, filepath.Join(bad, "not\\one"), "")
	code := env.write(t, `⎕ Main env ⇐
    files ← env.files
    ⟨metadata: attr⟩ ↞ ⎕ files std.io.fs.Metadata "tree/.hidden"
    (attr.kind ≢ "file") ∨ (attr.size ≢ ⟨known: 2⟩) ∨ ¬ attr.readOnly ∧ attr.hidden : 10
    (attr.modified ≠ 133444736000000000) ∨ attr.accessed ≠ attr.modified : 11
    ⟨metadata: pipe⟩ ↞ ⎕ files std.io.fs.Metadata "tree/pipe"
    (pipe.kind ≢ "other") ∨ pipe.size ≢ ⟨unknown: ⟨⟩⟩ : 12
    ⟨metadata: dangling⟩ ↞ ⎕ files std.io.fs.Metadata "tree/dangling"
    dangling.kind ≢ "link" : 13
    ⟨walked: all⟩ ↞ ⎕ files std.io.fs.Walk "tree"
    all ≢ "tree/.hidden"‿"tree/alias"‿"tree/child"‿"tree/child/λ.hap"‿"tree/dangling"‿"tree/pipe" : 14
    ⟨relative: invalid⟩ ↞ std.io.path.Relative "invalid"
    bad ← ⎕ files std.io.fs.List invalid
    bad ≢ ⟨listFailed: "unavailable"⟩ : 15
    ⟨relative: many⟩ ↞ std.io.path.Relative "many"
    ⟨listed: first⟩ ↞ ⎕ files std.io.fs.List many
    ⟨listed: second⟩ ↞ ⎕ files std.io.fs.List many
    (301 ≠ ≢ first) ∨ (first ≢ second) ∨ ("item000" ≢ first[0]) ∨ "item300" ≢ first[¯1] : 16
    0
`)
	app := env.build(t, code, "tree-info", "--grant", "files=read:"+root)
	env.success(t, app, "", "")
	if runtime.GOOS == "linux" {
		if err := os.Remove(filepath.Join(bad, "not\\one")); err != nil {
			t.Fatal(err)
		}
		save(t, filepath.Join(bad, "bad\xff"), "")
		env.success(t, app, "", "")
	}
	noRead := env.write(t, `⎕ Main env ⇐
    denied ← ⎕ env.files std.io.fs.List ⟨⟩
    denied ≢ ⟨listFailed: "unavailable"⟩ : 20
    inspected ← ⎕ env.files std.io.fs.Metadata "tree/.hidden"
    inspected ≢ ⟨inspectFailed: "unavailable"⟩ : 21
    0
`)
	env.success(t, env.build(t, noRead, "write-only", "--grant", "files=replace:"+root), "", "")
}
