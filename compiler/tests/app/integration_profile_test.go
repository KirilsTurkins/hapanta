package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestIntegrationProfile(t *testing.T) {
	env := installed(t)
	const fixtures = "library/tests/fixtures/development/"
	peer := env.build(t, fixtures+"session-peer.hap", "peer", "--grant", "stdout", "--grant", "sink=stderr")
	// Compare the raw frame before the application harness normalizes CRLF.
	frame := command{dir: env.work, stdin: []byte("frame\n")}.execute(t, peer)
	if string(frame.stdout) != "Content-Length: 4\r\n\r\n\"λ\"" || len(frame.stderr) != 0 {
		t.Fatalf("unexpected frame %q, diagnostics %q", frame.stdout, frame.stderr)
	}
	for _, mode := range bothModes {
		flags := append([]string{"test", fixtures + "session.hap", "--grant", "spawn=" + peer, "--profile", "integration", "--timings"}, mode...)
		output, diag := env.invoke(t, tool(t), "", 0, append(flags, "--", "hello λ")...)
		for _, phase := range []string{"compile ", "link ", "execute "} {
			if !strings.Contains(diag, phase) {
				t.Fatalf("no %s timing in %q", phase, diag)
			}
		}
		checkScratchReleased(t, output)
	}

	// Ordinary tests never launch Main. A nonzero integration exit must still
	// release the entire working directory, including nested fixture files.
	src := env.write(t, `
"isolated" ⊨ true
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    _ ← ⎕ env.files std.io.fs.ReplaceText ⟨path: "leftover", text: "scratch"⟩
    19
`)
	if out := run(t, "test", src); !strings.Contains(out, "PASS  isolated") {
		t.Fatal(out)
	}
	failed := command{exit: 19, silentExit: true}.execute(t, tool(t), "test", src, "--profile", "integration")
	checkScratchReleased(t, string(failed.stdout))
	reject(t, "test", src, "--grant", "timer")
	reject(t, "test", src, "--profile", "unknown")
	reject(t, "test", src, "--profile", "integration", "--grant", "files=rw:.")
	reject(t, "test", src, "--profile", "integration", "-o", filepath.Join(env.work, "forbidden.exe"))
}

func checkScratchReleased(t *testing.T, output string) {
	t.Helper()
	dir := strings.TrimSpace(output)
	if !filepath.IsAbs(dir) || filepath.Base(dir) != "scratch" {
		t.Fatalf("invalid scratch argument %q", dir)
	}
	if _, err := os.Stat(dir); !os.IsNotExist(err) {
		t.Fatalf("scratch %s still exists: %v", dir, err)
	}
}
