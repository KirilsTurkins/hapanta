package app

import (
	"io"
	"os"
	"os/exec"
	"syscall"
	"testing"
	"unsafe"
)

// Give the application a private hidden console. Never change the developer's
// keyboard mode or inject test input into their interactive window.
func TestSystemConsole(t *testing.T) {
	if len(os.Args) < 4 || os.Args[len(os.Args)-3] != "system-console-helper" {
		env := installed(t)
		path := env.write(t, `⎕ Main env ⇐
    ⟨dimensions: size⟩ ↞ ⎕ env.terminal std.io.console.Dimensions ⟨⟩
    (size.rows < 1) ∨ size.columns < 1 : 2
    ⟨key: key⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 3000
    key.unit ≠ 120 : 3
    ⟨timeout: _⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 5
    0
`)
		app := env.build(t, path, "console", "--grant", "terminal")
		wait := env.write(t, `⎕ Main env ⇐
    ⟨timeout: _⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 0
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write b"ready"
    ⟨signal: reason⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 5000
    reason ≢ "break" : 1
    ⟨signal: again⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 0
    again ≢ reason : 2
    0
`)
		listener := env.build(t, wait, "listener", "--grant", "lifecycle", "--grant", "stdout")
		cmd := exec.Command(os.Args[0], "-test.run=^TestSystemConsole$", "--", "system-console-helper", app, listener)
		cmd.SysProcAttr = &syscall.SysProcAttr{HideWindow: true, CreationFlags: 0x10}
		if output, err := cmd.CombinedOutput(); err != nil {
			t.Fatalf("%v: %s", err, output)
		}
		return
	}

	input, err := os.OpenFile("CONIN$", os.O_RDWR, 0)
	if err != nil {
		t.Fatal(err)
	}
	defer input.Close()
	output, err := os.OpenFile("CONOUT$", os.O_RDWR, 0)
	if err != nil {
		t.Fatal(err)
	}
	defer output.Close()
	mode := func() uint32 {
		var v uint32
		if err := syscall.GetConsoleMode(syscall.Handle(input.Fd()), &v); err != nil {
			t.Fatal(err)
		}
		return v
	}
	before := mode()
	// INPUT_RECORD with a single KEY_EVENT_RECORD for a lowercase x.
	key := [10]uint16{1, 0, 1, 0, 1, 88, 45, 120, 0, 0}
	var written uint32
	write := syscall.NewLazyDLL("kernel32.dll").NewProc("WriteConsoleInputW")
	if ok, _, err := write.Call(input.Fd(), uintptr(unsafe.Pointer(&key)), 1, uintptr(unsafe.Pointer(&written))); ok == 0 || written != 1 {
		t.Fatal(err)
	}
	cmd := exec.Command(os.Args[len(os.Args)-2])
	cmd.Stdin, cmd.Stdout, cmd.Stderr = input, output, os.Stderr
	if err := cmd.Run(); err != nil {
		t.Fatal(err)
	}
	if mode() != before {
		t.Fatal("terminal mode was not restored")
	}

	// Target the child group only, after the listener has installed its handler.
	child := exec.Command(os.Args[len(os.Args)-1])
	child.SysProcAttr = &syscall.SysProcAttr{CreationFlags: syscall.CREATE_NEW_PROCESS_GROUP}
	child.Stderr = os.Stderr
	pipe, err := child.StdoutPipe()
	if err != nil {
		t.Fatal(err)
	}
	if err := child.Start(); err != nil {
		t.Fatal(err)
	}
	defer child.Process.Kill()
	var ready [5]byte
	if _, err := io.ReadFull(pipe, ready[:]); err != nil || string(ready[:]) != "ready" {
		t.Fatalf("listener did not start: %v", err)
	}
	send := syscall.NewLazyDLL("kernel32.dll").NewProc("GenerateConsoleCtrlEvent")
	if ok, _, err := send.Call(syscall.CTRL_BREAK_EVENT, uintptr(child.Process.Pid)); ok == 0 {
		t.Fatal(err)
	}
	if err := child.Wait(); err != nil {
		t.Fatal(err)
	}
}
