package generation

import (
	"context"
	"errors"
	"fmt"
	"os"
	"path/filepath"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

// A successful launcher has two durable generations at most. Unknown
// files, modified backups and all paths outside the record stay intact.
func (s *Store) discard(g *Generation) error {
	if sameFile(s.Path, s.image(g)) {
		return errors.New("cannot remove the active generation")
	}
	if err := s.check(g); err != nil {
		return err
	}
	dir := s.folder(g)
	pending := filepath.Join(dir, pendingName)
	if sameFile(pending, s.image(g)) {
		if err := os.Remove(pending); err != nil {
			return err
		}
	}
	if err := os.Remove(s.image(g)); err != nil {
		return err
	}
	if err := os.Remove(filepath.Join(dir, compiler.Notice)); err != nil {
		return err
	}
	if err := os.Remove(filepath.Join(dir, recordName)); err != nil {
		return err
	}
	_ = os.Remove(dir) // empty only
	delete(s.all, g.Name)
	return nil
}

// Activate by a single same-volume replacement. A crash before it
// leaves the old hard link intact. A crash after it leaves the new
// hard link and a complete sealed record from which to recover.
func (s *Store) activate(ctx context.Context, stage string, next *Generation) error {
	if err := s.check(next); err != nil {
		return err
	}
	if err := compiler.Eligible(ctx, stage, s.image(next), next.Result); err != nil {
		return err
	}
	pending := filepath.Join(s.folder(next), pendingName)
	if sameFile(pending, s.image(next)) {
		if err := os.Remove(pending); err != nil {
			return err
		}
	}
	if err := os.Link(s.image(next), pending); err != nil {
		return fmt.Errorf("cannot prepare activation on this volume: %w", err)
	}
	defer os.Remove(pending)
	if err := ctx.Err(); err != nil {
		return err
	}
	if s.current != nil && !sameFile(s.Path, s.image(s.current)) {
		return errors.New("active executable changed during launcher")
	}
	if err := platform.Move(pending, s.Path, s.current != nil); err != nil {
		return err
	}
	s.current = next
	s.all[next.Name] = next
	return nil
}

func (s *Store) prune() []string {
	var warnings []string
	for name, g := range s.all {
		if s.current != nil && (name == s.current.Name || name == s.current.Previous) {
			continue
		}
		if err := s.discard(g); err != nil {
			warnings = append(warnings, fmt.Sprintf("retained generation %s: %v", name, err))
		}
	}
	return warnings
}
func (s *Store) Current() *Generation { return s.current }
func (s *Store) Notice() string {
	if s.current == nil {
		return ""
	}
	return filepath.Join(s.folder(s.current), compiler.Notice)
}

// A lost public hard link can be recreated by repair. Never guess which
// generation to repair when the publisher, release and policy do not
// designate exactly one authenticated record.
func (s *Store) repairBase(approved string) (*Generation, error) {
	base := s.current
	if base == nil {
		for _, g := range s.all {
			if g.Result.Identity != s.manifest.Identity || g.Policy != approved {
				continue
			}
			if base != nil {
				return nil, errors.New("ambiguous repair, install the desired release again")
			}
			base = g
		}
	}
	if base == nil || base.Result.Identity != s.manifest.Identity || base.Policy != approved {
		return nil, errors.New("repair requires the installed release and its existing approvals")
	}
	return base, nil
}

// A policy change invalidates every older rollback option, including
// repairs and reinstalls of the same version under a narrower policy.
func previous(base, next *Generation, repair bool) string {
	if base == nil || base.Policy != next.Policy || base.Result.Managed != next.Result.Managed {
		return ""
	}
	if repair || base.Result.Identity == next.Result.Identity && base.Result.Compiler == next.Result.Compiler &&
		base.Result.Graph == next.Result.Graph && base.Result.Support == next.Result.Support {
		return base.Previous
	}
	return base.Name
}

// Install always produces new machine code. A repair is constrained to
// the installed release and exactly the same approved binding policy.
func (s *Store) Install(ctx context.Context, stage string, in compiler.Inputs, profile string, roles map[string]string, repair bool) ([]string, error) {
	m := s.manifest
	approved := policy(roles)
	base := s.current
	if repair {
		var err error
		base, err = s.repairBase(approved)
		if err != nil {
			return nil, err
		}
		if base.Result.Managed != in.Managed {
			return nil, errors.New("repair cannot change deployment policy")
		}
	} else if s.current != nil {
		if err := s.check(s.current); err != nil {
			return nil, fmt.Errorf("active installation changed, use --hapanta repair: %w", err)
		}
	}
	result, err := in.Build(ctx, stage, m, roles)
	if err != nil {
		return nil, err
	}
	if result.Profile != profile {
		return nil, errors.New("worker used an unexpected native support profile")
	}
	if err := ctx.Err(); err != nil {
		return nil, err
	}
	dir, err := platform.Stage(s.home, "g-")
	if err != nil {
		return nil, err
	}
	g := &Generation{Format: 2, Grants: roles, ID: m.ID, Version: m.Version, Publisher: m.Publisher, Name: filepath.Base(dir),
		Policy: approved, NoticeBytes: m.NoticeBytes, Result: result}
	g.Previous = previous(base, g, repair)
	committed := false
	defer func() {
		if !committed {
			for _, name := range []string{imageName, compiler.Notice, recordName} {
				_ = os.Remove(filepath.Join(dir, name))
			}
			_ = os.Remove(dir)
		}
	}()
	if err := transfer(filepath.Join(stage, compiler.Candidate), s.image(g), result.SHA256, result.Bytes); err != nil {
		return nil, err
	}
	if err := transfer(filepath.Join(stage, compiler.Notice), filepath.Join(dir, compiler.Notice), result.Notice, int64(m.NoticeBytes)); err != nil {
		return nil, err
	}
	if err := s.record(g); err != nil {
		return nil, err
	}
	if err := s.activate(ctx, stage, g); err != nil {
		return nil, err
	}
	committed = true
	return s.prune(), nil
}
func (s *Store) Rollback(ctx context.Context, stage string, grants map[string]string) ([]string, error) {
	if s.current == nil || s.current.Previous == "" {
		return nil, errors.New("no permitted previous generation")
	}
	previous := s.all[s.current.Previous]
	if previous == nil || previous.Result.Managed != s.current.Result.Managed || previous.Policy != s.current.Policy || previous.Policy != policy(grants) {
		return nil, errors.New("rollback requires the previous generation and unchanged local approvals")
	}
	if err := s.check(s.current); err != nil {
		return nil, err
	}
	if err := s.activate(ctx, stage, previous); err != nil {
		return nil, err
	}
	return s.prune(), nil
}

func (s *Store) Uninstall() ([]string, error) {
	if s.current == nil {
		return nil, errors.New("no active installation")
	}
	if err := s.check(s.current); err != nil {
		return nil, err
	}
	if !sameFile(s.Path, s.image(s.current)) {
		return nil, errors.New("active file changed before uninstall")
	}
	if err := os.Remove(s.Path); err != nil {
		return nil, err
	}
	s.current = nil
	return s.prune(), nil
}
