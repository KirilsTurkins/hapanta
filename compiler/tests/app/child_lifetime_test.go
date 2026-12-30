//go:build windows

package app

import (
	"bytes"
	"errors"
	"io"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"syscall"
	"testing"
	"time"
)

// A blocked grandchild keeps its own socket open. Its supervisor cannot
// help with cleanup after forced termination, so only the OS can release it.
func TestChildLifetime(t *testing.T) {
	env := installed(t)
	listener, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer listener.Close()
	wait := env.write(t, `⎕ Wait peer ←
    ⟨written: _⟩ ↞ ⎕ peer.sink std.io.Write b"ready"
    _ ← ⎕ peer.source std.task.stream.Next ⟨⟩
    0

⎕ Main env ⇐
    status ← ⎕ env.network std.net.WithConnection ⟨run: Wait, ms: 60000⟩
    _ ← ⎕ std.io.console.Print status
    0
`)
	child := env.build(t, wait, "waiting child", "--grant", "stdout",
		"--grant", "network=connect:"+listener.Addr().String()+";bytes=64;ms=60000")
	// Run starts with an empty environment. Supply SystemRoot for Winsock.
	launch := save(t, filepath.Join(env.work, "parent.hap"), `⎕ Main env ⇐
    ⟨present: system⟩ ↞ ⎕ env.env std.os.environment.Read "SystemRoot"
    vars ← [⟨name: "SystemRoot", value: system⟩]
    status ← ⎕ env.spawn std.app.process.Run ⟨args: ["wait"], environment: vars, timeoutMs: 60000⟩
    _ ← ⎕ std.io.console.Print status
    0
`)
	parent := env.build(t, launch, "supervisor", "--grant", "env=SystemRoot",
		"--grant", "stdout", "--grant", "spawn="+child)
	cmd := exec.Command(parent)
	cmd.Dir = env.root
	var report bytes.Buffer
	cmd.Stdout, cmd.Stderr = &report, &report
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if cmd.ProcessState == nil {
			_ = cmd.Process.Kill()
			_ = cmd.Wait()
		}
		if t.Failed() {
			t.Logf("supervisor %v, child report %s", cmd.ProcessState, report.String())
		}
	}()
	if err := listener.SetDeadline(time.Now().Add(15 * time.Second)); err != nil {
		t.Fatal(err)
	}
	conn, err := listener.AcceptTCP()
	if err != nil {
		t.Fatal(err)
	}
	defer conn.Close()
	readWithin := func(d time.Duration, into []byte) error {
		t.Helper()
		if err := conn.SetReadDeadline(time.Now().Add(d)); err != nil {
			t.Fatal(err)
		}
		_, err := io.ReadFull(conn, into)
		return err
	}
	var buf [5]byte
	if err := readWithin(5*time.Second, buf[:]); err != nil || string(buf[:]) != "ready" {
		t.Fatalf("expected a ready child, got %q (%v)", buf, err)
	}
	if err := readWithin(150*time.Millisecond, buf[:1]); !errors.Is(err, os.ErrDeadlineExceeded) {
		t.Fatalf("child did not stay connected while its parent was alive (%v)", err)
	}
	if err := cmd.Process.Kill(); err != nil {
		t.Fatal(err)
	}
	var exit *exec.ExitError
	if err := cmd.Wait(); !errors.As(err, &exit) {
		t.Fatalf("expected forced termination of the supervisor, got %v", err)
	}
	// Both orderly close and a connection reset are valid on Windows.
	if err := readWithin(5*time.Second, buf[:1]); !errors.Is(err, io.EOF) && !errors.Is(err, syscall.WSAECONNRESET) {
		t.Fatalf("expected the child socket to close when its parent exited, got %v", err)
	}
}
