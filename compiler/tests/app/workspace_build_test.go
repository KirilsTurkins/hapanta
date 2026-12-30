package app

import (
	"bytes"
	"encoding/json"
	"fmt"
	"os"
	"path/filepath"
	"reflect"
	"slices"
	"strings"
	"testing"
	"time"
	"unicode/utf8"
)

type workspaceStep struct {
	ID, ExitCode                                                 int
	Needs                                                        []int
	Args, Tasks, Grants                                          []string
	Directory                                                    string
	Package, Action, Profile, Status, Reason, Output, Log, Error string
	RequiresAllowRun                                             bool
	Diagnostic                                                   *workspaceDiagnostic
}

type buildReport struct {
	Schema, Jobs     int
	OK, Plan         bool
	Error, Workspace string
	Steps            []workspaceStep
	Counts           map[string]int
	Targets          []string
}

func workspaceBuild(t *testing.T, cwd string, success bool, args ...string) buildReport {
	t.Helper()
	c := command{dir: cwd, failure: !success, silentExit: !success, isolated: true}
	out := c.execute(t, tool(t), append(args, "--json")...)
	if !utf8.Valid(out.stdout) {
		t.Fatalf("%q returned invalid UTF-8", args)
	}
	var report buildReport
	if err := json.Unmarshal(out.stdout, &report); err != nil || report.Schema != 1 || report.OK != success || len(out.stderr) != 0 {
		t.Fatalf("%q returned %s, stderr %s (%v)", args, out.stdout, out.stderr, err)
	}
	for i, step := range report.Steps {
		if step.ID != i+1 {
			t.Fatalf("out-of-order step %+v", step)
		}
		for _, dependency := range step.Needs {
			if dependency < 1 || dependency >= step.ID {
				t.Fatalf("forward or invalid prerequisite %+v", step)
			}
		}
	}
	return report
}

func (r buildReport) step(t *testing.T, action, name, status string) workspaceStep {
	t.Helper()
	for _, step := range r.Steps {
		if step.Package == name && step.Action == action {
			if step.Status != status {
				t.Fatalf("%s %s expected %s, got %+v", action, name, status, step)
			}
			return step
		}
	}
	t.Fatalf("missing %s %s in %+v", action, name, r)
	return workspaceStep{}
}

const buildMembers = `members: ["left" ⋄ "right" ⋄ "shared" ⋄ "other"]`

func buildFixture(t *testing.T) string {
	t.Helper()
	root := directory(t, t.TempDir(), "multi package λ")
	save(t, filepath.Join(root, "workspace.hap"), "⟨"+buildMembers+"⟩")
	shared := directory(t, root, "shared")
	save(t, filepath.Join(shared, "package.hap"), `⟨name: "demo/shared", exposes: ["rate"]⟩`)
	save(t, filepath.Join(shared, "rate.hap"), "Double n ⇐ n + n\n")
	save(t, filepath.Join(shared, "tests.hap"), "\"shared math\" ⊨\n    42 ≡ here.rate.Double 21\n")
	for _, name := range []string{"left", "right"} {
		dir := directory(t, root, name)
		save(t, filepath.Join(dir, "package.hap"), fmt.Sprintf(`⟨name: "demo/%s", entry: "main.Main", needs: ⟨calc: "demo/shared"⟩⟩`, name))
		save(t, filepath.Join(dir, "main.hap"), "⎕ Main env ⇐\n    _ ← ⎕ std.io.console.Print calc.rate.Double 21\n    0\n")
	}
	other := directory(t, root, "other")
	save(t, filepath.Join(other, "package.hap"), `⟨name: "demo/other", entry: "main.Main", resources: ⟨label: "text file"⟩⟩`)
	save(t, filepath.Join(other, "text file"), "first")
	save(t, filepath.Join(other, "main.hap"), "⎕ Main env ⇐ ⟨status: 0, help: text ⊥ env.resources.label⟩\n")
	return root
}

func absent(t *testing.T, path string) {
	t.Helper()
	if _, err := os.Lstat(path); !os.IsNotExist(err) {
		t.Fatalf("expected no %s, got %v", path, err)
	}
}

