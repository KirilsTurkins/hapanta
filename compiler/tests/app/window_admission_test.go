package app

import (
	"fmt"
	"testing"
)

// Use the semantic window fixture so all checks run without a screen.
func TestWindowAdmission(t *testing.T) {
	i := installed(t)
	input := i.write(t, `Draw n ← std.ui.Text std.text.Show n
window ← std.ui.desktop.Window ⟨key: "x", title: "Test", draw: Draw⟩
n Good event ← std.ui.desktop.Stay n
n Plain event ← n
n Extra event ← ⟨stay: n, next: n⟩
n Unknown event ← ⟨reload: n⟩
program ← std.ui.desktop.Program ⟨initial: 1, windows: {[window]}, update: Good⟩
Case mode ←
    mode ≡ "mixed" : program ∪ ⟨draw: Draw⟩
    mode ≡ "many" : program ∪ ⟨windows: {[33] std.array.Fill window}⟩
    mode ≡ "keys" : program ∪ ⟨windows: {window‿window}⟩
    mode ≡ "callback" : program ∪ ⟨update: 42⟩
    mode ≡ "extra" : program ∪ ⟨update: Extra⟩
    mode ≡ "unknown" : program ∪ ⟨update: Unknown⟩
    ⟨initial: 1, draw: Draw, update: Plain⟩

⎕ Save port ←
    Send ← port.send
    Send ⟨event: 1⟩
⎕ Escaped spec ←
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithWindow ⟨program: spec, run: Save⟩
    ⎕ session.reply
⎕ Main env ⇐
    name ← env.argv[0]
    name ≡ "escaped" : ⎕ Escaped program
    spec ← ⟨program: Case name, events: [⟨event: 1⟩]⟩
    result ← ⎕ std.dev.test.WithWindow spec
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, input, fmt.Sprintf("window%d", k), append([]string{"--grant", "argv"}, mode...)...)
		for _, tc := range []struct{ name, why string }{
			{"mixed", "expected a serial view or a desktop program"},
			{"many", "more than 32 windows"},
			{"keys", "invalid or duplicate window key"},
			{"callback", "expected one desktop verb"},
			{"extra", "expected one desktop transition"},
			{"unknown", "unknown desktop transition"},
			{"serial", "a serial update must return a request"},
			{"escaped", "outside its scope"},
		} {
			t.Run(fmt.Sprintf("%d/%s", k, tc.name), func(t *testing.T) {
				out, err := i.invoke(t, exe, "", 1, tc.name)
				if out != "" {
					t.Fatalf("unexpected output %q", out)
				}
				requireText(t, err, tc.why)
			})
		}
	}
}
