package app

import (
	"crypto/sha256"
	"encoding/json"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"runtime"
	"slices"
	"strings"
	"testing"
)

func checkDevelopmentDefaults(t *testing.T) {
	env := installed(t)
	project := filepath.Join(env.work, "document generator")
	env.compiler(t, "new", "cli", project)
	profile := filepath.Join(project, "workspace.hap")
	save(t, profile, `⟨members: [], development: ⟨grants: ["argv" ⋄ "stdout" ⋄ "files" ⋄ "system"], files: "manage:."⟩⟩`)
	save(t, filepath.Join(project, "main.hap"), `⎕ Main env ⇐
    attempt ← ⎕ env.files std.io.fs.CreateDirectory "edition"
    system ← ("system" ⍙ env).exists
    restricted ← (≢ env.argv) > 0
    restricted ∧ system : 1
    restricted ∧ ¬ ("createFailed" ⍙ attempt).exists : 2
    restricted : ⎕ std.io.console.Print env.argv[0]
    ¬ system : 3
    ¬ ("created" ⍙ attempt).exists : 4
    ⎕ std.io.console.Print "published"
`)
	launch := command{isolated: true, dir: env.work}
	out := launch.execute(t, tool(t), "run", project)
	requireText(t, string(out.stdout), "published")
	if stat, err := os.Stat(filepath.Join(env.work, "edition")); err != nil || !stat.IsDir() {
		t.Fatal("expected the output directory under the caller's working directory")
	}
	out = launch.execute(t, tool(t), "run", project, "--grant", "files=read:.", "--deny", "system", "--", "--deny")
	requireText(t, string(out.stdout), "--deny")
	for _, flags := range [][]string{
		{"--grant", "system", "--deny", "system"},
		{"--deny", "system", "--grant", "system"},
	} {
		requireText(t, reject(t, append([]string{"run", project}, flags...)...), "both supply and deny")
	}
	requireText(t, reject(t, "run", project, "--deny", "sytem"), "role from the development profile")
	save(t, profile, `⟨members: [], development: ⟨grants: ["files"], files: "manage:.."⟩⟩`)
	requireText(t, reject(t, "run", project), "working directory")
	save(t, profile, `⟨members: [], development: ⟨grants: ["stdout"], files: "read:."⟩⟩`)
	requireText(t, reject(t, "run", project), "needs the files grant")
}

