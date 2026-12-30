package app

import (
	"fmt"
	"os"
	"path/filepath"
	"slices"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Inspect relocations in Hapanta's own object, before the runtime and
// system libraries contribute any of their imports.
func importRelocations(t *testing.T, path string, want ...string) {
	t.Helper()
	got, _ := nativeReferences(t, path)
	slices.Sort(got)
	slices.Sort(want)
	if !slices.Equal(got, want) {
		t.Fatalf("got imports %v, want %v", got, want)
	}
}

func TestSystemImports(t *testing.T) {
	t.Run("WidenTag", func(t *testing.T) {
		plan := verifyCells(t, `Project ⟨reading: x⟩ ← ⟨value: ⊥ x⟩
Project ⟨other: n⟩ ← ⟨value: n⟩
Project …_ ← ⟨missing: ⟨⟩⟩
⎕ std.io.console.Print (Project ⟨reading: ¯9223372036854775808i64⟩) ≡ ⟨value: ¯9223372036854775808⟩
⎕ std.io.console.Print (Project ⟨reading: 18446744073709551615u64⟩) ≡ ⟨value: 18446744073709551615⟩
⎕ std.io.console.Print (Project ⟨reading: 5i32‿7i32⟩) ≡ ⟨value: 5‿7⟩
⎕ std.io.console.Print (Project ⟨other: "n"⟩) ≡ ⟨value: "n"⟩
⎕ std.io.console.Print (Project ⟨bad: 9⟩) ≡ ⟨missing: ⟨⟩⟩
`, 5)
		requireText(t, plan, "hp_widen_tag")
	})
	program := source(t, `⎕ Save t ← ⟨deferred: t.clock std.time.Now ⟨⟩⟩
⎕ Expired _ ←
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Save⟩
    ⎕ session.reply.deferred
⎕ Exercise t ←
    work ← t.timer std.time.Sleep ⟨nanoseconds: 912345678901234567890123456789⟩
    ⟨measured: m⟩ ↞ ⎕ t.timer std.time.Measure work
    ⟨ticks: tick⟩ ↞ ⎕ t.timer std.time.Counter ⟨⟩
    ⟨now: n⟩ ↞ ⎕ t.clock std.time.Now ⟨⟩
    ⟨elapsed: m.elapsed.nanoseconds, now: n.unixNanoseconds, tick: tick⟩
⎕ Logical _ ←
    epoch ← ⟨unixNanoseconds: ¯123456789012345678901234567890⟩
    ⟨observed: o⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: epoch, run: Exercise⟩
    events ← ["acquire" ⋄ "measure" ⋄ "sleep" ⋄ "measure" ⋄ "measure" ⋄ "now" ⋄ "release"]
    log ← ⎕ std.io.console.Print o.reply
    o.trace.event ≡ events : 0
    2
⎕ timer Observe arg ←
    ⟨ticks: a⟩ ↞ ⎕ timer std.time.Counter arg
    ⟨ticks: b⟩ ↞ ⎕ timer std.time.Counter arg
    b ≥ a : 0
    4
⎕ First source ←
    ⟨item: bytes⟩ ↞ ⎕ source std.task.stream.Next ⟨⟩
    bytes ≡ b"clock" : 0
    3
⎕ Main env ⇐
    mode ← env.argv[0]
    mode ≡ "logical" : ⎕ Logical ⟨⟩
    mode ≡ "expired" : ⎕ Expired ⟨⟩
    mode ≡ "wrong" : ⎕ env.timer std.time.Now ⟨⟩
    mode ≡ "data" : ⎕ env.clock std.time.Now 1
    mode ≡ "counterdata" : ⎕ env.timer Observe 1
    mode ≡ "counterresource" : ⎕ env.clock Observe ⟨⟩
    mode ≡ "observed" : ⎕ env.timer Observe ⟨⟩
    ⟨relative: path⟩ ↞ std.io.path.Relative "input"
    mode ≡ "file" : ⎕ env.files std.io.fs.WithRead ⟨path: path, run: First⟩
    deferred ← env.clock std.time.Now ⟨⟩
    ⟨now: n⟩ ↞ ⎕ deferred
    delay ← env.timer std.time.Sleep ⟨nanoseconds: 2000000⟩
    ⟨measured: m⟩ ↞ ⎕ env.timer std.time.Measure delay
    first ← ⎕ std.io.console.Print n.unixNanoseconds
    second ← ⎕ std.io.console.Print m.elapsed.nanoseconds
    0
`)
	dir := filepath.Dir(program)
	root := directory(t, dir, "read")
	path := save(t, filepath.Join(root, "input"), "clock")
	for _, mode := range [][]string{nil, {"--no-opt"}} {
		base := filepath.Join(dir, fmt.Sprintf("mode%d", len(mode)))
		exe, obj := nativeOutputNames(base)
		args := []string{"build", program, "-o", exe, "--object", obj, "--grant", "argv", "--grant", "timer", "--grant", "clock", "--grant", "files=read:" + root}
		plan := run(t, append(append([]string{"explain", program, "--ir"}, args[6:]...), mode...)...)
		if len(mode) == 0 {
			requireText(t, plan, "hp_system_now", "hp_system_widen", "hp_system_project")
		} else {
			requireText(t, plan, "hp_system ")
			excludeText(t, plan, "hp_system_now", "hp_system_widen", "hp_system_project")
		}
		run(t, append(args, mode...)...)
		importRelocations(t, obj, "GetSystemTimePreciseAsFileTime", "QueryPerformanceCounter", "QueryPerformanceFrequency", "ReadFile", "CloseHandle")
		start := time.Now()
		fields := strings.Fields(execute(t, false, exe, "real"))
		end := time.Now()
		if len(fields) != 2 {
			t.Fatalf("expected two times, got %q", fields)
		}
		now, err := strconv.ParseInt(fields[0], 10, 64)
		if err != nil || now < start.Add(-time.Millisecond).UnixNano() || now > end.Add(time.Millisecond).UnixNano() || now%100 != 0 {
			t.Fatalf("wrong UTC conversion %s in %v ... %v", fields[0], start, end)
		}
		ns, err := strconv.ParseInt(fields[1], 10, 64)
		if err != nil || ns < 2000000 || ns > end.Sub(start).Nanoseconds()+1000000 {
			t.Fatalf("wrong counter conversion %q", fields[1])
		}
		checkLines(t, execute(t, false, exe, "logical"), []string{"⟨elapsed: 912345678901234567890123456789, now: -123456789012345678901234567890, tick: 912345678901234567890123456789⟩"})
		execute(t, false, exe, "observed")
		execute(t, false, exe, "file")
		if err := os.Rename(path, path+".done"); err != nil {
			t.Fatal(err)
		}
		if err := os.Rename(path+".done", path); err != nil {
			t.Fatal(err)
		}
		for _, tc := range []struct{ arg, want string }{
			{"wrong", "expected a wall clock"}, {"expired", "outside its scope"}, {"data", "clock read requires unit"},
			{"counterdata", "clock read requires unit"}, {"counterresource", "expected a timer"},
		} {
			if message := execute(t, true, exe, tc.arg); !strings.Contains(message, tc.want) {
				t.Fatalf("%s: %s", tc.arg, message)
			}
		}
	}
	t.Run("unused", func(t *testing.T) {
		pure := source(t, `⎕ Main _ ⇐
    reply ← ⎕ std.io.console.Print (⟨unixNanoseconds: 0⟩ std.time.Add ⟨nanoseconds: 3⟩)
    0
`)
		exe, obj := nativeOutputNames(filepath.Join(dir, "pure"))
		run(t, "build", pure, "-o", exe, "--object", obj)
		importRelocations(t, obj)
	})
	t.Run("access", func(t *testing.T) {
		for _, name := range []string{"GetSystemTimePreciseAsFileTime", "QueryPerformanceCounter", "QueryPerformanceFrequency", "ReadFile", "CloseHandle", "GetTickCount"} {
			verb := "native.windows." + name
			for _, decl := range []string{"Direct ← " + verb, "x Direct y ← x " + verb + " y"} {
				result := reject(t, "check", source(t, decl+"\n"))
				if !strings.Contains(result, verb) {
					t.Fatalf("%s: %s", decl, result)
				}
			}
		}
		paths := run(t, "source", "std.time.Now", "--native", "--path")
		for _, name := range []string{"host_calls.hpp", "system.cpp", "time.cpp"} {
			if !strings.Contains(paths, name) {
				t.Fatalf("could not find %s in %q", name, paths)
			}
		}
	})
}
