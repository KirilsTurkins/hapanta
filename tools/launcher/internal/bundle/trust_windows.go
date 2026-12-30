package bundle

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"fmt"
	"syscall"
	"unsafe"

	"hapanta.local/checks/tools/launcher/internal/platform"
)

// Windows SDK WINTRUST_FILE_INFO and WINTRUST_DATA, x64.
type trustFile struct {
	size          uint32
	path          *uint16
	file, subject uintptr
}
type trustData struct {
	size                   uint32
	policy, client         uintptr
	ui, revocation, choice uint32
	file                   *trustFile
	action                 uint32
	state, url             uintptr
	flags, context         uint32
	settings               uintptr
}

var trust = platform.DLL("wintrust.dll")
var verify = trust.NewProc("WinVerifyTrust")
var provider = trust.NewProc("WTHelperProvDataFromStateData")
var signer = trust.NewProc("WTHelperGetProvSignerFromChain")
var certificate = trust.NewProc("WTHelperGetProvCertFromChain")
var copyNative = platform.Kernel.NewProc("RtlMoveMemory")

// Verify Authenticode using only the local trust store and revocation
// cache. Bind the actual verified leaf to the publisher of this release.
func verifyPublisher(path, expected string) error {
	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return err
	}
	action := syscall.GUID{Data1: 0x00aac56b, Data2: 0xcd44, Data3: 0x11d0, Data4: [8]byte{0x8c, 0xc2, 0x00, 0xc0, 0x4f, 0xc2, 0x95, 0xee}}
	file := trustFile{path: name}
	file.size = uint32(unsafe.Sizeof(file))
	data := trustData{ui: 2, revocation: 1, choice: 1, file: &file, action: 1, flags: 0x1000 | 0x80 | 0x2000}
	data.size = uint32(unsafe.Sizeof(data))
	check := func() uint32 {
		status, _, _ := verify.Call(^uintptr(0), uintptr(unsafe.Pointer(&action)), uintptr(unsafe.Pointer(&data)))
		return uint32(status)
	}
	defer func() { data.action = 2; check() }()
	if status := check(); status != 0 {
		return fmt.Errorf("Windows publisher verification failed (0x%08x)", status)
	}
	if data.state == 0 {
		return errors.New("missing trust state")
	}
	state, _, _ := provider.Call(data.state)
	if state == 0 {
		return errors.New("missing signature provider")
	}
	leaf, _, _ := signer.Call(state, 0, 0, 0)
	if leaf == 0 {
		return errors.New("missing Authenticode signer")
	}
	ptr, _, _ := certificate.Call(leaf, 0)
	if ptr == 0 {
		return errors.New("missing Authenticode certificate")
	}
	// Read the fixed prefix of CRYPT_PROVIDER_CERT while the trust
	// provider owns the state. The certificate is released by CLOSE.
	var cert struct {
		size    uint32
		context *syscall.CertContext
	}
	copyNative.Call(uintptr(unsafe.Pointer(&cert)), ptr, unsafe.Sizeof(cert))
	c := cert.context
	if uintptr(cert.size) < unsafe.Sizeof(cert) || c == nil || c.EncodedCert == nil || c.Length == 0 || c.Length > 1<<20 {
		return errors.New("invalid signer certificate")
	}
	sum := sha256.Sum256(unsafe.Slice(c.EncodedCert, int(c.Length)))
	if expected != hex.EncodeToString(sum[:]) {
		return errors.New("launcher, compiler and application publisher must match")
	}
	return nil
}
