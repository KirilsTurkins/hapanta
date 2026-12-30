package app

import (
	"bytes"
	"fmt"
	"io/fs"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"testing"
)

func TestStandardSources(t *testing.T) {
	t.Run("notices", testComponentNotices)
	t.Run("inventory", testInstalledSources)
	t.Run("edit", testEditableLibrary)
	t.Run("workspace", testStandardWorkspace)
	t.Run("isolation", testLibraryIsolation)
}

// An application may give a local package and its alias exactly the
// spellings used inside the installed workspace. Neither resolution
// graph may replace a module in the other.
func testLibraryIsolation(t *testing.T) {
	env := installed(t)
	user := directory(t, env.work, "local")
	client := directory(t, env.work, "client")
	save(t, filepath.Join(env.work, "workspace.hap"), `⟨members: "local"‿"client"⟩`)
	save(t, filepath.Join(user, "package.hap"), `⟨name: "hapanta/text/unicode",
    needs: ⟨⟩, exposes: ["ascii"]⟩`)
	save(t, filepath.Join(user, "ascii.hap"), "HexDigit _ ⇐ 99u8\n")
	save(t, filepath.Join(client, "package.hap"), `⟨name: "sample/client",
    exposes: [],
    needs: ⟨unicode: "hapanta/text/unicode"⟩⟩`)
	test := save(t, filepath.Join(client, "tests.hap"), `"An alias stays in its own workspace" ⊨
    (unicode.ascii.HexDigit 65u8) ≡ 99u8
    (std.bytes.Unhex "aF") ≡ ⟨bytes: [175u8]⟩
`)
	for _, mode := range bothModes {
		env.test(t, test, 1, mode...)
	}
	requireText(t, reject(t, "check", save(t, test, "Read ← std.ascii.HexDigit\n")), "unsupported standard")
}

func sameFileContents(t *testing.T, left, right string) {
	t.Helper()
	if !bytes.Equal(read(t, left), read(t, right)) {
		t.Fatalf("installed %s differs from %s", left, right)
	}
}

func relativeFile(t *testing.T, root, path string) string {
	t.Helper()
	rel, err := filepath.Rel(root, path)
	if err != nil || !filepath.IsLocal(rel) {
		t.Fatalf("%s escaped %s: %v", path, root, err)
	}
	return rel
}

func checkInstalledGuides(t *testing.T, checkout, root string) {
	t.Helper()
	link := regexp.MustCompile(`\[[^\]\n]*\]\(([^()\n]+)\)`)
	// Only package-local pages are copied verbatim. The indexes and task guides are
	// checked by TestStandardGuides after their links have been relocated.
	if _, err := os.Stat(filepath.Join(root, "tests")); !os.IsNotExist(err) {
		t.Fatalf("test fixtures must stay outside the installed library: %v", err)
	}
	err := filepath.WalkDir(filepath.Join(checkout, "packages"), func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		if d.IsDir() || filepath.Ext(path) != ".md" {
			return nil
		}
		installed := filepath.Join(root, relativeFile(t, checkout, path))
		sameFileContents(t, installed, path)
		for _, match := range link.FindAllStringSubmatch(string(read(t, installed)), -1) {
			href := match[1]
			if strings.HasPrefix(href, "https://") || strings.HasPrefix(href, "http://") || strings.HasPrefix(href, "#") {
				continue
			}
			name, _, _ := strings.Cut(href, "#")
			if filepath.IsAbs(name) {
				t.Fatalf("absolute link in %s: %s", installed, href)
			}
			target, err := filepath.EvalSymlinks(filepath.Join(filepath.Dir(installed), name))
			if err != nil {
				return fmt.Errorf("%s links to %s: %w", installed, href, err)
			}
			relativeFile(t, root, target)
		}
		return nil
	})
	if err != nil {
		t.Fatal(err)
	}
	for _, file := range []string{"main.hap", "package.hap"} {
		sameFileContents(t, filepath.Join(filepath.Dir(root), "tools", "accounts", file),
			filepath.Join(filepath.Dir(checkout), "tools", "accounts", file))
	}
}

