package bundle

import (
	"errors"
	"fmt"
	"syscall"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

var (
	findResource   = platform.Kernel.NewProc("FindResourceW")
	sizeOfResource = platform.Kernel.NewProc("SizeofResource")
	loadResource   = platform.Kernel.NewProc("LoadResource")
	lockResource   = platform.Kernel.NewProc("LockResource")
	cabinet        = platform.DLL("cabinet.dll")
	newCodec       = cabinet.NewProc("CreateDecompressor")
	decode         = cabinet.NewProc("Decompress")
	closeCodec     = cabinet.NewProc("CloseDecompressor")
)

// Read only fixed RCDATA roles from the running image. No external
// bundle paths, executable overlays or names from the graph.
func resource(id, limit int) ([]byte, error) {
	ref, _, err := findResource.Call(0, uintptr(id), 10)
	if ref == 0 {
		return nil, fmt.Errorf("missing launcher resource %d: %w", id, err)
	}
	n, _, _ := sizeOfResource.Call(0, ref)
	if n == 0 || n > uintptr(limit) {
		return nil, errors.New("invalid launcher resource size")
	}
	data, _, err := loadResource.Call(0, ref)
	if data == 0 {
		return nil, err
	}
	p, _, err := lockResource.Call(data)
	if p == 0 {
		return nil, err
	}
	b := make([]byte, n)
	copyNative.Call(uintptr(unsafe.Pointer(&b[0])), p, n)
	return b, nil
}
func decompress(input []byte, size int) ([]byte, error) {
	if len(input) == 0 || size <= 0 || size > maxSize {
		return nil, errors.New("invalid compressed launcher resource")
	}
	var handle syscall.Handle
	ok, _, err := newCodec.Call(5, 0, uintptr(unsafe.Pointer(&handle))) // COMPRESS_ALGORITHM_LZMS, buffer mode
	if ok == 0 {
		return nil, err
	}
	defer closeCodec.Call(uintptr(handle))
	output := make([]byte, size)
	var written uintptr
	ok, _, err = decode.Call(uintptr(handle), uintptr(unsafe.Pointer(&input[0])), uintptr(len(input)),
		uintptr(unsafe.Pointer(&output[0])), uintptr(size), uintptr(unsafe.Pointer(&written)))
	if ok == 0 {
		return nil, fmt.Errorf("cannot decode launcher resource: %w", err)
	}
	if written != uintptr(size) {
		return nil, errors.New("wrong launcher component length")
	}
	return output, nil
}
