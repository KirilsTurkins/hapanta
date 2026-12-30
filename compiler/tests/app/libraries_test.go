package app

import (
	"bytes"
	"crypto/sha256"
	"debug/pe"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"testing"
)

type libraryPin struct {
	Name, Release, SHA256, Version, Directory string
	Direct, Downloaded                        bool
	Exposes, Dependencies                     []string
}

type workspaceDiagnostic struct {
	Message, File             string
	Line, Column, UTF16Column int
}

type libraryReport struct {
	Schema, Bytes                      int
	OK, Changed                        bool
	File, Name, SHA256, Version, Error string
	Libraries                          []libraryPin
	Tasks                              []struct {
		Name, Description, Action string
		Packages                  []string
		RequiresAllowRun          bool
	}
	Packages []struct {
		Name, Entry, Tests, Directory string
		Needs                         map[string]string
		Root                          bool
		Modules                       []struct {
			Name, SHA256 string
			Public       bool
			Bytes        int
		}
	}
	Diagnostic *workspaceDiagnostic
}

func workspaceReport(t *testing.T, args ...string) libraryReport {
	t.Helper()
	data := run(t, append(args, "--json")...)
	var report libraryReport
	if err := json.Unmarshal([]byte(data), &report); err != nil || !report.OK || report.Schema != 1 {
		t.Fatalf("expected a workspace report, got %q (%v)", data, err)
	}
	return report
}

func (p libraryPin) record(locked bool) string {
	value := fmt.Sprintf(`⟨name: %q, release: %q`, p.Name, p.Release)
	if locked {
		value += fmt.Sprintf(`, sha256: %q`, p.SHA256)
	}
	return value + "⟩"
}

func releasePin(t *testing.T, source, version, output string) (libraryPin, []byte) {
	t.Helper()
	data := run(t, "build", source, "--library", version, "-o", output, "--json")
	var report struct {
		Schema, Bytes, Packages     int
		OK                          bool
		Name, Version, SHA256, File string
	}
	if err := json.Unmarshal([]byte(data), &report); err != nil || !report.OK || report.Schema != 1 || report.Version != version || report.Packages == 0 {
		t.Fatalf("bad library report %q (%v)", data, err)
	}
	body := read(t, output)
	hash := sha256.Sum256(body)
	if report.Bytes != len(body) || report.SHA256 != hex.EncodeToString(hash[:]) || filepath.FromSlash(report.File) != output {
		t.Fatal("library digest, size or output differs", report)
	}
	url := fmt.Sprintf("https://github.com/%s/releases/download/v%s/%s", report.Name, version, filepath.Base(output))
	return libraryPin{Name: report.Name, Version: version, Release: url, SHA256: report.SHA256}, body
}

// A checked-out lock and content-addressed artifacts simulate a fresh,
// disconnected checkout. The production compiler must restore every source
// from those verified bytes. GitHub transport has separate protocol tests.
func cacheLibrary(t *testing.T, dir string, pin libraryPin, data []byte) string {
	t.Helper()
	directory := filepath.Join(dir, ".hapanta", "libraries", pin.SHA256)
	if err := os.MkdirAll(directory, 0700); err != nil {
		t.Fatal(err)
	}
	return save(t, filepath.Join(directory, "library.hlib"), string(data))
}
func lockLibraries(t *testing.T, dir string, pins ...libraryPin) string {
	t.Helper()
	var records []string
	for _, p := range pins {
		records = append(records, p.record(true))
	}
	return save(t, filepath.Join(dir, "workspace.lock"), "⟨format: 1, libraries: ["+strings.Join(records, " ⋄ ")+"]⟩\n")
}

