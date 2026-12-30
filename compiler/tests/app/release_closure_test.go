package app

import (
	"encoding/json"
	"os"
	"path/filepath"
	"testing"
)

func TestReleaseClosure(t *testing.T) {
	t.Run("private-dependency", func(t *testing.T) {
		root := t.TempDir()
		app := directory(t, root, "app")
		library := directory(t, root, "service")
		save(t, filepath.Join(root, "workspace.hap"), `⟨members: "app"‿"service"⟩`)
		save(t, filepath.Join(library, "package.hap"), `⟨name: "tools/service", needs: ⟨⟩, exposes: ["api"]⟩`)
		save(t, filepath.Join(app, "package.hap"), `⟨name: "tools/app", exposes: [],
    needs: ⟨svc: "tools/service"⟩⟩`)
		save(t, filepath.Join(library, "api.hap"), `hiddenOffset ← 17
PrivateRun x ← x + hiddenOffset
Unused x ⇐ "unusedDependencyCanary"
UseBoth options ⇐
    Local x ←
        PrivateRun ← options.handler
        PrivateRun x
    (Local options.data) + PrivateRun options.data
`)
		source := save(t, filepath.Join(app, "main.hap"), `Double x ← x × 2
input ← ⟨handler: Double, data: 4⟩
⎕ std.io.console.Print svc.api.UseBoth input
`)
		dest := t.TempDir()
		file := filepath.Join(dest, "Report.hir")
		run(t, "pack", source, "-o", file)
		data := string(read(t, file))
		requireText(t, data, "tools/service/api", "UseBoth")
		excludeText(t, data, "1‿3‿0", "2‿1‿0")
		excludeText(t, data, "hiddenOffset", "PrivateRun", "unusedDependencyCanary", root)
		for _, path := range []string{source, filepath.Join(library, "api.hap"), filepath.Join(app, "package.hap"), filepath.Join(library, "package.hap"), filepath.Join(root, "workspace.hap")} {
			if err := os.Remove(path); err != nil {
				t.Fatal(err)
			}
		}
		for _, opts := range [][]string{nil, {"--no-opt"}, {"--scalar"}} {
			args := append([]string{"run", file, "--allow-unsigned"}, opts...)
			requireText(t, run(t, args...), "29")
		}
	})
	t.Run("provider-closure", func(t *testing.T) {
		for _, spec := range []struct{ name, role, call, dependency string }{
			{"analysis", "analysis", "env.analysis std.dev.analysis.Inspect ⟨⟩", "developer compiler"},
			{"debug", "debug", "env.debug std.dev.debug.Prepare ⟨⟩", "developer compiler"},
			{"quic", "network", `env.network std.net.quic.Exchange b"x"`, "MsQuic"},
		} {
			t.Run(spec.name, func(t *testing.T) {
				path := source(t, "⎕ Main env ⇐\n    _ ← ⎕ "+spec.call+"\n    0\n")
				file := filepath.Join(t.TempDir(), "Test.hir")
				run(t, "pack", path, "--require", spec.role, "-o", file)
				report := run(t, "inspect-release", file, "--json")
				var manifest struct{ External []string }
				if err := json.Unmarshal([]byte(report), &manifest); err != nil || len(manifest.External) != 1 {
					t.Fatalf("missing dependency: %v %.512s", err, report)
				}
				requireText(t, manifest.External[0], spec.dependency)
				output := filepath.Join(t.TempDir(), "Launch.exe")
				requireText(t, reject(t, "bundle", file, "-o", output, "--allow-unsigned"), spec.dependency)
				if _, err := os.Stat(output); !os.IsNotExist(err) {
					t.Fatal("failed bundle published output")
				}
			})
		}
		file := filepath.Join(t.TempDir(), "Pure.hir")
		run(t, "pack", source(t, "⎕ std.io.console.Print std.net.quic.EncodeInteger 42\n"), "-o", file)
		requireText(t, run(t, "inspect-release", file, "--json"), `"external":[]`)
	})
}