func TestWorkspacePlanning(t *testing.T) {
	requireText(t, run(t, "build", "--help"), "--package", "--target", "--jobs", "--allow-run")
	requireText(t, run(t, "clean", "--help"), "modified files")
	root := buildFixture(t)
	cwd := directory(t, filepath.Join(root, "left"), "subdirectory")
	manifest := filepath.Join(root, "workspace.hap")
	args := []string{"build", "--package", "demo/left", "--plan"}
	plan := workspaceBuild(t, cwd, true, args...)
	if !plan.Plan || len(plan.Steps) != 2 || !strings.HasSuffix(plan.Workspace, "workspace.hap") {
		t.Fatal(plan)
	}
	lib := plan.step(t, "build", "demo/shared", "planned")
	app := plan.step(t, "build", "demo/left", "planned")
	if !slices.Equal(app.Needs, []int{lib.ID}) || !strings.HasSuffix(filepath.FromSlash(app.Output), filepath.Join("build", "left", executableName("main"))) {
		t.Fatal(plan)
	}
	if next := workspaceBuild(t, cwd, true, args...); !reflect.DeepEqual(plan, next) {
		t.Fatalf("plan changed between reads %+v %+v", plan, next)
	}
	all := workspaceBuild(t, cwd, true, "check", "--package", "demo/shared", "--dependents", "--plan", "--jobs", "auto")
	if len(all.Steps) != 3 || all.Jobs < 1 || all.Jobs > 4 || all.Jobs != plan.Jobs {
		t.Fatal(all)
	}
	for _, name := range []string{"demo/left", "demo/right"} {
		all.step(t, "check", name, "planned")
	}
	one := workspaceBuild(t, cwd, true, "build", "--package", "demo/left", "--dependents", "--plan")
	if len(one.Steps) != 2 {
		t.Fatal("a shared dependency pulled in its other consumers", one)
	}
	for _, tc := range []struct{ flag, value, reason string }{
		{"--jobs", "0", "1 to 64"}, {"--jobs", "3x", "1 to 64"}, {"--jobs", "65", "1 to 64"},
		{"--target", "absent", "unknown workspace target"},
		{"--profile", "../escape", "unknown build profile"},
		{"--package", "demo/unknown", "unknown workspace package"},
	} {
		result := workspaceBuild(t, cwd, false, "build", tc.flag, tc.value)
		requireText(t, result.Error, tc.reason)
	}
	requireText(t, reject(t, "build", manifest, "--dependents"), "requires --package")
	requireText(t, reject(t, "build", manifest, "--target"), "expected a value")
	requireText(t, reject(t, "test", manifest, "--force"), "unsupported workspace option")
	save(t, manifest, "⟨"+buildMembers+`, tasks: [
    ⟨name: "fast", action: "build", profile: "dev"⟩ ⋄
    ⟨name: "fixed", action: "check", packages: ["demo/left"]⟩
]⟩`)
	selected := workspaceBuild(t, cwd, true, "build", "--target", "fast", "--package", "demo/left", "--plan")
	if len(selected.Steps) != 2 || selected.Steps[1].Profile != "dev" {
		t.Fatal(selected)
	}
	requireText(t, workspaceBuild(t, cwd, false, "build", "--target", "fixed", "--package", "demo/right", "--plan").Error, "declares its own packages")
	for _, tc := range []struct{ extra, reason string }{
		{`tasks: [⟨name: "a", depends: ["b"]⟩ ⋄ ⟨name: "b", depends: ["a"]⟩]`, "a -> b -> a"},
		{`tasks: [⟨name: "a", depends: ["lost"]⟩]`, "unknown task lost"},
		{`tasks: [⟨name: "build", action: "check"⟩]`, "reserved workspace task"},
		{`tasks: [⟨name: "a", action: "shell"⟩]`, "unknown workspace task action"},
		{`tasks: [⟨name: "a", action: "check", description: "line\nbreak"⟩]`, "single line"},
		{`tasks: [⟨name: "a", action: "check", packages: ["demo/missing"]⟩]`, "unknown workspace task package"},
		{`tasks: [⟨name: "a", action: "check", profile: "absent"⟩]`, "unknown build profile"},
		{`tasks: [⟨name: "a", action: "run", packages: ["demo/shared"]⟩]`, "application entry"},
		{`tasks: [⟨name: "a", action: "pack", id: "CON", version: "1.0", packages: ["demo/left"]⟩]`, "application id"},
		{`tasks: [⟨name: "a", action: "library", version: "latest", packages: ["demo/shared"]⟩]`, "exact version"},
		{`profiles: [⟨name: "../escape"⟩]`, "expected a name"},
		{`profiles: [⟨name: "ci", cpu: "huge"⟩]`, "profile cpu"},
	} {
		save(t, manifest, "⟨"+buildMembers+", "+tc.extra+"⟩")
		result := workspaceBuild(t, cwd, false, "build", "--plan")
		requireText(t, result.Error, tc.reason)
		requireText(t, reject(t, "workspace", manifest), tc.reason)
	}
	// A starter root is also a package. Plain directory commands retain
	// their existing behavior, while workspace options select all members.
	save(t, manifest, "⟨"+buildMembers+"⟩")
	save(t, filepath.Join(root, "package.hap"), `⟨name: "demo/root", entry: "demo.Main"⟩`)
	save(t, filepath.Join(root, "demo.hap"), "⎕ Main env ⇐ 0\n")
	if direct := run(t, "check", root); !strings.Contains(direct, "demo.hap") || strings.Contains(direct, "demo/shared") {
		t.Fatal(direct)
	}
	requireText(t, run(t, "build", root, "--list"), "verify", "Profiles")
	fromRoot := workspaceBuild(t, root, true, "build", ".", "--plan")
	if len(fromRoot.Steps) != 5 {
		t.Fatal(fromRoot)
	}
	fromRoot.step(t, "build", "demo/root", "planned")
	absent(t, filepath.Join(root, ".hapanta"))
}