func TestWorkspaceLibraries(t *testing.T) {
	producer := sourceDirectory(t)
	helper := directory(t, producer, "private")
	api := directory(t, producer, "openapi")
	save(t, filepath.Join(producer, "workspace.hap"), `⟨members: "openapi"‿"private"⟩`)
	save(t, filepath.Join(helper, "package.hap"), `⟨name: "acme/numbers", exposes: ["math"]⟩`)
	save(t, filepath.Join(helper, "math.hap"), "Double x ⇐ 2 × x\n")
	save(t, filepath.Join(api, "package.hap"), `⟨name: "acme/openapi", needs: ⟨calc: "acme/numbers"⟩, exposes: ["client"], tests: "tests"⟩`)
	save(t, filepath.Join(api, "client.hap"), "Compute x ⇐ calc.math.Double here.hidden.Increment x\n")
	save(t, filepath.Join(api, "hidden.hap"), "Increment x ⇐ x + 1\n")
	save(t, filepath.Join(api, "tests.hap"), "\"test canary\" ⊨\n    42 ≡ here.client.Compute 20\n")
	save(t, filepath.Join(api, "unused.hap"), "Secret ← \"unused file canary\"\n")
	save(t, filepath.Join(api, "settings.txt"), "secrets canary\n")
	check := run(t, "check", producer)
	requireText(t, check, "acme/openapi", "acme/numbers")
	run(t, "check", api)
	requireText(t, run(t, "test", api), "1 passed")
	raw := workspaceReport(t, "workspace", api)
	if len(raw.Packages) != 2 || raw.Packages[1].Needs["calc"] != "acme/numbers" || raw.Packages[1].Tests != "tests" || len(raw.Libraries) != 0 {
		t.Fatal(raw)
	}
	run(t, "fetch", api, "--offline", "--locked")
	if _, err := os.Stat(filepath.Join(producer, "workspace.lock")); !os.IsNotExist(err) {
		t.Fatal("local workspace wrote a lock")
	}

	output := filepath.Join(sourceDirectory(t), "openapi.hlib")
	pin, data := releasePin(t, api, "1.5", output)
	requireText(t, string(data), "acme/openapi", "acme/numbers", "Increment")
	inventory := workspaceReport(t, "inspect-library", output)
	if inventory.Name != pin.Name || inventory.SHA256 != pin.SHA256 || inventory.Version != "1.5" ||
		inventory.Bytes != len(data) || len(inventory.Libraries) != 0 || len(inventory.Packages) != 2 {
		t.Fatal("wrong artifact inventory", inventory)
	}
	bundled, public := inventory.Packages[0], inventory.Packages[1]
	if bundled.Root || len(bundled.Modules) != 1 || bundled.Modules[0].Public || !public.Root ||
		public.Needs["calc"] != bundled.Name || len(public.Modules) != 2 ||
		!public.Modules[0].Public || public.Modules[1].Public || public.Modules[1].Name != "hidden" {
		t.Fatal("private module exposure", inventory)
	}
	for _, m := range public.Modules {
		original := read(t, filepath.Join(api, m.Name+".hap"))
		hash := sha256.Sum256(original)
		if m.Bytes != len(original) || m.SHA256 != hex.EncodeToString(hash[:]) {
			t.Fatal("incorrect source digest", m)
		}
	}
	listing := run(t, "inspect-library", output)
	requireText(t, listing, "acme/openapi/client.hap", "private  acme/numbers/math.hap", "private  acme/openapi/hidden.hap", pin.SHA256)
	excludeText(t, listing, "unused.hap", "tests.hap", "Increment x")
	truncated := save(t, filepath.Join(sourceDirectory(t), "partial.hlib"), string(data[:len(data)-1]))
	requireText(t, reject(t, "inspect-library", truncated), "artifact")
	excludeText(t, string(data), producer, "unused file canary", "test canary", "secrets canary")
	requireText(t, reject(t, "build", api, "--library", "1.5", "-o", output), "--force")
	run(t, "build", api, "--library", "1.5", "-o", output, "--force")
	if !bytes.Equal(data, read(t, output)) {
		t.Fatal("library is not deterministic")
	}

	dir := sourceDirectory(t)
	spec := save(t, filepath.Join(dir, "workspace.hap"), "⟨libraries: ["+pin.record(false)+"]⟩")
	pkg := save(t, filepath.Join(dir, "package.hap"), `⟨name: "shop/client", needs: ⟨api: "acme/openapi"⟩⟩`)
	program := "⎕ std.io.console.Print api.client.Compute 20\n"
	main := save(t, filepath.Join(dir, "main.hap"), program)
	direct := workspaceReport(t, "workspace", dir)
	if len(direct.Libraries) != 1 || direct.Libraries[0].Version != "1.5" {
		t.Fatal(direct)
	}
	requireText(t, reject(t, "check", main), "workspace.lock", "hapanta fetch")
	missing := readReport(t, run(t, "inspect", spec))
	if len(missing.Diagnostics) == 0 || !slices.Contains(missing.Dependencies, filepath.ToSlash(filepath.Join(dir, "workspace.lock"))) {
		t.Fatal("missing lock is not tracked by inspection", missing.Diagnostics, missing.Dependencies)
	}
	bad := command{exit: 1, silentExit: true, isolated: true, dir: dir}.execute(t, tool(t), "fetch", "--locked", "--json")
	var failure libraryReport
	if err := json.Unmarshal(bad.stdout, &failure); err != nil || failure.Schema != 1 || failure.OK || len(bad.stderr) != 0 {
		t.Fatalf("invalid restore diagnostic %s / %s (%v)", bad.stdout, bad.stderr, err)
	}
	requireText(t, failure.Error, "workspace.lock", "hapanta fetch")
	lock := lockLibraries(t, dir, pin)
	locked := read(t, lock)
	requireText(t, reject(t, "fetch", dir, "--locked", "--offline"), "offline cache miss")
	archive := cacheLibrary(t, dir, pin, data)
	result := workspaceReport(t, "fetch", dir, "--locked", "--offline")
	if result.Changed || len(result.Libraries) != 1 || result.Libraries[0].SHA256 != pin.SHA256 || result.Libraries[0].Downloaded || !result.Libraries[0].Direct {
		t.Fatal(result)
	}
	source := filepath.Join(result.Libraries[0].Directory, "client.hap")
	run(t, "check", main)
	checkLines(t, run(t, "run", main), []string{"42"})
	workspaceDoc := readReport(t, run(t, "inspect", spec))
	if len(workspaceDoc.Diagnostics) != 0 {
		t.Fatal(workspaceDoc.Diagnostics)
	}
	report := readReport(t, run(t, "inspect", main))
	for _, path := range []string{lock, source, archive, spec} {
		if !slices.Contains(report.Dependencies, filepath.ToSlash(path)) {
			t.Fatalf("missing dependency %s in %q", path, report.Dependencies)
		}
	}
	if len(report.Diagnostics) != 0 {
		t.Fatal(report.Diagnostics)
	}
	incomplete := save(t, filepath.Join(dir, "editing.hap"), "Next ← api.client.\n")
	requireText(t, run(t, "inspect", incomplete), "api.client.Compute")
	// Opening a dependency directly in the IDE must use the active lock.
	// An unrelated nested manifest cannot turn it into a local project.
	cached := filepath.Dir(source)
	shadow := save(t, filepath.Join(cached, "workspace.hap"), "⟨members: []⟩")
	run(t, "check", source)
	if m := readReport(t, run(t, "inspect", filepath.Join(cached, "package.hap"))); len(m.Diagnostics) != 0 {
		t.Fatal("cached manifest should validate through the lock", m.Diagnostics)
	}
	cachedReport := readReport(t, run(t, "inspect", source))
	if len(cachedReport.Diagnostics) != 0 || !slices.Contains(cachedReport.Dependencies, filepath.ToSlash(lock)) {
		t.Fatal("cached file lost its workspace lock", cachedReport.Diagnostics, cachedReport.Dependencies)
	}
	manifest := filepath.Join(cached, "package.hap")
	if err := os.Remove(manifest); err != nil {
		t.Fatal(err)
	}
	requireText(t, reject(t, "check", source), "hapanta fetch")
	missingView := readReport(t, run(t, "inspect", main))
	if len(missingView.Diagnostics) == 0 || !slices.Contains(missingView.Dependencies, filepath.ToSlash(manifest)) {
		t.Fatal("missing cached manifest was not tracked", missingView.Diagnostics, missingView.Dependencies)
	}
	if err := os.Remove(shadow); err != nil {
		t.Fatal(err)
	}
	run(t, "fetch", dir, "--locked", "--offline")
	run(t, "check", source)
	requireText(t, reject(t, "check", save(t, main, "Use ← api.hidden.Increment\n")), "private")
	save(t, pkg, `⟨name: "shop/client", needs: ⟨leak: "acme/numbers"⟩⟩`)
	requireText(t, reject(t, "check", save(t, main, "Use ← leak.math.Double\n")), "missing from workspace")
	save(t, pkg, `⟨name: "shop/client", needs: ⟨api: "acme/openapi"⟩⟩`)
	save(t, main, program)
	save(t, source, "Compute x ⇐ 0\n")
	requireText(t, reject(t, "check", main), "modified cached library")
	tampered := run(t, "inspect", incomplete)
	requireText(t, tampered, "modified cached library")
	excludeText(t, tampered, "api.client.Compute")
	run(t, "fetch", dir, "--offline", "--locked")
	checkLines(t, run(t, "run", main), []string{"42"})
	save(t, archive, "bad bytes")
	requireText(t, reject(t, "check", main), "SHA-256")
	requireText(t, reject(t, "fetch", dir, "--locked", "--offline"), "SHA-256")
	cacheLibrary(t, dir, pin, data)
	save(t, spec, "⟨libraries: ["+strings.Replace(pin.record(false), "v1.5/", "v1.5.0/", 1)+"]⟩")
	requireText(t, reject(t, "check", main), "out of date")
	requireText(t, reject(t, "fetch", dir, "--locked"), "out of date")
	if !bytes.Equal(locked, read(t, lock)) {
		t.Fatal("stale fetch changed workspace.lock")
	}
	save(t, spec, "⟨libraries: ["+pin.record(true)+"]⟩")
	file := filepath.Join(sourceDirectory(t), "consumer.hir")
	run(t, "pack", main, "-o", file)
	details := run(t, "inspect-release", file, "--json")
	requireText(t, details, `"module":"acme/openapi/client","version":"1.5"`, `"module":"shop/client/main","digest"`)
	excludeText(t, string(read(t, file)), dir, "unused file canary", pin.Release)
	if err := os.Remove(archive); err != nil {
		t.Fatal(err)
	}
	checkLines(t, run(t, "run", file, "--allow-unsigned"), []string{"42"})
	cacheLibrary(t, dir, pin, data)

	// Publish a second library against the locked first one. A consuming
	// app gets its closure, but no direct access to undeclared dependencies.
	save(t, pkg, `⟨name: "shop/orders", needs: ⟨api: "acme/openapi"⟩, exposes: ["orders"]⟩`)
	save(t, filepath.Join(dir, "orders.hap"), "Invoice x ⇐ api.client.Compute x\n")
	ordersFile := filepath.Join(sourceDirectory(t), "orders.hlib")
	orders, second := releasePin(t, dir, "2.0.4", ordersFile)
	stored := workspaceReport(t, "inspect-library", ordersFile)
	if len(stored.Libraries) != 1 || stored.Libraries[0].Release != pin.Release || stored.Libraries[0].SHA256 != pin.SHA256 {
		t.Fatal("missing external pin in inventory", stored)
	}
	requireText(t, string(second), pin.Release, pin.SHA256)
	excludeText(t, string(second), "Increment x")
	app := sourceDirectory(t)
	save(t, filepath.Join(app, "workspace.hap"), "⟨libraries: ["+orders.record(false)+"]⟩")
	consumer := save(t, filepath.Join(app, "package.hap"), `⟨name: "shop/report", needs: ⟨shop: "shop/orders"⟩⟩`)
	path := save(t, filepath.Join(app, "main.hap"), "⎕ std.io.console.Print shop.orders.Invoice 20\n")
	cacheLibrary(t, app, pin, data)
	cacheLibrary(t, app, orders, second)
	lockLibraries(t, app, orders)
	requireText(t, reject(t, "fetch", app, "--locked", "--offline"), "acme/openapi")
	lockLibraries(t, app, pin, orders)
	graph := workspaceReport(t, "fetch", app, "--locked", "--offline")
	if len(graph.Libraries) != 2 || graph.Libraries[0].Direct || !graph.Libraries[1].Direct ||
		!slices.Equal(graph.Libraries[0].Exposes, []string{"client"}) || len(graph.Libraries[0].Dependencies) != 0 ||
		!slices.Equal(graph.Libraries[1].Dependencies, []string{pin.Name}) {
		t.Fatal(graph)
	}
	checkLines(t, run(t, "run", path), []string{"42"})
	save(t, consumer, `⟨name: "shop/report", needs: ⟨api: "acme/openapi"⟩⟩`)
	requireText(t, reject(t, "check", save(t, path, program)), "missing from workspace")
}

