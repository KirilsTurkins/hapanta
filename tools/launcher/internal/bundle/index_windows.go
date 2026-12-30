// Package bundle admits one offline launcher image. A publish-time hash in
// the bootstrap pins the compiler before any staged code can be started.
package bundle

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"syscall"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
	"hapanta.local/checks/tools/launcher/support"
)

const (
	indexID = 51001
	maxSize = 256 << 20
	maxTool = 32 << 20
)

var workerHash string // set only when building the toolchain template
var names = [...]string{compiler.Worker, compiler.Application, compiler.Support}

type Component struct {
	ID         int    `json:"id"`
	Bytes      int    `json:"bytes"`
	Packed     int    `json:"packed"`
	Digest     string `json:"digest"`
	Compressed string `json:"compressed"`
}
type Index struct {
	Format       int         `json:"format"`
	Protocol     int         `json:"protocol"`
	Architecture string      `json:"architecture"`
	ID           string      `json:"id"`
	Version      string      `json:"version"`
	Identity     string      `json:"identity"`
	Publisher    string      `json:"publisher"`
	Development  bool        `json:"development"`
	Profile      string      `json:"profile"`
	Deployment   string      `json:"deployment"`
	Components   []Component `json:"components"`
}

func validID(s string) bool {
	if len(s) == 0 || len(s) > 80 || strings.HasSuffix(s, ".") || strings.Contains(s, "..") {
		return false
	}
	for i, c := range s {
		if !(c >= '0' && c <= '9' || c >= 'A' && c <= 'Z' || c >= 'a' && c <= 'z' || i > 0 && (c == '.' || c == '-' || c == '_')) {
			return false
		}
	}
	return true
}
func digest(s string) bool {
	d, err := hex.DecodeString(s)
	return err == nil && len(d) == sha256.Size && hex.EncodeToString(d) == s
}
func hash(data []byte) string {
	sum := sha256.Sum256(data)
	return hex.EncodeToString(sum[:])
}

func parse(data []byte) (Index, error) {
	var idx Index
	if len(data) > 16<<10 || json.Unmarshal(data, &idx) != nil {
		return Index{}, errors.New("invalid launcher index")
	}
	// The index contains only bounded ASCII identifiers and decimal
	// integers. Require the exact wire form, including all keys in order.
	canonical, err := json.Marshal(idx)
	if err != nil || !bytes.Equal(data, canonical) {
		return Index{}, errors.New("noncanonical or duplicate launcher fields")
	}
	if idx.Format != 2 || (idx.Deployment != "desktop" && idx.Deployment != "managed") || idx.Protocol != compiler.Protocol || idx.Architecture != "windows-amd64" ||
		!validID(idx.ID) || platform.Reserved(idx.ID) || !filepath.IsLocal(idx.ID) || !filepath.IsLocal(idx.ID+".exe") || !validID(idx.Version) ||
		!digest(idx.Identity) || len(idx.Components) != len(names) ||
		(idx.Development && idx.Publisher != "") || (!idx.Development && !digest(idx.Publisher)) {
		return Index{}, errors.New("incompatible launcher, app ID or publisher")
	}
	if !support.Known[idx.Profile] {
		return Index{}, errors.New("unsupported native support profile")
	}
	total := 0
	for i, p := range idx.Components {
		limit := maxTool
		if i == 1 {
			limit = maxSize
		}
		if p.ID != indexID+1+i || p.Bytes <= 0 || p.Bytes > limit || p.Packed <= 0 || p.Packed > limit ||
			!digest(p.Digest) || !digest(p.Compressed) {
			return Index{}, errors.New("invalid component descriptor")
		}
		total += p.Packed
	}
	if total > maxSize {
		return Index{}, errors.New("oversized launcher")
	}
	return idx, nil
}

