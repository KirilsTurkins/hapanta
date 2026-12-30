package app

import (
	"fmt"
	"path/filepath"
	"testing"
)

func TestIntegerSlots(t *testing.T) {
	src := source(t, `Combine d ←
    head ← (⊥ d.a) - ⊥ d.b
    factor ← (≢ d.extra) ⌈ 3
    (head × factor) + 17
Square x ←
    y ← ⊥ x
    y × y
Shift x ← ((⊥ x) + 1) - 7
Smaller d ← (⊥ d.a) ⌊ ⊥ d.b
Multiple d ←
    n ← ⊥ d.a
    ⟨sum: n + 4, original: n⟩
⎕ timer Difference request ←
    ⟨ticks: start⟩ ↞ ⎕ timer std.time.Counter ⟨⟩
    reply ← ⎕ request
    ⟨ticks: finish⟩ ↞ ⎕ timer std.time.Counter ⟨⟩
    (finish - start) × 19
⎕ Example t ←
    delay ← t.timer std.time.Sleep ⟨nanoseconds: 123456789012345678901⟩
    ⎕ t.timer Difference delay
⎕ Real env ←
    elapsed ← ⎕ env.timer Difference (std.io.console.Print "once")
    elapsed ≥ 0 : 0
    1
⎕ Main env ⇐
    env.argv[0] ≡ "wrong" : ⎕ env.clock Difference (std.io.console.Print "never")
    env.argv[0] ≡ "real" : ⎕ Real env
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Example⟩
    a ← ⎕ std.io.console.Print session.reply
    b ← ⎕ std.io.console.Print session.trace.event ≡ ["acquire" ⋄ "measure" ⋄ "sleep" ⋄ "measure" ⋄ "release"]
    c ← ⎕ std.io.console.Print Combine ⟨a: 90i32, b: 84u64, extra: "unit"⟩
    d ← ⎕ std.io.console.Print Combine ⟨a: ¯9223372036854775808i64, b: 1u8, extra: 1‿2‿3‿4⟩
    e ← ⎕ std.io.console.Print Combine ⟨a: 18446744073709551615u64, b: ¯3i32, extra: 1‿2‿3‿4‿5⟩
    f ← ⎕ std.io.console.Print Square 9223372036854775807i64
    g ← ⎕ std.io.console.Print Square ¯12i8
    h ← ⎕ std.io.console.Print Shift 9223372036854775807i64
    i ← ⎕ std.io.console.Print (Shift 1i32‿3i32‿7i32) ≡ ¯5‿¯3‿1
    j ← ⎕ std.io.console.Print Smaller ⟨a: 23u32, b: ¯89i32⟩
    k ← ⎕ std.io.console.Print (Multiple ⟨a: 2u8⟩) ≡ ⟨sum: 6, original: 2⟩
    0
`)
	for mode, flags := range [][]string{nil, {"--no-opt"}} {
		exe := filepath.Join(filepath.Dir(src), executableName(fmt.Sprintf("slots%d", mode)))
		permissions := []string{"--grant", "argv", "--grant", "timer", "--grant", "clock"}
		args := append(permissions, flags...)
		plan := run(t, append([]string{"explain", src, "--ir"}, args...)...)
		if mode == 0 {
			requireText(t, plan, "Difference  local exact arithmetic  operations=2", "Combine  local exact arithmetic  operations=4", "Square  local exact arithmetic", "Smaller  local exact arithmetic", "Shift  local exact arithmetic  operations=2")
			excludeText(t, plan, "Multiple  local exact arithmetic")
		} else {
			excludeText(t, plan, "local exact arithmetic")
		}
		run(t, append([]string{"build", src, "-o", exe}, args...)...)
		checkLines(t, execute(t, false, exe, "logical"), []string{
			"2345678991234567899119", "true", "35", "-36893488147419103219", "92233720368547758107",
			"85070591730234615847396907784232501249", "144", "9223372036854775801", "true", "-89", "true",
		})
		checkLines(t, execute(t, false, exe, "real"), []string{"once"})
		failed := execute(t, true, exe, "wrong")
		requireText(t, failed, "expected a timer")
		excludeText(t, failed, "never\n")
	}
}
