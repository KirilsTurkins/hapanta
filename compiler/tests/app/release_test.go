package app

import (
	"bytes"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"testing"
)

// Run the first application in the distribution guide from a directory
// outside the checkout. Only the Hapanta block comes from the guide.
func testReleaseWalkthrough(t *testing.T) {
	env := installed(t)
	guide := filepath.Join(env.root, "docs", "implementation", "distribution.md")
	save(t, filepath.Join(env.work, "main.hap"), guideProgram(t, guide, "⎕ Main env"))
	publish := command{dir: env.work, isolated: true}
	invoke := func(args ...string) string {
		t.Helper()
		return strings.TrimSpace(string(publish.execute(t, tool(t), args...).stdout))
	}
	invoke("pack", "main.hap", "-o", "Welcome.hir", "--require", "argv", "--app-version", "1.0.0", "--source-map", "Welcome.private.json")
	requireText(t, invoke("inspect-release", "Welcome.hir"), "Welcome", "1.0.0")
	invoke("check", "Welcome.hir", "--allow-unsigned")
	if got := invoke("run", "Welcome.hir", "--allow-unsigned", "--grant", "argv", "--", "Ada"); got != "Ada" {
		t.Fatalf("direct release output %q", got)
	}
	invoke("bundle", "Welcome.hir", "-o", "Welcome.exe", "--allow-unsigned")
	destination := t.TempDir()
	launcher := save(t, filepath.Join(destination, "Welcome.exe"), string(read(t, filepath.Join(env.work, "Welcome.exe"))))
	local := command{dir: destination, isolated: true, env: []string{"LOCALAPPDATA=" + destination}}
	out := local.execute(t, launcher, "--hapanta", "inspect", "--quiet", "--allow-unsigned")
	var inspection struct{ Description struct{ ID, Version string } }
	if err := json.Unmarshal(out.stdout, &inspection); err != nil || inspection.Description.ID != "Welcome" || inspection.Description.Version != "1.0.0" {
		t.Fatalf("launcher inspection: %v %.500s", err, out.stdout)
	}
	for i, arg := range []string{"Ada", "Grace"} {
		args := []string{"--hapanta", "run", "--quiet", "--allow-unsigned"}
		if i == 0 {
			args = append(args, "--grant", "argv")
		}
		result := local.execute(t, launcher, append(args, "--", arg)...)
		if got := strings.TrimSpace(string(result.stdout)); got != arg {
			t.Fatalf("launch %d output %q", i, got)
		}
	}
	local.execute(t, launcher, "--hapanta", "uninstall", "--quiet", "--allow-unsigned")
}

