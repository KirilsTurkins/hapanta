// Launcher tests own PE inspection, installation, repair and comparison
// against the baseline compiler. The benchmark application owns all worker
// protocols, input generation, timing and result validation.
package qualification

import (
	"context"
	"crypto/sha256"
	"encoding/json"
	"flag"
	"fmt"
	"io/fs"
	"os"
	"os/exec"
	"path/filepath"
	"strings"
	"syscall"
	"testing"
	"unsafe"
)

var releaseCompiler = flag.String("release-compiler", "", "Hapanta compiler for offline launcher checks")

func checkout(t *testing.T) string {
	t.Helper()
	dir, err := filepath.Abs("../../../..")
	requireMeasurement(t, err)
	if _, err := os.Stat(filepath.Join(dir, "tools", "benchmarker", "main.hap")); err != nil {
		t.Fatal(err)
	}
	return dir
}

func scratch(t *testing.T) string {
	t.Helper()
	parent := filepath.Join(checkout(t), "build", "benchmarker")
	requireMeasurement(t, os.MkdirAll(parent, 0700))
	dir, err := os.MkdirTemp(parent, "launcher-")
	requireMeasurement(t, err)
	t.Cleanup(func() { requireMeasurement(t, os.RemoveAll(dir)) })
	return dir
}

func relative(t *testing.T, path string) string {
	name, err := filepath.Rel(checkout(t), path)
	requireMeasurement(t, err)
	return filepath.ToSlash(name)
}

type fixtureSource struct {
	hapanta, resource, resourceSHA256 string
	grants                            []string
}

func stageSource(t *testing.T, ctx context.Context, compiler, family, dir string) (string, fixtureSource) {
	t.Helper()
	root := checkout(t)
	requireMeasurement(t, os.MkdirAll(dir, 0700))
	if family == "runner" {
		stage := scratch(t)
		digest, err := execute(ctx, root, compiler, "run", "tools/benchmarker", "--", "-assemble", relative(t, stage))
		requireMeasurement(t, err)
		files, err := filepath.Glob(filepath.Join(stage, "*.hap"))
		requireMeasurement(t, err)
		for _, name := range files {
			data, err := os.ReadFile(name)
			requireMeasurement(t, err)
			requireMeasurement(t, os.WriteFile(filepath.Join(dir, filepath.Base(name)), data, 0600))
		}
		return digest, fixtureSource{hapanta: "runner.hap", grants: []string{"timer"}}
	}
	app := fixtureSource{hapanta: "hapanta/src/desk/app/main.hap", resource: "resources/application.properties",
		grants: []string{"sink=stderr", "network=listen:127.0.0.1:0;bytes=1073741824;ms=3600000"}}
	src := os.DirFS(filepath.Join(root, "tools", "benchmarker", "suites", "giga"))
	hash := sha256.New()
	requireMeasurement(t, fs.WalkDir(src, "hapanta", func(name string, entry fs.DirEntry, err error) error {
		if err != nil || entry.IsDir() {
			return err
		}
		if filepath.Ext(name) != ".hap" && name != "hapanta/"+app.resource {
			return nil
		}
		data, err := fs.ReadFile(src, name)
		if err != nil {
			return err
		}
		data = []byte(strings.ReplaceAll(string(data), "\r\n", "\n"))
		fmt.Fprintf(hash, "%s %x\n", name, sha256.Sum256(data))
		target := filepath.Join(dir, filepath.FromSlash(name))
		if err := os.MkdirAll(filepath.Dir(target), 0700); err != nil {
			return err
		}
		return os.WriteFile(target, data, 0600)
	}))
	app.resourceSHA256 = measuredDigest(t, filepath.Join(dir, "hapanta", app.resource))
	return fmt.Sprintf("%x", hash.Sum(nil)), app
}

type releaseCase struct{ ID, Folder string }

func (c releaseCase) HTTP() bool { return c.Folder == "giga" }
func catalog(t *testing.T) []releaseCase {
	b, err := os.ReadFile(filepath.Join(checkout(t), "tools", "benchmarker", "design", "catalog.json"))
	requireMeasurement(t, err)
	var cases []releaseCase
	requireMeasurement(t, json.Unmarshal(b, &cases))
	return cases
}

type databaseHost struct{ java, dir string }

