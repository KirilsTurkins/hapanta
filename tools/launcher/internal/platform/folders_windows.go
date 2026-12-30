package platform

import (
	"bytes"
	"crypto/rand"
	"encoding/hex"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"syscall"
	"unsafe"
)

var (
	advapi             = DLL("advapi32.dll")
	securityDescriptor = advapi.NewProc("ConvertStringSecurityDescriptorToSecurityDescriptorW")
	securityInfo       = advapi.NewProc("GetNamedSecurityInfoW")
	securityControl    = advapi.NewProc("GetSecurityDescriptorControl")
	securityACL        = advapi.NewProc("GetSecurityDescriptorDacl")
	driveType          = Kernel.NewProc("GetDriveTypeW")
	moveFile           = Kernel.NewProc("MoveFileExW")
)

// All generated directories deny inherited rights. Existing installation
// stores must have this same protected ACL and belong to this user.
type protection struct {
	descriptor uintptr
	sid        string
}

func (p protection) close() {
	if p.descriptor != 0 {
		syscall.LocalFree(syscall.Handle(p.descriptor))
	}
}
func permissions() (protection, error) {
	token, err := syscall.OpenCurrentProcessToken()
	if err != nil {
		return protection{}, err
	}
	defer token.Close()
	user, err := token.GetTokenUser()
	if err != nil {
		return protection{}, err
	}
	id, err := user.User.Sid.String()
	if err != nil {
		return protection{}, err
	}
	// OI | CI for files and directories. No inherited ACEs from a shared
	// downloads folder or a user-selected parent directory.
	sddl, err := syscall.UTF16PtrFromString("O:" + id + "D:P(A;OICI;FA;;;SY)(A;OICI;FA;;;" + id + ")")
	if err != nil {
		return protection{}, err
	}
	p := protection{sid: id}
	ok, _, err := securityDescriptor.Call(uintptr(unsafe.Pointer(sddl)), 1, uintptr(unsafe.Pointer(&p.descriptor)), 0)
	if ok == 0 {
		return protection{}, err
	}
	return p, nil
}

type acl struct {
	revision, unused      byte
	size, count, reserved uint16
}

func (a *acl) data() []byte {
	if a == nil || a.size < 8 || a.count != 2 {
		return nil
	}
	return unsafe.Slice((*byte)(unsafe.Pointer(a)), int(a.size))
}
func (p protection) check(path *uint16) error {
	var (
		actual                       uintptr
		owner                        *syscall.SID
		list, expected               *acl
		control                      uint16
		revision, present, defaulted uint32
	)
	// SE_FILE_OBJECT, OWNER_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION.
	code, _, _ := securityInfo.Call(uintptr(unsafe.Pointer(path)), 1, 5, uintptr(unsafe.Pointer(&owner)), 0,
		uintptr(unsafe.Pointer(&list)), 0, uintptr(unsafe.Pointer(&actual)))
	if code != 0 {
		return syscall.Errno(code)
	}
	defer syscall.LocalFree(syscall.Handle(actual))
	if owner == nil {
		return errors.New("missing installation directory owner")
	}
	id, err := owner.String()
	if err != nil || id != p.sid {
		return errors.New("installation directory belongs to another account")
	}
	ok, _, err := securityControl.Call(actual, uintptr(unsafe.Pointer(&control)), uintptr(unsafe.Pointer(&revision)))
	if ok == 0 {
		return err
	}
	if control&0x1000 == 0 {
		return errors.New("installation directory has inherited permissions")
	}
	ok, _, err = securityACL.Call(p.descriptor, uintptr(unsafe.Pointer(&present)), uintptr(unsafe.Pointer(&expected)), uintptr(unsafe.Pointer(&defaulted)))
	if ok == 0 {
		return err
	}
	if present == 0 || expected.data() == nil || !bytes.Equal(expected.data(), list.data()) {
		return errors.New("unexpected permissions on installation directory")
	}
	return nil
}

// Validate every component before use. Device, remote and reparse paths
// cannot serve as stores, staging directories or activation destinations.
func Reserved(component string) bool {
	base, _, _ := strings.Cut(strings.ToUpper(component), ".")
	base = strings.TrimRight(base, " ")
	switch base {
	case "NUL", "CON", "AUX", "PRN", "CONIN$", "CONOUT$", "CLOCK$":
		return true
	}
	if strings.HasPrefix(base, "COM") || strings.HasPrefix(base, "LPT") {
		return len([]rune(base)) == 4 && strings.Contains("123456789¹²³", base[3:])
	}
	return false
}

