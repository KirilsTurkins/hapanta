// Package generation owns the per-user native generations. The normal
// executable's file identity is the commit point, so launching it never
// requires launcher, a package registry or a forwarding executable.
package generation

import (
	"bytes"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"os"
	"path/filepath"
	"strings"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

const (
	recordName  = "commit.bin"
	imageName   = "application.exe"
	pendingName = "activate.exe"
)

type Generation struct {
	Format                                         int
	ID, Version, Publisher, Name, Previous, Policy string
	Grants                                         map[string]string
	NoticeBytes                                    int
	Result                                         compiler.Result
}

type Store struct {
	Path     string
	home     string
	manifest compiler.Manifest
	lock     *os.File
	current  *Generation
	all      map[string]*Generation
}

func policy(roles map[string]string) string {
	if roles == nil {
		roles = map[string]string{}
	}
	// encoding/json orders string keys. Bind the exact local approvals to this generation.
	data, _ := json.Marshal(roles)
	return fmt.Sprintf("%x", sha256.Sum256(data))
}
func validName(s string) bool {
	if len(s) != 34 || !strings.HasPrefix(s, "g-") {
		return false
	}
	b, err := hex.DecodeString(s[2:])
	return err == nil && hex.EncodeToString(b) == s[2:]
}
func (s *Store) folder(g *Generation) string { return filepath.Join(s.home, g.Name) }
func (s *Store) image(g *Generation) string  { return filepath.Join(s.folder(g), imageName) }
func (s *Store) scope(name string) string {
	return strings.ToUpper(filepath.Join(s.home, name, recordName))
}

func (s *Store) read(name string) (*Generation, error) {
	if !validName(name) {
		return nil, errors.New("invalid generation name")
	}
	folder := filepath.Join(s.home, name)
	if err := platform.Directory(folder, false, true); err != nil {
		return nil, err
	}
	path := filepath.Join(folder, recordName)
	if err := platform.OrdinaryFile(path); err != nil {
		return nil, err
	}
	file, err := os.Open(path)
	if err != nil {
		return nil, err
	}
	defer file.Close()
	raw, err := io.ReadAll(io.LimitReader(file, (1<<20)+1))
	if err != nil {
		return nil, err
	}
	data, err := platform.Open(s.scope(name), raw)
	if err != nil {
		return nil, errors.New("cannot authenticate local installation record")
	}
	var g Generation
	if json.Unmarshal(data, &g) != nil || g.Format != 2 || policy(g.Grants) != g.Policy || g.Name != name || g.ID != s.manifest.ID ||
		g.Previous != "" && (!validName(g.Previous) || g.Previous == g.Name) ||
		g.NoticeBytes < 1 || g.NoticeBytes > compiler.MaxNotices || g.Result.Protocol != compiler.Protocol {
		return nil, errors.New("invalid installation record")
	}
	return &g, nil
}

func (s *Store) record(g *Generation) error {
	body, err := json.Marshal(g)
	if err != nil {
		return err
	}
	sealed, err := platform.Seal(s.scope(g.Name), body)
	if err != nil {
		return err
	}
	return write(filepath.Join(s.folder(g), recordName), bytes.NewReader(sealed))
}
func write(path string, src io.Reader) error {
	f, err := os.OpenFile(path, os.O_CREATE|os.O_EXCL|os.O_WRONLY, 0600)
	if err != nil {
		return err
	}
	_, err = io.Copy(f, src)
	if err == nil {
		err = f.Sync()
	}
	return errors.Join(err, f.Close())
}
func transfer(src, dst, digest string, size int64) error {
	if err := platform.OrdinaryFile(src); err != nil {
		return err
	}
	in, err := os.Open(src)
	if err != nil {
		return err
	}
	defer in.Close()
	if err := write(dst, io.LimitReader(in, size+1)); err != nil {
		return err
	}
	return compiler.VerifyFile(dst, digest, size)
}
func sameFile(a, b string) bool {
	left, err := os.Lstat(a)
	if err != nil || !left.Mode().IsRegular() {
		return false
	}
	right, err := os.Lstat(b)
	return err == nil && right.Mode().IsRegular() && os.SameFile(left, right)
}
func (s *Store) check(g *Generation) error {
	if g == nil || g.Publisher != s.manifest.Publisher {
		return errors.New("generation has a different publisher")
	}
	if err := platform.Directory(s.folder(g), false, true); err != nil {
		return err
	}
	if err := compiler.VerifyFile(s.image(g), g.Result.SHA256, g.Result.Bytes); err != nil {
		return err
	}
	return compiler.VerifyFile(filepath.Join(s.folder(g), compiler.Notice), g.Result.Notice, int64(g.NoticeBytes))
}

// Open never treats an arbitrary existing executable as an installation.
// Match an authenticated generation using the volume and file ID.
func Open(root string, m compiler.Manifest, create bool) (*Store, error) {
	root, err := platform.Local(root)
	if err != nil {
		return nil, err
	}
	if m.ID == "" || !filepath.IsLocal(m.ID) || strings.ContainsAny(m.ID, "/\\:") || m.ID == "." || platform.Reserved(m.ID) {
		return nil, errors.New("invalid application filename")
	}
	s := &Store{
		Path: filepath.Join(root, m.ID+".exe"), home: filepath.Join(root, ".hapanta-"+m.ID),
		manifest: m, all: map[string]*Generation{},
	}
	if err := platform.Directory(s.home, create, true); err != nil {
		return nil, err
	}
	s.lock, err = platform.Lock(filepath.Join(s.home, "install.lock"))
	if err != nil {
		return nil, err
	}
	if err := s.discover(); err != nil {
		s.Close()
		return nil, err
	}
	return s, nil
}
func (s *Store) Close() {
	if s.lock != nil {
		_ = s.lock.Close()
		s.lock = nil
	}
	// Even a failed Windows directory removal can block the next launcher's
	// ReadDir after it acquires the lock. Only try to remove an empty store.
	if len(s.all) == 0 {
		_ = os.Remove(s.home)
	}
}
func (s *Store) discover() error {
	err := platform.OrdinaryFile(s.Path)
	present := err == nil
	if err != nil && !errors.Is(err, os.ErrNotExist) {
		return err
	}
	entries, err := os.ReadDir(s.home)
	if err != nil {
		return err
	}
	for _, entry := range entries {
		if !validName(entry.Name()) || !entry.IsDir() {
			continue
		}
		g, err := s.read(entry.Name())
		if err != nil {
			// Leave incomplete or unrelated material alone. A current file
			// without a matching authentic record will be refused below.
			continue
		}
		if g.Publisher != s.manifest.Publisher {
			return errors.New("existing installation belongs to another publisher")
		}
		s.all[g.Name] = g
		if present && sameFile(s.image(g), s.Path) {
			if s.current != nil {
				return errors.New("ambiguous active installation")
			}
			s.current = g
		}
	}
	if present && s.current == nil {
		return errors.New("refusing to replace an unrecognized executable")
	}
	return nil
}