// Open checks the envelope before unpacking any component. Development
// mode is only available to explicitly unsigned packages. A failed
// production signature is never retried under developer policy.
func Open(allowDevelopment func() bool) (Index, error) {
	data, err := resource(indexID, 16<<10)
	if err != nil {
		return Index{}, err
	}
	idx, err := parse(data)
	if err != nil {
		return Index{}, err
	}
	if idx.Development {
		if !allowDevelopment() {
			return Index{}, errors.New("unsigned development launcher requires explicit --allow-unsigned or interactive consent")
		}
	} else {
		image, err := os.Executable()
		if err != nil {
			return Index{}, err
		}
		if err := verifyPublisher(image, idx.Publisher); err != nil {
			return Index{}, err
		}
	}
	if !digest(workerHash) {
		return Index{}, errors.New("missing compiler identity")
	}
	return idx, nil
}

// Authenticode updates the checksum and certificate directory and
// appends a WIN_CERTIFICATE. Compare the rest of the signed image to
// the exact unsigned toolchain build (zero checksum, 8-byte aligned).
func pinned(data []byte, development bool) bool {
	if development {
		return hash(data) == workerHash
	}
	if len(data) < 64 || string(data[:2]) != "MZ" {
		return false
	}
	u32 := binary.LittleEndian.Uint32
	pe := int(u32(data[60:]))
	opt := pe + 24
	dir := opt + 112 + 4*8
	if pe < 64 || dir+8 > len(data) || string(data[pe:pe+4]) != "PE\x00\x00" || binary.LittleEndian.Uint16(data[opt:]) != 0x20b {
		return false
	}
	start, size := int(u32(data[dir:])), int(u32(data[dir+4:]))
	if start < dir+8 || start%8 != 0 || size < 8 || start+size != len(data) {
		return false
	}
	raw := bytes.Clone(data[:start])
	clear(raw[opt+64 : opt+68])
	clear(raw[dir : dir+8])
	return hash(raw) == workerHash
}

type Files struct {
	compiler.Inputs
	held []*os.File
}

func (f *Files) Close() {
	for _, file := range f.held {
		_ = file.Close()
	}
	f.held = nil
}

func (f *Files) write(path string, data []byte, expected string) error {
	out, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	_, writeErr := out.Write(data)
	if err := out.Close(); err != nil {
		return err
	}
	if writeErr != nil {
		return writeErr
	}
	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return err
	}
	h, err := syscall.CreateFile(name, syscall.GENERIC_READ, syscall.FILE_SHARE_READ, nil, syscall.OPEN_EXISTING,
		syscall.FILE_FLAG_OPEN_REPARSE_POINT, 0)
	if err != nil {
		return err
	}
	f.held = append(f.held, os.NewFile(uintptr(h), path))
	return compiler.VerifyFile(path, expected, int64(len(data)))
}

func (idx Index) Stage(ctx context.Context, root string) (*Files, error) {
	files := &Files{Inputs: compiler.Inputs{Development: idx.Development, Managed: idx.Deployment == "managed"}}
	success := false
	defer func() {
		if !success {
			files.Close()
		}
	}()
	for i, part := range idx.Components {
		if err := ctx.Err(); err != nil {
			return nil, err
		}
		packed, err := resource(part.ID, part.Packed)
		if err != nil {
			return nil, err
		}
		if len(packed) != part.Packed || hash(packed) != part.Compressed {
			return nil, fmt.Errorf("damaged compressed component %s", names[i])
		}
		data, err := decompress(packed, part.Bytes)
		if err != nil {
			return nil, err
		}
		if hash(data) != part.Digest {
			return nil, fmt.Errorf("damaged component %s", names[i])
		}
		path := filepath.Join(root, names[i])
		if i == 0 && !pinned(data, idx.Development) {
			return nil, errors.New("wrong finalizer for this launcher")
		}
		if err := files.write(path, data, part.Digest); err != nil {
			return nil, err
		}
		switch i {
		case 0:
			files.Worker = sha256.Sum256(data)
			if !idx.Development {
				if err := verifyPublisher(path, idx.Publisher); err != nil {
					return nil, err
				}
			}
		case 1:
			files.Graph = sha256.Sum256(data)
		case 2:
			files.Platform = sha256.Sum256(data)
		}
	}
	success = true
	return files, nil
}

func (idx Index) Check(m compiler.Manifest) error {
	if idx.Identity != m.Identity || idx.ID != m.ID || idx.Version != m.Version || idx.Publisher != m.Publisher {
		return errors.New("release does not match launcher index")
	}
	return nil
}