func Local(path string) (string, error) {
	path = filepath.FromSlash(path)
	volume := filepath.VolumeName(path)
	if !filepath.IsAbs(path) || len(volume) != 2 || volume[1] != ':' || len(path) < 4 || len(path) > 31000 {
		return "", errors.New("launcher requires an absolute directory on a local fixed drive")
	}
	path = strings.TrimRight(path, `\`)
	for _, part := range strings.Split(path[3:], `\`) {
		if part == "" || part == "." || part == ".." || strings.HasSuffix(part, ".") || strings.HasSuffix(part, " ") ||
			strings.ContainsAny(part, "<>:\"|?*") || Reserved(part) || !filepath.IsLocal(part) {
			return "", errors.New("invalid or reserved component in launcher directory")
		}
	}
	drive, err := syscall.UTF16PtrFromString(path[:3])
	if err != nil {
		return "", err
	}
	kind, _, _ := driveType.Call(uintptr(unsafe.Pointer(drive)))
	if kind != 3 {
		return "", errors.New("installation needs a local fixed drive")
	}
	return path, nil
}

func ordinary(path string, folder bool) error {
	ptr, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return err
	}
	attr, err := syscall.GetFileAttributes(ptr)
	if err != nil {
		return err
	}
	if attr&syscall.FILE_ATTRIBUTE_REPARSE_POINT != 0 ||
		(attr&syscall.FILE_ATTRIBUTE_DIRECTORY != 0) != folder {
		return fmt.Errorf("unexpected file type or reparse point at %s", path)
	}
	return nil
}
func OrdinaryFile(path string) error { return ordinary(path, false) }

// Directory optionally creates missing components. A private endpoint is
// always authenticated, even when it already existed before this run.
func Directory(path string, create, private bool) error {
	path, err := Local(path)
	if err != nil {
		return err
	}
	p, err := permissions()
	if err != nil {
		return err
	}
	defer p.close()
	var sa syscall.SecurityAttributes
	sa.Length = uint32(unsafe.Sizeof(sa))
	sa.SecurityDescriptor = p.descriptor
	part := path[:3]
	for _, component := range strings.Split(path[3:], `\`) {
		part = filepath.Join(part, component)
		ptr, err := syscall.UTF16PtrFromString(part)
		if err != nil {
			return err
		}
		err = ordinary(part, true)
		if create && errors.Is(err, os.ErrNotExist) {
			err = syscall.CreateDirectory(ptr, &sa)
			if err == nil || errors.Is(err, os.ErrExist) {
				err = ordinary(part, true)
			}
		}
		if err != nil {
			return fmt.Errorf("installation path %s: %w", part, err)
		}
		if private && part == path {
			if err := p.check(ptr); err != nil {
				return fmt.Errorf("private directory %s: %w", part, err)
			}
		}
	}
	return nil
}
func Random() (string, error) {
	var buf [16]byte
	if _, err := rand.Read(buf[:]); err != nil {
		return "", err
	}
	return hex.EncodeToString(buf[:]), nil
}
func Stage(base, prefix string) (string, error) {
	if err := Directory(base, false, false); err != nil {
		return "", err
	}
	id, err := Random()
	if err != nil {
		return "", err
	}
	path := filepath.Join(base, prefix+id)
	if _, err := os.Lstat(path); !errors.Is(err, os.ErrNotExist) {
		return "", errors.New("staging directory is already in use")
	}
	if err := Directory(path, true, true); err != nil {
		return "", err
	}
	return path, nil
}

// An existing lock is never opened, deleted or recovered by guessing
// a PID. Windows removes our exclusively created lock on handle close.
func Lock(path string) (*os.File, error) {
	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return nil, err
	}
	h, err := syscall.CreateFile(name, syscall.GENERIC_READ|syscall.GENERIC_WRITE, 0, nil, syscall.CREATE_NEW,
		0x04000000|syscall.FILE_FLAG_OPEN_REPARSE_POINT, 0) // FILE_FLAG_DELETE_ON_CLOSE
	if err != nil {
		return nil, fmt.Errorf("launcher is busy or cannot acquire the installation lock: %w", err)
	}
	return os.NewFile(uintptr(h), path), nil
}
func Move(src, dst string, replace bool) error {
	from, err := syscall.UTF16PtrFromString(src)
	if err != nil {
		return err
	}
	to, err := syscall.UTF16PtrFromString(dst)
	if err != nil {
		return err
	}
	flags := uintptr(8) // MOVEFILE_WRITE_THROUGH, never copy between volumes.
	if replace {
		flags |= 1
	}
	ok, _, err := moveFile.Call(uintptr(unsafe.Pointer(from)), uintptr(unsafe.Pointer(to)), flags)
	if ok == 0 {
		return fmt.Errorf("activate %s: %w", dst, err)
	}
	return nil
}
