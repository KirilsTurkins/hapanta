package app

import (
	"fmt"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

// A copied tool must report its build identity even in an unrelated checkout.
func TestToolVersions(t *testing.T) {
	i := installed(t)
	want := "Hapanta " + strings.TrimSpace(string(read(t, filepath.Join(i.root, "VERSION.txt"))))
	save(t, filepath.Join(i.work, "VERSION.txt"), "99999\n")
	check := func(name, dir, exe string, args ...string) {
		t.Run(name, func(t *testing.T) {
			o := command{dir: dir, isolated: true}.execute(t, exe, args...)
			if got := strings.TrimSpace(string(o.stdout)); got != want || len(o.stderr) != 0 {
				t.Fatalf("expected %q alone, got stdout %q, stderr %q", want, got, o.stderr)
			}
		})
	}
	compiler := tool(t)
	bin := func(name string) string { return filepath.Join(filepath.Dir(compiler), executableName(name)) }
	for _, name := range []string{"fmt", "lint", "lsp", "dap"} {
		check(name, i.work, compiler, name, "--version")
		check("hapanta-"+name, i.work, bin("hapanta-"+name), "--version")
	}
	for _, name := range []string{"new", "account"} {
		check(name, i.work, compiler, name, "--version")
	}
	// Checkout tools can identify themselves without publishing, starting a
	// worker or modifying a report. The portable publisher needs no font API.
	for _, name := range []string{"builder", "installer", "publisher/portable"} {
		check(name, i.root, compiler, "run", "tools/"+name, "--grant", "argv", "--grant", "stdout", "--grant", "files=read:.", "--", "--version")
	}
	check("support", i.root, compiler, "run", "common/support", "--grant", "argv", "--grant", "files=read:.", "--", "--version")
	// A source invocation needs an explicit resource. A working directory
	// containing a different VERSION.txt must never supply a tool's identity.
	formatter := filepath.Join(i.root, "tools", "formatter")
	check("source-resource", i.work, compiler, "run", formatter, "--resource", "toolVersion="+filepath.Join(i.root, "VERSION.txt"), "--", "--version")
	t.Run("missing-resource", func(t *testing.T) {
		o := command{dir: i.work, isolated: true, failure: true}.execute(t, compiler, "run", formatter, "--", "--version")
		requireText(t, string(o.stderr), "--resource toolVersion=VERSION.txt")
		if len(o.stdout) != 0 {
			t.Fatalf("unexpected version without a resource: %q", o.stdout)
		}
	})
	if runtime.GOOS == "windows" {
		check("hapanta-finalize", i.work, bin("hapanta-finalize"), "--version")
		check("provision", i.work, bin("provision"), "--version")
		check("hapanta-launcher", i.work, bin("hapanta-launcher"), "--hapanta", "--version")
		for _, name := range []string{"publisher", "benchmarker", "releaser"} {
			check(name, i.root, compiler, "run", "tools/"+name, "--grant", "files=read:.", "--", "--version")
		}
	}
}

// Compare every ISA ceiling exposed by the native compiler.
var cpuModes = func() [][]string {
	if runtime.GOARCH == "amd64" {
		return [][]string{nil, {"--max256"}, {"--sse2"}, {"--scalar"}, {"--no-opt"}}
	}
	return [][]string{nil, {"--scalar"}, {"--no-opt"}}
}()

// Use ordinary source paths relative to the project root and a clean
// toolchain environment, including for the child applications.
type installation struct {
	root, work string
}

// Use the same physical path as the compiler's source identities.
// In particular, a Windows runner may give Go an 8.3 temporary path.
func sourceDirectory(t testing.TB) string {
	t.Helper()
	root, err := filepath.EvalSymlinks(t.TempDir())
	if err != nil {
		t.Fatal(err)
	}
	return root
}

func installed(t *testing.T) installation {
	t.Helper()
	root, err := filepath.Abs(filepath.Join("..", "..", ".."))
	if err != nil {
		t.Fatal(err)
	}
	return installation{root, directory(t, sourceDirectory(t), "hapanta check λ")}
}

func (i installation) write(t *testing.T, body string) string {
	t.Helper()
	return save(t, filepath.Join(i.work, "case.hap"), body)
}

func (i installation) invoke(t *testing.T, exe, input string, exit int, args ...string) (string, string) {
	t.Helper()
	o := command{isolated: true, dir: i.root, exit: exit, stdin: []byte(input)}.execute(t, exe, args...)
	return strings.ReplaceAll(string(o.stdout), "\r\n", "\n"), strings.ReplaceAll(string(o.stderr), "\r\n", "\n")
}

func (i installation) compiler(t *testing.T, args ...string) string {
	t.Helper()
	out, _ := i.invoke(t, tool(t), "", 0, args...)
	return out
}

func nativeOutputNames(base string) (string, string) {
	if runtime.GOOS == "windows" {
		return executableName(base), base + ".obj"
	}
	return executableName(base), base + ".o"
}

func executableName(name string) string {
	if runtime.GOOS == "windows" {
		return name + ".exe"
	}
	return name
}

func (i installation) build(t *testing.T, src, name string, flags ...string) string {
	t.Helper()
	exe := filepath.Join(i.work, executableName(name))
	i.compiler(t, append([]string{"build", src, "-o", exe}, flags...)...)
	return exe
}

func (i installation) success(t *testing.T, exe, input, want string) {
	t.Helper()
	out, err := i.invoke(t, exe, input, 0)
	if strings.TrimSpace(out) != want || err != "" {
		t.Fatalf("%s with %q\ngot %q stderr %q\nwant %q", exe, input, out, err, want)
	}
}

func (i installation) fails(t *testing.T, exe, input string, why ...string) {
	t.Helper()
	out, err := i.invoke(t, exe, input, 1)
	if out != "" {
		t.Fatalf("%s produced output before fault\n%s\n%s", exe, out, err)
	}
	requireText(t, err, why...)
}

func (i installation) test(t *testing.T, path string, count int, flags ...string) string {
	t.Helper()
	plan := i.compiler(t, append([]string{"test", path, "--verbose"}, flags...)...)
	if strings.Count(plan, "PASS  ") != count || !strings.HasSuffix(strings.TrimSpace(plan), fmt.Sprintf("%d passed", count)) {
		t.Fatalf("expected %d assertions in %s\n%s", count, path, plan)
	}
	return plan
}

func requireText(t *testing.T, s string, parts ...string) {
	t.Helper()
	for _, part := range parts {
		if !strings.Contains(s, part) {
			t.Fatalf("missing %q in\n%s", part, s)
		}
	}
}

func excludeText(t *testing.T, s string, parts ...string) {
	t.Helper()
	for _, part := range parts {
		if strings.Contains(s, part) {
			t.Fatalf("unexpected %q in\n%s", part, s)
		}
	}
}
