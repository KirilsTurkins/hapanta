//go:build darwin || linux

package app

import (
	"bytes"
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"syscall"
	"testing"
)

// Exercise the generated backend's local administration without a listener.
func TestPosixProjectAdministration(t *testing.T) {
	env := installed(t)
	t.Run("queue operator", checkQueueOperator)
	t.Run("accounts", func(t *testing.T) {
		project := filepath.Join(env.work, "accounts")
		env.compiler(t, "new", "backend", project)
		env.compiler(t, "account", "add", project)
		body := env.compiler(t, "account", "list", project)
		var users struct {
			Accounts []struct{ Sid, Tenant, Subject string }
			Rights   []struct{ Sid, Right string }
		}
		if err := json.Unmarshal([]byte(body), &users); err != nil {
			t.Fatal(err)
		}
		id := fmt.Sprintf("uid:%d", os.Geteuid())
		var rights []string
		for _, grant := range users.Rights {
			if grant.Sid != id {
				t.Fatalf("unexpected account %q", grant.Sid)
			}
			rights = append(rights, grant.Right)
		}
		slices.Sort(rights)
		if len(users.Accounts) != 1 || users.Accounts[0].Sid != id || users.Accounts[0].Subject != "developer" || !slices.Equal(rights, []string{"users.read", "users.register", "users.write"}) {
			t.Fatalf("profile %q", body)
		}
		// A concurrent writer must not overwrite the outcome of an earlier edit.
		file := filepath.Join(project, "state", "accounts.json")
		lock, err := os.OpenFile(file+".lock", os.O_RDWR, 0)
		if err != nil {
			t.Fatal(err)
		}
		defer lock.Close()
		if err = syscall.Flock(int(lock.Fd()), syscall.LOCK_EX|syscall.LOCK_NB); err != nil {
			t.Fatal(err)
		}
		before := read(t, file)
		requireText(t, reject(t, "account", "remove", project), "profile busy")
		if !bytes.Equal(before, read(t, file)) {
			t.Fatal("busy profile changed")
		}
		if err = syscall.Flock(int(lock.Fd()), syscall.LOCK_UN); err != nil {
			t.Fatal(err)
		}
		env.compiler(t, "account", "remove", project)
		after := env.compiler(t, "account", "list", project)
		if err = json.Unmarshal([]byte(after), &users); err != nil || len(users.Accounts) != 0 || len(users.Rights) != 0 {
			t.Fatalf("revocation %q (%v)", after, err)
		}
	})
	t.Run("storage", func(t *testing.T) {
		project := filepath.Join(env.work, "storage")
		env.compiler(t, "new", "backend", project)
		state := filepath.Join(project, "state")
		live := filepath.Join(state, "data.hapdb")
		recovery := filepath.Join(state, "recovered.hapdb")
		plan := env.compiler(t, "db", "plan", project)
		if !json.Valid([]byte(plan)) {
			t.Fatalf("plan %q", plan)
		}
		if _, err := os.Stat(live); !os.IsNotExist(err) {
			t.Fatal("plan created a live database", err)
		}
		requireText(t, env.compiler(t, "db", "migrate", project), "migrated")
		manifest := env.compiler(t, "db", "backup", project)
		backup := filepath.Join(state, "backup.hapdb")
		image := read(t, backup)
		checksum := fmt.Sprintf("%x", sha256.Sum256(image))
		requireText(t, manifest, checksum)
		if st, err := os.Stat(backup); err != nil || st.Mode().Perm()&0077 != 0 {
			t.Fatalf("backup is not private %v %v", st, err)
		}
		reject(t, "db", "restore", project, strings.Repeat("0", 64))
		if _, err := os.Stat(recovery); !os.IsNotExist(err) {
			t.Fatal("unapproved recovery was published", err)
		}
		original := read(t, live)
		requireText(t, env.compiler(t, "db", "restore", project, checksum), "active")
		if !bytes.Equal(read(t, recovery), image) || !bytes.Equal(read(t, live), original) {
			t.Fatal("incorrect restore")
		}
		reject(t, "db", "restore", project, checksum)
		if !bytes.Equal(read(t, recovery), image) || !bytes.Equal(read(t, backup), image) {
			t.Fatal("second restore changed an existing image")
		}
		if files, err := filepath.Glob(filepath.Join(state, ".hapanta-data-*")); err != nil || len(files) != 0 {
			t.Fatalf("unpublished files %v %v", files, err)
		}
	})
}
