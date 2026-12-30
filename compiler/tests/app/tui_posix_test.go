//go:build linux || darwin

package app

import (
	"bytes"
	"context"
	"io"
	"os"
	"os/exec"
	"syscall"
	"testing"
	"time"
	"unsafe"
)

// Exercise the actual line discipline, screen controls and fragmented
// terminal input. No developer console, window server or external peer.
func exerciseTerminal(t *testing.T, exe, mode string) {
	master, err := os.OpenFile("/dev/ptmx", os.O_RDWR|syscall.O_NOCTTY, 0)
	if err != nil {
		t.Fatal(err)
	}
	defer master.Close()
	slave, err := os.OpenFile(devptsSlave(t, master), os.O_RDWR|syscall.O_NOCTTY, 0)
	if err != nil {
		t.Fatal(err)
	}
	defer slave.Close()
	size := [4]uint16{18, 96}
	ttyIoctl(t, slave, syscall.TIOCSWINSZ, unsafe.Pointer(&size))
	initial := ttyAttributes(t, slave)
	ctx, cancel := context.WithTimeout(context.Background(), 20*time.Second)
	defer cancel()
	args := []string{mode}
	if mode == "picker" {
		args = nil
	}
	cmd := exec.CommandContext(ctx, exe, args...)
	var diagnostics bytes.Buffer
	cmd.Stdin, cmd.Stdout, cmd.Stderr = slave, slave, &diagnostics
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if cmd.ProcessState == nil {
			cancel()
			cmd.Wait()
		}
	}()
	chunks := make(chan []byte)
	go func() {
		defer close(chunks)
		for {
			p := make([]byte, 8192)
			n, err := master.Read(p)
			if err != nil {
				return
			}
			select {
			case chunks <- p[:n]:
			case <-ctx.Done():
				return
			}
		}
	}()
	var output bytes.Buffer
	waitAfter := func(offset int, want string) {
		t.Helper()
		for !bytes.Contains(output.Bytes()[offset:], []byte(want)) {
			select {
			case p, ok := <-chunks:
				if !ok {
					t.Fatalf("terminal closed before %q: %q", want, output.Bytes())
				}
				output.Write(p)
			case <-ctx.Done():
				cmd.Wait()
				t.Fatalf("terminal missing %q: %q %s", want, output.Bytes(), diagnostics.String())
			}
		}
	}
	wait := func(want string) { waitAfter(0, want) }
	send := func(s string) {
		t.Helper()
		if _, err := io.WriteString(master, s); err != nil {
			t.Fatal(err)
		}
	}
	if mode == "picker" {
		wait("--help")
		wait("--version")
	} else if mode == "scroll" {
		wait("Ctrl+P")
	} else {
		wait("Job 1 ")
	}
	if ttyAttributes(t, slave).Lflag&(syscall.ICANON|syscall.ECHO) != 0 {
		t.Fatal("expected raw mode")
	}
	switch mode {
	case "picker":
		send("ver\r")
	case "scroll":
		output.Reset()
		send("\x1b[B")
		wait("\x1b[2;1H\x1b[1M\x1b[11;1H\x1b[1L")
		wait("Entry 10 /")
		output.Reset()
		send("\x1b[A")
		wait("\x1b[11;1H\x1b[1M\x1b[2;1H\x1b[1L")
		wait("Entry 0 /")
		send("\x03")
	case "interrupt":
		send("\x03")
	case "wheel":
		send("\x1b[<65;4;5M\x11") // wheel down inside the grid, Ctrl+Q
	default:
		send("\x1b[")
		send("B")
	}
	if mode == "live" {
		wait("Job 2 ")
		// A real resize repaints without requiring another input event.
		output.Reset()
		size[1] = 68
		ttyIoctl(t, slave, syscall.TIOCSWINSZ, unsafe.Pointer(&size))
		wait("Queue monitor")
		send("\t\x1b[200~Hi\x1b[201~\x1b[D!🐚\t ")
		wait("Paused")
		wait("H!🐚i")
		send("\t\r")
	}
	wait("\x1b[?1049l")
	if mode == "picker" {
		// The screen control sequences themselves contain digits.
		const leave = "\x1b[?1049l"
		start := bytes.Index(output.Bytes(), []byte(leave)) + len(leave)
		waitAfter(start, "\n")
		if result := output.Bytes()[start:]; string(bytes.TrimSpace(result)) != "1" {
			t.Fatalf("missing output on restored screen: %q", result)
		}
	}
	err = cmd.Wait()
	terminalExit(t, mode, err, diagnostics.String())
	if ttyAttributes(t, slave) != initial {
		t.Fatal("terminal settings leaked")
	}
	for _, exit := range []string{"\x1b[?25h", "\x1b[?2004l", "\x1b[?1000l", "\x1b[?1006l"} {
		if !bytes.Contains(output.Bytes(), []byte(exit)) {
			t.Errorf("missing cleanup %q", exit)
		}
	}
}