// Use the public launcher for project creation from a clean installation.
// Compile every package, including libraries without an executable entry.
func TestProjectTemplates(t *testing.T) {
	t.Run("development defaults", checkDevelopmentDefaults)
	t.Run("queue operator", checkQueueOperator)
	env := installed(t)
	root := filepath.Join(env.root, "tools", "starters", "templates")
	entries, err := os.ReadDir(root)
	if err != nil || len(entries) == 0 {
		t.Fatalf("missing starter templates: %v", err)
	}
	listing := env.compiler(t, "new", "--list")
	var names []string
	for _, entry := range entries {
		if !entry.IsDir() {
			continue
		}
		name := entry.Name()
		names = append(names, name)
		t.Run(name, func(t *testing.T) {
			template := filepath.Join(root, name)
			heading, _, _ := strings.Cut(string(read(t, filepath.Join(template, "README.md"))), "\n")
			requireText(t, listing, name+"  "+strings.TrimSpace(strings.TrimPrefix(heading, "# ")))
			path := filepath.Join(env.work, name+" project λ")
			args := []string{"new", name, path}
			env.compiler(t, args...)
			sameFileContents(t, filepath.Join(path, "HAPANTA-NOTICES.txt"),
				filepath.Join(filepath.Dir(tool(t)), "standard", "NOTICE.txt"))
			if _, err := os.Stat(filepath.Join(path, "LICENSE")); !os.IsNotExist(err) {
				t.Fatalf("starter should leave the project license to its owner: %v", err)
			}
			ignore := string(read(t, filepath.Join(path, ".gitignore")))
			requireText(t, ignore, ".hapanta/", "*.hlib")
			excludeText(t, ignore, "workspace.lock", "*.lock")
			checkGeneratedOperations(t, env, name, path)
			requireText(t, reject(t, args...), "destination already exists")
			var packages int
			err := filepath.WalkDir(template, func(file string, d fs.DirEntry, err error) error {
				if err != nil || d.IsDir() {
					return err
				}
				rel := relativeFile(t, template, file)
				created := filepath.Join(path, rel)
				if d.Name() != "package.hap" && d.Name() != "workspace.hap" {
					sameFileContents(t, file, created)
					return nil
				}
				body := string(read(t, created))
				expected := strings.ReplaceAll(string(read(t, file)), "local/"+name, "local/"+filepath.Base(path))
				if body != expected {
					t.Fatalf("incorrect local package references in %s", rel)
				}
				if d.Name() == "workspace.hap" {
					return nil
				}
				packages++
				excludeText(t, body, "version:", "exposes: []", "needs: ⟨⟩")
				dir := filepath.Dir(created)
				if strings.Contains(body, "entry:") {
					requireText(t, body, "name: \"local/"+filepath.Base(path)+"\"", "entry: \"main.Main\"")
					env.compiler(t, "check", dir)
					exe := publishedProject(t, env, dir)
					if name == "cli" {
						help := env.compiler(t, "run", dir, "--", "--help")
						if plain := env.compiler(t, "run", dir, "--deny", "terminal"); plain != help || strings.Contains(plain, "\x1b") {
							t.Fatalf("unexpected CLI fallback without a terminal grant: %q", plain)
						}
						exerciseTerminal(t, exe, "picker")
					}
				} else {
					requireText(t, body, "exposes:")
					if _, err := os.Stat(filepath.Join(dir, "main.hap")); !os.IsNotExist(err) {
						t.Fatal("unexpected application entry in library")
					}
				}
				return nil
			})
			if err != nil {
				t.Fatalf("invalid project %s: %v", name, err)
			}
			// A starter can declare tests in both its application and its libraries.
			profile := filepath.Join(path, "workspace.hap")
			checkStarterTasks(t, name, path)
			for _, mode := range bothModes {
				requireText(t, env.compiler(t, append([]string{"test", profile}, mode...)...), " passed")
			}
			if packages < 3 {
				t.Fatalf("expected application and supporting packages, got %d", packages)
			}
		})
	}
	if lines := strings.Split(strings.TrimSpace(listing), "\n"); len(lines) != len(names) {
		t.Fatalf("starter list %q does not match templates %v", listing, names)
	}
}

// The generated package names contain spaces and non-ASCII text. Inspect
// each workflow through the public CLI without opening a window or server.
func checkStarterTasks(t *testing.T, kind, path string) {
	t.Helper()
	member := "local/" + filepath.Base(path)
	listing := run(t, "build", path, "--list")
	excludeText(t, listing, "\n  test-all ", "\n  reference ")
	plan := func(name string) buildReport {
		t.Helper()
		requireText(t, listing, name)
		return workspaceBuild(t, path, true, "build", "--target", name, "--plan")
	}
	switch kind {
	case "cli":
		commands := plan("test-commands")
		if len(commands.Steps) != 1 {
			t.Fatal(commands)
		}
		commands.step(t, "test", member+"/commands", "planned")
		preview := plan("preview-help")
		help := preview.step(t, "run", member, "planned")
		if !help.RequiresAllowRun || len(help.Args) != 1 || help.Args[0] != "--help" ||
			len(help.Needs) != 1 || help.Needs[0] != preview.step(t, "test", member+"/commands", "planned").ID {
			t.Fatal(preview)
		}
	case "desktop":
		views := plan("check-views")
		if len(views.Steps) != 2 {
			t.Fatal(views)
		}
		views.step(t, "check", member+"/state", "planned")
		views.step(t, "check", member+"/views", "planned")
		debug := plan("build-debug")
		debug.step(t, "test", member, "planned")
		app := debug.step(t, "build", member, "planned")
		if app.Profile != "debug" || !strings.Contains(app.Output, "build-debug") {
			t.Fatal(app)
		}
	case "backend":
		services := plan("test-services")
		if len(services.Steps) != 1 {
			t.Fatal(services)
		}
		services.step(t, "test", member+"/services", "planned")
		api := plan("check-api")
		api.step(t, "test", member+"/services", "planned")
		api.step(t, "test", member, "planned")
		api.step(t, "check", member+"/controllers", "planned")
	}
}

