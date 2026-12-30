package app

import (
	"fmt"
	"os"
	"path/filepath"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Read workload names from the programs that actually run. Never grant a
// capability just because a fixture mentions it in a comment.
type standardWorkload struct {
	name, file     string
	labels, grants []string
}

func standardWorkloads(t *testing.T, i installation) []standardWorkload {
	t.Helper()
	members := map[string]string{}
	missing := map[string]bool{}
	for _, line := range strings.Split(strings.TrimSpace(i.compiler(t, "standard")), "\n") {
		fields := strings.Fields(line)
		if len(fields) == 0 {
			continue
		}
		member := fields[0]
		dot := strings.LastIndexByte(member, '.')
		if dot < 4 || !strings.HasPrefix(member, "std.") {
			t.Fatalf("unexpected member %q", member)
		}
		members[member] = member[:dot]
		missing[member[:dot]] = true
	}
	dir := filepath.Join(i.root, "library", "tests", "benchmarks")
	files, err := os.ReadDir(dir)
	if err != nil {
		t.Fatal(err)
	}
	label := regexp.MustCompile(`here\.measure\.Run ⟨name: "(std\.[a-zA-Z0-9._/-]+)", work: [a-zA-Z0-9_]+⟩`)
	literals := regexp.MustCompile(`⍝[^\n]*|"(?:[^"\\]|\\.)*"`)
	names := regexp.MustCompile(`\bstd\.[a-zA-Z0-9._]+`)
	var suite []standardWorkload
	for _, file := range files {
		if file.IsDir() || file.Name() == "measure.hap" || filepath.Ext(file.Name()) != ".hap" {
			continue
		}
		w := standardWorkload{name: strings.TrimSuffix(file.Name(), ".hap"), file: filepath.Join(dir, file.Name())}
		src := strings.TrimPrefix(string(read(t, w.file)), "\ufeff")
		first, _, _ := strings.Cut(src, "\n")
		if grants, ok := strings.CutPrefix(first, "⍝ Grants "); ok {
			w.grants = strings.Fields(grants)
		}
		// A label in a comment or a quoted string does not count as a call.
		refs := map[string]bool{}
		for _, name := range names.FindAllString(literals.ReplaceAllString(src, " "), -1) {
			refs[name] = true
		}
		seen := map[string]bool{}
		for _, line := range strings.Split(src, "\n") {
			if !strings.HasPrefix(strings.TrimSpace(line), "_ ← ⎕ env.timer here.measure.Run ") {
				continue
			}
			match := label.FindStringSubmatch(line)
			if match == nil || seen[match[1]] {
				t.Fatalf("%s has a malformed or duplicate workload %q", w.name, line)
			}
			seen[match[1]] = true
			member, _, _ := strings.Cut(match[1], "/")
			module, ok := members[member]
			if !ok || !refs[member] {
				t.Errorf("%s labels a member it does not use or the compiler does not publish: %s", w.name, member)
			}
			delete(missing, module)
			w.labels = append(w.labels, match[1])
		}
		if len(w.labels) == 0 {
			t.Errorf("%s has no measurements", w.name)
		}
		suite = append(suite, w)
	}
	if len(missing) > 0 {
		var list []string
		for name := range missing {
			list = append(list, name)
		}
		sort.Strings(list)
		t.Errorf("modules without a benchmark: %s", strings.Join(list, ", "))
	}
	if len(suite) == 0 || len(members) == 0 {
		t.Fatal("empty benchmark or public inventory")
	}
	return suite
}

func (w standardWorkload) options(t *testing.T, env installation) []string {
	t.Helper()
	flags := []string{"--force", "--grant", "timer", "--grant", "stdout"}
	if *reference {
		flags = append(flags, "--no-opt")
	}
	for _, grant := range w.grants {
		switch grant {
		case "deploy":
			// Only the installer location probe needs deployment authority.
			if w.name != "deployment" {
				t.Fatalf("unexpected deployment grant in %s", w.name)
			}
		case "child":
			// The grant is fixed to a newly built, grant-free child.
			file := env.write(t, "⎕ Main _ ⇐ 7\n")
			grant = "spawn=" + env.build(t, file, "exit status", "--force")
		case "scratch":
			dir := t.TempDir()
			save(t, filepath.Join(dir, "sample"), strings.Repeat("x", 4096))
			if w.name == "filesystem_tree" {
				for i := range 4 {
					child := directory(t, dir, fmt.Sprintf("dir%d", i))
					for n := range 32 {
						save(t, filepath.Join(child, fmt.Sprintf("%02d.dat", n)), "")
					}
				}
			}
			if w.name == "source_tree" {
				save(t, filepath.Join(dir, "sample.hap"), "Square x ← x × x\n")
			}
			grant = "files=manage:" + dir
		case "ipc=pipe", "ipc=shared", "ipc=semaphore", "ipc=queue":
			grant += fmt.Sprintf(":hapanta_bench_%d_%d", os.Getpid(), time.Now().UnixNano())
		case "network=udp-listen:127.0.0.1:0", "entropy", "vault=hapanta-bench-nonexistent", "meter", "user", "system", "lifecycle", "debug":
		default:
			t.Fatalf("unexpected benchmark grant %q", grant)
		}
		flags = append(flags, "--grant", grant)
	}
	return flags
}

// Timings are evidence for comparisons on one host. The test only checks
// coverage, successful execution, sample names and the ordering of results.
func TestStandardBenchmarks(t *testing.T) {
	i := installed(t)
	suite := standardWorkloads(t, i)
	for _, w := range suite {
		t.Run(w.name, func(t *testing.T) {
			env := installed(t)
			exe := env.build(t, w.file, w.name, w.options(t, env)...)
			input := ""
			if w.name == "console_numbers" {
				for _, word := range []string{"-12345 ", "15.625 ", "1.25e-4 "} {
					input += strings.Repeat(strings.Repeat(word, 512)+"\n", 8)
				}
			}
			out, stderr := env.invoke(t, exe, input, 0)
			if stderr != "" && w.name != "task_scopes" {
				t.Errorf("unexpected diagnostics: %.400s", stderr)
			}
			lines := strings.Split(strings.TrimSpace(out), "\n")
			if len(lines) != len(w.labels) {
				t.Fatalf("expected %d measurements, got %.400s", len(w.labels), out)
			}
			for n, line := range lines {
				fields := strings.Fields(line)
				if len(fields) != 4 || fields[0] != w.labels[n] {
					t.Fatalf("expected %s, got %q", w.labels[n], line)
				}
				var ns [3]uint64
				for j, word := range fields[1:] {
					v, err := strconv.ParseUint(word, 10, 64)
					if err != nil {
						t.Fatalf("invalid time in %q", line)
					}
					ns[j] = v
				}
				if ns[0] < ns[1] || ns[0] > ns[2] {
					t.Errorf("median outside sample range: %q", line)
				}
				t.Log(line)
			}
		})
	}
}