func comparisonDB(t *testing.T, ctx context.Context, root string) (databaseHost, string) {
	java, err := exec.LookPath("java")
	requireMeasurement(t, err)
	jar := os.Getenv("H2_JAR")
	if jar == "" {
		jar = filepath.Join(os.Getenv("USERPROFILE"), ".m2", "repository", "com", "h2database", "h2", "2.4.240", "h2-2.4.240.jar")
	}
	dir := filepath.Join(root, "giga")
	host := filepath.Join(dir, "host")
	requireMeasurement(t, os.MkdirAll(host, 0700))
	src := filepath.Join(checkout(t), "tools", "benchmarker")
	for name, file := range map[string]string{
		"host/H2Host.java":    filepath.Join(src, "drivers", "giga", "H2Host.java"),
		"host/statements.sql": filepath.Join(src, "drivers", "giga", "statements.sql"),
		"schema.sql":          filepath.Join(src, "suites", "giga", "schema.sql"), "host/h2.jar": jar,
	} {
		data, err := os.ReadFile(file)
		requireMeasurement(t, err)
		requireMeasurement(t, os.WriteFile(filepath.Join(dir, name), data, 0600))
	}
	digest := measuredDigest(t, filepath.Join(host, "h2.jar"))
	if digest != "29b70e427cc1c40cdc376283adbb0cc62853073797bb5fe5761f81fe73d57ce0" {
		t.Fatal("unexpected H2 driver")
	}
	_, err = execute(ctx, host, "javac", "-encoding", "UTF-8", "-proc:none", "-g:none", "H2Host.java")
	requireMeasurement(t, err)
	return databaseHost{java, dir}, digest
}

func timeRelease(t *testing.T, ctx context.Context, images timingImages, db databaseHost, c releaseCase, size string, pass, cpu, rounds, target, warm int) releaseTrial {
	t.Helper()
	family, prefix := "runner", ""
	if c.HTTP() {
		family, prefix = "giga", "server_"
	}
	dir := scratch(t)
	grant := "spawn=set"
	for i, key := range []string{"hap", "c", "cpp", "rust"} {
		grant += "|" + prefix + key + "|" + images[family][i] + "|" + dir
	}
	args := []string{"run", "tools/benchmarker", "--grant", "env=PATH,USERPROFILE,SystemRoot,TEMP,TMP,NUMBER_OF_PROCESSORS,PROCESSOR_IDENTIFIER"}
	if c.HTTP() {
		grant += "|server_java|" + db.java + "|" + db.dir
		args = append(args, "--grant", "network=connect:127.0.0.1:*;bytes=1073741824;ms=3600000")
	}
	file := filepath.Join(dir, "trial.json")
	args = append(args, "--grant", grant, "--", "-parity", fmt.Sprint(pass), "-case", c.ID, "-size", size, "-cpu", fmt.Sprint(cpu), "-rounds", fmt.Sprint(rounds), "-target-ms", fmt.Sprint(target), "-warmup-ms", fmt.Sprint(warm), "-out", relative(t, file))
	_, err := execute(ctx, checkout(t), *releaseCompiler, args...)
	requireMeasurement(t, err)
	data, err := os.ReadFile(file)
	requireMeasurement(t, err)
	var row releaseTrial
	requireMeasurement(t, json.Unmarshal(data, &row))
	if row.Case != c.ID || row.Size != size || len(row.Marks) != rounds*4 {
		t.Fatal("incomplete launcher measurements")
	}
	return row
}

func execute(ctx context.Context, dir, bin string, args ...string) (string, error) {
	cmd := exec.CommandContext(ctx, bin, args...)
	cmd.Dir = dir
	data, err := cmd.CombinedOutput()
	if err != nil {
		return "", fmt.Errorf("%s %s: %w\n%s", filepath.Base(bin), strings.Join(args, " "), err, data)
	}
	return strings.TrimSpace(string(data)), nil
}

var kernel = syscall.NewLazyDLL("kernel32.dll")
var getAffinity = kernel.NewProc("GetProcessAffinityMask")
var setAffinity = kernel.NewProc("SetProcessAffinityMask")

func lockCPU(cpu int) (func(), error) {
	handle, err := syscall.GetCurrentProcess()
	if err != nil {
		return nil, err
	}
	var old, system uintptr
	ok, _, err := getAffinity.Call(uintptr(handle), uintptr(unsafe.Pointer(&old)), uintptr(unsafe.Pointer(&system)))
	if ok == 0 {
		return nil, err
	}
	ok, _, err = setAffinity.Call(uintptr(handle), uintptr(1)<<cpu)
	if ok == 0 {
		return nil, err
	}
	return func() { setAffinity.Call(uintptr(handle), old) }, nil
}