func TestRelease(t *testing.T) {
	revision := strings.TrimSpace(string(read(t, filepath.Join(installed(t).root, "VERSION.txt"))))
	t.Run("walkthrough", testReleaseWalkthrough)
	t.Run("publisher", func(t *testing.T) {
		// The publishing computer does not need an execution receipt,
		// developer libraries, linker or CPU profile for this application.
		temp := t.TempDir()
		exe := save(t, filepath.Join(temp, "hapanta.exe"), string(read(t, tool(t))))
		file := filepath.Join(temp, "demo.hir")
		src := save(t, filepath.Join(temp, "original.hap"), "Twice value ← value + value\nTwice 21\n")
		c := command{isolated: true, dir: temp}
		c.execute(t, exe, "pack", src, "-o", file)
		c.execute(t, exe, "check", file, "--allow-unsigned")
		c.execute(t, exe, "explain", file, "--allow-unsigned")
		// A consumer can provision and link this exact release with
		// only the full executable and its one pinned support profile.
		if err := os.Remove(src); err != nil {
			t.Fatal(err)
		}
		save(t, filepath.Join(temp, "hapanta-core.hps"), string(read(t, filepath.Join(filepath.Dir(tool(t)), "hapanta-core.hps"))))
		c.execute(t, exe, "build", file, "--allow-unsigned", "-o", filepath.Join(temp, "demo.exe"))
		if _, err := os.Stat(filepath.Join(temp, "hapanta.local")); !os.IsNotExist(err) {
			t.Fatal("unexpected external machine receipt")
		}
	})
	t.Run("publisher-inputs", func(t *testing.T) {
		dir := t.TempDir()
		save(t, filepath.Join(dir, "package.hap"), `⟨name: "local/test", exposes: [], needs: ⟨⟩, entry: "main.Main"⟩`)
		src := save(t, filepath.Join(dir, "main.hap"), "⎕ Main env ⇐ ⟨status: 0, help: env.argv[0]⟩\n")
		development := save(t, filepath.Join(dir, "workspace.hap"), `⟨members: [], development: ⟨grants: ["argv"], localSetting: "secretDevelopmentSetting"⟩⟩`)
		file := filepath.Join(dir, "Program.hir")
		run(t, "pack", dir, "-o", file, "--project-roles")
		data := read(t, file)
		excludeText(t, string(data), "secretDevelopmentSetting", dir)
		requireText(t, reject(t, "run", file, "--allow-unsigned"), "missing required release role argv")
		requireText(t, run(t, "run", file, "--allow-unsigned", "--grant", "argv", "--", "user value"), "user value")
		if err := os.WriteFile(development, []byte("Invalid developer profile"), 0600); err != nil {
			t.Fatal(err)
		}
		run(t, "pack", dir, "-o", file, "--force", "--require", "argv")
		if !bytes.Equal(data, read(t, file)) {
			t.Fatal("developer profile influenced explicit release")
		}
		input := save(t, filepath.Join(dir, "config.json"), "{}")
		for _, args := range [][]string{
			{"--notice", input, "--source-map", input},
			{"--resource", "config=" + input, "--source-map", input},
			{"--resource", "config=" + file},
		} {
			requireText(t, reject(t, append([]string{"pack", src, "-o", file, "--force"}, args...)...), "output conflicts with an input")
		}
		reject(t, "pack", dir, "-o", file, "--force", "--project-roles", "--project-roles")
		reject(t, "pack", dir, "-o", file, "--force", "--force")
		if !bytes.Equal(data, read(t, file)) || string(read(t, input)) != "{}" {
			t.Fatal("rejected publication modified an input")
		}
	})
	t.Run("projection", func(t *testing.T) {
		location := directory(t, t.TempDir(), "canaryPhysicalLocation")
		const body = `⍝ privateCommentCanary
SecretAlgorithm privateInput ←
    copiedSecret ← privateInput + 1
    copiedSecret
"privateTestCanary" ⊨ 42 ≡ SecretAlgorithm 41
⎕ std.io.console.Print ⟨answer: SecretAlgorithm (ℤ std.math.number.Parse "41").number, message: "publicTextCanary"⟩
`
		root := save(t, filepath.Join(location, "privateFilename.hap"), body)
		file := filepath.Join(t.TempDir(), "Test.hir")
		private := filepath.Join(location, "private.json")
		run(t, "pack", root, "-o", file, "--source-map", private)
		data := read(t, file)
		visible := []string{"publicTextCanary", "answer"}
		hidden := []string{"privateCommentCanary", "privateTestCanary", "privateInput", "SecretAlgorithm",
			"copiedSecret", "privateFilename", "canaryPhysicalLocation"}
		requireText(t, string(data), visible...)
		excludeText(t, string(data), hidden...)
		var manifest struct {
			Format, Language        int
			Producer, Version       string
			Id, Identity, Publisher string
			Modules                 []struct{ Module, Digest string }
		}
		if err := json.Unmarshal([]byte(run(t, "inspect-release", file, "--json")), &manifest); err != nil {
			t.Fatal(err)
		}
		if len(data) < 20 || strconv.Itoa(manifest.Language) != revision ||
			int(binary.LittleEndian.Uint32(data[16:20])) != manifest.Language ||
			manifest.Producer != "Hapanta "+revision || manifest.Version != "1" {
			t.Fatalf("inconsistent HIR language or application identity: %+v", manifest)
		}
		if manifest.Format != 2 || manifest.Id != "Test" || len(manifest.Identity) != 64 || manifest.Publisher != "" || len(manifest.Modules) < 2 {
			t.Fatalf("unexpected release %v", manifest)
		}
		requireText(t, string(read(t, private)), manifest.Identity, "privateFilename.hap", "privateInput", "copiedSecret")
		moved := source(t, strings.NewReplacer("privateInput", "one", "SecretAlgorithm", "Calculate",
			"copiedSecret", "two", "privateTestCanary", "a different test").Replace(body))
		other := filepath.Join(t.TempDir(), "Test.hir")
		run(t, "pack", moved, "-o", other)
		if !bytes.Equal(data, read(t, other)) {
			t.Fatal("renaming private names or changing directory changed release")
		}
		requireText(t, reject(t, "build", file), "--allow-unsigned")
		reject(t, "pack", root, "-o", file, "--force", "--grant", "files=rw:.")
		reject(t, "pack", root, "-o", file, "--force", "--sign-cert", "bad")
		reject(t, "build", file, "--allow-unsigned", "--debug")
		reject(t, "build", file, "--allow-unsigned", "--tests")
		reject(t, "build", file, "--allow-unsigned", "--resource", "x="+private)
		reject(t, "kernels", file, "--allow-unsigned", "-o", filepath.Join(location, "bad.obj"))
		if !bytes.Equal(data, read(t, file)) {
			t.Fatal("failed publication changed the original file")
		}
		obj := filepath.Join(location, "App.obj")
		app := filepath.Join(location, "App.exe")
		if err := os.Remove(root); err != nil {
			t.Fatal(err)
		}
		run(t, "build", file, "--allow-unsigned", "--object", obj, "-o", app)
		for _, path := range []string{app, obj} {
			generated := string(read(t, path))
			excludeText(t, generated, hidden...)
			requireText(t, generated, "publicTextCanary")
		}
		output := execute(t, false, app)
		requireText(t, output, "publicTextCanary", "42")
		excludeText(t, output, hidden...)
		for _, mode := range []string{"--no-opt", "--scalar", "--sse2", "--max256"} {
			requireText(t, run(t, "explain", file, "--allow-unsigned", mode), "Local machine only")
		}
	})
	t.Run("admission", func(t *testing.T) {
		dir := t.TempDir()
		table := save(t, filepath.Join(dir, "binary"), "\x00A\xff\x00\x7f")
		empty := save(t, filepath.Join(dir, "empty"), "")
		root := source(t, `⎕ Main env ⇐
    env.resources.binary ≢ 0u8‿65u8‿255u8‿0u8‿127u8 : ⟨status: 1, diagnostic: "binary changed"⟩
    env.resources.empty ≢ b"" : ⟨status: 2, diagnostic: "empty changed"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
		file := filepath.Join(dir, "Data.hir")
		run(t, "pack", root, "-o", file, "--require", "argv", "--optional", "timer",
			"--resource", "binary="+table, "--resource", "empty="+empty)
		for _, path := range []string{table, empty, root} {
			if err := os.Remove(path); err != nil {
				t.Fatal(err)
			}
		}
		requireText(t, reject(t, "run", file, "--allow-unsigned"), "missing required release role argv")
		requireText(t, reject(t, "run", file, "--allow-unsigned", "--grant", "argv", "--grant", "files=rw:."), "undeclared release role files")
		for _, extra := range [][]string{nil, {"--grant", "timer"}} {
			args := append([]string{"run", file, "--allow-unsigned", "--grant", "argv"}, extra...)
			requireText(t, run(t, append(args, "--", "round trip")...), "round trip")
		}
		data := read(t, file)
		for _, pos := range []int{0, 8, 16, 24, 32, 36, 49, 128, len(data) / 2, len(data) - 1} {
			data[pos] ^= 0x40
			save(t, file, string(data))
			diagnostic := reject(t, "check", file, "--allow-unsigned")
			if pos == 16 {
				requireText(t, diagnostic, "repack with Hapanta "+revision)
			}
			data[pos] ^= 0x40
		}
	})
	t.Run("kernel-fault", func(t *testing.T) {
		src := source(t, `Double privateValue∷i32 ← privateValue + privateValue
xs ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print Double xs
`)
		dir := t.TempDir()
		path := filepath.Join(dir, "Fault.hir")
		siteMap := filepath.Join(dir, "Fault.json")
		run(t, "pack", src, "-o", path, "--source-map", siteMap)
		var private struct {
			Sites []struct {
				ID, Line int
				File     string
			}
		}
		if err := json.Unmarshal(read(t, siteMap), &private); err != nil {
			t.Fatal(err)
		}
		// Windows can spell the temporary directory with an 8.3 alias.
		// Compare file identities while the source still exists.
		input, err := os.Stat(src)
		if err != nil {
			t.Fatal(err)
		}
		equation := make(map[string]bool)
		for _, s := range private.Sites {
			if s.Line == 1 {
				if file, err := os.Stat(s.File); err == nil && os.SameFile(input, file) {
					equation[strconv.Itoa(s.ID)] = true
				}
			}
		}
		if len(equation) == 0 {
			t.Fatal("source map contains no sites for the first line of the input")
		}
		if err := os.Remove(src); err != nil {
			t.Fatal(err)
		}
		for index, options := range [][]string{nil, {"--max256"}, {"--sse2"}, {"--scalar"}} {
			exe := filepath.Join(dir, fmt.Sprintf("case%d.exe", index))
			run(t, append([]string{"build", path, "--allow-unsigned", "-o", exe}, options...)...)
			for _, pos := range []int{0, 7, 16, 19} {
				in := strings.Repeat("0 ", pos) + "2147483647 " + strings.Repeat("0 ", 20-pos) + "\n"
				diagnostic := string((command{failure: true, stdin: []byte(in)}).execute(t, exe).stderr)
				requireText(t, diagnostic, "site-", fmt.Sprintf("overflow at index %d", pos))
				excludeText(t, diagnostic, "privateValue", "v$", "V$", ".hap", src)
				site := regexp.MustCompile(`site-([0-9]+)`).FindStringSubmatch(diagnostic)
				if len(site) != 2 {
					t.Fatal(diagnostic)
				}
				if !equation[site[1]] {
					t.Fatalf("fault did not map back to the equation: %v", diagnostic)
				}
			}
		}
	})
	t.Run("contracts", func(t *testing.T) {
		dir := t.TempDir()
		stats := save(t, filepath.Join(dir, "stats.hap"), "Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]\nTotals a∷ℤ[row:m,col:n] ⇐ +/@col a\n")
		root := save(t, filepath.Join(dir, "main.hap"), `Report flagged ←
    flagged : here.stats.Totals [1‿2 ⋄ 3‿4]@[row,item]
    0‿0
⎕ std.io.console.Print Report false
`)
		file := filepath.Join(dir, "Report.hir")
		requireText(t, reject(t, "pack", root, "-o", file), "missing axis col", "stats.hap", "main.hap")
		save(t, root, `Report spec ←
    spec.enabled : here.stats.Totals spec.table
    0‿0
⎕ Main env ⇐
    table ← env.argv @ [1‿2 ⋄ 3‿4]
    _ ← ⎕ std.io.console.Print Report ⟨enabled: env.argv[0] ≡ "row", table: table⟩
    0
`)
		run(t, "pack", root, "--require", "argv", "-o", file)
		for _, name := range []string{root, stats} {
			if err := os.Remove(name); err != nil {
				t.Fatal(err)
			}
		}
		app := filepath.Join(dir, "Report.exe")
		run(t, "build", file, "--allow-unsigned", "--grant", "argv", "-o", app)
		requireText(t, execute(t, false, app, "skip", "item"), "[0 0]")
		requireText(t, execute(t, false, app, "row", "col"), "[3 7]")
		fault := execute(t, true, app, "row", "item")
		requireText(t, fault, "missing axis col", "site-")
		excludeText(t, fault, ".hap", dir, "Report flagged")
	})
}