// Private helpers and manifests are compiler inputs too. Discover them
// from the checkout so moving a provider into Hapanta adds coverage here.
func TestInstalledHelpers(t *testing.T) {
	catalog := readSourceCatalog(t)
	root, checkout := catalog.root, catalog.checkout
	public := map[string]bool{}
	for _, path := range catalog.publicPaths {
		public[path] = true
	}
	var helpers, manifests int
	files := map[string]bool{}
	err := fs.WalkDir(os.DirFS(checkout), "packages", func(file string, entry fs.DirEntry, err error) error {
		if err != nil || entry.IsDir() {
			return err
		}
		files[file] = true
		name := strings.TrimSuffix(filepath.Base(file), ".hap")
		if catalog.modules[name] == file {
			return nil // Checked with the public catalog.
		}
		path := filepath.Join(root, file)
		sameFileContents(t, path, filepath.Join(checkout, file))
		switch {
		case name == "package":
			manifests++
		case file == "packages/workspace.hap" || filepath.Ext(file) != ".hap":
		default:
			helpers++
			run(t, "check", path)
			if catalog.modules[name] == "" && !public["std."+name] {
				requireText(t, reject(t, "source", "std."+name), "unknown")
			}
		}
		return nil
	})
	if err != nil || helpers == 0 || manifests == 0 || !files["packages/workspace.hap"] {
		t.Fatalf("invalid source inventory (%v)", err)
	}
	err = fs.WalkDir(os.DirFS(root), "packages", func(file string, entry fs.DirEntry, err error) error {
		if err == nil && !entry.IsDir() && !files[file] {
			t.Errorf("unexpected installed file %s", file)
		}
		return err
	})
	if err != nil {
		t.Fatal(err)
	}
	t.Logf("Checked %d private modules and %d package manifests", helpers, manifests)
}

// Each inventory test runs in a separate process. Read the same definitions
// in each so a new public module cannot fall between the CLI and link checks.
type sourceCatalog struct {
	env                            installation
	root, checkout                 string
	modules, publicPaths, expected map[string]string
	program                        string
}

func readSourceCatalog(t *testing.T) sourceCatalog {
	t.Helper()
	env := installed(t)
	dir := filepath.Join(filepath.Dir(tool(t)), "standard")
	checkout := filepath.Join(env.root, "library")
	registry := regexp.MustCompile(`HAP_STANDARD\((std\.\w+(?:\.\w+)?), (\w+), (\w+), (\w+), "(.)", "([a-z0-9/]+)", "(\w+)"\)`)
	modules := map[string]string{}
	publicPaths := map[string]string{}
	expected := map[string]string{}
	var program strings.Builder
	definitions := string(read(t, filepath.Join(dir, "native", "common", "standard.def")))
	for index, m := range registry.FindAllStringSubmatch(definitions, -1) {
		path, module, verb, kind, edition, pkg, role := m[1], m[2], m[3], m[4], m[5], m[6], m[7]
		name := path + "." + verb
		file := "packages/" + pkg + "/" + module + ".hap"
		if expected[name] != "" || (modules[module] != "" && (modules[module] != file || publicPaths[module] != path)) {
			t.Fatalf("conflicting registration %s", name)
		}
		modules[module] = file
		publicPaths[module] = path
		valence, local := "monad", "Verb"
		if kind == "constant" || kind == "form" {
			valence, local = "value", "value"
		} else if strings.HasSuffix(kind, "2") {
			valence = "dyad"
		}
		expected[name] = strings.Join([]string{name, pkg, edition, valence, role, file}, " ")
		fmt.Fprintf(&program, "%s%d ← %s\n", local, index, name)
	}
	if len(expected) == 0 {
		t.Fatal("empty standard library catalog")
	}
	return sourceCatalog{
		env: env, root: dir, checkout: checkout, modules: modules,
		publicPaths: publicPaths, expected: expected, program: program.String(),
	}
}

