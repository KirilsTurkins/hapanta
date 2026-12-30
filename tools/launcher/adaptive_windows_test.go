package main

import (
	"bytes"
	"context"
	"errors"
	"os"
	"os/exec"
	"path/filepath"
	"reflect"
	"strings"
	"sync"
	"testing"
	"time"
)

func TestApplicationArguments(t *testing.T) {
	args := []string{"--quiet", "--repair", "--allow-unsigned", "--", "", "a λ", "--hapanta"}
	for _, input := range [][]string{args, append([]string{"--hapanta", "run", "--"}, args...)} {
		o, err := parse(input)
		if err != nil || o.action != "run" || o.quiet || o.development || !reflect.DeepEqual(o.arguments, args) {
			t.Fatalf("application options escaped into launcher: %+v %v", o, err)
		}
	}
	for _, args := range [][]string{
		{"--hapanta", "unknown", "--quiet"},
		{"--hapanta", "inspect", "--quiet", "--grant", "argv"},
		{"--hapanta", "run", "--quiet", "arg"},
		{"--hapanta", "prepare", "--quiet", "--deployment", "managed"},
	} {
		if _, err := parse(args); err == nil {
			t.Fatal("accepted invalid launcher arguments", args)
		}
	}
}

func (f *fixture) runArgs(grant bool, args ...string) []string {
	opts := []string{"--hapanta", "run", "--quiet", "--allow-unsigned", "--root", f.destination}
	if grant {
		opts = append(opts, "--grant", "argv")
	}
	return append(append(opts, "--"), args...)
}

func TestSelfCompilation(t *testing.T) {
	f := newFixture(t)
	initial, set := cpuDomain(t)
	f.pack(t, "1.0.0")
	bundle := contents(t, f.launcher)
	path := filepath.Join(f.destination, f.id+".exe")
	run := func(grant, changed bool, env []string) []byte {
		t.Helper()
		output := command(t, f.launcher, env, true, f.runArgs(grant, "input")...)
		if strings.Count(string(output), "1.0.0") != 1 || bytes.Contains(output, []byte("Hardware changed")) != changed {
			t.Fatalf("unexpected launcher response: %.1400s", output)
		}
		if !bytes.Equal(bundle, contents(t, f.launcher)) {
			t.Fatal("launcher modified its own release")
		}
		return contents(t, path)
	}
	cold := run(true, false, f.env)
	// An ordinary file cannot serve as a staging directory. A warm
	// launch must not need the finalizer, worker exchange or extraction.
	blocked := put(t, filepath.Join(t.TempDir(), "no-staging"), []byte("x"))
	env := append(append([]string(nil), f.env...), "TEMP="+blocked, "TMP="+blocked)
	if !bytes.Equal(cold, run(false, false, env)) {
		t.Fatal("warm launch changed the image")
	}
	set(initial & -initial)
	defer set(initial)
	refused := command(t, f.launcher, env, false, f.runArgs(false, "input")...)
	if bytes.Contains(refused, []byte("1.0.0")) || !bytes.Contains(refused, []byte("Hardware changed")) || !bytes.Equal(cold, contents(t, path)) {
		t.Fatalf("unavailable staging ran or replaced an incompatible image: %.1200s", refused)
	}
	small := run(false, true, f.env)
	if bytes.Equal(cold, small) || !bytes.Equal(small, run(false, false, env)) {
		t.Fatal("failed to adapt to a narrower CPU allocation")
	}
	set(initial)
	if bytes.Equal(small, run(false, true, f.env)) {
		t.Fatal("failed to adapt to a wider CPU allocation")
	}
	f.invoke(t, "uninstall", "", "--allow-unsigned")
}

func TestDesktopApprovals(t *testing.T) {
	f := newFixture(t)
	f.pack(t, "1.0.0")
	expect := func(ok bool, args []string, want string) {
		t.Helper()
		out := command(t, f.launcher, f.env, ok, args...)
		if !bytes.Contains(out, []byte(want)) {
			t.Fatalf("expected %q in %.1024s", want, out)
		}
	}
	expect(true, f.runArgs(true, "first"), "1.0.0")
	expect(true, f.runArgs(false, "second"), "1.0.0")
	more := []string{"--hapanta", "run", "--quiet", "--allow-unsigned", "--root", f.destination, "--grant", "argv", "--grant", "timer", "--", "extra"}
	expect(false, more, "different launch approvals")
	// A changed package must not inherit the previous user's grants,
	// even with the same app name and publisher.
	f.pack(t, "2.0.0")
	expect(false, f.runArgs(false, "new"), "missing required")
	expect(true, f.runArgs(true, "new"), "2.0.0")
	expect(true, f.runArgs(false, "again"), "2.0.0")
}

