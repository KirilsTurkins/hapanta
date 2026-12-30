package app

import (
	"flag"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

var stageCMake = flag.String("stage-cmake", "cmake", "path to CMake for the source staging test")

func TestAdapterStaging(t *testing.T) {
	t.Run("adapters", testAdapterStaging)
	t.Run("modules", testPackageStaging)
	t.Run("starters", testStarterStaging)
	t.Run("guides", testGuideStaging)
	t.Run("outside-build", func(t *testing.T) {
		env := installed(t)
		build, outside, source := t.TempDir(), t.TempDir(), t.TempDir()
		for script, subdir := range map[string]string{"StageSources": "tools/starters", "StageRuntime": "standard/native", "StageGuides": "standard"} {
			path := filepath.Join(outside, subdir)
			rejected := command{exit: 1}.execute(t, *stageCMake, "-Werror=dev", "-Dsource="+source, "-Ddocs="+source, "-Ddestination="+path,
				"-Dbuild_root="+build, "-P", filepath.Join(env.root, "cmake", script+".cmake"))
			requireText(t, string(rejected.stderr), "Unexpected staging directory")
			if _, err := os.Lstat(path); !os.IsNotExist(err) {
				t.Fatalf("invalid destination created by %s: %v", script, err)
			}
		}
	})
}

func testGuideStaging(t *testing.T) {
	env := installed(t)
	before, after, build := t.TempDir(), t.TempDir(), t.TempDir()
	old, next := directory(t, before, "library"), directory(t, after, "library")
	earlier := directory(t, old, filepath.Join("guides", "old"))
	latest := directory(t, next, filepath.Join("guides", "new"))
	for _, library := range []string{old, next} {
		save(t, filepath.Join(library, "README.md"), "Installed\n[Private](../implementation/distribution.md) <!-- checkout -->\n")
	}
	save(t, filepath.Join(old, "obsolete.md"), "[Packages](../../library/packages/)\n")
	save(t, filepath.Join(earlier, "guide.md"), "Guide\n")
	save(t, filepath.Join(earlier, "edited.md"), "Original\n")
	save(t, filepath.Join(latest, "guide.md"), "Guide\n")
	retired := map[string]string{}
	for _, config := range []string{"Release", "Debug"} {
		out := filepath.Join(build, config, "standard")
		stage := func(docs string) {
			t.Helper()
			command{}.execute(t, *stageCMake, "-Werror=dev", "-Ddocs="+docs, "-Ddestination="+out,
				"-Dbuild_root="+build, "-P", filepath.Join(env.root, "cmake", "StageGuides.cmake"))
		}
		stage(before)
		if got := string(read(t, filepath.Join(out, "README.md"))); strings.TrimSpace(got) != "Installed" {
			t.Fatalf("checkout link in staged index: %q", got)
		}
		for path, want := range map[string]string{"obsolete.md": "[Packages](packages/)", "guides/old/guide.md": "Guide"} {
			got := string(read(t, filepath.Join(out, path)))
			if strings.TrimSpace(got) != want {
				t.Fatalf("unexpected staged page %s: %q", path, got)
			}
			retired[filepath.Base(path)] = got
		}
		edited := save(t, filepath.Join(out, "guides", "old", "edited.md"), "Edited\n")
		local := save(t, filepath.Join(out, "local.md"), "Local\n")
		stage(after)
		stage(after)
		for _, path := range []string{"obsolete.md", "guides/old/guide.md"} {
			if _, err := os.Stat(filepath.Join(out, path)); !os.IsNotExist(err) {
				t.Fatalf("obsolete guide %s, stat error %v", path, err)
			}
		}
		if string(read(t, edited)) != "Edited\n" || string(read(t, local)) != "Local\n" {
			t.Fatal("edited or unrelated guide changed")
		}
		if got := string(read(t, filepath.Join(out, "guides", "new", "guide.md"))); got != retired["guide.md"] {
			t.Fatalf("unexpected moved page: %q", got)
		}
	}
	checkRetired(t, build, "guides", retired)
}

func testStarterStaging(t *testing.T) {
	env := installed(t)
	build, source := t.TempDir(), t.TempDir()
	public := []string{"main.hap", "generation/project.hap", "templates/cli/README.md",
		"templates/cli/resources/app-icon.svg", "templates/backend/resources/app-icon.svg",
		"templates/desktop/state/navigation.hap", "templates/desktop/resources/app-icon.svg",
		"templates/backend/main.hap", "operations/accounts.json", "operations/.gitignore",
		"operations/build.gitignore", "templates/backend/change.hap", "catalog/choices.hap"}
	private := []string{"templates/backend/state/accounts.json", "templates/backend/state/profile.hap",
		"templates/cli/output.exe", "templates/cli/.hapanta/dependency/main.hap",
		"templates/cli/resources/extra.svg", "templates/backend/resources/private.svg",
		"templates/desktop/resources/local.svg", "operations/state/accounts.json", "operations/local.hap"}
	for _, file := range append(public, private...) {
		path := filepath.Join(source, file)
		if err := os.MkdirAll(filepath.Dir(path), 0755); err != nil {
			t.Fatal(err)
		}
		save(t, path, file)
	}
	out := filepath.Join(build, "Release", "tools", "starters")
	command{}.execute(t, *stageCMake, "-Werror=dev", "-Dsource="+source, "-Ddestination="+out,
		"-Dbuild_root="+build, "-P", filepath.Join(env.root, "cmake", "StageSources.cmake"))
	for _, file := range public {
		sameFileContents(t, filepath.Join(source, file), filepath.Join(out, file))
	}
	for _, file := range private {
		if _, err := os.Stat(filepath.Join(out, file)); !os.IsNotExist(err) {
			t.Errorf("unexpected staged file %s (%v)", file, err)
		}
	}
}

func testAdapterStaging(t *testing.T) {
	env := installed(t)
	source := t.TempDir()
	common := t.TempDir()
	support := directory(t, common, "support")
	profiles := save(t, filepath.Join(support, "profiles.def"), "HAP_SUPPORT(core, 0, 0)\n")
	const generator = "⍝ generator\n"
	const previous = "package support\n//go:embed profiles.def\nvar definitions string\n"
	save(t, filepath.Join(support, "main.hap"), generator)
	save(t, filepath.Join(directory(t, support, ".hapanta"), "local.def"), "local\n")
	build := t.TempDir()
	providers := directory(t, source, filepath.Join("standard", "data"))
	const adapter = "namespace hap::rt::lib { HAP_STD(example,Compute) {} }\n"
	current := save(t, filepath.Join(providers, "current.cpp"), adapter)
	other := directory(t, source, filepath.Join("standard", "jobs"))
	const helper = "// local helper\n"
	second := save(t, filepath.Join(other, "current.cpp"), helper)
	const header = "#pragma once\n"
	save(t, filepath.Join(providers, "local.hpp"), header)
	for _, config := range []string{"Release", "Debug"} {
		out := filepath.Join(build, config, "standard", "native")
		root := filepath.Join(out, "standard")
		stage := func() {
			t.Helper()
			command{}.execute(t, *stageCMake, "-Werror=dev", "-Dsource="+source, "-Dcommon="+common, "-Ddestination="+out,
				"-Dbuild_root="+build, "-P", filepath.Join(env.root, "cmake", "StageRuntime.cmake"))
		}
		// Different domains can use the same basename. The previous flat
		// helper and a removed nested adapter are both outside lookup now.
		stage()
		staged := filepath.Join(out, "common", "support")
		sameFileContents(t, profiles, filepath.Join(staged, "profiles.def"))
		if entries, err := os.ReadDir(staged); err != nil || len(entries) != 1 {
			t.Fatalf("unexpected staged support files %v: %v", entries, err)
		}
		oldSource := save(t, filepath.Join(staged, "profiles.go"), previous)
		oldGenerator := save(t, filepath.Join(staged, "main.hap"), generator)
		local := save(t, filepath.Join(staged, "local.hap"), "⍝ user\n")
		sameFileContents(t, current, filepath.Join(root, "data", "current.cpp"))
		sameFileContents(t, second, filepath.Join(root, "jobs", "current.cpp"))
		if got := string(read(t, filepath.Join(root, "data", "local.hpp"))); got != header {
			t.Fatal(got)
		}
		old := save(t, filepath.Join(root, "data", "earlier.cpp"), adapter)
		flat := save(t, filepath.Join(root, "current.cpp"), helper)
		extra := save(t, filepath.Join(root, "unrelated.cpp"), "// unrelated source\n")
		stage()
		stage()
		for _, path := range []string{old, flat, oldSource, oldGenerator} {
			if _, err := os.Stat(path); !os.IsNotExist(err) {
				t.Fatalf("obsolete source %s, stat error %v", path, err)
			}
		}
		if got := string(read(t, extra)); got != "// unrelated source\n" {
			t.Fatal("unrelated file changed")
		}
		if got := string(read(t, local)); got != "⍝ user\n" {
			t.Fatal("local support file changed")
		}
		sameFileContents(t, current, filepath.Join(root, "data", "current.cpp"))
		sameFileContents(t, second, filepath.Join(root, "jobs", "current.cpp"))
	}
	checkRetired(t, build, "adapters", map[string]string{"earlier.cpp": adapter, "current.cpp": helper})
	checkRetired(t, build, "support", map[string]string{"profiles.go": previous, "main.hap": generator})
}

func testPackageStaging(t *testing.T) {
	env := installed(t)
	before, after := t.TempDir(), t.TempDir()
	build := t.TempDir()
	const manifest = "⟨name: \"test/protocols\"⟩\n"
	const helper = "Double x ⇐ x + x\n"
	const bindings = "⍝ Retired module\r\nRead ⇐ native.retired.Read\r\n\r\nWrite ⇐ native.retired.Write\r\n"
	const local = "⍝ Local notes\n"
	const license = "License for example data\n"
	oldPackage := filepath.Join("development", "protocols")
	newPackage := filepath.Join("development", "tools", "protocols")
	old := directory(t, before, oldPackage)
	next := directory(t, after, newPackage)
	for _, path := range []string{old, next} {
		save(t, filepath.Join(path, "package.hap"), manifest)
		save(t, filepath.Join(path, "NOTICE.txt"), license)
	}
	save(t, filepath.Join(old, "edited.hap"), helper)
	save(t, filepath.Join(old, "helper.hap"), helper)
	save(t, filepath.Join(old, "retired.hap"), bindings)
	live := save(t, filepath.Join(next, "live.hap"), helper)
	save(t, filepath.Join(before, "workspace.hap"), "⟨members: [\"development/protocols\"]⟩\n")
	workspace := save(t, filepath.Join(after, "workspace.hap"), "⟨members: [\"development/tools/protocols\"]⟩\n")
	retired := map[string]string{"package.hap": manifest, "helper.hap": helper, "retired.hap": bindings, "NOTICE.txt": license}
	for _, config := range []string{"Release", "Debug"} {
		packages := filepath.Join(build, config, "standard", "packages")
		stage := func(source string) {
			t.Helper()
			command{}.execute(t, *stageCMake, "-Werror=dev", "-Dsource="+source, "-Ddestination="+packages,
				"-Dbuild_root="+build, "-P", filepath.Join(env.root, "cmake", "StageSources.cmake"))
		}
		stage(before)
		folder := filepath.Join(packages, oldPackage)
		edited := save(t, filepath.Join(folder, "edited.hap"), local)
		// Even a file with the same contents as a generated file is not
		// ours to archive when the path isn't in the previous inventory.
		extra := save(t, filepath.Join(folder, "unrelated.hap"), bindings)
		stage(after)
		stage(after)
		sameFileContents(t, live, filepath.Join(packages, newPackage, "live.hap"))
		sameFileContents(t, workspace, filepath.Join(packages, "workspace.hap"))
		for name := range retired {
			if _, err := os.Stat(filepath.Join(folder, name)); !os.IsNotExist(err) {
				t.Fatalf("obsolete module %s, stat error %v", name, err)
			}
		}
		if string(read(t, edited)) != local || string(read(t, extra)) != bindings {
			t.Fatal("edited or unrelated file changed")
		}
	}
	checkRetired(t, build, "modules", retired)
}

func checkRetired(t *testing.T, build, group string, want map[string]string) {
	t.Helper()
	count := make(map[string]int)
	err := filepath.WalkDir(filepath.Join(build, "CMakeFiles", "retired-"+group),
		func(path string, d os.DirEntry, err error) error {
			if err == nil && !d.IsDir() {
				if body, ok := want[d.Name()]; !ok || string(read(t, path)) != body {
					t.Fatalf("unexpected archive %s", path)
				}
				count[d.Name()]++
			}
			return err
		})
	if err != nil {
		t.Fatal(err)
	}
	for name := range want {
		if count[name] != 2 {
			t.Fatalf("archived %s %d times, want one per configuration", name, count[name])
		}
	}
}
