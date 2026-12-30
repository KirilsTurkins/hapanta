package app

import (
	"os"
	"strconv"
	"syscall"
	"testing"
	"unsafe"
)

const ttyReadSettings = syscall.TCGETS

func devptsSlave(t *testing.T, master *os.File) string {
	var unlock, number uint32
	ttyIoctl(t, master, syscall.TIOCSPTLCK, unsafe.Pointer(&unlock))
	ttyIoctl(t, master, syscall.TIOCGPTN, unsafe.Pointer(&number))
	return "/dev/pts/" + strconv.Itoa(int(number))
}
