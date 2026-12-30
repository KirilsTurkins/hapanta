// Package app builds and exercises real Hapanta programs in private directories.
package app

import (
	"bytes"
	"context"
	"flag"
	"os"
	"os/exec"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

var compiler = flag.String("compiler", os.Getenv("HAPANTA"), "path to the local Hapanta compiler")

func tool(t testing.TB) string {
	t.Helper()
	if *compiler == "" {
		t.Fatal("provide -args -compiler <path to hapanta> or set HAPANTA")
	}
	exe, err := filepath.Abs(*compiler)
	if err != nil {
		t.Fatal(err)
	}
	return exe
}

func save(t testing.TB, name, contents string) string {
	t.Helper()
	if err := os.WriteFile(name, []byte(contents), 0600); err != nil {
		t.Fatal(err)
	}
	return name
}

func source(t *testing.T, contents string) string {
	t.Helper()
	return save(t, filepath.Join(t.TempDir(), "program.hap"), contents)
}

type command struct {
	stdin      []byte
	env        []string
	failure    bool
	exit       int // A required nonzero exit status, if given.
	dir        string
	isolated   bool
	silentExit bool // the application reports an expected status without a diagnostic
}

type output struct{ stdout, stderr []byte }

func (c command) execute(t testing.TB, exe string, args ...string) output {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 160*time.Second)
	defer cancel()
	cmd := exec.CommandContext(ctx, exe, args...)
	cmd.Dir = c.dir
	if c.isolated {
		// Exclude the developer toolchain from the child process. The
		// installed compiler must be able to find everything it needs.
		for _, entry := range os.Environ() {
			key, _, _ := strings.Cut(entry, "=")
			switch strings.ToUpper(key) {
			case "PATH", "INCLUDE", "LIB", "LIBPATH", "LINK", "_LINK_", "CL", "_CL_":
				continue
			}
			cmd.Env = append(cmd.Env, entry)
		}
		if runtime.GOOS == "windows" {
			cmd.Env = append(cmd.Env, "PATH="+filepath.Join(os.Getenv("SystemRoot"), "System32"))
		} else {
			// Use only the host's system linker and CRT on Linux.
			cmd.Env = append(cmd.Env, "PATH=/usr/bin:/bin")
		}
	} else if c.env != nil {
		cmd.Env = os.Environ()
	}
	cmd.Env = append(cmd.Env, c.env...)
	if c.stdin != nil {
		cmd.Stdin = bytes.NewReader(c.stdin)
	}
	var stdout, stderr bytes.Buffer
	cmd.Stdout, cmd.Stderr = &stdout, &stderr
	err := cmd.Run()
	if ctx.Err() != nil {
		t.Fatalf("timeout running %s %q\n%s", exe, args, stderr.String())
	}
	wantFailure := c.failure || c.exit != 0
	if cmd.ProcessState == nil || (err != nil) != wantFailure || (c.exit != 0 && cmd.ProcessState.ExitCode() != c.exit) {
		t.Fatalf("%s %q returned %v\nstdout\n%s\nstderr\n%s", exe, args, err, stdout.String(), stderr.String())
	}
	if wantFailure && !c.silentExit && stderr.Len() == 0 {
		t.Fatalf("%s %q failed without a diagnostic (%v)", exe, args, err)
	}
	return output{stdout.Bytes(), stderr.Bytes()}
}

func execute(t *testing.T, wantFailure bool, exe string, args ...string) string {
	t.Helper()
	out := command{failure: wantFailure}.execute(t, exe, args...)
	data := out.stdout
	if wantFailure {
		data = out.stderr
	}
	return strings.ReplaceAll(string(data), "\r\n", "\n")
}

func run(t *testing.T, args ...string) string {
	t.Helper()
	return execute(t, false, tool(t), args...)
}

func reject(t *testing.T, args ...string) string {
	t.Helper()
	return execute(t, true, tool(t), args...)
}

func checkLines(t *testing.T, actual string, expected []string) {
	t.Helper()
	lines := strings.Split(strings.TrimSuffix(actual, "\n"), "\n")
	if len(lines) != len(expected) {
		t.Fatalf("got %d lines, want %d\n%s", len(lines), len(expected), actual)
	}
	for i, want := range expected {
		if lines[i] != want {
			t.Fatalf("line %d\ngot  %s\nwant %s", i+1, lines[i], want)
		}
	}
}