func TestInstalledModules(t *testing.T) {
	catalog := readSourceCatalog(t)
	var names []string
	for module := range catalog.modules {
		names = append(names, module)
	}
	sort.Strings(names)
	for _, module := range names {
		file := catalog.modules[module]
		path := filepath.Join(catalog.root, file)
		sameFileContents(t, path, filepath.Join(catalog.checkout, file))
		name := catalog.publicPaths[module]
		if got := filepath.Clean(strings.TrimSpace(run(t, "source", name, "--path"))); got != path {
			t.Fatalf("got %s, expected %s", got, path)
		}
		run(t, "check", name)
	}
	run(t, "check", filepath.Join(catalog.root, catalog.modules["stream"]))
	t.Logf("Checked %d installed public modules", len(names))
}

func testInstalledSources(t *testing.T) {
	catalog := readSourceCatalog(t)
	env, dir, expected := catalog.env, catalog.root, catalog.expected
	checkInstalledGuides(t, catalog.checkout, dir)
	sourceLines := map[string][]string{}
	seenNative := map[string]bool{}
	count, direct := len(expected), 0
	for _, entry := range strings.Split(strings.TrimSpace(run(t, "standard")), "\n") {
		fields := strings.Fields(entry)
		if len(fields) != 7 {
			t.Fatalf("unexpected inventory line: %s", entry)
		}
		name, source, where := fields[0], fields[5], fields[6]
		file, raw, ok := strings.Cut(where, ":")
		line, err := strconv.Atoi(raw)
		if !ok || err != nil || line < 1 || expected[name] != strings.Join(fields[:5], " ")+" "+file {
			t.Fatalf("unexpected declaration %s (wanted %s)", entry, expected[name])
		}
		delete(expected, name)
		if sourceLines[file] == nil {
			sourceLines[file] = strings.Split(string(read(t, filepath.Join(dir, file))), "\n")
		}
		if line > len(sourceLines[file]) {
			t.Fatalf("invalid source location %s", where)
		}
		heading := strings.TrimSpace(sourceLines[file][line-1])
		requireText(t, heading, name[strings.LastIndex(name, ".")+1:], "⇐")
		native := "⇐ native." + strings.TrimSuffix(filepath.Base(file), ".hap") + name[strings.LastIndexByte(name, '.'):]
		switch source {
		case "Hapanta":
			if strings.HasSuffix(heading, native) {
				t.Fatalf("misclassified native binding: %s", name)
			}
		case "native":
			direct++
			if !strings.HasSuffix(heading, native) {
				t.Fatalf("missing binding in %s", heading)
			}
			impl := strings.TrimSpace(run(t, "source", name, "--native", "--path"))
			if filepath.Ext(impl) != ".cpp" {
				t.Fatalf("missing implementation %s: %s", name, impl)
			}
			rel := relativeFile(t, filepath.Join(dir, "native"), impl)
			if !seenNative[impl] {
				sameFileContents(t, impl, filepath.Join(env.root, "runtime", rel))
				seenNative[impl] = true
			}
		default:
			t.Fatalf("unknown source type %s", entry)
		}
	}
	if len(expected) != 0 {
		t.Fatalf("missing declarations: %v", expected)
	}
	requireText(t, reject(t, "source", "std.task.stream.Map", "--native", "--path"), "written in Hapanta")
	requireText(t, run(t, "source", "std.dev.test.WithSource", "--native", "--path"), "resource.cpp")
	requireText(t, run(t, "source", "native.scope.Bracket", "--path"), "resource.cpp")
	paths := strings.TrimSpace(run(t, "source", "std.telemetry.metric.Count", "--native", "--path"))
	requireText(t, paths, "diagnostics.cpp")
	distinct := map[string]bool{}
	for _, path := range strings.Split(paths, "\n") {
		if distinct[path] {
			t.Fatalf("duplicate provider %s", path)
		}
		distinct[path] = true
	}
	requireText(t, reject(t, "source", "std.math.stats.Mean", "--native"), "std.math.stats.Mean")
	requireText(t, reject(t, "source", "std.math.stats.Unknown"), "unknown")
	exe := env.build(t, env.write(t, catalog.program), "all")
	env.success(t, exe, "", "")
	for _, hidden := range []string{"std.gregorian.Civil", "native.fields.AtMost", "native.text.Utf8", "native.text.Normalize", "std.ucd.foldKeys"} {
		requireText(t, reject(t, "check", env.write(t, "Read ← "+hidden+"\n")), hidden)
	}
	t.Logf("Linked %d modules, %d public members, %d Hapanta, %d native", len(catalog.modules), count, count-direct, direct)
}

