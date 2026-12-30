// Package progress uses the optional Windows Shell progress dialog. No
// shell command, temporary script or executable dependency is involved.
package progress

import (
	"runtime"
	"syscall"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

var (
	ole          = platform.DLL("ole32.dll")
	initialize   = ole.NewProc("CoInitializeEx")
	uninitialize = ole.NewProc("CoUninitialize")
	create       = ole.NewProc("CoCreateInstance")
	class        = syscall.GUID{Data1: 0xf8383852, Data2: 0xfcd3, Data3: 0x11d1, Data4: [8]byte{0xa6, 0xb9, 0x00, 0x60, 0x97, 0xdf, 0x5b, 0xd4}}
	iid          = syscall.GUID{Data1: 0xebbc7c04, Data2: 0x315e, Data3: 0x11d2, Data4: [8]byte{0xb6, 0x2f, 0x00, 0x60, 0x97, 0xdf, 0x5b, 0xd4}}
)

// The Windows x64 IProgressDialog vtable, beginning with IUnknown.
// The COM object and its methods stay on the initializing thread.
type methods struct {
	query, addRef, release                           uintptr
	start, stop, title, animation, canceled          uintptr
	progress, progress64, line, cancelMessage, timer uintptr
}
type dialog struct{ v *methods }

func createDialog() *dialog {
	runtime.LockOSThread()
	// COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE
	hr, _, _ := initialize.Call(0, 6)
	if int32(hr) < 0 {
		runtime.UnlockOSThread()
		return nil
	}
	var d *dialog
	hr, _, _ = create.Call(uintptr(unsafe.Pointer(&class)), 0, 1, uintptr(unsafe.Pointer(&iid)), uintptr(unsafe.Pointer(&d)))
	if int32(hr) < 0 || d == nil {
		uninitialize.Call()
		runtime.UnlockOSThread()
		return nil
	}
	return d
}

func (d *dialog) release() {
	syscall.SyscallN(d.v.release, uintptr(unsafe.Pointer(d)))
	uninitialize.Call()
	runtime.UnlockOSThread()
}

func show(action, app string) indicator {
	title, _ := syscall.UTF16PtrFromString("Hapanta launcher")
	line, err := syscall.UTF16PtrFromString(action)
	if err != nil {
		return nil
	}
	name, err := syscall.UTF16PtrFromString(app)
	if err != nil {
		return nil
	}
	stopping, _ := syscall.UTF16PtrFromString("Canceling launcher and cleaning up temporary files…")
	d := createDialog()
	if d == nil {
		return nil
	}
	this := uintptr(unsafe.Pointer(d))
	syscall.SyscallN(d.v.title, this, uintptr(unsafe.Pointer(title)))
	syscall.SyscallN(d.v.line, this, 1, uintptr(unsafe.Pointer(line)), 0, 0)
	syscall.SyscallN(d.v.line, this, 2, uintptr(unsafe.Pointer(name)), 0, 0)
	syscall.SyscallN(d.v.cancelMessage, this, uintptr(unsafe.Pointer(stopping)), 0)
	// PROGDLG_NOTIME | PROGDLG_MARQUEEPROGRESS. Code generation has
	// no reliable percent complete or time remaining.
	hr, _, _ := syscall.SyscallN(d.v.start, this, 0, 0, 0x24, 0)
	if int32(hr) < 0 {
		d.release()
		return nil
	}
	return d
}
func (d *dialog) canceled() bool {
	b, _, _ := syscall.SyscallN(d.v.canceled, uintptr(unsafe.Pointer(d)))
	return b != 0
}
func (d *dialog) close() {
	syscall.SyscallN(d.v.stop, uintptr(unsafe.Pointer(d)))
	d.release()
}
