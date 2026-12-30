package app

import (
	"fmt"
	"path/filepath"
	"testing"
)

// Both reads must remain at their original call sites. In particular,
// a failed import must not cause another attempt, and an alternative
// provider must receive every operation even when the arguments agree.
func TestRepeatedQueries(t *testing.T) {
	src := source(t, `
⎕ timer Span request ←
    ⟨ticks: start⟩ ↞ ⎕ timer std.time.Counter ⟨⟩
    result ← ⎕ request
    ⟨ticks: finish⟩ ↞ ⎕ timer std.time.Counter ⟨⟩
    finish - start

⎕ timer Mixed arg ←
    ⟨ticks: a⟩ ↞ ⎕ timer std.time.Counter ⟨⟩
    ⟨ticks: b⟩ ↞ ⎕ timer std.time.Counter arg
    b - a

⎕ Fixture t ←
    ⎕ t.timer Span (t.timer std.time.Sleep ⟨nanoseconds: 12800440000000000000000000000⟩)
⎕ Timed timer ←
    elapsed ← ⎕ timer Span (timer std.time.Sleep ⟨nanoseconds: 5000000⟩)
    elapsed > 0 : 0
    1
⎕ Main env ⇐
    env.argv[0] ≡ "real" : ⎕ Timed env.timer
    env.argv[0] ≡ "bad" : ⎕ env.timer Mixed 0
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Fixture⟩
    a ← ⎕ std.io.console.Print session.reply
    b ← ⎕ std.io.console.Print session.trace.event ≡ ["acquire" ⋄ "measure" ⋄ "sleep" ⋄ "measure" ⋄ "release"]
    0
`)
	for i, flags := range bothModes {
		base := filepath.Join(filepath.Dir(src), fmt.Sprintf("clock%d", i))
		exe, obj := nativeOutputNames(base)
		args := append([]string{"--grant", "argv", "--grant", "timer"}, flags...)
		plan := run(t, append([]string{"explain", src, "--ir"}, args...)...)
		run(t, append([]string{"build", src, "-o", exe, "--object", obj}, args...)...)
		if i == 0 {
			requireText(t, plan, "Span  repeated signed queries=1")
			excludeText(t, plan, "Mixed  repeated signed queries")
			_, direct := nativeReferences(t, obj)
			calls := direct["$win64_QueryPerformanceCounter"]
			if calls != 2 {
				t.Fatalf("expected two direct counter calls, found %d", calls)
			}
		} else {
			excludeText(t, plan, "repeated signed queries")
		}
		checkLines(t, execute(t, false, exe, "logical"), []string{"12800440000000000000000000000", "true"})
		if out := execute(t, false, exe, "real"); out != "" {
			t.Fatalf("unexpected output from real timer %q", out)
		}
		requireText(t, execute(t, true, exe, "bad"), "clock read requires unit")
	}
}
