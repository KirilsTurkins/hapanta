package compiler

import (
	"bytes"
	"context"
	"crypto/sha256"
	"debug/pe"
	"flag"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

var toolchain = flag.String("toolchain", "", "Hapanta build directory")

func data(t *testing.T, path string) []byte {
	t.Helper()
	b, err := os.ReadFile(path)
	if err != nil {
		t.Fatal(err)
	}
	return b
}
func put(t *testing.T, root, name string, b []byte) string {
	t.Helper()
	path := filepath.Join(root, name)
	if err := os.WriteFile(path, b, 0600); err != nil {
		t.Fatal(err)
	}
	return path
}
func stage(t *testing.T, body, profile string, options ...string) (string, Inputs) {
	t.Helper()
	source, root := t.TempDir(), t.TempDir()
	hir := filepath.Join(root, Application)
	args := []string{"pack", put(t, source, "main.hap", []byte(body)), "--id", "Example", "-o", hir}
	cmd := exec.Command(filepath.Join(*toolchain, "hapanta.exe"), append(args, options...)...)
	if out, err := cmd.CombinedOutput(); err != nil {
		t.Fatalf("pack: %v\n%s", err, out)
	}
	worker := data(t, filepath.Join(*toolchain, Worker))
	put(t, root, Worker, worker)
	support := data(t, filepath.Join(*toolchain, "hapanta-"+profile+".hps"))
	put(t, root, Support, support)
	return root, Inputs{Graph: sha256.Sum256(data(t, hir)), Platform: sha256.Sum256(support), Worker: sha256.Sum256(worker), Development: true}
}

func requireIncompleteProfile(t *testing.T, profile, body string, options ...string) {
	t.Helper()
	root, in := stage(t, body, profile, options...)
	ctx, cancel := context.WithTimeout(context.Background(), time.Minute)
	defer cancel()
	if _, err := in.Inspect(ctx, root); err == nil || !strings.Contains(err.Error(), "incomplete native support") {
		t.Fatalf("%s profile unexpectedly covered the release: %v", profile, err)
	}
}

func runCase(t *testing.T, body, profile string, grants map[string]string, expect string, status int, args ...string) {
	var roles []string
	for name := range grants {
		roles = append(roles, "--require", name)
	}
	root, in := stage(t, body, profile, roles...)
	ctx, cancel := context.WithTimeout(context.Background(), 90*time.Second)
	defer cancel()
	m, err := in.Inspect(ctx, root)
	if err != nil {
		t.Fatal(err)
	}
	r, err := in.Build(ctx, root, m, grants)
	if err != nil {
		t.Fatal(err)
	}
	if r.Profile != profile {
		t.Fatalf("profile mismatch: %s", r.Profile)
	}
	path := filepath.Join(root, Candidate)
	if err := Eligible(ctx, root, path, r); err != nil {
		t.Fatal(err)
	}
	if profile == "core" {
		invalid := data(t, path)
		invalid[r.Contract+8] ^= 1
		other := r
		other.SHA256 = fmt.Sprintf("%x", sha256.Sum256(invalid))
		if err := Eligible(ctx, root, put(t, t.TempDir(), "foreign.bin", invalid), other); err == nil {
			t.Fatal("different CPU domain accepted")
		}
		invalid = data(t, path)
		invalid[r.Contract+40] = 75
		other = r
		other.ExtendedDevice = 75
		other.SHA256 = fmt.Sprintf("%x", sha256.Sum256(invalid))
		if err := Eligible(ctx, root, put(t, t.TempDir(), "inconsistent.bin", invalid), other); err == nil {
			t.Fatal("extended device target without a compatible emitter accepted")
		}
	}
	exe, err := pe.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	opt := exe.OptionalHeader.(*pe.OptionalHeader64)
	if exe.Machine != pe.IMAGE_FILE_MACHINE_AMD64 || opt.AddressOfEntryPoint == 0 ||
		opt.DllCharacteristics&0x160 != 0x160 || opt.DataDirectory[3].Size == 0 ||
		opt.DataDirectory[5].Size == 0 || opt.DataDirectory[9].Size == 0 || opt.DataDirectory[10].Size == 0 {
		t.Fatal("missing entry, unwind, ASLR, DEP, TLS or load configuration")
	}
	text, err := exe.Section(".htext").Data()
	if err != nil || r.Code > int64(len(text)) {
		t.Fatalf("invalid application code: %v", err)
	}
	compareObject(t, ctx, root, r, grants, text[:r.Code])
	for _, section := range exe.Sections {
		if section.Characteristics&0xa0000000 == 0xa0000000 {
			t.Fatal("writable code section")
		}
	}
	imported, err := exe.ImportedSymbols()
	if err != nil || len(imported) == 0 {
		t.Fatalf("missing import table: %v", err)
	}
	exe.Close()
	for _, name := range imported {
		symbol, library, _ := strings.Cut(name, ":")
		if profile == "core" && !strings.EqualFold(library, "kernel32.dll") && !strings.EqualFold(library, "crypt32.dll") {
			t.Fatalf("unnecessary core import %s", name)
		}
		if profile == "sockets" && (symbol == "GetKernelObjectSecurity" || symbol == "NtQueryEaFile") {
			t.Fatalf("file metadata linked into the sockets profile: %s", name)
		}
	}
	// The test harness, never launcher, launches the candidate. At this
	// point no compiler, release or runtime archive remains beside it.
	for _, name := range []string{Worker, Application, Support} {
		if err := os.Remove(filepath.Join(root, name)); err != nil {
			t.Fatal(err)
		}
	}
	cmd := exec.CommandContext(ctx, path, args...)
	cmd.Dir = root
	cmd.Env = []string{"SystemRoot=" + os.Getenv("SystemRoot"), "PATH=" + filepath.Join(os.Getenv("SystemRoot"), "System32")}
	if _, ok := grants["deploy"]; ok {
		cmd.Env = append(cmd.Env, "LOCALAPPDATA="+t.TempDir())
	}
	out, err := cmd.CombinedOutput()
	if cmd.ProcessState == nil || cmd.ProcessState.ExitCode() != status || !strings.Contains(string(out), expect) {
		t.Fatalf("candidate returned %v, output %q, want exit %d and %q", err, out, status, expect)
	}
	t.Logf("%s  code %d  image %d  imports %v", profile, r.Code, r.Bytes, r.Imports)
}

func TestOfflineFinalizer(t *testing.T) {
	if *toolchain == "" {
		t.Skip("requires -toolchain")
	}
	t.Run("entry", func(t *testing.T) {
		runCase(t, `⎕ Main env ⇐
    ⟨status: 0, help: env.argv[0]⟩
`, "core", map[string]string{"argv": ""}, "hello λ", 0, "hello λ")
	})
	t.Run("closures", func(t *testing.T) {
		runCase(t, `Double x∷i32 ← x + x
Plus n ←
    Add a ← a + n
    Add 25
⎕ std.io.console.Print Plus 17
⎕ std.io.console.Print Double 1i32‿2i32‿3i32
`, "service", nil, "42", 0)
	})
	t.Run("zones", func(t *testing.T) {
		const zoned = `Show moment ←
    ⟨zoned: instant⟩ ↞ ⟨unixNanoseconds: moment⟩ std.calendar.InZone "Europe/Berlin"
    instant.offset
⎕ std.io.console.Print Show 0
`
		// Named transitions are ordinary Hapanta equations in the release.
		// Run with only the core archive and no installed calendar files.
		runCase(t, zoned, "core", nil, "3600", 0)
	})
	t.Run("optional-providers", func(t *testing.T) {
		// The archive must cover optional roles even before a policy grants
		// them, including when an execution won't use the role.
		for _, role := range []string{"files", "entropy"} {
			requireIncompleteProfile(t, "core", "⎕ Main env ⇐ 0\n", "--optional", role)
		}
	})
	t.Run("deployment", func(t *testing.T) {
		// Check the grant and the operation separately. A release must carry
		// the provider even if the user never approves an optional role.
		requireIncompleteProfile(t, "local", "⎕ Main env ⇐ 0\n", "--optional", "deploy")
		const locations = `⎕ Main env ⇐
    paths ← ⎕ env.deploy std.app.deployment.Locations ⟨⟩
    ⟨status: 0, help: paths.suffix⟩
`
		requireIncompleteProfile(t, "local", locations)
		runCase(t, locations, "setup", map[string]string{"deploy": ""}, ".exe", 0)
		runCase(t, locations, "setupui", map[string]string{"deploy": "", "window": "hidden"}, ".exe", 0)
	})
	t.Run("secure", func(t *testing.T) {
		const same = `Same a ←
    a std.crypto.FixedEqual b"abc" : 42
    0
⎕ std.io.console.Print Same b"abc"
`
		requireIncompleteProfile(t, "core", same)
		runCase(t, same, "secure", nil, "42", 0)
	})
	t.Run("sockets", func(t *testing.T) {
		// The invocation skips the connection. Its provider must still be
		// included, and the offline launcher check must not try the endpoint.
		runCase(t, `⎕ Visit peer ← 0
⎕ Main env ⇐
    env.argv[0] ≡ "connect" : ⎕ env.network std.net.WithConnection ⟨run: Visit, ms: 100⟩
    ⟨status: 0, help: "offline"⟩
`, "sockets", map[string]string{"network": "connect:127.0.0.1:8080;bytes=64;ms=100", "argv": ""}, "offline", 0, "offline")
	})
	t.Run("unwind", func(t *testing.T) {
		runCase(t, `Throw x ← 10 ÷ x
⎕ std.io.console.Print Throw 0
`, "full", nil, "site-", 1)
	})
	t.Run("resources", func(t *testing.T) {
		runCase(t, `⎕ Main env ⇐ ⟨status: 0, help: "window kit"⟩
`, "window", map[string]string{"window": ""}, "window kit", 0)
	})
	t.Run("exclusive-output", func(t *testing.T) {
		root, in := stage(t, "⎕ std.io.console.Print 3\n", "core")
		ctx, cancel := context.WithTimeout(context.Background(), time.Minute)
		defer cancel()
		m, err := in.Inspect(ctx, root)
		if err != nil {
			t.Fatal(err)
		}
		for _, name := range []string{Notice, Candidate} {
			kept := put(t, root, name, []byte("keep"))
			if _, err := in.Build(ctx, root, m, nil); err == nil || !strings.Contains(err.Error(), "cannot create staged artifact") {
				t.Fatalf("expected exclusive creation of %s: %v", name, err)
			}
			if string(data(t, kept)) != "keep" {
				t.Fatal("overwrote a staging file", name)
			}
			if err := os.Remove(kept); err != nil {
				t.Fatal(err)
			}
		}
	})
	t.Run("reject", func(t *testing.T) {
		root, in := stage(t, "⎕ std.io.console.Print 123\n", "core")
		ctx, cancel := context.WithTimeout(context.Background(), time.Minute)
		defer cancel()
		strict := in
		strict.Development = false
		if _, err := strict.Inspect(ctx, root); err == nil {
			t.Fatal("accepted unsigned release")
		}
		m, err := in.Inspect(ctx, root)
		if err != nil {
			t.Fatal(err)
		}
		if _, err := in.Build(ctx, root, m, map[string]string{"argv": ""}); err == nil {
			t.Fatal("accepted undeclared role")
		}
		p := data(t, filepath.Join(root, Support))
		p[len(p)-1] ^= 1
		put(t, root, Support, p)
		in.Platform = sha256.Sum256(p)
		if _, err := in.Build(ctx, root, m, nil); err == nil {
			t.Fatal("accepted modified support even with an updated transport digest")
		}
		if _, err := os.Stat(filepath.Join(root, Candidate)); !os.IsNotExist(err) {
			t.Fatal("left a rejected executable")
		}
		p = bytes.Repeat([]byte{0}, 1024)
		put(t, root, Application, p)
		in.Graph = sha256.Sum256(p)
		if _, err := in.Inspect(ctx, root); err == nil {
			t.Fatal("accepted invalid release")
		}
	})
}

// Verify exact backend parity before relocation, then normalize only
// the fixups listed in that object and compare the actual image bytes.
func compareObject(t *testing.T, ctx context.Context, root string, r Result, grants map[string]string, linked []byte) {
	t.Helper()
	dir := t.TempDir()
	obj := filepath.Join(dir, "reference.obj")
	args := []string{"build", filepath.Join(root, Application), "--allow-unsigned", "--object", obj, "-o", filepath.Join(dir, "reference.exe")}
	for role, config := range grants {
		option := role
		if config != "" {
			option += "=" + config
		}
		args = append(args, "--grant", option)
	}
	cmd := exec.CommandContext(ctx, filepath.Join(*toolchain, "hapanta.exe"), args...)
	if out, err := cmd.CombinedOutput(); err != nil {
		t.Fatalf("direct HIR build: %v\n%s", err, out)
	}
	f, err := pe.Open(obj)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	section := f.Section(".text")
	code, err := section.Data()
	if err != nil || len(code) != len(linked) || fmt.Sprintf("%x", sha256.Sum256(code)) != r.Instructions {
		t.Fatalf("full and small compilers disagree on %d bytes of code: %v", r.Code, err)
	}
	normalized := bytes.Clone(linked)
	for _, ref := range section.Relocs {
		at := int(ref.VirtualAddress)
		size := 4
		switch ref.Type {
		case 1:
			size = 8
		case 3, 4:
		default:
			t.Fatalf("unexpected COFF relocation type %d", ref.Type)
		}
		copy(normalized[at:at+size], code[at:at+size])
	}
	if !bytes.Equal(normalized, code) {
		t.Fatal("image writer changed a non-relocation byte")
	}
}
