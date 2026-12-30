package app

import (
	"bytes"
	"os"
	"syscall"
	"testing"
	"unsafe"
)

const ttyReadSettings = syscall.TIOCGETA

func devptsSlave(t *testing.T, master *os.File) string {
	ttyIoctl(t, master, syscall.TIOCPTYGRANT, nil)
	ttyIoctl(t, master, syscall.TIOCPTYUNLK, nil)
	var name [128]byte
	ttyIoctl(t, master, syscall.TIOCPTYGNAME, unsafe.Pointer(&name[0]))
	return string(bytes.TrimRight(name[:], "\x00"))
}