func copySourceTree(t *testing.T, from, to string) {
	t.Helper()
	err := filepath.WalkDir(from, func(path string, d fs.DirEntry, err error) error {
		if err != nil {
			return err
		}
		dest := filepath.Join(to, relativeFile(t, from, path))
		if d.IsDir() {
			return os.MkdirAll(dest, 0700)
		}
		if !d.Type().IsRegular() {
			return fmt.Errorf("unexpected source entry %s", path)
		}
		return os.WriteFile(dest, read(t, path), 0600)
	})
	if err != nil {
		t.Fatal(err)
	}
}

func mutateSource(t *testing.T, path, original, before, after string) {
	t.Helper()
	if strings.Count(original, before) != 1 || before == after {
		t.Fatalf("edit must match once in %s: %q", path, before)
	}
	edited := strings.Replace(original, before, after, 1)
	save(t, path, edited)
	if string(read(t, path)) != edited {
		t.Fatalf("edit not saved: %s", path)
	}
}

func testEditableLibrary(t *testing.T) {
	// All writes go into a private copy. The staged executable must be
	// able to find both the installed modules and the local link inputs.
	env := installed(t)
	original := filepath.Dir(tool(t))
	root := directory(t, env.work, "toolchain")
	packages := filepath.Join(root, "standard", "packages")
	copySourceTree(t, filepath.Join(original, "standard", "packages"), packages)
	archives, err := filepath.Glob(filepath.Join(original, "hapanta-*.hps"))
	if err != nil || len(archives) == 0 {
		t.Fatalf("missing native support: %v", err)
	}
	items := []string{filepath.Base(tool(t)), "hapanta.local"}
	for _, file := range archives {
		items = append(items, filepath.Base(file))
	}
	for _, item := range items {
		if err := os.WriteFile(filepath.Join(root, item), read(t, filepath.Join(original, item)), 0700); err != nil {
			t.Fatal(err)
		}
	}
	compiler := filepath.Join(root, filepath.Base(tool(t)))
	runLocal := func(args ...string) string {
		t.Helper()
		return strings.TrimSpace(execute(t, false, compiler, args...))
	}
	fail := func(why string, args ...string) { t.Helper(); requireText(t, execute(t, true, compiler, args...), why) }
	// Checking a private module directly must work even when the path is
	// relative to the package. Imports do not confer native provider access.
	private := filepath.Join(packages, "storage", "relational", "helper.hap")
	save(t, private, "Read field ⇐ records.fields.Path field\nSort fields ⇐ here.query.Order fields\n")
	command{dir: filepath.Dir(private), isolated: true}.execute(t, compiler, "check", filepath.Base(private))
	save(t, private, "Read ⇐ native.analysis.Batch\n")
	fail("native.analysis.Batch", "check", private)
	// Target selection may bind a registered pure operation in a private
	// definition of a public source. A field in an ordinary package is
	// never a provider choice, even with the exact same spelling.
	const choice = "native.platform.Select ⟨provider: native.crypto.Digest, portable: hashing.digests.Digest⟩"
	save(t, private, "Read ← native.platform.Select ⟨provider: here.query.Order, portable: here.query.Order⟩\nCheck x ⇐ x Read x\n")
	fail("native.platform.Select", "check", private)
	session := filepath.Join(packages, "web", "backend", "sessions", "websession.hap")
	savedSession := string(read(t, session))
	for _, bad := range []string{
		"native.platform.Select ⟨provider: native.entropy.Read, portable: hashing.digests.Digest⟩",
		"native.platform.Select ⟨provider: native.unknown.Hash, portable: hashing.digests.Digest⟩",
		"native.platform.Select ⟨provider: native.crypto.Digest, portable: native.crypto.Digest⟩",
	} {
		mutateSource(t, session, savedSession, choice, bad)
		fail("expected a pure native operation and a Hapanta verb", "standard", "std.web.session")
	}
	mutateSource(t, session, savedSession, choice, "native.platform.Select ⟨provider: native.crypto.Digest⟩")
	fail("expected a local provider choice", "standard", "std.web.session")
	save(t, session, savedSession)

	// Only a directly returned request can retain its original startup hook.
	// An unrelated pure expression, pure provider or wrong valence must fail.
	jobs := filepath.Join(packages, "application", "jobs", "jobs.hap")
	public := string(read(t, jobs))
	const worker = "queue native.queue.Work ⟨bind: here.worker.Bind, spec: spec⟩"
	requireText(t, runLocal("source", "std.app.jobs.Run"), worker)
	for _, bad := range []string{"spec", "queue native.imaging.Pixels spec", "native.queue.Work spec", "queue native.missing.Work spec"} {
		mutateSource(t, jobs, public, worker, bad)
		fail("wrong valence or request marker for std.app.jobs.Run", "standard", "std.app.jobs")
	}
	save(t, jobs, public)
	// A flat file cannot shadow a registered name or extend a module.
	stray := "Echo word ⇐ word\n"
	save(t, filepath.Join(root, "standard", "text.hap"), stray)
	use := env.write(t, "⎕ std.io.console.Print std.text.Trim std.text.Show 42\n")
	if s := runLocal("run", use); s != "42" {
		t.Fatal(s)
	}
	fail("std.text.Echo", "check", env.write(t, "⎕ std.io.console.Print std.text.Echo \"abc\"\n"))
	actual := filepath.Join(packages, "text", "unicode", "text.hap")
	pristine := string(read(t, actual))
	save(t, actual, pristine+"\n"+stray)
	fail("unknown standard declaration", "standard", "std.text")
	save(t, actual, pristine)
	module := filepath.Clean(runLocal("source", "std.bytes.ReadBig16", "--path"))
	if module != filepath.Join(packages, "core", "bytes", "bytes.hap") {
		t.Fatalf("incorrect toolchain root %s", module)
	}
	originalSource := string(read(t, module))
	before, after := "⟨read: 256 ⊥ octets⟩", "⟨read: 256 ⊥ ⌽ octets⟩"
	requireText(t, runLocal("source", "std.bytes.ReadBig16"), before)
	example := env.write(t, `⎕ Main env ⇐
    ⟨read: n⟩ ↞ std.bytes.ReadBig16 1u8‿2u8
    printed ← ⎕ std.io.console.Print n
    0
`)
	build := func(name, want string) string {
		t.Helper()
		exe := filepath.Join(env.work, name+".exe")
		runLocal("build", example, "-o", exe)
		env.success(t, exe, "", want)
		return exe
	}
	first := build("original", "258")
	mutateSource(t, module, originalSource, before, after)
	requireText(t, runLocal("source", "std.bytes.ReadBig16"), after)
	build("edited", "513")
	env.success(t, first, "", "258")
	mutateSource(t, module, originalSource, "ReadBig16 octets", "⎕ ReadBig16 octets")
	fail("wrong valence or request marker", "check", example)
	mutateSource(t, module, originalSource, "ReadBig16 octets∷u8[·] ⇐", "ReadBig16 octets∷u8[·] ←")
	fail("missing standard declaration", "check", example)
	save(t, module, originalSource)
	manifest := filepath.Join(filepath.Dir(module), "package.hap")
	contents := string(read(t, manifest))
	for _, item := range []struct{ before, after, why string }{
		{"hapanta/core/bytes", "other/bytes", "expected installed hapanta/core/bytes"},
		{"name:", "version: 1, name:", "unknown package field version"},
		{"name:", "edition: 1, name:", "unknown package field edition"},
		{`"bytes"`, `"hiddenbytes"`, "incorrect exposed modules"},
	} {
		mutateSource(t, manifest, contents, item.before, item.after)
		fail(item.why, "check", example)
		fail(item.why, "standard", "std.bytes")
	}
	save(t, manifest, contents)
	checkPackageEdges(t, packages, runLocal, fail, example)
	if err := os.Rename(module, module+".absent"); err != nil {
		t.Fatal(err)
	}
	fail("missing installed file", "standard")
}