func TestManagedService(t *testing.T) {
	f := newFixture(t)
	initial, set := cpuDomain(t)
	hir := publishFixture(t, "2.0.0")
	tool := filepath.Join(*toolchain, "hapanta.exe")
	command(t, tool, nil, true, "bundle", hir, "--deployment", "managed", "--allow-unsigned", "-o", f.launcher)
	if out := command(t, f.launcher, f.env, false, f.runArgs(true)...); !bytes.Contains(out, []byte("prepare")) {
		t.Fatalf("expected managed preparation diagnostic: %s", out)
	}
	active := f.invoke(t, "prepare", "", "--grant", "argv", "--allow-unsigned")
	if !active.Native.Managed || active.Deployment != "managed" || active.Native.Affinity != uint64(initial) {
		t.Fatalf("invalid managed generation %+v", active)
	}
	// A strict subset of the original set still supports the emitted
	// instructions. It would trigger the desktop guard. Managed startup
	// relies on the operator's placement and a local machine receipt.
	set(initial & -initial)
	defer set(initial)
	f.launch(t, active, "2.0.0")
	other := publishFixture(t, "3.0.0")
	command(t, tool, nil, true, "bundle", other, "--deployment", "managed", "--allow-unsigned", "-o", f.launcher, "--force")
	narrower := f.invoke(t, "prepare", "", "--grant", "argv", "--allow-unsigned")
	if narrower.Native.Affinity == active.Native.Affinity {
		t.Fatal("managed preparation skipped the hardware scan")
	}
	f.invoke(t, "rollback", "domain changed", "--grant", "argv", "--allow-unsigned")
}

func TestLaunchReturnsApplicationStatus(t *testing.T) {
	f := newFixture(t)
	tool := filepath.Join(*toolchain, "hapanta.exe")
	dir := t.TempDir()
	hir := filepath.Join(dir, "Demo.hir")
	source := put(t, filepath.Join(dir, "main.hap"), []byte(`⎕ Main env ⇐
    env.argv[1] ≡ "device" : ⟨status: 4, diagnostic: env.argv[0]⟩
    ⟨status: 3, diagnostic: env.argv[0]⟩
`))
	command(t, tool, nil, true, "pack", source, "--require", "argv", "-o", hir)
	command(t, tool, nil, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	arg := "--quiet λ \"a b\" \\"
	ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
	defer cancel()
	for _, tc := range []struct {
		label string
		want  int
	}{{"cpu", 3}, {"device", 4}} {
		cmd := exec.CommandContext(ctx, f.launcher, f.runArgs(true, arg, tc.label)...)
		cmd.Env = f.env
		out, err := cmd.CombinedOutput()
		var exit *exec.ExitError
		if !errors.As(err, &exit) || exit.ExitCode() != tc.want || strings.Count(string(out), arg) != 1 || bytes.Contains(out, []byte("Hardware changed")) {
			t.Fatalf("application status %d was reinterpreted or user code ran twice: %v %.1400s", tc.want, err, out)
		}
	}
}

func TestConcurrentFirstLaunch(t *testing.T) {
	f := newFixture(t)
	f.pack(t, "1.0.0")
	ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
	defer cancel()
	var group sync.WaitGroup
	for i := 0; i < 4; i++ {
		group.Add(1)
		go func() {
			defer group.Done()
			cmd := exec.CommandContext(ctx, f.launcher, f.runArgs(true, "test")...)
			cmd.Env = f.env
			out, err := cmd.CombinedOutput()
			if err != nil || !bytes.Contains(out, []byte("1.0.0")) {
				t.Errorf("parallel launch %v %.1000s", err, out)
			}
		}()
	}
	group.Wait()
	entries, err := os.ReadDir(filepath.Join(f.destination, ".hapanta-"+f.id))
	if err != nil || len(entries) != 1 || !entries[0].IsDir() {
		t.Fatalf("first launches produced multiple generations: %v %v", entries, err)
	}
}
