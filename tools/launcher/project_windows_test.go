package main

import (
	"bytes"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"

	"hapanta.local/checks/tools/launcher/internal/compiler"
)

var (
	receivedLauncher = flag.String("received-launcher", "", "previously published Command launcher for an independent destination test")
	receivedDigest   = flag.String("received-sha256", "", "expected SHA-256 from the trusted publisher build")
	receivedSigner   = flag.String("received-publisher", "", "expected certificate SHA-256 or development for an unsigned test fixture")
)

var sampleOutput = flag.String("release-sample", "", "optional new absolute output folder for the CLI starter release")

// No certificate discovery or environment-based opt-in. The publisher
// must explicitly name the public fingerprint for this signing exercise.
var signStarter = flag.String("sign-starter-with", "", "sign the CLI fixture and launcher using this certificate SHA-256")

func starterPolicy(t *testing.T) (pack, bundle, install []string) {
	t.Helper()
	if *signStarter == "" {
		return nil, []string{"--allow-unsigned"}, []string{"--allow-unsigned"}
	}
	leaf, err := hex.DecodeString(*signStarter)
	if err != nil || len(leaf) != 32 || hex.EncodeToString(leaf) != *signStarter {
		t.Fatal("expected a lowercase SHA-256 certificate fingerprint")
	}
	cert := []string{"--sign-cert", *signStarter}
	return cert, cert, nil
}

// Build the real CLI starter with its package graph and standard library,
// discard its sources, then move only the launcher to the destination.
func TestPublishedStarter(t *testing.T) {
	f := fixtureFor(t, "Command")
	pack, bundle, install := starterPolicy(t)
	exe := filepath.Join(*toolchain, "hapanta.exe")
	out := *sampleOutput
	if out == "" {
		out = t.TempDir()
	} else if !filepath.IsAbs(out) {
		t.Fatal("sample directory must be absolute")
	} else if err := os.Mkdir(out, 0700); err != nil {
		t.Fatal(err)
	}
	hir := filepath.Join(out, "Command.hir")
	launcher := filepath.Join(out, "CommandLauncher.exe")
	if !t.Run("publish", func(t *testing.T) {
		src := filepath.Join(t.TempDir(), "command")
		command(t, exe, nil, true, "new", "cli", src)
		command(t, exe, nil, true, append([]string{"pack", src, "--project-roles", "--app-version", "1.0.0", "-o", hir}, pack...)...)
		command(t, exe, nil, true, append([]string{"check", hir}, install...)...)
		command(t, exe, nil, true, append([]string{"bundle", hir, "-o", launcher}, bundle...)...)
	}) {
		t.FailNow()
	}
	raw := contents(t, launcher)
	t.Logf("Command launcher SHA-256 %x", sha256.Sum256(raw))
	verifyStarter(t, f, raw, *signStarter, install)
}

// Build this package with go test -c for a lab machine with no SDK,
// Go installation, developer compiler, source tree or standard library.
// The publisher supplies the expected hash independently. Never infer
// it from a file on the destination or automatically approve development.
func TestReceivedStarter(t *testing.T) {
	if *receivedLauncher == "" {
		t.Skip("requires -received-launcher")
	}
	if *signStarter != "" || *sampleOutput != "" {
		t.Fatal("publication options unavailable in destination checks")
	}
	pub := *receivedSigner
	var install []string
	if pub == "development" {
		pub = ""
		install = []string{"--allow-unsigned"}
	} else if leaf, err := hex.DecodeString(pub); err != nil || len(leaf) != sha256.Size || pub != hex.EncodeToString(leaf) {
		t.Fatal("expected a lowercase publisher certificate SHA-256 or explicit development")
	}
	if *receivedDigest == "" {
		t.Fatal("supply the expected launcher SHA-256 from the publisher")
	}
	data := contents(t, *receivedLauncher)
	if fmt.Sprintf("%x", sha256.Sum256(data)) != *receivedDigest {
		t.Fatal("launcher differs from the trusted publisher build")
	}
	verifyStarter(t, destinationFixture(t, "Command"), data, pub, install)
}