func TestWorkspaceIncremental(t *testing.T) {
	root := buildFixture(t)
	first := workspaceBuild(t, root, true, "build", "--jobs", "4")
	left := first.step(t, "build", "demo/left", "done").Output
	right := first.step(t, "build", "demo/right", "done").Output
	other := first.step(t, "build", "demo/other", "done").Output
	for _, path := range []string{left, right} {
		requireText(t, execute(t, false, path), "42")
	}
	requireText(t, execute(t, false, other), "first")
	// Force recognizably old timestamps. A no-op build must keep them, even
	// when there is a new, unreachable source in the dependency directory.
	old := time.Unix(1600000000, 0)
	stamp := func(path string) {
		t.Helper()
		if err := os.Chtimes(path, old, old); err != nil {
			t.Fatal(err)
		}
	}
	stamp(left)
	stamp(right)
	stamp(other)
	save(t, filepath.Join(root, "shared", "unused.hap"), "invalid unused file!")
	second := workspaceBuild(t, root, true, "build", "--jobs", "3")
	if second.Counts["up-to-date"] != 4 {
		t.Fatal(second)
	}
	for _, path := range []string{left, right, other} {
		if info, err := os.Stat(path); err != nil || !info.ModTime().Equal(old) {
			t.Fatalf("replaced unchanged %s: %v %v", path, info, err)
		}
	}
	// The contents change while both length and modification time stay fixed.
	math := filepath.Join(root, "shared", "rate.hap")
	stamp(math)
	save(t, math, "Double n ⇐ n - n\n")
	stamp(math)
	next := workspaceBuild(t, root, true, "build", "--plan")
	for _, name := range []string{"demo/left", "demo/right"} {
		requireText(t, next.step(t, "build", name, "planned").Reason, "sources changed")
	}
	next.step(t, "build", "demo/other", "up-to-date")
	requireText(t, execute(t, false, left), "42")
	third := workspaceBuild(t, root, true, "build", "--jobs", "3")
	third.step(t, "build", "demo/other", "up-to-date")
	for _, path := range []string{left, right} {
		requireText(t, execute(t, false, path), "0")
	}
	label := filepath.Join(root, "other", "text file")
	save(t, label, "again")
	stamp(label)
	resources := workspaceBuild(t, root, true, "build", "--package", "demo/other")
	requireText(t, resources.step(t, "build", "demo/other", "done").Reason, "resources changed")
	requireText(t, execute(t, false, other), "again")
	changed := workspaceBuild(t, root, true, "build", "--package", "demo/other", "--no-opt")
	requireText(t, changed.step(t, "build", "demo/other", "done").Reason, "settings changed")
	dev := workspaceBuild(t, root, true, "build", "--package", "demo/other", "--profile", "dev")
	development := dev.step(t, "build", "demo/other", "done").Output
	if development == other {
		t.Fatal("profile outputs overlap")
	}
	// External edits and arbitrary files are never silently overwritten.
	save(t, right, "belongs to someone else")
	conflict := workspaceBuild(t, root, false, "build", "--package", "demo/right")
	requireText(t, conflict.step(t, "build", "demo/right", "failed").Error, "exists", "--force")
	unowned := save(t, filepath.Join(filepath.Dir(left), "unmanaged"), "keep")
	cleanPlan := workspaceBuild(t, root, true, "clean", "--plan")
	cleanPlan.step(t, "clean", "demo/right", "preserved")
	cleanPlan.step(t, "clean", "demo/left", "planned")
	requireText(t, execute(t, false, left), "0")
	cleaned := workspaceBuild(t, root, true, "clean")
	cleaned.step(t, "clean", "demo/right", "preserved")
	absent(t, left)
	absent(t, left+".hap-build")
	absent(t, other)
	requireText(t, string(read(t, unowned)), "keep")
	requireText(t, string(read(t, right)), "someone else")
	requireText(t, execute(t, false, development), "again")
	workspaceBuild(t, root, true, "clean", "--profile", "dev")
	absent(t, development)
	save(t, left, "foreign")
	requireText(t, workspaceBuild(t, root, false, "build").Error, "exists", "--force")
	requireText(t, string(read(t, left)), "foreign")
	workspaceBuild(t, root, true, "build", "--force", "--jobs", "2")
	requireText(t, execute(t, false, left), "0")
	requireText(t, execute(t, false, right), "0")
}

