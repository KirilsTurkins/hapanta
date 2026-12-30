package app

import (
	"bytes"
	"context"
	"fmt"
	"os"
	"os/exec"
	"strings"
	"syscall"
	"testing"
	"time"
	"unsafe"
)

// Start a dedicated, hidden console. Never attach to a user's terminal.
func exerciseTerminal(t *testing.T, exe, mode string) {
	self, err := os.Executable()
	if err != nil {
		t.Fatal(err)
	}
	ctx, cancel := context.WithTimeout(context.Background(), 25*time.Second)
	defer cancel()
	cmd := exec.CommandContext(ctx, self, "-test.run=^TestTUIConsoleChild$", "--", exe, mode)
	cmd.SysProcAttr = &syscall.SysProcAttr{CreationFlags: 0x10, HideWindow: true} // CREATE_NEW_CONSOLE
	if out, err := cmd.CombinedOutput(); err != nil {
		t.Fatalf("console driver: %v: %s", err, out)
	}
}

func TestTUIConsoleChild(t *testing.T) {
	args := os.Args
	if len(args) != 5 || args[2] != "--" {
		t.Skip("private console child")
	}
	kernel := syscall.NewLazyDLL("kernel32.dll")
	var pid uint32
	n, _, err := kernel.NewProc("GetConsoleProcessList").Call(uintptr(unsafe.Pointer(&pid)), 1)
	if n != 1 || pid != uint32(os.Getpid()) {
		t.Fatalf("no private console: %v", err)
	}
	open := func(name string) *os.File {
		f, e := os.OpenFile(name, os.O_RDWR, 0)
		if e != nil {
			t.Fatal(e)
		}
		t.Cleanup(func() { f.Close() })
		return f
	}
	input, output := open("CONIN$"), open("CONOUT$")
	mode := func(file *os.File) uint32 {
		var value uint32
		if e := syscall.GetConsoleMode(syscall.Handle(file.Fd()), &value); e != nil {
			t.Fatal(e)
		}
		return value
	}
	cp := func() uintptr { page, _, _ := kernel.NewProc("GetConsoleOutputCP").Call(); return page }
	in, out, page := mode(input), mode(output), cp()
	ctx, cancel := context.WithTimeout(context.Background(), 15*time.Second)
	defer cancel()
	var diagnostics bytes.Buffer
	childArgs := args[4:]
	if args[4] == "picker" {
		childArgs = nil // The generated CLI only opens its picker without arguments.
	}
	cmd := exec.CommandContext(ctx, args[3], childArgs...)
	cmd.Stdin, cmd.Stdout, cmd.Stderr = input, output, &diagnostics
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if cmd.ProcessState == nil {
			cancel()
			cmd.Wait()
		}
	}()
	for mode(input)&7 != 0 {
		if ctx.Err() != nil {
			t.Fatal("no raw input session")
		}
		time.Sleep(time.Millisecond)
	}
	// A full frame writes the bottom right cell. Read back the live
	// buffer to catch wrapping that would scroll the first row away.
	type info struct {
		width, height, x, y, attributes int16
		left, top, right, bottom        int16
		maxWidth, maxHeight             int16
	}
	read := func() (string, string, string, []string) {
		screen, err := os.OpenFile("CONOUT$", os.O_RDWR, 0)
		if err != nil {
			t.Fatal(err)
		}
		defer screen.Close()
		var size info
		if ok, _, e := kernel.NewProc("GetConsoleScreenBufferInfo").Call(screen.Fd(), uintptr(unsafe.Pointer(&size))); ok == 0 {
			t.Fatal(e)
		}
		line := func(y int16) string {
			data := make([]uint16, int(size.right-size.left)+1)
			position := uintptr(uint16(size.left)) | uintptr(uint16(y))<<16
			var n uint32
			ok, _, e := kernel.NewProc("ReadConsoleOutputCharacterW").Call(screen.Fd(), uintptr(unsafe.Pointer(&data[0])),
				uintptr(len(data)), position, uintptr(unsafe.Pointer(&n)))
			if ok == 0 {
				t.Fatal(e)
			}
			return syscall.UTF16ToString(data[:n])
		}
		var rows []string
		if args[4] == "scroll" {
			for i := int16(1); i <= 10; i++ {
				rows = append(rows, strings.TrimSpace(line(size.top+i)))
			}
		} else if args[4] == "picker" {
			for i := size.top; i <= size.bottom; i++ {
				rows = append(rows, strings.TrimSpace(line(i)))
			}
		}
		return line(size.top), line(max(size.top, size.bottom-1)), line(size.bottom), rows
	}
	waitFrame := func(status, note string, offset int) {
		t.Helper()
		for {
			top, controls, bottom, rows := read()
			match := true
			for i, row := range rows {
				match = match && row == fmt.Sprintf("Entry %d /", i+offset)
			}
			if match && strings.Contains(top, "ORBIT") && strings.Contains(top, status) &&
				strings.Contains(controls, note) && strings.Contains(bottom, "Ctrl+P") {
				return
			}
			if ctx.Err() != nil {
				t.Fatalf("incomplete frame, title %q, rows %q, controls %q, footer %q", top, rows, controls, bottom)
			}
			time.Sleep(10 * time.Millisecond)
		}
	}
	if args[4] != "picker" {
		waitFrame("Running", "Note", 0)
	}
	// Win32 INPUT_RECORD with a KEY_EVENT_RECORD payload.
	type key struct {
		Event, Down            uint32
		Repeat, VK, Scan, Char uint16
		Modifiers              uint32
	}
	var keys []key
	add := func(code, unit uint16) {
		keys = append(keys, key{Event: 1, Down: 1, Repeat: 1, VK: code, Char: unit})
	}
	send := func() {
		t.Helper()
		var sent uint32
		ok, _, e := kernel.NewProc("WriteConsoleInputW").Call(input.Fd(), uintptr(unsafe.Pointer(&keys[0])), uintptr(len(keys)), uintptr(unsafe.Pointer(&sent)))
		if ok == 0 || int(sent) != len(keys) {
			t.Fatalf("sent %d: %v", sent, e)
		}
		keys = keys[:0]
	}
	switch args[4] {
	case "picker":
		for {
			_, _, _, rows := read()
			menu := strings.Join(rows, "\n")
			if strings.Contains(menu, "--help") && strings.Contains(menu, "--version") {
				break
			}
			if ctx.Err() != nil {
				t.Fatalf("no command picker in %q", menu)
			}
			time.Sleep(10 * time.Millisecond)
		}
		add('V', 'v')
		add('E', 'e')
		add('R', 'r')
		add(13, 13)
	case "scroll":
		add(40, 0)
		send()
		waitFrame("Running", "Note", 1)
		add(38, 0)
		send()
		waitFrame("Running", "Note", 0)
		add('C', 3)
		keys[0].Modifiers = 8
	case "interrupt":
		add('C', 3)
		keys[0].Modifiers = 8 // LEFT_CTRL_PRESSED
	case "wheel":
		// The Win32 records share a 16-byte union. Send one negative
		// wheel step at cell (3, 4), then exit via the accelerator.
		type mouse struct {
			Event, Position, Buttons, Modifiers, Flags uint32
		}
		wheel := mouse{Event: 2, Position: 3 | (4 << 16), Buttons: 0xff88 << 16, Flags: 4}
		keys = append(keys, *(*key)(unsafe.Pointer(&wheel)))
		add('Q', 17)
		keys[1].Modifiers = 8
	default:
		add(40, 0) // Down
		add(9, 9)
		add('H', 'H')
		keys = append(keys, key{Event: 1, Repeat: 1, VK: 'H', Char: 'H'})
		add('I', 'i')
		add(37, 0) // Left
		add('1', '!')
		// A supplementary character from ConPTY can arrive solely
		// in the character fields of two VK_MENU key-up records.
		for _, unit := range []uint16{0xd83d, 0xdc1a} {
			keys = append(keys, key{Event: 1, Down: 1, Repeat: 1, VK: 18, Modifiers: 2},
				key{Event: 1, Repeat: 1, VK: 18, Char: unit})
		}
		add(9, 9)
		add(32, 32)
		if args[4] == "live" {
			send()
			waitFrame("Paused", "H!", 0)
		}
		add(9, 9)
		add(13, 13)
	}
	send()
	err = cmd.Wait()
	terminalExit(t, args[4], err, diagnostics.String())
	if args[4] == "picker" {
		_, _, _, rows := read()
		if got := strings.TrimSpace(strings.Join(rows, "\n")); got != "1" {
			t.Fatalf("expected the command result on the restored screen, got %q", got)
		}
	}
	if in != mode(input) || out != mode(output) || page != cp() {
		t.Fatalf("input %#x -> %#x, output %#x -> %#x, code page %d -> %d",
			in, mode(input), out, mode(output), page, cp())
	}
}