func verifyStarter(t *testing.T, f *fixture, launcher []byte, publisher string, install []string) {
	t.Helper()
	put(t, f.launcher, launcher)
	view := f.invoke(t, "inspect", "", install...)
	if view.ID != "Command" || view.Publisher != publisher || view.Description == nil || view.Description.Publisher != publisher || len(view.Components) != 3 {
		t.Fatal("starter inspection or publisher mismatch")
	}
	installed := f.invoke(t, "prepare", "", append(install, "--grant", "argv", "--grant", "stdout", "--grant", "terminal")...)
	if installed.ID != view.ID || installed.Identity != view.Identity || installed.Publisher != view.Publisher || installed.Native == nil ||
		installed.Native.Compiler != view.Components[0].Digest || installed.Native.Support != view.Components[2].Digest || installed.Native.Affinity == 0 || installed.Path != filepath.Join(f.destination, "Command.exe") {
		t.Fatal("starter installation does not match the inspected release")
	}
	if err := os.Remove(f.launcher); err != nil {
		t.Fatal(err)
	}
	if tmp, err := os.ReadDir(f.staging); err != nil || len(tmp) != 0 {
		t.Fatal("temporary launcher dependency", err)
	}
	if err := compiler.VerifyFile(installed.Path, installed.Native.SHA256, installed.Native.Bytes); err != nil {
		t.Fatal(err)
	}
	t.Logf("release %s, compiler %s, support %s, code %s", installed.Identity, installed.Native.Compiler, installed.Native.Support, installed.Native.Instructions)
	t.Logf("process mask %#x, cache bytes %d/%d/%d, AVX %t AVX2 %t AVX512F %t AVX512VL %t FMA %t POPCNT %t",
		installed.Native.Affinity, installed.Native.L1, installed.Native.L2, installed.Native.L3, installed.Native.AVX, installed.Native.AVX2,
		installed.Native.AVX512F, installed.Native.AVX512VL, installed.Native.FMA, installed.Native.POPCNT)
	t.Logf("build cost %+v", installed.Native.Build)
	raw := command(t, installed.Path, f.env, true, "--version")
	if strings.TrimSpace(string(raw)) != "1" {
		t.Fatalf("invalid installed CLI output: %.1024s", raw)
	}
	t.Logf("%s %s, %d native code bytes, CLI reply %s", installed.ID, installed.Version, installed.Native.Code, raw)
}

// Publish the independent formatter project with its declared launch roles.
// The installed formatter must be able to check and replace files using
// only the directory chosen on the destination.
func TestInstalledFormatter(t *testing.T) {
	f := fixtureFor(t, "Format")
	if !t.Run("publish", func(t *testing.T) {
		// Publish the full formatter workspace with the same version resource as CMake.
		src, err := filepath.Abs(filepath.Join("..", "formatter"))
		if err != nil {
			t.Fatal(err)
		}
		tool := filepath.Join(*toolchain, "hapanta.exe")
		hir := filepath.Join(t.TempDir(), "Format.hir")
		version := filepath.Join(src, "..", "..", "VERSION.txt")
		command(t, tool, nil, true, "pack", src, "--project-roles", "--resource", "toolVersion="+version, "-o", hir)
		raw := contents(t, hir)
		if !bytes.Contains(raw, []byte("tools/formatter/main")) || bytes.Contains(raw, []byte(src)) ||
			bytes.Contains(raw, []byte(filepath.ToSlash(src))) ||
			bytes.Contains(raw, []byte("Separate private and public equations after bodies")) {
			t.Fatal("incorrect formatter dependency or disclosure")
		}
		command(t, tool, nil, true, "bundle", hir, "--allow-unsigned", "-o", f.launcher)
	}) {
		t.FailNow()
	}
	files := t.TempDir()
	doc, err := json.Marshal(map[string]string{"files": "rw:" + files, "argv": "", "stdout": "", "sink": "stderr"})
	if err != nil {
		t.Fatal(err)
	}
	policy := put(t, filepath.Join(t.TempDir(), "format.json"), doc)
	app := f.invoke(t, "prepare", "", "--allow-unsigned", "--policy", policy)
	for _, file := range []string{f.launcher, policy} {
		if err := os.Remove(file); err != nil {
			t.Fatal(err)
		}
	}
	const name = "λ.hap"
	const input = "Sum x ←\n    +/ x\nMeasure x ⇐\n    Sum x"
	const want = "Sum x ←\n    +/ x\n\nMeasure x ⇐\n    Sum x\n"
	path := put(t, filepath.Join(files, name), []byte(input))
	for _, step := range []struct {
		args         []string
		success      bool
		output, body string
	}{
		{[]string{name}, false, name, input},
		{[]string{"-w", name}, true, name, want},
		{[]string{name}, true, "", want},
	} {
		got := strings.TrimSpace(string(command(t, app.Path, f.env, step.success, step.args...)))
		if got != step.output || string(contents(t, path)) != step.body {
			t.Fatalf("installed formatter %q produced %q with file %q", step.args, got, contents(t, path))
		}
	}
}