// All files named workspace.hap in the source tree must be real manifests.
// Run the CLI from each file and check every alias, including dormant edges.
func TestRepositoryWorkspaces(t *testing.T) {
	root := installed(t).root
	for _, area := range []string{"common", "compiler", "library", "tools"} {
		count := 0
		err := filepath.WalkDir(filepath.Join(root, area), func(path string, d os.DirEntry, err error) error {
			if err != nil {
				return err
			}
			if d.IsDir() {
				if d.Name() == ".hapanta" {
					return filepath.SkipDir
				}
				return nil
			}
			if d.Name() != "workspace.hap" {
				return nil
			}
			count++
			dir := filepath.Dir(path)
			t.Run(relativeFile(t, root, dir), func(t *testing.T) {
				report := workspaceReport(t, "workspace", path)
				checkRepositoryTasks(t, dir, report)
				names := map[string]bool{}
				for _, lib := range report.Libraries {
					names[lib.Name] = true
				}
				for _, p := range report.Packages {
					if names[p.Name] || p.Name == "" {
						t.Fatalf("ambiguous package %q in %s", p.Name, path)
					}
					names[p.Name] = true
					file := filepath.Join(p.Directory, "package.hap")
					if _, err := os.Stat(file); err != nil {
						t.Fatal(err)
					}
				}
				for _, p := range report.Packages {
					for alias, dep := range p.Needs {
						if !names[dep] {
							t.Errorf("%s needs %q through %s but no provider is declared", p.Name, dep, alias)
						}
					}
				}
			})
			return nil
		})
		if err != nil {
			t.Fatal(err)
		}
		if count == 0 {
			t.Errorf("no workspace manifests under %s", area)
		}
	}
}