func TestWorkspaceRecipes(t *testing.T) {
	root := buildFixture(t)
	manifest := save(t, filepath.Join(root, "workspace.hap"), "⟨"+buildMembers+`,
    profiles: [⟨name: "ci", base: "dev", cpu: "scalar"⟩],
    tasks: [
        ⟨name: "units", action: "test", packages: ["demo/shared"], description: "Run shared tests."⟩ ⋄
        ⟨name: "app", action: "build", profile: "ci", packages: ["demo/left"], depends: ["units"]⟩ ⋄
        ⟨name: "sdk", action: "library", packages: ["demo/shared"], version: "1.5", depends: ["units"]⟩ ⋄
        ⟨name: "portable", action: "pack", packages: ["demo/left"], id: "demo.left", version: "1.0.1", depends: ["units"]⟩ ⋄
        ⟨name: "ship", depends: ["app" ⋄ "sdk" ⋄ "portable"], description: "Build all artifacts."⟩
    ]⟩`)
	requireText(t, run(t, "build", manifest, "--list"), "units", "ship", "ci", "verify", "demo.left", "1.0.1", "Run shared tests.", "Build all artifacts.", "unoptimized")
	for _, report := range []string{run(t, "workspace", manifest, "--json"), run(t, "build", manifest, "--list", "--json")} {
		requireText(t, report, `"name":"ship"`, `"cpu":"scalar"`, `"description":"Build all artifacts."`, `"description":"Run shared tests."`)
	}
	plan := workspaceBuild(t, root, true, "build", "--target", "ship", "--target", "sdk", "--plan")
	if len(plan.Steps) != 5 || plan.Steps[0].Action != "test" {
		t.Fatalf("diamond did not coalesce %+v", plan)
	}
	absent(t, filepath.Join(root, ".hapanta"))
	result := workspaceBuild(t, root, true, "build", "--target", "ship", "--jobs", "3")
	test := result.step(t, "test", "demo/shared", "done")
	requireText(t, test.Log, "1 passed")
	native := result.step(t, "build", "demo/left", "done")
	if native.Profile != "ci" || !strings.Contains(native.Output, "build-ci") {
		t.Fatal(native)
	}
	requireText(t, execute(t, false, native.Output), "42")
	archive := result.step(t, "library", "demo/shared", "done").Output
	inspection := workspaceReport(t, "inspect-library", archive)
	if inspection.Name != "demo/shared" || inspection.Version != "1.5" {
		t.Fatal(inspection)
	}
	manual := filepath.Join(root, "manual.hlib")
	run(t, "build", filepath.Join(root, "shared"), "--library", "1.5", "-o", manual)
	if !bytes.Equal(read(t, archive), read(t, manual)) {
		t.Fatal("library differs from the direct publisher")
	}
	packed := result.step(t, "pack", "demo/left", "done").Output
	requireText(t, run(t, "inspect-release", packed, "--json"), "demo.left", "1.0.1")
	requireText(t, run(t, "run", packed, "--allow-unsigned"), "42")
	direct := filepath.Join(root, "manual.hir")
	run(t, "pack", filepath.Join(root, "left"), "--project-roles", "--id", "demo.left", "--app-version", "1.0.1", "-o", direct)
	if !bytes.Equal(read(t, packed), read(t, direct)) {
		t.Fatal("release differs from the direct publisher")
	}
	warm := workspaceBuild(t, root, true, "build", "--target", "ship", "--jobs", "2")
	warm.step(t, "test", "demo/shared", "done")
	if warm.Counts["up-to-date"] != 4 {
		t.Fatal(warm)
	}
	verify := workspaceBuild(t, root, true, "verify", "--package", "demo/right", "--jobs", "2")
	verify.step(t, "check", "demo/right", "done")
	verify.step(t, "test", "demo/shared", "done")
	verify.step(t, "build", "demo/right", "done")
	// A declared run task is the only extension point. Arguments must never
	// be shell-expanded or confused with compiler options.
	save(t, filepath.Join(root, "left", "main.hap"), "⎕ Main env ⇐ ⟨status: 0, help: env.argv[0]⟩\n")
	save(t, manifest, "⟨"+buildMembers+`,
    development: [⟨member: "left", grants: ["argv"]⟩],
    tasks: [⟨name: "tool", action: "run", packages: ["demo/left"], args: ["--force $(echo unsafe) & value"]⟩]⟩`)
	args := []string{"build", "--target", "tool"}
	requireText(t, workspaceBuild(t, root, false, args...).Error, "--allow-run")
	tool := workspaceBuild(t, root, true, append(args, "--plan")...).step(t, "run", "demo/left", "planned")
	if !tool.RequiresAllowRun || len(tool.Args) != 1 {
		t.Fatal(tool)
	}
	runTool := workspaceBuild(t, root, true, append(args, "--allow-run")...).step(t, "run", "demo/left", "done")
	requireText(t, runTool.Log, tool.Args[0])

	// Force truncation within a three-byte scalar. The worker must keep
	// draining the pipe, and the complete report must remain valid UTF-8.
	save(t, filepath.Join(root, "left", "main.hap"), "⎕ Main env ⇐\n    _ ← ⎕ std.io.console.Print 400000 std.text.Repeat \"€\"\n    0\n")
	large := workspaceBuild(t, root, true, append(args, "--allow-run")...).step(t, "run", "demo/left", "done")
	if len(large.Log) < 1<<20 || len(large.Log) > (1<<20)+4096 || !strings.Contains(large.Log, "[output truncated after 1 MiB]") {
		t.Fatalf("unexpected task log length or missing truncation notice, %d bytes", len(large.Log))
	}
}

