//go:build linux || darwin

package app

import (
	"bytes"
	"context"
	"io"
	"os"
	"os/exec"
	"runtime"
	"syscall"
	"testing"
	"time"
	"unsafe"
)

func ttyIoctl(t *testing.T, tty *os.File, operation uintptr, arg unsafe.Pointer) {
	t.Helper()
	_, _, e := syscall.Syscall(syscall.SYS_IOCTL, tty.Fd(), operation, uintptr(arg))
	runtime.KeepAlive(tty)
	if e != 0 {
		t.Fatalf("ioctl %x on %s: %v", operation, tty.Name(), e)
	}
}

func ttyAttributes(t *testing.T, slave *os.File) syscall.Termios {
	t.Helper()
	var attr syscall.Termios
	ttyIoctl(t, slave, ttyReadSettings, unsafe.Pointer(&attr))
	return attr
}

// Give the program an actual tty, with an independent controller at the
// other end. Don't rely on a terminal or serial device on the build agent.
func TestPosixTTY(t *testing.T) {
	for _, name := range []string{"console", "uart"} {
		t.Run(name, func(t *testing.T) {
			env := installed(t)
			master, err := os.OpenFile("/dev/ptmx", os.O_RDWR|syscall.O_NOCTTY, 0)
			if err != nil {
				t.Fatal(err)
			}
			defer master.Close()
			path := devptsSlave(t, master)
			slave, err := os.OpenFile(path, os.O_RDWR|syscall.O_NOCTTY, 0)
			if err != nil {
				t.Fatal(err)
			}
			defer slave.Close()
			size := [4]uint16{35, 91, 0, 0}
			ttyIoctl(t, slave, syscall.TIOCSWINSZ, unsafe.Pointer(&size))
			initial := ttyAttributes(t, slave)
			source := `⎕ Main env ⇐
    ⟨dimensions: d⟩ ↞ ⎕ env.terminal std.io.console.Dimensions ⟨⟩
    (d.columns ≢ 91) ∨ d.rows ≢ 35 : 1
    ⟨timeout: _⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 0
    ⟨key: one⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 5000
    one.unit ≢ 955 : 2
    ⟨key: high⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 5000
    ⟨key: low⟩ ↞ ⎕ env.terminal std.io.console.ReadRaw 0
    (high.unit ≢ 55357) ∨ low.unit ≢ 56832 : 3
    0
`
			grant := "terminal"
			wire := "λ😀"
			if name == "uart" {
				grant = "serial=" + path
				wire = "ping"
				source = `⎕ Main env ⇐
    ⎕ Transfer port ←
        Read ← port.read
        Write ← port.write
        ⟨bytes: data⟩ ↞ ⎕ Read 4
        data ≢ b"ping" : ⟨error: data⟩
        ⎕ Write b"pong"
    ⟨written: 4⟩ ↞ ⎕ env.serial std.hardware.serial.WithPort ⟨bits: 8, parity: "none", stop: 1, baud: 115200, timeoutMs: 5000, run: Transfer⟩
    0
`
			}
			exe := env.build(t, env.write(t, source), name, "--grant", grant)
			ctx, cancel := context.WithTimeout(context.Background(), 12*time.Second)
			defer cancel()
			cmd := exec.CommandContext(ctx, exe)
			var errors bytes.Buffer
			cmd.Stderr = &errors
			if name == "console" {
				cmd.Stdin = slave
				cmd.Stdout = slave
			}
			if err := cmd.Start(); err != nil {
				t.Fatal(err)
			}
			defer func() {
				if cmd.ProcessState == nil {
					cancel()
					cmd.Wait()
				}
			}()
			// Wait for the child to enter raw mode before injecting bytes.
			end := time.Now().Add(4 * time.Second)
			for ttyAttributes(t, slave).Lflag&(syscall.ICANON|syscall.ECHO) != 0 {
				if time.Now().After(end) {
					cancel()
					err := cmd.Wait()
					t.Fatalf("raw mode never observed: %v %s", err, errors.String())
				}
				time.Sleep(time.Millisecond)
			}
			if n, err := master.Write([]byte(wire)); err != nil || n != len(wire) {
				t.Fatal(n, err)
			}
			if err := cmd.Wait(); err != nil {
				t.Fatal(err, errors.String())
			}
			if name == "uart" {
				if err := syscall.SetNonblock(int(master.Fd()), true); err != nil {
					t.Fatal(err)
				}
				var reply [4]byte
				n, err := syscall.Read(int(master.Fd()), reply[:])
				if err != nil || n != 4 || string(reply[:]) != "pong" {
					t.Fatal(n, err, reply)
				}
			}
			if after := ttyAttributes(t, slave); after != initial {
				t.Fatalf("tty mode leaked: before %#v after %#v", initial, after)
			}
		})
	}
}

func TestPosixStop(t *testing.T) {
	env := installed(t)
	exe := env.build(t, env.write(t, `⎕ Main env ⇐
    ⟨timeout: _⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 0
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write b"!"
    ⟨signal: name⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 5000
    ⟨signal: again⟩ ↞ ⎕ env.lifecycle std.os.signal.Wait 0
    name ≢ again : 1
    _ ← ⎕ std.io.console.Print name
    0
`), "signals", "--grant", "lifecycle", "--grant", "stdout")
	for _, tc := range []struct {
		name string
		sig  syscall.Signal
	}{{"shutdown", syscall.SIGTERM}, {"break", syscall.SIGQUIT}, {"interrupt", syscall.SIGINT}} {
		t.Run(tc.name, func(t *testing.T) {
			ctx, cancel := context.WithTimeout(context.Background(), 9*time.Second)
			defer cancel()
			cmd := exec.CommandContext(ctx, exe)
			var errors bytes.Buffer
			cmd.Stderr = &errors
			stdout, err := cmd.StdoutPipe()
			if err != nil {
				t.Fatal(err)
			}
			if err = cmd.Start(); err != nil {
				t.Fatal(err)
			}
			defer func() {
				if cmd.ProcessState == nil {
					cancel()
					cmd.Wait()
				}
			}()
			var ready [1]byte
			if _, err = io.ReadFull(stdout, ready[:]); err != nil || ready[0] != '!' {
				t.Fatal(err, ready)
			}
			if err = cmd.Process.Signal(tc.sig); err != nil {
				t.Fatal(err)
			}
			output, err := io.ReadAll(stdout)
			if err != nil {
				t.Fatal(err)
			}
			if err = cmd.Wait(); err != nil || string(bytes.TrimSpace(output)) != tc.name {
				t.Fatal(err, string(output), errors.String())
			}
		})
	}
}
