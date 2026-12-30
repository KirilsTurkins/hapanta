package main

import (
	"bytes"
	"context"
	"debug/pe"
	"encoding/json"
	"flag"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"syscall"
	"testing"
	"time"

	"hapanta.local/checks/tools/launcher/internal/compiler"
	"hapanta.local/checks/tools/launcher/internal/platform"
)

var toolchain = flag.String("toolchain", "", "Hapanta build directory")

func put(t testing.TB, path string, data []byte) string {
	t.Helper()
	if err := os.WriteFile(path, data, 0600); err != nil {
		t.Fatal(err)
	}
	return path
}
func contents(t *testing.T, path string) []byte {
	t.Helper()
	data, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	return data
}
func command(t testing.TB, program string, env []string, success bool, args ...string) []byte {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
	defer cancel()
	cmd := exec.CommandContext(ctx, program, args...)
	cmd.Dir = filepath.Dir(program)
	cmd.Env = env
	out, err := cmd.CombinedOutput()
	if cmd.ProcessState == nil || ctx.Err() != nil || success != (err == nil) {
		t.Fatalf("%s %q: %v\n%.1400s", filepath.Base(program), args, err, out)
	}
	return out
}

type fixture struct {
	id, destination, staging, launcher string
	env                                []string
}

func newFixture(t *testing.T) *fixture {
	t.Helper()
	return fixtureFor(t, "Demo")
}

func fixtureFor(t *testing.T, id string) *fixture {
	t.Helper()
	if *toolchain == "" {
		t.Skip("requires -toolchain")
	}
	return destinationFixture(t, id)
}

func destinationFixture(t testing.TB, id string) *fixture {
	t.Helper()
	base := t.TempDir()
	temp := t.TempDir()
	system := filepath.Dir(platform.System)
	// Only the OS and this temporary user profile are available through
	// the environment. The compiler and its libraries are elsewhere.
	env := []string{"SystemRoot=" + system, "WINDIR=" + system, "PATH=" + platform.System, "TEMP=" + temp, "TMP=" + temp, "LOCALAPPDATA=" + base}
	return &fixture{id: id, destination: filepath.Join(base, "Test app λ"), staging: temp, launcher: filepath.Join(t.TempDir(), id+"Launcher.exe"), env: env}
}
func publishFixture(t testing.TB, version string, options ...string) string {
	t.Helper()
	compilerPath := filepath.Join(*toolchain, "hapanta.exe")
	project := t.TempDir()
	body := fmt.Sprintf(`⎕ Main env ⇐
    env.resources.value ≢ 0u8‿65u8‿255u8 : ⟨status: 1, diagnostic: "changed resource"⟩
    ⟨status: 0, help: "%s"⟩
`, version)
	source := put(t, filepath.Join(project, "main.hap"), []byte(body))
	resource := put(t, filepath.Join(project, "value.bin"), []byte{0, 65, 255})
	notice := put(t, filepath.Join(project, "notes.txt"), []byte("Example notice λ"))
	hir := filepath.Join(project, "Demo.hir")
	args := []string{"pack", source, "-o", hir, "--app-version", version, "--require", "argv", "--optional", "timer",
		"--resource", "value=" + resource, "--notice", notice}
	args = append(args, options...)
	command(t, compilerPath, nil, true, args...)
	return hir
}