func TestWorkspaceRunBindings(t *testing.T) {
	root := buildFixture(t)
	save(t, filepath.Join(root, "workspace.hap"), "⟨"+buildMembers+`,
    tasks: [
        ⟨name: "before", action: "run", packages: ["demo/right"]⟩ ⋄
        ⟨name: "ui", action: "run", packages: ["demo/left"], args: ["ui"], depends: ["before"]⟩ ⋄
        ⟨name: "all", depends: ["ui"]⟩
    ]⟩`)
	save(t, filepath.Join(root, "right", "main.hap"), "⎕ Main _ ⇐ 0\n")
	save(t, filepath.Join(root, "left", "main.hap"), "⎕ Main env ⇐ ⟨status: 0, help: \"|\" std.text.Join env.argv⟩\n")
	inputs := []string{"--grant", "argv", "--grant", "files=read:.", "--", "a b", "--json"}
	for _, target := range [][]string{{"all"}, {"build"}, {"ui", "--target", "before"}} {
		args := append([]string{"build", "--plan", "--target"}, target...)
		requireText(t, workspaceBuild(t, root, false, append(args, "--grant", "argv")...).Error, "one explicit run target")
	}
	for _, mode := range []string{"--plan", "--allow-run"} {
		args := append([]string{"build", "--target", "ui", mode, "--json"}, inputs...)
		out := command{dir: root}.execute(t, tool(t), args...)
		var report buildReport
		if err := json.Unmarshal(out.stdout, &report); err != nil || !report.OK || len(report.Steps) != 2 {
			t.Fatalf("run target failed: %v %s", err, out.stdout)
		}
		before, selected := report.Steps[0], report.Steps[1]
		if len(before.Args)+len(before.Grants) != 0 || !slices.Equal(selected.Args, []string{"ui", "a b", "--json"}) ||
			!slices.Equal(selected.Grants, []string{"argv", "files"}) {
			t.Fatalf("unexpected run bindings %+v", report.Steps)
		}
		if mode == "--allow-run" {
			requireText(t, selected.Log, "ui|a b|--json")
		}
	}
}