// Exercise the tasks shipped in the checkout without executing project tools.
// The compiler accepts arbitrary task names in users' own workspaces.
func checkRepositoryTasks(t *testing.T, dir string, report libraryReport) {
	t.Helper()
	for _, task := range report.Tasks {
		t.Run(task.Name, func(t *testing.T) {
			if task.Name == "reference" || task.Name == "test-all" {
				t.Error("the repository test runner owns the release and dev profiles")
			}
			if strings.TrimSpace(task.Description) == "" {
				t.Error("missing task description for hapanta build --list")
			}
			plan := workspaceBuild(t, dir, true, "build", "--target", task.Name, "--plan")
			if !plan.Plan || len(plan.Steps) == 0 {
				t.Fatal("empty workspace plan", plan)
			}
			runs := slices.ContainsFunc(plan.Steps, func(step workspaceStep) bool { return step.Action == "run" })
			if runs != task.RequiresAllowRun {
				t.Fatal("execution permission differs from the plan", task, plan)
			}
			for _, name := range task.Packages {
				if !slices.ContainsFunc(plan.Steps, func(step workspaceStep) bool {
					return step.Package == name && step.Action == task.Action
				}) {
					t.Errorf("missing %s step for %s", task.Action, name)
				}
			}
		})
	}
}

