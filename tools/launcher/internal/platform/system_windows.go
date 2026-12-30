// Package platform contains the small set of Windows services shared by
// launcher, the worker supervisor and the per-user installation store.
package platform

import (
	"path/filepath"
	"syscall"
	"unsafe"
)

// kernel32 is already loaded by the process. Resolve all other platform
// libraries by their absolute system paths, independent of PATH and cwd.
var Kernel = syscall.NewLazyDLL("kernel32.dll")
var System = systemDirectory()

func systemDirectory() string {
	var path [32768]uint16
	n, _, _ := Kernel.NewProc("GetSystemDirectoryW").Call(uintptr(unsafe.Pointer(&path[0])), uintptr(len(path)))
	if n == 0 || n >= uintptr(len(path)) {
		panic("cannot locate the Windows system directory")
	}
	return syscall.UTF16ToString(path[:n])
}
func DLL(name string) *syscall.LazyDLL {
	return syscall.NewLazyDLL(filepath.Join(System, name))
}
