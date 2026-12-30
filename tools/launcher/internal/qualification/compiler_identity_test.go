package qualification

import (
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"strings"

	"hapanta.local/checks/tools/launcher/support"
)

// A worker links installed libraries and imports installed Hapanta sources.
// They can change independently of the compiler executable. Do not collect
// local machine receipts, paths, starter projects or source browsing copies.
type compilerIdentity struct {
	executable, support string
}

func digestBytes(b []byte) string { return fmt.Sprintf("%x", sha256.Sum256(b)) }

func identifyCompiler(path string) (compilerIdentity, error) {
	program, err := os.ReadFile(path)
	if err != nil {
		return compilerIdentity{}, err
	}
	support, err := supportDigest(os.DirFS(filepath.Dir(path)))
	if err != nil {
		return compilerIdentity{}, fmt.Errorf("read installed Hapanta libraries: %w", err)
	}
	return compilerIdentity{digestBytes(program), support}, nil
}

func (id compilerIdentity) verify(path string) error {
	current, err := identifyCompiler(path)
	if err != nil {
		return err
	}
	if current != id {
		return fmt.Errorf("Hapanta compiler or libraries changed while building the worker")
	}
	return nil
}

// Standard installations carry the native support inventory. A compiler from
// another layout can still run, with only its executable fingerprint.
func supportDigest(root fs.FS) (string, error) {
	files := support.Archives[:]
	for _, name := range files {
		if _, err := fs.Stat(root, name); os.IsNotExist(err) {
			return "", nil
		} else if err != nil {
			return "", err
		}
	}
	const packages = "standard/packages"
	if _, err := fs.Stat(root, packages); err == nil {
		err = fs.WalkDir(root, packages, func(name string, d fs.DirEntry, err error) error {
			if err != nil {
				return err
			}
			if !d.IsDir() && strings.EqualFold(filepath.Ext(name), ".hap") {
				if !d.Type().IsRegular() {
					return fmt.Errorf("irregular library file %s", name)
				}
				files = append(files, name)
			}
			return nil
		})
		if err != nil {
			return "", err
		}
	} else if !os.IsNotExist(err) {
		return "", err
	}
	h := sha256.New()
	for _, name := range files {
		data, err := fs.ReadFile(root, name)
		if err != nil {
			return "", err
		}
		// WalkDir uses lexical order and forward slashes. Prefix both fields
		// with an unsigned little-endian 64-bit length to delimit arbitrary bytes.
		h.Write(binary.LittleEndian.AppendUint64(nil, uint64(len(name))))
		h.Write([]byte(name))
		h.Write(binary.LittleEndian.AppendUint64(nil, uint64(len(data))))
		h.Write(data)
	}
	return fmt.Sprintf("%x", h.Sum(nil)), nil
}
