package platform

import (
	"bytes"
	"errors"
	"syscall"
	"unsafe"
)

var (
	crypt     = DLL("crypt32.dll")
	protect   = crypt.NewProc("CryptProtectData")
	unprotect = crypt.NewProc("CryptUnprotectData")
)

type blob struct {
	length uint32
	data   *byte
}

// Protect per-user installation metadata separately from the native
// compiler's machine-scoped deployment receipt. No key files.
func cryptRecord(fn *syscall.LazyProc, scope string, record []byte) ([]byte, error) {
	if len(record) == 0 || len(record) > 1<<20 {
		return nil, errors.New("invalid installation record")
	}
	label := []byte("Hapanta installation 2/" + scope)
	entropy := blob{uint32(len(label)), &label[0]}
	in := blob{uint32(len(record)), &record[0]}
	var out blob
	ok, _, err := fn.Call(uintptr(unsafe.Pointer(&in)), 0, uintptr(unsafe.Pointer(&entropy)), 0, 0, 1, uintptr(unsafe.Pointer(&out)))
	if ok == 0 {
		return nil, err
	}
	defer syscall.LocalFree(syscall.Handle(uintptr(unsafe.Pointer(out.data))))
	if out.length == 0 || out.length > 1<<20 || out.data == nil {
		return nil, errors.New("invalid protected installation record")
	}
	return bytes.Clone(unsafe.Slice(out.data, int(out.length))), nil
}

func Seal(scope string, data []byte) ([]byte, error) { return cryptRecord(protect, scope, data) }
func Open(scope string, data []byte) ([]byte, error) { return cryptRecord(unprotect, scope, data) }
