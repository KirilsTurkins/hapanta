package app

import (
	"fmt"
	"testing"
)

// A malformed last description must prevent the first request from
// printing. A saved operation must stop working when the fixture ends.
func TestTaskAdmission(t *testing.T) {
	i := installed(t)
	input := i.write(t, `⎕ Print item ← ⎕ std.io.console.Print item
⎕ Escape time ←
    Advance ← time.advance
    Jump ← time.jump
    ⟨advance: Advance ⟨nanoseconds: 1⟩, jump: Jump ⟨nanoseconds: 1⟩⟩
⎕ Main env ⇐
    mode ← env.argv[0]
    first ← Print "should not run"
    mode ≡ "malformed" : ⎕ std.task.All (⊂ first)‿(⊂ 0)
    mode ≡ "axis" : ⎕ std.task.All [first]@[job]
    mode ≡ "limit" : ⎕ std.task.EachBounded ⟨items: ["should not run"], limit: 0, run: Print⟩
    mode ≡ "negative" : ⎕ env.timer std.time.Sleep ⟨nanoseconds: ¯1⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Escape⟩
    ⎕ session.reply.(mode)
`)
	for k, mode := range bothModes {
		flags := append([]string{"--grant", "argv", "--grant", "timer"}, mode...)
		exe := i.build(t, input, fmt.Sprintf("admission%d", k), flags...)
		for _, tc := range []struct{ name, why string }{
			{"malformed", "expected a request description"},
			{"axis", "expected a positional vector"},
			{"limit", "expected a positive concurrency bound"},
			{"negative", "negative sleep interval"},
			{"advance", "outside its scope"},
			{"jump", "outside its scope"},
		} {
			t.Run(fmt.Sprintf("%d/%s", k, tc.name), func(t *testing.T) {
				out, err := i.invoke(t, exe, "", 1, tc.name)
				if out != "" {
					t.Fatalf("request started before admission: %q", out)
				}
				requireText(t, err, tc.why)
			})
		}
	}
}