func TestWorkspaceInputs(t *testing.T) {
	root := buildFixture(t)
	entry := filepath.Join(root, "left", "main.hap")
	previous := read(t, entry)
	private := save(t, filepath.Join(root, "left", "private.hap"), "Value n ⇐ n + n\n")
	save(t, entry, strings.Replace(string(previous), "calc.rate.Double", "here.private.Value", 1))
	args := []string{"build", "--package", "demo/left"}
	product := workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "done").Output
	requireText(t, execute(t, false, product), "42")
	save(t, private, "Value n ⇐ n - n\n")
	workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "done")
	requireText(t, execute(t, false, product), "0")
	save(t, entry, string(previous))
	workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "done")
	if err := os.Remove(private); err != nil {
		t.Fatal(err)
	}
	// Removed imports must not leak from the prior receipt into its successor.
	workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "up-to-date")
	requireText(t, execute(t, false, product), "42")
	// The package now gets its module from a release. Every warm build must
	// still verify the archive, the lock and the actual installed source.
	unrelated := []string{"build", "--package", "demo/other"}
	workspaceBuild(t, root, true, unrelated...).step(t, "build", "demo/other", "done")
	pin, body := releasePin(t, filepath.Join(root, "shared"), "1.0", filepath.Join(root, "shared.hlib"))
	save(t, filepath.Join(root, "workspace.hap"), `⟨members: ["left" ⋄ "other"], libraries: [`+pin.record(false)+`]⟩`)
	lock := lockLibraries(t, root, pin)
	archive := cacheLibrary(t, root, pin, body)
	fetched := workspaceReport(t, "fetch", root, "--offline", "--locked")
	if len(fetched.Libraries) != 1 {
		t.Fatal(fetched)
	}
	loose := filepath.Join(fetched.Libraries[0].Directory, "rate.hap")
	workspaceBuild(t, root, true, unrelated...).step(t, "build", "demo/other", "up-to-date")
	workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "done")
	workspaceBuild(t, root, true, args...).step(t, "build", "demo/left", "up-to-date")
	save(t, loose, "Double n ⇐ n - n\n")
	requireText(t, workspaceBuild(t, root, false, args...).step(t, "build", "demo/left", "failed").Error, "modified cached library")
	run(t, "fetch", root, "--offline", "--locked")
	save(t, archive, "not the locked archive")
	requireText(t, workspaceBuild(t, root, false, args...).Error, "SHA-256")
	save(t, archive, string(body))
	originalLock := read(t, lock)
	save(t, lock, "not a manifest\n")
	workspaceBuild(t, root, false, args...)
	save(t, lock, string(originalLock))
	workspaceBuild(t, root, true, "clean")
	if !bytes.Equal(read(t, lock), originalLock) || !bytes.Equal(read(t, archive), body) {
		t.Fatal("clean changed a dependency")
	}
	absent(t, product)
}