func (f *fixture) pack(t *testing.T, version string, options ...string) string {
	t.Helper()
	hir := publishFixture(t, version, options...)
	compilerPath := filepath.Join(*toolchain, "hapanta.exe")
	out := command(t, compilerPath, nil, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher, "--force")
	t.Log(strings.TrimSpace(string(out)))
	exe, err := pe.Open(f.launcher)
	if err != nil {
		t.Fatal(err)
	}
	defer exe.Close()
	if exe.Machine != pe.IMAGE_FILE_MACHINE_AMD64 || exe.OptionalHeader.(*pe.OptionalHeader64).Subsystem != 3 || exe.Section(".rsrc") == nil {
		t.Fatal("launcher is not a console Windows x64 executable with resources")
	}
	return hir
}
func (f *fixture) invoke(t *testing.T, action, want string, args ...string) response {
	t.Helper()
	flags := append([]string{"--hapanta", action, "--quiet", "--root", f.destination}, args...)
	out := command(t, f.launcher, f.env, want == "", flags...)
	children, err := os.ReadDir(f.staging)
	if err != nil || len(children) != 0 {
		t.Fatalf("staging files after launcher: %v %v", children, err)
	}
	if want != "" {
		if !strings.Contains(string(out), want) {
			t.Fatalf("want failure %q, got %.1024s", want, out)
		}
		return response{}
	}
	var reply response
	if err := json.Unmarshal(out, &reply); err != nil || reply.ID != f.id || len(reply.Warnings) != 0 {
		t.Fatalf("launcher response: %v %.1400s", err, out)
	}
	return reply
}
func (f *fixture) launch(t *testing.T, r response, version string) {
	t.Helper()
	path := filepath.Join(f.destination, f.id+".exe")
	if r.Path != path || r.Version != version || r.Native == nil || r.Native.Identity != r.Identity || r.Native.Affinity == 0 {
		t.Fatalf("incomplete generation: %+v", r)
	}
	if err := compiler.VerifyFile(path, r.Native.SHA256, r.Native.Bytes); err != nil {
		t.Fatal(err)
	}
	out := command(t, path, f.env, true, "test")
	if !strings.Contains(string(out), version) {
		t.Fatalf("application output %.100s", out)
	}
}
func TestCleanupAfterInterruptedWrite(t *testing.T) {
	root := t.TempDir()
	stage := filepath.Join(root, "staging")
	if err := os.Mkdir(stage, 0700); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{compiler.Worker, compiler.Support, compiler.Application, compiler.Notice, compiler.Candidate} {
		put(t, filepath.Join(stage, name), []byte("partial output"))
	}
	// Unexpected content must be preserved and reported to the operator.
	other := put(t, filepath.Join(stage, "other"), []byte("keep"))
	if err := removeStage(stage); err == nil {
		t.Fatal("unexpected staging file was removed or ignored")
	}
	files, err := os.ReadDir(stage)
	if err != nil || len(files) != 1 || files[0].Name() != "other" || string(contents(t, other)) != "keep" {
		t.Fatalf("incorrect cleanup %v %v", files, err)
	}
	if err := os.Remove(other); err != nil {
		t.Fatal(err)
	}
	if err := removeStage(stage); err != nil {
		t.Fatal(err)
	}
}