func TestWorkspaceCommands(t *testing.T) {
	dir := sourceDirectory(t)
	apps := directory(t, dir, "apps")
	workspace := save(t, filepath.Join(dir, "workspace.hap"), `⟨members: "shared"‿"apps/left"‿"apps/right"⟩`)
	shared := directory(t, dir, "shared")
	pkg := save(t, filepath.Join(shared, "package.hap"), `⟨name: "shop/rates", exposes: ["rate"]⟩`)
	save(t, filepath.Join(shared, "rate.hap"), "Double n ⇐ n + n\n")
	save(t, filepath.Join(shared, "tests.hap"), "\"default test module\" ⊨\n    42 ≡ here.rate.Double 21\n")
	for i, name := range []string{"left", "right"} {
		app := directory(t, apps, name)
		save(t, filepath.Join(app, "package.hap"), fmt.Sprintf(`⟨name: "shop/%s", entry: "main.Main", needs: ⟨calc: "shop/rates"⟩⟩`, name))
		save(t, filepath.Join(app, "main.hap"), fmt.Sprintf("⎕ Main env ⇐\n    _ ← ⎕ std.io.console.Print calc.rate.Double %d\n    0\n", 21+i))
	}
	report := workspaceReport(t, "workspace", workspace)
	if len(report.Packages) != 3 || report.Packages[0].Entry != "main.Main" || report.Packages[1].Entry != "" {
		t.Fatal(report)
	}
	requireText(t, run(t, "check", dir, "--no-opt"), "shop/rates", "shop/left", "shop/right")
	requireText(t, run(t, "test", workspace), "shop/rates", "1 passed")
	requireText(t, run(t, "build", dir), "Checked library shop/rates", "shop/left", "shop/right")
	checkApps := func() {
		t.Helper()
		for i, name := range []string{"left", "right"} {
			path := filepath.Join(dir, ".hapanta", "build", "apps", name, executableName("main"))
			out := command{dir: dir, isolated: true}.execute(t, path)
			checkLines(t, strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), []string{fmt.Sprint(42 + 2*i)})
		}
	}
	checkApps()
	requireText(t, run(t, "build", workspace), "3 up-to-date")
	run(t, "build", workspace, "--force")
	checkApps()
	save(t, pkg, `⟨name: "shop/rates", exposes: ["rate"], needs: ⟨no: "missing/rates"⟩⟩`)
	requireText(t, reject(t, "check", workspace), "missing/rates")
	requireText(t, reject(t, "fetch", dir, "--offline"), "missing/rates")
	save(t, pkg, `⟨name: "shop/rates", exposes: ["rate"], tests: "absent"⟩`)
	requireText(t, reject(t, "test", workspace), "missing project entry or test module")
	save(t, filepath.Join(apps, "workspace.hap"), "⟨members: \"left\"‿\"right\"⟩")
	requireText(t, reject(t, "workspace", dir), "nested workspace")
	requireText(t, reject(t, "check", filepath.Join(apps, "left")), "missing from workspace")
}

