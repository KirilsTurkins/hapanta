package app

import (
	"fmt"
	"os/exec"
	"strings"
	"testing"
)

func terminalExit(t *testing.T, mode string, err error, diagnostics string) {
	t.Helper()
	if mode == "fault" {
		exit, ok := err.(*exec.ExitError)
		if !ok || exit.ExitCode() != 1 || !strings.Contains(diagnostics, "terminal probe failure") {
			t.Fatalf("expected application fault, got %v, %s", err, diagnostics)
		}
	} else if err != nil || diagnostics != "" {
		t.Fatalf("terminal exit %v, %s", err, diagnostics)
	}
}

// Use the same entry in redirected and live sessions. The private terminal
// driver sends Down, Tab, an edit, Tab, Space, Tab and Enter.
func TestTerminalInterface(t *testing.T) {
	env := installed(t)
	// Shared view records do not require a desktop backend. Keep the
	// terminal API independently discoverable in the installed catalog.
	requireText(t, env.compiler(t, "standard", "--modules", "std.tui"), "std.tui  hapanta/ui/tui  tui.hap")
	excludeText(t, env.compiler(t, "standard", "--modules", "std.ui"), "hapanta/ui/tui")
	excludeText(t, env.compiler(t, "standard", "--packages", "std.tui"), "hapanta/ui/desktop", "hapanta/ui/windows")
	guide := strings.Join(guideListings(t, env.libraryGuide("ui/terminal.md")), "\n\n")
	demo := string(read(t, fixture(t, "fixtures/ui/terminal")))
	start, _, ok := strings.Cut(demo, "⎕ Main env")
	if !ok {
		t.Fatal("missing terminal demo entry")
	}
	probe := start + `
Invalid mode ←
    size ← ⟨columns: 12, rows: 4⟩
    command ← std.ui.Button ⟨key: "q", label: "Q", event: ⟨quit: true⟩⟩
    m View area ←
        mode ≡ "keys" : std.ui.Column command‿command
        mode ≡ "tracks" : std.tui.Rows ⟨sizes: [1], children: command‿command⟩
        mode ≡ "grid" : std.tui.Grid ⟨key: "q", headings: "Id"‿"Job", row: Row, count: 1, selected: 0, change: Change⟩
        command
    options ← program ∪ ⟨draw: View⟩
    mode ≡ "viewport" : options std.tui.Start ⟨columns: 4096, rows: 65⟩
    mode ≡ "colour" : (options ∪ ⟨palette: ⟨focus: ⟨bg: 256⟩⟩⟩) std.tui.Start size
    options std.tui.Start size
⎕ Main env ⇐
    mode ← (env.argv , [""])[0]
    ¬ mode ∊ ""‿"live"‿"fault"‿"interrupt"‿"wheel"‿"scroll" : ≢ (Invalid mode).keys
    ⎕ Receive model ←
        (mode ≡ "fault") ∧ model.index = 1 : ↯ "terminal probe failure"
        model.connected : ⟨⟩
        other ← ⎕ env.terminal std.io.console.ReadRaw 0
        other ≢ ⟨busy: ⟨⟩⟩ : ↯ "a raw reader could steal terminal input"
        ⟨event: ⟨connected: true⟩⟩
    data ← initial ∪ ⟨connected: false⟩
    active ← program ∪ ⟨initial: data, receive: Receive⟩
    m Band area ←
        Entry i ← std.ui.Heading ⟨text: ("Entry " , (std.text.Show i) , " /")⟩
        body ← std.ui.Column Entry¨ m.index + ⍳ 10
        header ← std.ui.Text "ORBIT  Running"
        std.tui.Rows ⟨sizes: 1‿¯1‿1‿1, children: header‿body‿(std.ui.Text "Note")‿(std.ui.Text "Ctrl+P")⟩
    m Shift input ←
        input ≡ ⟨key: "Down"⟩ : m ∪ ⟨index: 1⟩
        input ≡ ⟨key: "Up"⟩ : m ∪ ⟨index: 0⟩
        m
    Choose _ ←
        mode ≡ "scroll" : active ∪ ⟨draw: Band, input: Shift⟩
        active
    reply ← ⎕ env std.tui.Run Choose ⟨⟩
    reply ≡ ⟨unavailable: ⟨⟩⟩ : 2
    ⟨finished: model⟩ ↞ reply
    after ← ⎕ env.terminal std.io.console.ReadRaw 0
    after ≡ ⟨busy: ⟨⟩⟩ : ↯ "terminal input remained locked"
    Check true ← 0
    Check false ← 3
    mode ∊ "interrupt"‿"scroll" : Check (model.index = 0) ∧ ¬ model.quit
    mode ≡ "wheel" : Check (model.index = 1) ∧ model.quit
    (model.index ≠ 1) ∨ (model.note ≢ "H!🐚i") ∨ ¬ model.connected ∧ model.paused ∧ model.quit : 3
    0
`
	for i, flags := range bothModes {
		t.Run(fmt.Sprintf("mode%d", i), func(t *testing.T) {
			env.test(t, env.write(t, guide), 1, flags...)
			exe := env.build(t, env.write(t, probe), fmt.Sprintf("queue%d", i),
				append([]string{"--grant", "terminal", "--grant", "stdout", "--grant", "argv"}, flags...)...)
			redirected := command{exit: 2, isolated: true, silentExit: true}.execute(t, exe)
			if len(redirected.stdout)+len(redirected.stderr) != 0 {
				t.Fatalf("redirected terminal changed output %q %q", redirected.stdout, redirected.stderr)
			}
			for _, invalid := range []struct{ name, message string }{
				{"viewport", "terminal viewport outside cell budget"},
				{"keys", "duplicate terminal control key"},
				{"tracks", "expected at most 1024 matching terminal tracks"},
				{"grid", "expected one text per terminal column"},
				{"colour", "terminal colour outside 0 to 255"},
			} {
				t.Run(invalid.name, func(t *testing.T) {
					out, err := env.invoke(t, exe, "", 1, invalid.name)
					if out != "" {
						t.Fatalf("unexpected output %q", out)
					}
					requireText(t, err, invalid.message)
				})
			}
			for _, mode := range []string{"live", "fault", "interrupt", "wheel", "scroll"} {
				t.Run(mode, func(t *testing.T) { exerciseTerminal(t, exe, mode) })
			}
		})
	}
}