func checkPackageEdges(t *testing.T, root string, compile func(...string) string, fail func(string, ...string), example string) {
	t.Helper()
	all := compile("standard", "--packages")
	requireText(t, all, "hapanta/web/backend/server", "hapanta/web/backend/api", "wire=hapanta/formats/json", "hapanta/core/records", "hapanta/formats/scalars")
	modules := compile("standard", "--modules", "hapanta/web/http")
	requireText(t, modules, "std.http.cookie  hapanta/web/http/state  cookie.hap", "std.http.v2  hapanta/web/http/v2  http2.hap")
	excludeText(t, modules, "hapanta/web/websocket", "hapanta/web/backend", "hapanta/formats/")
	group := compile("standard", "--modules", "std.http")
	requireText(t, group, "std.http  hapanta/web/http/core  http.hap", "std.http.cookie", "std.http.v3")
	excludeText(t, group, "std.web.websocket")
	fail("unknown public standard module or family", "standard", "--modules", "std.http1")
	fail("unknown standard module", "standard", "--packages", "std.cookie")
	// A namespace selects its children. An exact module selects its own members,
	// even if it is also a parent. Source inspection needs a concrete module.
	for _, report := range []string{compile("standard", "std.formats"), compile("standard", "--bindings", "std.formats")} {
		requireText(t, report, "std.formats.json.Parse  ", "std.formats.xml.Parse  ")
		excludeText(t, report, "std.geo.json.", "std.cbor.")
	}
	for _, report := range []string{compile("standard", "std.http"), compile("standard", "--bindings", "std.http")} {
		requireText(t, report, "std.http.Method  ")
		excludeText(t, report, "std.http.cookie.Parse", "std.http.v1.")
	}
	versions := compile("standard", "--modules", "std.http.v1")
	requireText(t, versions, "std.http.v1  hapanta/web/http/v1  http1.hap")
	excludeText(t, versions, "std.http.v2", "std.http.v3")
	formats := compile("standard", "--packages", "std.formats")
	requireText(t, formats, "hapanta/formats/xml", "hapanta/formats/json")
	excludeText(t, formats, "hapanta/formats/organizer/")
	cookies := compile("standard", "--packages", "std.http.cookie.Parse")
	if cookies != compile("standard", "--packages", "std.http.cookie") {
		t.Fatal("module and member select different owners")
	}
	requireText(t, cookies, "hapanta/web/http/headers", "hapanta/web/http/state")
	excludeText(t, cookies, "hapanta/network/", "hapanta/security/", "hapanta/web/backend/", "hapanta/web/http/v", "hapanta/web/http/control")
	// Each pseudo-field consumer shares the URI checks through the control package.
	for _, module := range []string{"std.http.v2", "std.http.v3", "std.http.bhttp", "std.web.websocket"} {
		protocol := compile("standard", "--packages", module)
		requireText(t, protocol, "httpcontrol=hapanta/web/http/control", "refs=hapanta/network/uri")
	}
	dav := compile("standard", "--packages", "hapanta/web/dav")
	requireText(t, dav, "hapanta/web/dav/calendar", "hapanta/web/dav/contacts", "hapanta/web/dav/core", "hapanta/formats/xml")
	excludeText(t, dav, "hapanta/web/backend/", "hapanta/web/http/v3")
	fail("unknown public standard module or family", "standard", "--modules", "hapanta/web/htt")
	fail("unknown public standard module or family", "standard", "--modules", "std.htt")
	fail("missing standard workspace member", "standard", "--packages", "hapanta/web/htt")
	fail("invalid standard source argument", "standard", "--modules", "--bindings")
	fail("invalid standard source argument", "standard", "--packages", "--modules")
	fail("invalid standard source argument", "standard", "--modules", "--used", example)
	xml := compile("standard", "--packages", "std.formats.xml")
	requireText(t, xml, "hapanta/formats/xml", "boxes=hapanta/core/boxes", "values=hapanta/formats/scalars", "unicode=hapanta/text/unicode", "math=hapanta/math/numbers", "hapanta/time/civil")
	excludeText(t, xml, "hapanta/core/arrays", "hapanta/web/", "hapanta/formats/json", "hapanta/concurrency/", "hapanta/time/clock", "hapanta/time/zones")
	for _, module := range []string{"std.formats.json", "std.formats.yaml"} {
		formats := compile("standard", "--packages", module)
		requireText(t, formats, "escaping=hapanta/text/escaping")
		excludeText(t, formats, "hapanta/formats/encoding", "hapanta/network/", "hapanta/security/", "hapanta/web/", "hapanta/formats/organizer/")
	}
	uri := compile("standard", "--packages", "std.uri")
	requireText(t, uri, "addresses=hapanta/network/addresses", "escaping=hapanta/text/escaping")
	excludeText(t, uri, "hapanta/network/transport", "hapanta/security/", "hapanta/web/")
	uuid := compile("standard", "--packages", "std.data.uuid")
	requireText(t, uuid, "securehost=hapanta/security/host")
	excludeText(t, uuid, "hapanta/security/cryptography")
	if xml != compile("standard", "--packages", "std.formats.xml.Parse") || xml != compile("standard", "--packages", "hapanta/formats/xml") {
		t.Fatal("package and public entry disagree")
	}
	fail("unknown standard module", "standard", "--packages", "std.ascii")
	fail("unknown standard module", "standard", "--packages", "std")
	fail("unknown standard module", "standard", "--packages", "std.formats.xml.Missing")
	fail("missing standard workspace member", "standard", "--packages", "hapanta/no/such")
	fail("invalid standard source argument", "standard", "--packages", "--bindings")
	fail("invalid standard source argument", "standard", "--bindings", "--packages")
	fail("invalid standard source argument", "standard", "--packages", "--used", example)

	// A module can still have callers after an individual export loses
	// its last use. The report retains zero counts for that case.
	func() {
		file := filepath.Join(root, "core", "boxes", "chunks.hap")
		original := string(read(t, file))
		defer save(t, file, original)
		save(t, file, original+"\nOrphan x ⇐ x\nPrivate x ← x\n")
		helpers := compile("standard", "--helpers", "hapanta/core/boxes")
		requireText(t, helpers, "hapanta/core/boxes/chunks.Append  ", "hapanta/core/boxes/chunks.Orphan  0  packages/core/boxes/chunks.hap:")
		excludeText(t, helpers, "chunks.Private", "hapanta/core/bytes/", "hapanta/formats/")
	}()
	fail("missing standard workspace member", "standard", "--helpers", "hapanta/core/box")
	fail("invalid standard source argument", "standard", "--helpers", "--modules")
	fail("invalid standard source argument", "standard", "--helpers", "--used", example)

	// Check the transitive graph at manifest loading time. None of the
	// altered text/bytes dependencies are required to run ReadBig16.
	check := func(name, before, after, diagnostic string) {
		t.Helper()
		file := filepath.Join(root, name)
		original := string(read(t, file))
		mutateSource(t, file, original, before, after)
		defer save(t, file, original)
		fail(diagnostic, "check", example)
	}
	check("workspace.hap", `"core/bytes"`, `"core/unknown"`, "missing standard workspace member core/bytes")
	check("workspace.hap", `"core/bytes"`, `"core/arrays"`, "duplicate standard workspace member")
	check("workspace.hap", `"core/bytes"`, `"../core/bytes"`, "workspace member must be a relative directory")
	check("core/bytes/package.hap", "hapanta/text/unicode", "hapanta/missing/unicode", "missing from standard workspace")
	check("core/bytes/package.hap", "hapanta/text/unicode", "hapanta/../../unicode", "missing from standard workspace")
	check("core/bytes/package.hap", "hapanta/text/unicode", "hapanta/math/numbers", "duplicate standard dependency")
	check("core/bytes/package.hap", "unicode:", "native:", "reserved dependency name native")
	check("math/numbers/package.hap", "unicode:", `unicode: ⟨from: "1.5"⟩, other:`, "Version ranges are not supported")
	check("core/boxes/package.hap", "needs: ⟨⟩", `needs: ⟨more: "hapanta/core/bytes"⟩`, "standard package dependency cycle")
	// Replace just the peer name. Wrapping a prefix in brackets would
	// create a nested vector when the package adds another export.
	check("text/unicode/package.hap", `"ascii"`, `"privateascii"`, "ascii is private to hapanta/text/unicode")
	check("text/unicode/package.hap", `"ascii"`, `"bytes"`, "incorrect exposed modules")
	check("core/bytes/hexadecimal.hap", "unicode.ascii.HexDigit", "std.text.Show", "standard source must use here or a declared dependency")
	func() {
		manifest := filepath.Join(root, "core", "bytes", "package.hap")
		original := string(read(t, manifest))
		mutateSource(t, manifest, original, "unicode:", "spelling:")
		defer save(t, manifest, original)
		fail("unknown qualified verb unicode.", "check", "std.bytes")
	}()
	func() {
		manifest := filepath.Join(root, "workspace.hap")
		original := string(read(t, manifest))
		mutateSource(t, manifest, original, `"application/jobs" ⋄`, "")
		defer save(t, manifest, original)
		compile("standard", "--packages", "std.formats.xml")
		fail("missing standard workspace member application/jobs", "standard", "--packages")
	}()
	// The graph is loaded on demand. A broken unrelated package is
	// reported by the complete inventory, without entering this build.
	unrelated := filepath.Join(root, "ui", "desktop", "package.hap")
	original := string(read(t, unrelated))
	mutateSource(t, unrelated, original, "hapanta/ui/desktop", "bad/desktop")
	defer save(t, unrelated, original)
	compile("check", example)
	fail("expected installed hapanta/ui/desktop", "standard", "--packages")
}

func testStandardWorkspace(t *testing.T) {
	env := installed(t)
	for _, pkg := range []string{"orders", "shop"} {
		copySourceTree(t, filepath.Join(env.root, "compiler", "tests", "regression", "workspace", pkg), filepath.Join(env.work, pkg))
	}
	save(t, filepath.Join(env.work, "workspace.hap"), `⟨members: "shop"‿"orders"⟩`)
	invoice := filepath.Join(env.work, "shop", "invoice.hap")
	run(t, "check", invoice)
	use := save(t, filepath.Join(env.work, "shop", "use.hap"), `"Original array access" ⊨
    ⟨found: 5⟩ ≡ 5‿6 std.array.At 0
    row ← ⟨id: 42, city: "Ü"⟩
    ((∷ row) std.formats.json.Decode std.formats.json.Encode row) ≡ ⟨decoded: row⟩
`)
	requireText(t, run(t, "test", use), "1 passed")
	for _, name := range []string{"std.math.number.Parse", "std.text.Utf8", "std.bytes.ReadBig16"} {
		save(t, use, "Read ← "+name+"\n")
		run(t, "check", use)
	}
}
