// Command portability compares published releases across the native CI jobs.
// Run at the checkout root. Only the two SHA-256 digests leave the host.
package main

import (
	"crypto/hmac"
	"crypto/sha256"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
)

func check(compiler string) error {
	dir, err := os.MkdirTemp("", "hapanta-portability-")
	if err != nil {
		return err
	}
	defer os.RemoveAll(dir)
	source := filepath.Join(dir, "main.hap")
	// Include a portable provider choice in the cross-host HIR comparison.
	mac := hmac.New(sha256.New, []byte("receipt"))
	mac.Write([]byte("hapanta"))
	if err := os.WriteFile(source, []byte("⎕ std.io.console.Print (⍕ +/ 1‿2‿3) , \"/\" , std.bytes.Hex b\"receipt\" std.crypto.HmacSha256 b\"hapanta\"\n"), 0600); err != nil {
		return err
	}
	for _, test := range []struct {
		id, path, want string
		args           []string
	}{
		{"smoke", source, fmt.Sprintf("6/%x", mac.Sum(nil)), nil},
		{"command", filepath.Join("tools", "starters", "templates", "cli"), "1", []string{"--", "--version"}},
	} {
		hir := filepath.Join(dir, test.id+".hir")
		pack := exec.Command(compiler, "pack", test.path, "-o", hir, "--id", test.id)
		pack.Stderr = os.Stderr
		if err := pack.Run(); err != nil {
			return fmt.Errorf("pack %s: %w", test.id, err)
		}
		data, err := os.ReadFile(hir)
		if err != nil {
			return err
		}
		args := append([]string{"run", hir, "--allow-unsigned"}, test.args...)
		run := exec.Command(compiler, args...)
		run.Stderr = os.Stderr
		output, err := run.Output()
		if err != nil {
			return fmt.Errorf("run %s: %w", test.id, err)
		}
		if got := strings.TrimSpace(string(output)); got != test.want {
			return fmt.Errorf("%s returned %q, want %q", test.id, got, test.want)
		}
		fmt.Printf("%s=%x\n", test.id, sha256.Sum256(data))
	}
	return nil
}

func main() {
	if len(os.Args) != 2 {
		fmt.Fprintln(os.Stderr, "usage: go run ./compiler/tests/portability/main.go <compiler>")
		os.Exit(2)
	}
	if err := check(os.Args[1]); err != nil {
		fmt.Fprintln(os.Stderr, err)
		os.Exit(1)
	}
}