// A queue and its operator entry are application choices. Add them to a
// temporary backend and check that a transactional outbox shares the store.
func checkQueueOperator(t *testing.T) {
	env := installed(t)
	project := filepath.Join(env.work, "queued")
	env.compiler(t, "new", "backend", project)
	requireText(t, reject(t, "jobs", "inspect", project), "no queue")
	profile := filepath.Join(project, "workspace.hap")
	body := strings.Replace(string(read(t, profile)), `"database"`, `"database" ⋄ "queue"`, 1)
	save(t, profile, strings.Replace(body, "grants:", `outbox: "database", grants:`, 1))
	save(t, filepath.Join(project, "jobs.hap"), `⎕ Main env ⇐
    env.argv ≢ ["inspect"] : 2
    ⟨inspected: page⟩ ↞ ⎕ env.operator std.app.jobs.Inspect ⟨limit: 100⟩
    ⎕ std.io.console.Print text ⊥ std.formats.json.Encode page
`)
	requireText(t, reject(t, "explain", project, "--grant", "database=first.hapdb", "--grant", "queue=second.hapdb"), "same storage address")
	requireText(t, reject(t, "explain", project, "--grant", "queue=:memory:"), "shared storage")
	env.compiler(t, "explain", project, "--grant", "database=sql:pg:local:outbox")
	env.compiler(t, "db", "plan", project)
	env.compiler(t, "db", "migrate", project)
	var page struct{ Rows []json.RawMessage }
	if err := json.Unmarshal([]byte(env.compiler(t, "jobs", "inspect", project)), &page); err != nil || page.Rows == nil || len(page.Rows) != 0 {
		t.Fatalf("expected an empty queue, got %+v (%v)", page, err)
	}
}

// Compare the installed generator's output with the checkout's operator inputs.
func checkGeneratedOperations(t *testing.T, env installation, name, path string) {
	t.Helper()
	root := filepath.Join(env.root, "tools", "starters", "operations")
	if name == "backend" {
		for _, file := range []string{"state/accounts.json", ".gitignore"} {
			sameFileContents(t, filepath.Join(root, filepath.Base(file)), filepath.Join(path, file))
		}
		if info, err := os.Stat(filepath.Join(path, "state", "control")); err != nil || !info.IsDir() {
			t.Fatalf("missing backend control directory: %v", err)
		}
		return
	}
	sameFileContents(t, filepath.Join(root, "build.gitignore"), filepath.Join(path, ".gitignore"))
	for _, file := range []string{"change.hap", "state/accounts.json"} {
		if _, err := os.Stat(filepath.Join(path, file)); !os.IsNotExist(err) {
			t.Fatalf("unexpected operator file %s in %s", file, name)
		}
	}
}

