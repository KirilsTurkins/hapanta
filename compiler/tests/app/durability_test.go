package app

import (
	"bufio"
	"bytes"
	"context"
	"encoding/binary"
	"io"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Wait for an independently built client to acquire a revision or make
// an uncommitted SQL write. Release its stdin only after the parent has
// observed that exact boundary.
type pausedWriter struct {
	cmd    *exec.Cmd
	input  io.WriteCloser
	err    bytes.Buffer
	ctx    context.Context
	waited bool
}

func pauseWriter(t *testing.T, exe, verb, expect string) *pausedWriter {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 45*time.Second)
	t.Cleanup(cancel)
	w := &pausedWriter{ctx: ctx, cmd: exec.CommandContext(ctx, exe, verb)}
	input, err := w.cmd.StdinPipe()
	if err != nil {
		t.Fatal(err)
	}
	w.input = input
	output, err := w.cmd.StdoutPipe()
	if err != nil {
		t.Fatal(err)
	}
	w.cmd.Stderr = &w.err
	if err := w.cmd.Start(); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() {
		if !w.waited {
			_ = w.cmd.Process.Kill()
			_ = w.cmd.Wait()
		}
		_ = input.Close()
	})
	line, err := bufio.NewReader(output).ReadString('\n')
	if err != nil || strings.TrimSpace(line) != expect {
		t.Fatalf("%s ready line %q, want %s (%v)", verb, line, expect, err)
	}
	return w
}
func (w *pausedWriter) release(t *testing.T) {
	t.Helper()
	if _, err := io.WriteString(w.input, "go"); err != nil {
		t.Fatal(err)
	}
	if err := w.input.Close(); err != nil {
		t.Fatal(err)
	}
}
func (w *pausedWriter) status(t *testing.T) int {
	t.Helper()
	err := w.cmd.Wait()
	w.waited = true
	if w.ctx.Err() != nil || w.cmd.ProcessState == nil {
		t.Fatalf("unresponsive writer (%v)\n%s", err, w.err.String())
	}
	return w.cmd.ProcessState.ExitCode()
}

func TestDurability(t *testing.T) {
	t.Run("writers", testPublication)
	t.Run("compaction", testCompactSnapshot)
}

func testPublication(t *testing.T) {
	root := t.TempDir()
	volume := filepath.Join(root, "data.hapdb")
	exe := filepath.Join(root, executableName("claim"))
	run(t, "build", fixture(t, "fixtures/storage/race"), "-o", exe, "--grant", "journal=init:"+volume, "--grant", "database=sql:"+volume, "--grant", "argv", "--grant", "stdin", "--grant", "stdout")
	view := func(v int) {
		t.Helper()
		if got := strings.TrimSpace(execute(t, false, exe, "view")); got != strconv.Itoa(v) {
			t.Fatalf("published revision %q, want %d", got, v)
		}
	}
	execute(t, false, exe, "setup")
	view(0)
	initial := read(t, volume)
	for i := 0; i < 4; i++ {
		a := pauseWriter(t, exe, "claim", strconv.Itoa(i))
		b := pauseWriter(t, exe, "claim", strconv.Itoa(i))
		a.release(t)
		b.release(t)
		x, y := a.status(t), b.status(t)
		if !(x == 0 && y == 4 || x == 4 && y == 0) {
			t.Fatalf("expected one commit and one conflict, got %d,%d\n%s\n%s", x, y, a.err.String(), b.err.String())
		}
		view(i + 1)
	}
	interrupted := pauseWriter(t, exe, "crash", "42")
	if err := interrupted.cmd.Process.Kill(); err != nil {
		t.Fatal(err)
	}
	if interrupted.status(t) == 0 {
		t.Fatal("interrupted transaction succeeded")
	}
	// Retrying the same primary key must succeed.
	complete := pauseWriter(t, exe, "crash", "42")
	complete.release(t)
	if complete.status(t) != 0 {
		t.Fatalf("retry failed\n%s", complete.err.String())
	}

	committed := read(t, volume)
	if len(initial) < 8192 || len(committed) <= 8192 {
		t.Fatal("incomplete publication slots")
	}
	read64 := binary.LittleEndian.Uint64
	slot := 16
	if read64(committed[4112:]) > read64(committed[16:]) {
		slot += 4096
	}
	if read64(committed[slot+8:]) != uint64(len(committed)) {
		t.Fatal("latest publication does not end at committed size")
	}
	write := func(data []byte) {
		t.Helper()
		if err := os.WriteFile(volume, data, 0600); err != nil {
			t.Fatal(err)
		}
	}
	write(append(bytes.Clone(committed), []byte("unpublished")...))
	view(4)
	damaged := bytes.Clone(committed)
	damaged[len(damaged)-80] ^= 1
	for _, data := range [][]byte{damaged, committed[:len(committed)-1], []byte("unrelated file")} {
		write(data)
		command{failure: true, silentExit: true}.execute(t, exe, "view")
		if !bytes.Equal(read(t, volume), data) {
			t.Fatal("failed recovery changed the damaged data")
		}
	}
	// A durable frame is invisible until the publication slot changes.
	write(append(bytes.Clone(initial[:8192]), committed[8192:]...))
	view(0)
	write(committed)
	view(4)
}

func testCompactSnapshot(t *testing.T) {
	dir := t.TempDir()
	live := filepath.Join(dir, "history.hapdb")
	backup := filepath.Join(dir, "compact.hapdb")
	target := filepath.Join(dir, "restored.hapdb")
	runSnapshot := func(database, mode string) {
		launch(t, "fixtures/storage/snapshot", nil, []string{mode}, "argv", "migrate="+live, "snapshot="+backup, "recovery="+target, "database=sql:"+database)
	}
	runSnapshot(live, "create")
	original, image := read(t, live), read(t, backup)
	if !bytes.Equal(image, read(t, target)) || len(original) <= len(image)+4000000 || len(image) <= 4000000 {
		t.Fatalf("invalid compact snapshot (%d to %d)", len(original), len(image))
	}
	if !bytes.Contains(original, []byte("obsolete-payload")) || bytes.Contains(image, []byte("obsolete-payload")) ||
		bytes.Contains(image, []byte("revision-1")) || !bytes.Contains(image, []byte("revision-2")) {
		t.Fatal("incorrect snapshot visibility")
	}
	read64 := binary.LittleEndian.Uint64
	if max(read64(image[16:]), read64(image[4112:])) < 2 {
		t.Fatal("missing snapshot revision")
	}
	runSnapshot(target, "check")
	if !bytes.Equal(read(t, live), original) || !bytes.Equal(read(t, backup), image) {
		t.Fatal("restore changed source files")
	}
	t.Logf("verified snapshot and independent indexes, %d to %d bytes", len(original), len(image))
}
