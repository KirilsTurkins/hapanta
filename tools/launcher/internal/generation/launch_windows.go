package generation

import (
	"context"
	"errors"
	"os"
	"syscall"
	"time"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

// Desktop launches coalesce on the same lock as explicit maintenance.
// Hold it through process creation only. A long-running program never
// holds the compiler lock. Never break a live or unrecognized lock.
func Acquire(ctx context.Context, root string, m compiler.Manifest) (*Store, error) {
	for {
		s, err := Open(root, m, true)
		if err == nil || (!errors.Is(err, syscall.ERROR_FILE_EXISTS) && !errors.Is(err, syscall.ERROR_ALREADY_EXISTS)) {
			return s, err
		}
		select {
		case <-ctx.Done():
			return nil, ctx.Err()
		case <-time.After(60 * time.Millisecond):
		}
	}
}

// On a cold launch, upgrade the index identity to the manifest admitted
// by the pinned worker without releasing the lock between the two.
func (s *Store) Bind(m compiler.Manifest) error {
	if m.ID != s.manifest.ID || m.Publisher != s.manifest.Publisher || m.Version != s.manifest.Version || m.Identity != s.manifest.Identity {
		return errors.New("release changed during preparation")
	}
	s.manifest = m
	return nil
}

func (g *Generation) Approved(grants map[string]string) bool {
	return g.Policy == policy(grants)
}

// Pin the private generation, not a path chosen by the application or a
// mutable search path. Deny writes and replacement until CreateProcess has
// opened that same image. Never guess whether a damaged image can execute.
func (s *Store) Pin() (*os.File, error) {
	g := s.current
	if g == nil || g.Result.Managed {
		return nil, errors.New("no active desktop generation")
	}
	path := s.image(g)
	if err := platform.OrdinaryFile(path); err != nil {
		return nil, err
	}
	name, err := syscall.UTF16PtrFromString(path)
	if err != nil {
		return nil, err
	}
	handle, err := syscall.CreateFile(name, syscall.GENERIC_READ, syscall.FILE_SHARE_READ, nil, syscall.OPEN_EXISTING,
		syscall.FILE_FLAG_OPEN_REPARSE_POINT, 0)
	if err != nil {
		return nil, err
	}
	file := os.NewFile(uintptr(handle), path)
	if err := s.check(g); err != nil {
		file.Close()
		return nil, err
	}
	if !sameFile(path, s.Path) {
		file.Close()
		return nil, errors.New("active executable changed during startup")
	}
	return file, nil
}