// The same application must reach the native backend unchanged when its
// local dependency is replaced by a release. The support desk exercises
// private packages, nested members, resources and host capabilities. No
// server is started and the test never contacts a network.
func TestLibraryCodeGeneration(t *testing.T) {
	env := installed(t)
	suite := filepath.Join(env.root, "tools", "benchmarker", "suites", "giga", "hapanta")
	local := filepath.Join(suite, "src", "desk")
	pin, body := releasePin(t, filepath.Join(local, "api"), "1.5", filepath.Join(env.work, "api.hlib"))
	client := directory(t, env.work, "consumer")
	copySourceTree(t, filepath.Join(local, "app"), filepath.Join(client, "app"))
	save(t, filepath.Join(client, "workspace.hap"), `⟨members: ["app"], libraries: [`+pin.record(false)+"]⟩")
	lockLibraries(t, client, pin)
	cacheLibrary(t, client, pin, body)
	run(t, "fetch", client, "--offline", "--locked")
	resource := "settings=" + filepath.Join(suite, "resources", "application.properties")
	compile := func(t *testing.T, name, workspace string, release bool) ([]byte, []byte) {
		t.Helper()
		_, object := nativeOutputNames(filepath.Join(env.work, name))
		entry := filepath.Join(workspace, "app", "main.hap")
		flags := []string{"--grant", "sink=stderr", "--grant", "network=listen:127.0.0.1:0;bytes=1073741824;ms=3600000", "--object", object}
		if release {
			file := filepath.Join(env.work, name+".hir")
			env.compiler(t, "pack", entry, "-o", file, "--id", "desk", "--require", "sink", "--require", "network", "--resource", resource)
			entry = file
			flags = append(flags, "--allow-unsigned")
		} else {
			flags = append(flags, "--resource", resource)
		}
		exe := env.build(t, entry, name, flags...)
		return read(t, object), read(t, exe)
	}
	t.Run("development", func(t *testing.T) {
		// Fault messages use source locations in development builds. A
		// different cache path changes constants and linked addresses.
		// Compare instructions and fixups before applying relocations.
		first, _ := compile(t, "local", local, false)
		second, _ := compile(t, "restored", client, false)
		compareLibraryCode(t, first, second, true)
	})
	t.Run("release", func(t *testing.T) {
		obj, exe := compile(t, "local-release", local, true)
		restored, native := compile(t, "restored-release", client, true)
		if runtime.GOOS == "windows" {
			compareLibraryProducts(t, obj, restored, exe, native)
			return
		}
		compareLibraryCode(t, obj, restored, true)
		compareLibraryCode(t, exe, native, false)
	})
}