// Every executable starter must also support publication.
// Only role names and the declared outbox relation come from the project.
// No server, window or durable store is started during this build check.
func publishedProject(t *testing.T, env installation, project string) string {
	t.Helper()
	output := t.TempDir()
	hir := filepath.Join(output, "Application.hir")
	exe := filepath.Join(output, "Application.exe")
	env.compiler(t, "pack", project, "--project-roles", "-o", hir)
	type resource struct{ Name, Digest string }
	var description struct {
		Entry, Outbox      bool
		Required, External []string
		Resources          []resource
	}
	if err := json.Unmarshal([]byte(env.compiler(t, "inspect-release", hir, "--json")), &description); err != nil || !description.Entry || len(description.External) > 0 {
		t.Fatalf("unexpected release for %s: %v %+v", project, err, description)
	}
	icon := read(t, filepath.Join(project, "resources", "app-icon.svg"))
	want := resource{Name: "icon", Digest: fmt.Sprintf("%x", sha256.Sum256(icon))}
	if !slices.Contains(description.Resources, want) {
		t.Fatalf("starter release is missing the project icon: %+v", description.Resources)
	}
	args := []string{"build", hir, "--allow-unsigned", "-o", exe}
	for _, role := range description.Required {
		if description.Outbox && (role == "database" || role == "queue") {
			role += "=" + filepath.Join(output, "shared.store")
		}
		args = append(args, "--grant", role)
	}
	env.compiler(t, args...)
	return exe
}

func TestEntryConvention(t *testing.T) {
	env := installed(t)
	project := filepath.Join(env.work, "standalone")
	env.compiler(t, "new", "cli", project)
	original := env.compiler(t, "run", project)
	if err := os.Rename(filepath.Join(project, "main.hap"), filepath.Join(project, "report.hap")); err != nil {
		t.Fatal(err)
	}
	for _, name := range []string{"package.hap", "tests.hap"} {
		path := filepath.Join(project, name)
		body := string(read(t, path))
		save(t, path, strings.NewReplacer("main.Main", "report.Main", "here.main.", "here.report.").Replace(body))
	}
	env.compiler(t, "check", project)
	env.compiler(t, "test", project)
	if other := execute(t, false, publishedProject(t, env, project)); other != original {
		t.Fatal("packaging a non-default entry changed output")
	}
	if other := env.compiler(t, "run", project); other != original || strings.TrimSpace(other) == "" {
		t.Fatal("changing the entry filename changed output")
	}
}

// The desktop starter creates a private directory, publishes once and
// releases it even on a collision. Check the same grant boundaries as the
// installed starter without needing a desktop session.
func TestProjectStaging(t *testing.T) {
	env := installed(t)
	input := fixture(t, "fixtures/system/staging")
	for k, mode := range bothModes {
		label := []string{"optimized", "reference"}[k]
		t.Run(label, func(t *testing.T) {
			dir := t.TempDir()
			source := filepath.Join(dir, "keep")
			save(t, source, "original")
			runStage := func(grant, name, want string) {
				t.Helper()
				exe := env.build(t, input, label+name,
					append([]string{"--grant", "argv", "--grant", "stdout", "--grant", "files=" + grant + ":" + dir}, mode...)...)
				out, err := env.invoke(t, exe, "", 0, name)
				if strings.TrimSpace(out) != want || err != "" || string(read(t, source)) != "original" {
					t.Fatalf("stage %s returned %q, stderr %q", name, out, err)
				}
			}
			runStage("read", "read", "denied")
			if runtime.GOOS != "windows" {
				outside := t.TempDir()
				save(t, filepath.Join(outside, "keep"), "protected")
				link := filepath.Join(dir, "link")
				if err := os.Symlink(outside, link); err != nil {
					t.Fatal(err)
				}
				runStage("manage", "linked", "contained")
				if list, err := os.ReadDir(outside); err != nil || len(list) != 1 || string(read(t, filepath.Join(outside, "keep"))) != "protected" {
					t.Fatalf("staging followed a link: %v %v", list, err)
				}
				if err := os.Remove(link); err != nil {
					t.Fatal(err)
				}
			}
			runStage("manage", "publish", "ready")
			if list, err := os.ReadDir(dir); err != nil || len(list) != 2 || string(read(t, filepath.Join(dir, "output", "views", "home.hap"))) != "ready" {
				t.Fatalf("unexpected staged project: %v %v", list, err)
			}
		})
	}
}
