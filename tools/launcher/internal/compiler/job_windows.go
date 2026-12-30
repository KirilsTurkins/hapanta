package compiler

import (
	"context"
	"fmt"
	"io"
	"os"
	"os/exec"
	"syscall"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

var (
	createJob    = platform.Kernel.NewProc("CreateJobObjectW")
	configureJob = platform.Kernel.NewProc("SetInformationJobObject")
	assignJob    = platform.Kernel.NewProc("AssignProcessToJobObject")
)

// JOBOBJECT_EXTENDED_LIMIT_INFORMATION (Windows x64 SDK).
type limits struct {
	processTime, jobTime                                       int64
	flags                                                      uint32
	minWorkingSet, maxWorkingSet                               uintptr
	active                                                     uint32
	affinity                                                   uintptr
	priority, scheduling                                       uint32
	counters                                                   [6]uint64
	processMemory, jobMemory, peakProcessMemory, peakJobMemory uintptr
}

func supervise(ctx context.Context, cmd *exec.Cmd, request []byte) error {
	job, _, err := createJob.Call(0, 0)
	if job == 0 {
		return fmt.Errorf("create compiler job: %w", err)
	}
	defer syscall.CloseHandle(syscall.Handle(job))
	// Active-process limit, per-process memory and kill on job close.
	bound := limits{flags: 0x8 | 0x100 | 0x2000, active: 1, processMemory: 2 << 30}
	ok, _, err := configureJob.Call(job, 9, uintptr(unsafe.Pointer(&bound)), unsafe.Sizeof(bound))
	if ok == 0 {
		return fmt.Errorf("set compiler job limits: %w", err)
	}
	// Own the original creation handle. Reopening by PID can be denied on
	// restricted desktops and cannot prove that the PID still refers to
	// this child. The finalizer waits for our first frame before doing work.
	if err := ctx.Err(); err != nil {
		return err
	}
	input, send, err := os.Pipe()
	if err != nil {
		return err
	}
	defer input.Close()
	defer send.Close()
	output, stdout, err := os.Pipe()
	if err != nil {
		return err
	}
	defer output.Close()
	defer stdout.Close()
	diagnostic, stderr, err := os.Pipe()
	if err != nil {
		return err
	}
	defer diagnostic.Close()
	defer stderr.Close()
	attrs := syscall.ProcAttr{Dir: cmd.Dir, Env: cmd.Env, Sys: cmd.SysProcAttr,
		Files: []uintptr{input.Fd(), stdout.Fd(), stderr.Fd()}}
	_, handle, err := syscall.StartProcess(cmd.Path, cmd.Args, &attrs)
	if err != nil {
		return err
	}
	process := syscall.Handle(handle)
	defer syscall.CloseHandle(process)
	input.Close()
	stdout.Close()
	stderr.Close()
	ok, _, assignErr := assignJob.Call(job, handle)
	if ok == 0 {
		_ = syscall.TerminateProcess(process, 1)
		_, _ = syscall.WaitForSingleObject(process, syscall.INFINITE)
		return fmt.Errorf("assign compiler to launcher job: %w", assignErr)
	}
	// Drain both bounded streams even when the request exceeds a pipe
	// buffer. A deadline or a failed transfer must also reap the worker.
	done := make(chan error, 4)
	drain := func(dst io.Writer, src *os.File) {
		_, err := io.Copy(dst, src)
		done <- err
	}
	go drain(cmd.Stdout, output)
	go drain(cmd.Stderr, diagnostic)
	go func() {
		_, err := send.Write(request)
		if closeErr := send.Close(); err == nil {
			err = closeErr
		}
		done <- err
	}()
	go func() {
		_, err := syscall.WaitForSingleObject(process, syscall.INFINITE)
		done <- err
	}()
	cancel := ctx.Done()
	var failure error
	for pending := 4; pending > 0; {
		select {
		case err = <-done:
			pending--
		case <-cancel:
			err, cancel = ctx.Err(), nil
		}
		if err != nil && failure == nil {
			failure = err
			_ = syscall.TerminateProcess(process, 1)
		}
	}
	if failure != nil {
		return failure
	}
	var code uint32
	if err := syscall.GetExitCodeProcess(process, &code); err != nil {
		return err
	}
	if code != 0 {
		return fmt.Errorf("exit status %d", code)
	}
	return nil
}