// HIR strips source paths. Each independent finalization issues a fresh
// Windows machine receipt. Compare every other byte in both products,
// including their headers, linked instructions, literals and target flags.
func compareLibraryProducts(t *testing.T, obj, restored, exe, native []byte) {
	t.Helper()
	parse := func(data []byte) *pe.File {
		t.Helper()
		file, err := pe.NewFile(bytes.NewReader(data))
		if err != nil {
			t.Fatal(err)
		}
		return file
	}
	file := parse(obj)
	profile := -1
	for _, symbol := range file.Symbols {
		if symbol.Name == "hapanta_local_profile" {
			profile = int(symbol.Value)
		}
	}
	const header = 44
	match := func(file *pe.File, section string, first, second []byte) {
		t.Helper()
		data := file.Section(section)
		if data == nil || profile < 0 || profile+header > int(data.Size) {
			t.Fatalf("no local profile in %s", section)
		}
		pos := int(data.Offset) + profile
		if pos+header > len(first) || string(first[pos:pos+4]) != "HAP7" {
			t.Fatalf("bad local profile in %s", section)
		}
		length := int(binary.LittleEndian.Uint32(first[pos+16 : pos+20]))
		if length == 0 || profile+header+length > int(data.Size) {
			t.Fatalf("unexpected receipt length in %s", section)
		}
		start := pos + header
		end := start + length
		if len(first) != len(second) || end > len(first) || !bytes.Equal(first[:start], second[:start]) || !bytes.Equal(first[end:], second[end:]) {
			t.Fatalf("%s differs outside the installation receipt", section)
		}
		t.Logf("%s product agrees outside receipt (%d total bytes)", section, len(first))
	}
	match(file, ".rdata", obj, restored)
	match(parse(exe), ".hdata", exe, native)
}