func TestWorkspaceGenerator(t *testing.T) {
	root := t.TempDir()
	generator := directory(t, root, "generator")
	app := directory(t, root, "app")
	manifest := save(t, filepath.Join(root, "workspace.hap"), `⟨members: ["generator" ⋄ "app"],
    development: [⟨member: "generator", grants: ["files"], files: "replace:."⟩],
    tasks: [
        ⟨name: "generate", action: "run", packages: ["demo/gen"]⟩ ⋄
        ⟨name: "assemble", action: "build", packages: ["demo/app"], depends: ["generate"]⟩
    ]⟩`)
	save(t, filepath.Join(generator, "package.hap"), `⟨name: "demo/gen", entry: "make.Main"⟩`)
	save(t, filepath.Join(app, "package.hap"), `⟨name: "demo/app", entry: "main.Main"⟩`)
	save(t, filepath.Join(app, "main.hap"), "⎕ Main env ⇐\n    _ ← ⎕ std.io.console.Print here.generated.Value 21\n    0\n")
	src := filepath.Join(generator, "make.hap")
	buildTool := func(file, content string) {
		t.Helper()
		save(t, src, fmt.Sprintf(`⎕ Main env ⇐
    ⟨replaced: _⟩ ↞ ⎕ env.files std.io.fs.ReplaceText ⟨path: %q, text: %q⟩
    0
`, file, content))
	}
	generated := filepath.Join(app, "generated.hap")
	buildTool("app/generated.hap", "Value n ⇐ n + n\n")
	args := []string{"build", "--target", "assemble", "--jobs", "2"}
	request := append(slices.Clone(args), "--allow-run")
	plan := workspaceBuild(t, app, true, append(args, "--plan")...)
	generation := plan.step(t, "run", "demo/gen", "planned")
	// A sandbox can permit opening the workspace but deny enumerating its ancestors.
	// Compare directory identities so a symlink in the host's temporary path is harmless.
	expected, err := os.Stat(root)
	if err != nil {
		t.Fatal(err)
	}
	dir := filepath.FromSlash(generation.Directory)
	actual, err := os.Stat(dir)
	if err != nil {
		t.Fatal(err)
	}
	if !slices.Equal(generation.Grants, []string{"files=replace:."}) ||
		!filepath.IsAbs(dir) || filepath.Clean(dir) != dir || !os.SameFile(expected, actual) {
		t.Fatalf("plan omitted a generator capability or its working directory: %+v", generation)
	}
	var catalog struct {
		Targets []struct {
			Name             string
			RequiresAllowRun bool
		}
	}
	if err := json.Unmarshal([]byte(run(t, "build", manifest, "--list", "--json")), &catalog); err != nil {
		t.Fatal(err)
	}
	var gated []string
	for _, task := range catalog.Targets {
		if task.RequiresAllowRun {
			gated = append(gated, task.Name)
		}
	}
	if !slices.Equal(gated, []string{"assemble", "generate"}) {
		t.Fatal("run permission must be visible on a task and all its consumers", gated)
	}
	plan.step(t, "build", "demo/app", "planned")
	requireText(t, workspaceBuild(t, app, false, args...).Error, "--allow-run")
	absent(t, generated)
	absent(t, filepath.Join(root, ".hapanta"))
	first := workspaceBuild(t, app, true, request...)
	output := first.step(t, "build", "demo/app", "done").Output
	requireText(t, execute(t, false, output), "42")
	again := workspaceBuild(t, app, true, request...)
	again.step(t, "run", "demo/gen", "done")
	again.step(t, "build", "demo/app", "up-to-date")
	buildTool("app/generated.hap", "Value n ⇐ n - n\n")
	workspaceBuild(t, app, true, request...).step(t, "build", "demo/app", "done")
	requireText(t, execute(t, false, output), "0")
	// A changed recipe is never interpreted as an authorization to run
	// a different task or substitute different capabilities.
	buildTool("workspace.hap", "⟨members: []⟩\n")
	changed := workspaceBuild(t, app, false, request...)
	requireText(t, changed.step(t, "run", "demo/gen", "failed").Error, "workspace changed")
	changed.step(t, "build", "demo/app", "skipped")
	requireText(t, string(read(t, manifest)), "members: []")
}