func TestStandaloneLauncher(t *testing.T) {
	f := newFixture(t)
	hir := f.pack(t, "1.0.0")
	compilerPath := filepath.Join(*toolchain, "hapanta.exe")
	original := contents(t, f.launcher)
	// Neither an unsigned default nor a missing signing identity can
	// overwrite an output. A failed publication preserves the old bytes.
	command(t, compilerPath, nil, false, "bundle", hir, "-o", f.launcher, "--force")
	command(t, compilerPath, nil, false, "bundle", hir, "--sign-cert", strings.Repeat("0", 64), "-o", f.launcher, "--force")
	command(t, compilerPath, nil, false, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	if !bytes.Equal(original, contents(t, f.launcher)) {
		t.Fatal("failed bundle replaced an existing launcher")
	}
	if err := os.Remove(hir); err != nil {
		t.Fatal(err)
	}
	f.invoke(t, "inspect", "--allow-unsigned")
	view := f.invoke(t, "inspect", "", "--allow-unsigned")
	if view.Description == nil || len(view.Components) != 3 || len(view.Description.Resources) != 1 || view.Description.Required[0] != "argv" {
		t.Fatalf("missing release description %+v", view)
	}
	if _, err := os.Lstat(f.destination); !os.IsNotExist(err) {
		t.Fatal("inspection wrote to the destination")
	}
	f.invoke(t, "prepare", "missing required", "--allow-unsigned")
	f.invoke(t, "prepare", "undeclared", "--allow-unsigned", "--grant", "argv", "--grant", "network")
	r := f.invoke(t, "prepare", "", "--allow-unsigned", "--grant", "argv")
	if view.Identity != r.Identity || r.Native == nil || r.Native.Compiler != view.Components[0].Digest || r.Native.Graph != view.Components[1].Digest || r.Native.Support != view.Components[2].Digest {
		t.Fatal("wrong release, compiler or platform installed")
	}
	notices := contents(t, r.Notice)
	if len(notices) != view.Description.NoticeBytes {
		t.Fatal("notice size changed")
	}
	components := contents(t, filepath.Join(*toolchain, "standard", "NOTICE.txt"))
	if len(components) == 0 || !bytes.HasPrefix(notices, components) || !bytes.Contains(notices[len(components):], []byte("Example notice λ")) {
		t.Fatal("launcher must preserve the complete component notices followed by publisher notices")
	}
	if err := os.Remove(f.launcher); err != nil {
		t.Fatal(err)
	}
	f.launch(t, r, "1.0.0")
	seen := map[string]bool{}
	err := filepath.WalkDir(f.destination, func(path string, d os.DirEntry, err error) error {
		if err == nil && !d.IsDir() {
			switch d.Name() {
			case "commit.bin", "Demo.exe", "application.exe":
			case compiler.Notice:
				if !strings.Contains(string(contents(t, path)), "Example notice λ") {
					t.Fatal("notice content")
				}
			default:
				t.Errorf("unexpected installed file %s", path)
			}
			seen[d.Name()] = true
		}
		return err
	})
	if err != nil || len(seen) != 4 {
		t.Fatalf("installation inventory: %v %v", seen, err)
	}
	t.Logf("installed %d bytes, code %d, profile %s", r.Native.Bytes, r.Native.Code, r.Profile)
}

func TestLauncherLifecycle(t *testing.T) {
	f := newFixture(t)
	f.pack(t, "1.0.0")
	policy := put(t, filepath.Join(t.TempDir(), "roles.json"), []byte(`{"argv":""}`))
	one := f.invoke(t, "prepare", "", "--allow-unsigned", "--policy", policy)
	f.launch(t, one, "1.0.0")
	keep := put(t, filepath.Join(f.destination, "personal.txt"), []byte("preserved"))
	lock, err := platform.Lock(filepath.Join(f.destination, ".hapanta-Demo", "install.lock"))
	if err != nil {
		t.Fatal(err)
	}
	f.invoke(t, "prepare", "busy", "--allow-unsigned", "--grant", "argv")
	lock.Close()
	f.invoke(t, "repair", "approvals", "--allow-unsigned", "--grant", "argv", "--grant", "timer")
	repair := f.invoke(t, "repair", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, repair, "1.0.0")
	if one.Native.Instructions != repair.Native.Instructions {
		t.Fatal("repair changed the code plan")
	}
	if err := os.Remove(repair.Path); err != nil {
		t.Fatal(err)
	}
	// The sealed generation survives loss of its public hard link.
	repair = f.invoke(t, "repair", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, repair, "1.0.0")
	f.pack(t, "2.0.0")
	f.invoke(t, "repair", "repair requires", "--allow-unsigned", "--grant", "argv")
	f.launch(t, repair, "1.0.0")
	// Windows can refuse an atomic replacement while another application
	// holds the active file. Force that failure after a successful compile.
	func() {
		name, err := syscall.UTF16PtrFromString(repair.Path)
		if err != nil {
			t.Fatal(err)
		}
		h, err := syscall.CreateFile(name, syscall.GENERIC_READ, syscall.FILE_SHARE_READ, nil, syscall.OPEN_EXISTING, 0, 0)
		if err != nil {
			t.Fatal(err)
		}
		defer syscall.CloseHandle(h)
		f.invoke(t, "prepare", "activate ", "--allow-unsigned", "--grant", "argv")
	}()
	f.launch(t, repair, "1.0.0")
	entries, err := os.ReadDir(filepath.Join(f.destination, ".hapanta-Demo"))
	if err != nil || len(entries) != 1 || !entries[0].IsDir() || !strings.HasPrefix(entries[0].Name(), "g-") {
		t.Fatalf("failed activation left a candidate or lost the active generation: %v %v", entries, err)
	}
	two := f.invoke(t, "prepare", "", "--allow-unsigned", "--grant", "argv")
	f.launch(t, two, "2.0.0")
	f.invoke(t, "rollback", "unchanged", "--allow-unsigned", "--grant", "argv", "--grant", "timer")
	restored := f.invoke(t, "rollback", "", "--allow-unsigned", "--grant", "argv")
	if restored.Native.SHA256 != repair.Native.SHA256 {
		t.Fatal("did not restore the previous image")
	}
	f.launch(t, restored, "1.0.0")
	f.invoke(t, "uninstall", "", "--allow-unsigned")
	if _, err := os.Stat(restored.Path); !os.IsNotExist(err) || string(contents(t, keep)) != "preserved" {
		t.Fatal("incorrect uninstall")
	}
	put(t, restored.Path, []byte("unrelated file"))
	f.invoke(t, "prepare", "unrecognized executable", "--allow-unsigned", "--grant", "argv")
	if string(contents(t, restored.Path)) != "unrelated file" {
		t.Fatal("replaced an unrelated executable")
	}
}