func TestWorkspaceValidation(t *testing.T) {
	dir := sourceDirectory(t)
	lib := save(t, filepath.Join(dir, "package.hap"), `⟨name: "acme/api", exposes: ["api"]⟩`)
	src := save(t, filepath.Join(dir, "api.hap"), "Double n ⇐ n + n\n")
	for _, literal := range []string{"1", "1.5+", "01.5", "1.*", "1.5.0.1", "1.5..", "1.5-3.5", "1.05", "1.5.01", "latest", "4294967296.1"} {
		requireText(t, reject(t, "build", dir, "--library", literal, "-o", filepath.Join(dir, "test.hlib")), "exact library version")
	}
	for _, tc := range []struct{ field, reason string }{
		{`version: "1.5"`, "unknown package field version"},
		{"edition: 1", "unknown package field edition"},
		{`needs: ⟨svc: ⟨name: "acme/api", from: 1‿0‿0, until: 3‿0‿0⟩⟩`, "Version ranges"},
		{`needs: ⟨api: ⟨name: "acme/api", version: "1.5"⟩⟩`, "workspace.hap"},
		{`needs: ⟨std: "acme/api"⟩`, "reserved dependency"},
		{`libraries: []`, "unknown package field"},
		{`entry: "run"`, "module and .Main"},
		{`entry: "../run.Main"`, "module and .Main"},
		{`tests: "tests.hap"`, "module name"},
	} {
		save(t, lib, `⟨name: "acme/api", `+tc.field+`⟩`)
		requireText(t, reject(t, "check", src), tc.reason)
		requireText(t, run(t, "inspect", lib), tc.reason)
	}
	save(t, lib, `⟨name: "acme/api", exposes: ["api" ⋄ "missing"]⟩`)
	dest := filepath.Join(dir, "broken.hlib")
	requireText(t, reject(t, "build", dir, "--library", "1.5", "-o", dest), "missing or redirected")
	for _, tc := range []struct{ code, reason string }{
		{"Double x ⇐ here.unknown.Value x\n", "missing module"},
		{"Double x ← x + x\n", "shared declaration"},
		{"Double x ⇐ x + x\nDouble 3\n", "unexpected top-level expression"},
	} {
		save(t, filepath.Join(dir, "missing.hap"), tc.code)
		requireText(t, reject(t, "build", dir, "--library", "1.5", "-o", dest), tc.reason)
		requireText(t, reject(t, "check", dir), tc.reason)
	}
	if _, err := os.Stat(dest); !os.IsNotExist(err) {
		t.Fatal("invalid library produced output")
	}
	save(t, lib, `⟨name: "acme/app"⟩`)
	workspace := filepath.Join(dir, "workspace.hap")
	good := "https://github.com/acme/api/releases/download/v1.5/api.hlib"
	for _, tc := range []struct{ from, to string }{
		{"https:", "http:"}, {"github.com", "github.com.invalid"}, {"github.com", "github.com@localhost"},
		{"acme/api", "acme/.."}, {"releases/download", "releases/latest/download"}, {"v1.5", "latest"},
		{"v1.5", "v1.5..3.5"}, {"v1.5", "v1.*"}, {"v1.5", "v1.5%2F.."}, {"v1.5", "1‿5‿0"},
		{"api.hlib", "api.zip"}, {"api.hlib", "api.hlib?token=bad"}, {"api.hlib", "../api.hlib"},
	} {
		value := libraryPin{Name: "acme/api", Release: strings.Replace(good, tc.from, tc.to, 1)}
		save(t, workspace, "⟨libraries: ["+value.record(false)+"]⟩")
		requireText(t, reject(t, "fetch", dir, "--offline"), "exact GitHub release")
	}
	save(t, workspace, "⟨libraries: ["+(libraryPin{Name: "acme/api", Release: good}).record(false)+"]⟩")
	requireText(t, reject(t, "fetch", dir, "--offline", "--github-auth"), "cannot be combined")
	// Override any inherited value. Both inputs must fail before a request is sent.
	for _, token := range []string{"", "sentinel value\r\ninjected: no"} {
		bad := command{exit: 1, silentExit: true, isolated: true, dir: dir,
			env: []string{"HAPANTA_GITHUB_TOKEN=" + token}}.execute(t, tool(t), "fetch", "--github-auth", "--json")
		var result libraryReport
		if err := json.Unmarshal(bad.stdout, &result); err != nil || result.OK || len(bad.stderr) != 0 {
			t.Fatalf("invalid authenticated restore diagnostic %s (%v)", bad.stdout, err)
		}
		requireText(t, result.Error, "HAPANTA_GITHUB_TOKEN")
		excludeText(t, string(bad.stdout), "sentinel", "injected")
	}
	if _, err := os.Stat(filepath.Join(dir, "workspace.lock")); !os.IsNotExist(err) {
		t.Fatal("authentication failure wrote a lock")
	}
	value := libraryPin{Name: "acme/api", Release: good, SHA256: "ABC"}
	save(t, workspace, fmt.Sprintf("⟨libraries: [⟨name: %q, release: %q,\n    sha256: %q⟩]⟩", value.Name, value.Release, value.SHA256))
	requireText(t, reject(t, "workspace", dir), "workspace.hap:2:13", "SHA-256")
	save(t, workspace, "⟨libraries: ["+value.record(false)+" ⋄ "+strings.Replace(value.record(false), "v1.5/", "v3.5/", 1)+"]⟩")
	requireText(t, reject(t, "fetch", dir, "--offline"), "duplicate library")
	save(t, workspace, "⟨libraries: ["+value.record(false)+"]⟩")
	save(t, lib, `⟨name: "acme/api"⟩`)
	requireText(t, reject(t, "fetch", dir, "--offline"), "conflicts with a workspace package")
	requireText(t, run(t, "inspect", workspace), "conflicts with a workspace package")
	save(t, lib, `⟨name: "acme/app"⟩`)
	save(t, workspace, `⟨members: [".hapanta"]⟩`)
	requireText(t, reject(t, "workspace", dir), "reserved .hapanta")
	save(t, workspace, `⟨members: [], edition: 1⟩`)
	requireText(t, reject(t, "workspace", dir), "unknown workspace field edition")
	save(t, lib, `⟨name: "acme/app", entry: "main.Main"⟩`)
	save(t, filepath.Join(dir, "main.hap"), "⎕ Main _ ⇐ 0\n")
	requireText(t, reject(t, "check", dir), "unknown workspace field edition")
	// The non-BMP character takes one column in source and two in an LSP edit.
	save(t, workspace, "⍝ manifest\n⟨members: [\"lab🦉\"], mystery: \"x\"⟩\n")
	bad := command{exit: 1, silentExit: true, isolated: true, dir: dir}.execute(t, tool(t), "workspace", "--json")
	var failure libraryReport
	if err := json.Unmarshal(bad.stdout, &failure); err != nil || failure.OK || failure.Diagnostic == nil || len(bad.stderr) != 0 {
		t.Fatalf("missing machine-readable manifest error %s (%v)", bad.stdout, err)
	}
	d := failure.Diagnostic
	if filepath.FromSlash(d.File) != workspace || d.Line != 1 || d.Column != 29 || d.UTF16Column != 30 || !strings.Contains(d.Message, "unknown workspace field") {
		t.Fatalf("wrong zero-based diagnostic %+v", d)
	}
}
