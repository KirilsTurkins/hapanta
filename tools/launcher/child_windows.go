package main

import (
	"errors"
	"fmt"
	"os"
	"os/exec"
	"syscall"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

// Matched by runtime/platform/start.cpp only while signaling the private
// event. Application exits with either value otherwise pass through.
const (
	cpuMismatch    = 3
	deviceMismatch = 4
)

type application struct {
	cmd        *exec.Cmd
	mismatch   syscall.Handle
	generation string
}

// A private, unnamed, inherited event distinguishes rejection by the
// native pre-entry guard from an application returning the same status.
// No shell, re-quoting, redirected output, working directory change, or
// timeout on the lifetime of the running application.
func startApplication(image *os.File, generation string, args []string, monitor bool) (*application, error) {
	cmd := exec.Command(image.Name(), args...)
	// Explorer can start a GUI application with no standard handles.
	// Leave absent streams nil for os/exec to connect to the null device.
	if _, err := syscall.GetFileType(syscall.Handle(os.Stdin.Fd())); err == nil {
		cmd.Stdin = os.Stdin
	}
	if _, err := syscall.GetFileType(syscall.Handle(os.Stdout.Fd())); err == nil {
		cmd.Stdout = os.Stdout
	}
	if _, err := syscall.GetFileType(syscall.Handle(os.Stderr.Fd())); err == nil {
		cmd.Stderr = os.Stderr
	}
	var event syscall.Handle
	if monitor {
		var sa syscall.SecurityAttributes
		sa.Length = uint32(unsafe.Sizeof(sa))
		sa.InheritHandle = 1
		create := platform.DLL("kernel32.dll").NewProc("CreateEventW")
		handle, _, err := create.Call(uintptr(unsafe.Pointer(&sa)), 1, 0, 0)
		if handle == 0 {
			return nil, fmt.Errorf("creating startup event: %w", err)
		}
		event = syscall.Handle(handle)
		cmd.Env = append(os.Environ(), fmt.Sprintf("HAPANTA_STARTUP_EVENT=%x", handle))
		cmd.SysProcAttr = &syscall.SysProcAttr{AdditionalInheritedHandles: []syscall.Handle{event}}
	} else {
		// The native CPU guard still runs, and the adapter will decline
		// unsupported hardware. Suppress only the rebuild notification.
		cmd.Env = append(os.Environ(), "HAPANTA_STARTUP_EVENT=")
	}
	if err := cmd.Start(); err != nil {
		if event != 0 {
			syscall.CloseHandle(event)
		}
		return nil, fmt.Errorf("starting the locally compiled application: %w", err)
	}
	return &application{cmd, event, generation}, nil
}

func (app *application) wait() (int, bool, error) {
	if app.mismatch != 0 {
		defer syscall.CloseHandle(app.mismatch)
	}
	err := app.cmd.Wait()
	var exit *exec.ExitError
	if err != nil && !errors.As(err, &exit) {
		return 1, false, err
	}
	code := app.cmd.ProcessState.ExitCode()
	if app.mismatch == 0 || code != cpuMismatch && code != deviceMismatch {
		return code, false, nil
	}
	signalled, err := syscall.WaitForSingleObject(app.mismatch, 0)
	if err != nil {
		return 1, false, err
	}
	return code, signalled == syscall.WAIT_OBJECT_0, nil
}