func TestWorkspaceFailures(t *testing.T) {
	root := buildFixture(t)
	dir := filepath.Join(root, "shared")
	save(t, filepath.Join(dir, "rate.hap"), "Double n ← n + n\n")
	failed := workspaceBuild(t, root, false, "build", "--keep-going", "--jobs", "3")
	requireText(t, failed.step(t, "build", "demo/shared", "failed").Error, "shared declaration")
	for _, name := range []string{"demo/left", "demo/right"} {
		skipped := failed.step(t, "build", name, "skipped")
		absent(t, skipped.Output)
		requireText(t, skipped.Reason, "prerequisite failed")
	}
	failed.step(t, "build", "demo/other", "done")
	// A shared stage gate must be transparent to plans, progress numbering
	// and failure reporting. In this workflow even the independent output
	// has to wait for all leaf checks.
	manifest := save(t, filepath.Join(root, "workspace.hap"), "⟨"+buildMembers+`,
    tasks: [⟨name: "checked", action: "build", depends: ["check"]⟩]⟩`)
	checked := []string{"build", "--target", "checked", "--keep-going"}
	preview := workspaceBuild(t, root, true, append(checked, "--plan")...)
	var leaves []int
	for _, step := range preview.Steps {
		if step.Action == "check" && step.Package != "demo/shared" {
			leaves = append(leaves, step.ID)
		}
	}
	if len(preview.Steps) != 8 || len(leaves) != 3 {
		t.Fatal(preview)
	}
	for _, root := range []workspaceStep{
		preview.step(t, "build", "demo/shared", "planned"),
		preview.step(t, "build", "demo/other", "up-to-date"),
	} {
		if !slices.Equal(root.Needs, leaves) {
			t.Fatalf("plan for %s lost a stage prerequisite %v, want %v", root.Package, root.Needs, leaves)
		}
	}
	requireText(t, run(t, "build", manifest, "--target", "checked", "--plan"), "[8/8]")
	blocked := workspaceBuild(t, root, false, checked...)
	if len(blocked.Steps) != 8 || blocked.Counts["skipped"] != 6 || blocked.Counts["failed"] != 1 {
		t.Fatal(blocked)
	}
	requireText(t, blocked.step(t, "build", "demo/other", "skipped").Reason, "prerequisite failed: check demo/")
	save(t, filepath.Join(dir, "rate.hap"), "Double n ⇐ n + n\n")
	save(t, filepath.Join(dir, "tests.hap"), "\"failure\" ⊨\n    40 ≡ here.rate.Double 21\n")
	verify := workspaceBuild(t, root, false, "verify", "--package", "demo/left", "--keep-going", "--jobs", "3")
	test := verify.step(t, "test", "demo/shared", "failed")
	if test.ExitCode == 0 || test.Log == "" {
		t.Fatal(test)
	}
	skipped := verify.step(t, "build", "demo/left", "skipped")
	absent(t, skipped.Output)
	// Invalid source and lock failures cannot leave successful receipts.
	save(t, filepath.Join(root, "left", "main.hap"), "⎕ Main env ⇐ missing.Name 4\n")
	failed = workspaceBuild(t, root, false, "build", "--package", "demo/left")
	broken := failed.step(t, "build", "demo/left", "failed")
	d := broken.Diagnostic
	if d == nil || filepath.Base(d.File) != "main.hap" || d.Message == "" ||
		d.Line != 0 || d.Column == 0 || d.UTF16Column != d.Column || !strings.Contains(broken.Error, d.Message) {
		t.Fatalf("missing source location on failed build %+v, %+v", broken, d)
	}
	out := broken.Output
	absent(t, out)
	absent(t, out+".hap-build")
	save(t, filepath.Join(root, "left", "main.hap"), "⎕ Main env ⇐ 0\n")
	workspaceBuild(t, root, true, "build", "--package", "demo/left")
	save(t, out+".hap-build", "invalid")
	requireText(t, workspaceBuild(t, root, false, "build", "--package", "demo/left").Error, "invalid build receipt")
	workspaceBuild(t, root, true, "build", "--package", "demo/left", "--force")
	// A cache directory cannot redirect output or clean to another tree.
	another := buildFixture(t)
	external := t.TempDir()
	if err := os.Symlink(external, filepath.Join(another, ".hapanta")); err == nil {
		for _, action := range []string{"build", "clean"} {
			requireText(t, workspaceBuild(t, another, false, action).Error, "link")
			requireText(t, workspaceBuild(t, another, false, action, "--plan").Error, "link")
		}
		if entries, err := os.ReadDir(external); err != nil || len(entries) != 0 {
			t.Fatal(entries, err)
		}
	}
}
