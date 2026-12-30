package platform

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
)

func TestPrivateFolderAndLock(t *testing.T) {
	base := t.TempDir()
	stage, err := Stage(base, "test-")
	if err != nil {
		t.Fatal(err)
	}
	if err := Directory(stage, false, true); err != nil {
		t.Fatal(err)
	}
	if err := Directory(base, false, true); err == nil {
		t.Fatal("unprotected directory")
	}
	lock := filepath.Join(stage, "install.lock")
	file, err := Lock(lock)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := Lock(lock); err == nil {
		t.Fatal("concurrent lock")
	}
	if err := file.Close(); err != nil {
		t.Fatal(err)
	}
	if _, err := os.Lstat(lock); !os.IsNotExist(err) {
		t.Fatal("lock survived handle close", err)
	}
	for _, bad := range []string{"", `.\one`, `\\host\share\path`, `\\?\C:\path`, `C:\`, `C:\aaa\..\test`, `C:\x\aux.txt`, `C:\test:ads`, `C:\bad.\end`} {
		if _, err := Local(bad); err == nil {
			t.Errorf("accepted %q", bad)
		}
	}
}
func TestSealedRecord(t *testing.T) {
	data := []byte("record")
	packed, err := Seal("scope", data)
	if err != nil {
		t.Fatal(err)
	}
	raw, err := Open("scope", packed)
	if err != nil || !bytes.Equal(raw, data) {
		t.Fatal(err)
	}
	if _, err := Open("wrong", packed); err == nil {
		t.Fatal("wrong record scope accepted")
	}
	packed[len(packed)-1] ^= 1
	if _, err := Open("scope", packed); err == nil {
		t.Fatal("changed record accepted")
	}
}
