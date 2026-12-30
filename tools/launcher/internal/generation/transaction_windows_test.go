package generation

import (
	"bytes"
	"crypto/sha256"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

func TestPriorGeneration(t *testing.T) {
	n := &Generation{Name: "new", Policy: "scope", Result: compiler.Result{Identity: "app", Compiler: "one", Support: "profile"}}
	old := *n
	old.Name, old.Previous = "old", "saved"
	if previous(nil, n, false) != "" || previous(&old, n, false) != "saved" {
		t.Fatal("fresh installation or reinstall history")
	}
	old.Result.Compiler = "other"
	if previous(&old, n, false) != "old" || previous(&old, n, true) != "saved" {
		t.Fatal("cannot tell a toolchain upgrade from a repair")
	}
	old.Policy = "broader"
	if previous(&old, n, false) != "" || previous(&old, n, true) != "" {
		t.Fatal("kept an earlier generation after a policy change")
	}
	old.Policy = n.Policy
	s := &Store{manifest: compiler.Manifest{Identity: "app"}, all: map[string]*Generation{"old": &old}}
	if g, err := s.repairBase("scope"); err != nil || g != &old {
		t.Fatalf("missing link recovery: %v", err)
	}
	s.all["new"] = n
	if _, err := s.repairBase("scope"); err == nil {
		t.Error("selected an ambiguous generation")
	}
	s.current = n
	if _, err := s.repairBase("different"); err == nil {
		t.Error("repair changed the policy")
	}
}

func TestInterruptedCommitAndRecordIntegrity(t *testing.T) {
	root := t.TempDir()
	m := compiler.Manifest{ID: "Example", Identity: strings.Repeat("a", 64)}
	s, err := Open(root, m, true)
	if err != nil {
		t.Fatal(err)
	}
	defer func() {
		if s != nil {
			s.Close()
		}
	}()
	fixture := []byte("inert generation fixture")
	sum := fmt.Sprintf("%x", sha256.Sum256(fixture))
	generation := func() *Generation {
		dir, err := platform.Stage(s.home, "g-")
		if err != nil {
			t.Fatal(err)
		}
		g := &Generation{Format: 2, ID: m.ID, Version: "1.2.3", Name: filepath.Base(dir),
			Policy: policy(nil), NoticeBytes: len(fixture),
			Result: compiler.Result{Protocol: compiler.Protocol, Identity: m.Identity, Bytes: int64(len(fixture)), SHA256: sum, Notice: sum}}
		if err := write(s.image(g), bytes.NewReader(fixture)); err != nil {
			t.Fatal(err)
		}
		if err := write(filepath.Join(dir, compiler.Notice), bytes.NewReader(fixture)); err != nil {
			t.Fatal(err)
		}
		if err := s.record(g); err != nil {
			t.Fatal(err)
		}
		return g
	}
	current := generation()
	if err := os.Link(s.image(current), s.Path); err != nil {
		t.Fatal(err)
	}
	next := generation()
	pending := filepath.Join(s.folder(next), pendingName)
	if err := os.Link(s.image(next), pending); err != nil {
		t.Fatal(err)
	}
	record := filepath.Join(s.folder(current), recordName)
	image := s.Path
	s.Close()
	s, err = Open(root, m, false)
	if err != nil {
		t.Fatal(err)
	}
	if s.Current() == nil || s.Current().Name != current.Name {
		t.Fatal("interrupted update changed the active generation")
	}
	if warnings := s.prune(); len(warnings) > 0 {
		t.Fatal(warnings)
	}
	if _, err := os.Lstat(pending); !os.IsNotExist(err) {
		t.Error("verified uncommitted candidate remains")
	}
	s.Close()
	s = nil
	foreign := m
	foreign.Publisher = strings.Repeat("f", 64)
	if store, err := Open(root, foreign, false); err == nil {
		store.Close()
		t.Fatal("accepted a different publisher")
	}
	data, err := os.ReadFile(record)
	if err != nil {
		t.Fatal(err)
	}
	data[len(data)/2] ^= 1
	if err := os.WriteFile(record, data, 0600); err != nil {
		t.Fatal(err)
	}
	if store, err := Open(root, m, true); err == nil {
		store.Close()
		t.Fatal("accepted damaged state")
	}
	if data, err := os.ReadFile(image); err != nil || !bytes.Equal(data, fixture) {
		t.Fatal("installation changed after rejecting damaged state")
	}
}
