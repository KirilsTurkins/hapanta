package app

import (
	"bytes"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestFileReplacement(t *testing.T) {
	code := source(t, `⎕ Wait left ←
    left = 0 : ⟨publish: 0⟩
    ⎕ Wait left - 1
⎕ Mix output ←
    delayed ← output std.io.Write 0u8‿255u8
    ⟨written: a⟩ ↞ ⎕ output std.io.Write 2 ↓ b"abλ"
    ⟨written: b⟩ ↞ ⎕ delayed
    ⟨written: c⟩ ↞ ⎕ output std.io.Write b"!" , b"?"
    ⟨written: d⟩ ↞ ⎕ delayed
    ⟨publish: a + b + c + d⟩
⎕ mode Send output ←
    ⟨written: empty⟩ ↞ ⎕ output std.io.Write b""
    mode ≡ "empty" : ⟨publish: empty⟩
    mode ≡ "interleave" : ⎕ Mix output
    ⟨written: size⟩ ↞ ⎕ output std.io.Write 150001 ↑ {⍵ , ⍵}⍣17 b"λ"
    ⟨flushed: done⟩ ↞ ⎕ output std.io.Flush ⟨⟩
    ⟨written: last⟩ ↞ ⎕ output std.io.Write b"!"
    mode ≡ "discard" : ⟨discard: last⟩
    mode ≡ "fault" : ⟨publish: 1 ÷ empty⟩
    mode ≡ "deadline" : ⎕ Wait 100000000
    mode ≡ "escape" : ⟨discard: output std.io.Write b"saved"⟩
    ⟨publish: size + last⟩

⎕ Check env ←
    mode ← env.argv[0]
    ⟨relative: file⟩ ↞ std.io.path.Relative "α/document"
    Client output ← mode Send output
    work ← env.files std.io.fs.WithReplace ⟨path: file, run: Client⟩
    mode ≡ "deadline" : ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 50000000⟩, work: work⟩
    result ← ⎕ work
    mode ≡ "escape" : ⎕ result.discarded
    result
⎕ Main env ⇐
    reply ← ⎕ Check env
    printed ← ⎕ std.io.console.Print reply
    0
`)
	parent := filepath.Dir(code)
	root := directory(t, parent, "documents")
	folder := directory(t, root, "α")
	target := filepath.Join(folder, "document")
	assert := func(t *testing.T, want []byte) {
		t.Helper()
		names, err := os.ReadDir(folder)
		if err != nil || len(names) != 1 || names[0].Name() != filepath.Base(target) {
			t.Fatalf("unexpected directory after closing transaction: %v %v", names, err)
		}
		got := read(t, target)
		if !bytes.Equal(got, want) {
			t.Fatalf("expected %d original bytes, have %d", len(want), len(got))
		}
	}
	compile := func(i int, grant string, flags []string) string {
		base := filepath.Join(parent, fmt.Sprintf("replace%d%s", i, grant))
		exe, obj := nativeOutputNames(base)
		args := []string{"build", code, "-o", exe, "--object", obj, "--grant", "argv", "--grant", "timer", "--grant", "files=" + grant + ":" + root}
		run(t, append(args, flags...)...)
		importRelocations(t, obj, "CloseHandle", "WriteFile", "FlushFileBuffers")
		return exe
	}
	old := []byte("preserve")
	for i, flags := range [][]string{nil, {"--no-opt"}} {
		save(t, target, string(old))
		exe := compile(i, "replace", flags)
		for _, tc := range []struct{ mode, out, message string }{
			{"discard", "⟨discarded: 1⟩", ""},
			{"fault", "", "zero"},
			{"deadline", "⟨expired: ⟨⟩⟩", ""},
			{"escape", "", "outside its scope"},
		} {
			out := execute(t, tc.message != "", exe, tc.mode)
			if tc.message != "" && !strings.Contains(out, tc.message) || tc.message == "" && strings.TrimSpace(out) != tc.out {
				t.Errorf("%s %v returned %q", tc.mode, flags, out)
			}
			assert(t, old)
		}
		checkReplacementTarget(t, exe, target)
		assert(t, old)
		if reply := strings.TrimSpace(execute(t, false, exe, "empty")); reply != "⟨replaced: 0⟩" {
			t.Errorf("empty publication: %s", reply)
		}
		assert(t, nil)
		if reply := strings.TrimSpace(execute(t, false, exe, "interleave")); reply != "⟨replaced: 8⟩" {
			t.Errorf("mixed writes: %s", reply)
		}
		assert(t, []byte("λ\x00\xff!?\x00\xff"))
		if reply := strings.TrimSpace(execute(t, false, exe, "publish")); reply != "⟨replaced: 150002⟩" {
			t.Errorf("publication: %s", reply)
		}
		content := bytes.Repeat([]byte("λ"), 75001)
		content[len(content)-1] = '!'
		assert(t, content)
	}
	exe := compile(2, "read", nil)
	save(t, target, string(old))
	if reply := strings.TrimSpace(execute(t, false, exe, "publish")); reply != "⟨openFailed: unavailable⟩" {
		t.Errorf("read grant: %s", reply)
	}
	assert(t, old)
}
