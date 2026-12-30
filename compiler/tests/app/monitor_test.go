package app

import (
	"fmt"
	"testing"
)

func TestMonitor(t *testing.T) {
	t.Run("transitions", testMonitorTransitions)
	t.Run("scope", testMonitorScope)
	t.Run("cancellation", testMonitorCancellation)
}

func testMonitorTransitions(t *testing.T) {
	// All workers first wait on the same closed gate. Opening it makes
	// every update eligible but each worker still needs its own ticket.
	plan := verifyCells(t, `state Reserve event ←
    event ≡ "read" : ⟨reply: state.next⟩
    event ≡ "open" : ⟨reply: state.next, next: ⟨next: state.next, open: true⟩⟩
    ¬ state.open : ⟨wait: ⟨⟩⟩
    ⟨reply: state.next, next: ⟨next: state.next + 1, open: true⟩⟩
⎕ Run port ←
    Use ← port.use
    ⎕ Worker i ←
        i = 1 : ⎕ Use "open"
        ⎕ Use "take"
    first ← ⎕ Use "read"
    issued ← ⎕ std.task.EachBounded ⟨items: ⍳ 8, run: Worker, limit: 8⟩
    later ← ⎕ std.task.EachBounded ⟨items: 10 + ⍳ 513, run: Worker, limit: 8⟩
    final ← ⎕ Use "read"
    ⟨first: first, issued: issued, later: later, final: final⟩
⎕ Check _ ←
    answer ← ⎕ ⟨next: 10, open: false⟩ std.task.WithMonitor ⟨step: Reserve, run: Run⟩
    accepted ← answer.issued[(⍳ 8) ≠ 1]
    a ← ⎕ std.io.console.Print answer.first = 10
    b ← ⎕ std.io.console.Print answer.issued[1] = 10
    c ← ⎕ std.io.console.Print accepted[⍋ accepted] ≡ 10 + ⍳ 7
    d ← ⎕ std.io.console.Print answer.later[⍋ answer.later] ≡ 17 + ⍳ 513
    ⎕ std.io.console.Print answer.final = 530
⎕ Check 0
`, 5)
	requireText(t, plan, "hp_std_scope_Bracket")
}

func testMonitorScope(t *testing.T) {
	i := installed(t)
	app := i.write(t, `x Step y ← ⟨next: x + y, reply: x⟩
⎕ x Effect y ← ⟨reply: 0⟩
x Bad y ← ⟨state: 9, reply: 9⟩
x Both y ← ⟨wait: ⟨⟩, reply: 1⟩
x Wrong y ← ⟨wait: true⟩
x Pattern y ← ⟨next: i32, reply: 9⟩
x BadResult y ← 0
⎕ Save port ←
    Use ← port.use
    ⟨saved: Use 2, port: port⟩
⎕ Apply port ←
    Use ← port.use
    before ← ⎕ Use 2
    ⎕ Use 3
⎕ Open n ←
    printed ← ⎕ std.io.console.Print "opened"
    ⟨opened: n⟩
⎕ Release n ←
    printed ← ⎕ std.io.console.Print n
    ⟨closed: ⟨⟩⟩
last Finish reply ← last + reply
⎕ Check mode ←
    mode ≡ "release" : ⎕ (Open 40) std.task.Using ⟨step: Step, run: Apply, finish: Finish, release: Release⟩
    mode ≡ "mixed" : ⎕ (Open 0) std.task.Using ⟨step: Step, use: Step, run: Apply, release: Release⟩
    mode ≡ "effect" : ⎕ (Open 0) std.task.Using ⟨step: Effect, run: Apply, release: Release⟩
    mode ≡ "both" : ⎕ 0 std.task.WithMonitor ⟨step: Both, run: Apply⟩
    mode ≡ "wrong" : ⎕ 0 std.task.WithMonitor ⟨step: Wrong, run: Apply⟩
    mode ≡ "bad" : ⎕ 0 std.task.WithMonitor ⟨step: Bad, run: Apply⟩
    mode ≡ "pattern" : ⎕ 0 std.task.WithMonitor ⟨step: Pattern, run: Apply⟩
    mode ≡ "result" : ⎕ 0 std.task.WithMonitor ⟨step: BadResult, run: Apply⟩
    saved ← ⎕ 0 std.task.WithMonitor ⟨step: Step, run: Save⟩
    mode ≡ "saved" : ⎕ saved.saved
    ⎕ Apply saved.port
⎕ Main env ⇐
    reply ← ⎕ Check env.argv[0]
    printed ← ⎕ std.io.console.Print reply
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("monitor%d", k), append([]string{"--grant", "argv"}, mode...)...)
		out, err := i.invoke(t, exe, "", 0, "release")
		if out != "opened\n45\n87\n" || err != "" {
			t.Fatalf("expected release with last state, got %q %q", out, err)
		}
		for id, fragment := range map[string]string{
			"mixed": "both use and step", "effect": "step must be pure", "both": "a waiting step",
			"wrong": "a waiting step", "bad": "return reply", "result": "return a reply",
			"pattern": "state must be concrete", "saved": "outside its scope", "leaked": "outside its scope",
		} {
			out, msg := i.invoke(t, exe, "", 1, id)
			if out != "" {
				t.Fatalf("unexpected effects in %s: %q", id, out)
			}
			requireText(t, msg, fragment)
		}
	}
}

func testMonitorCancellation(t *testing.T) {
	i := installed(t)
	app := i.write(t, `state Take msg ←
    msg ≡ "read" : ⟨reply: state⟩
    msg ≡ "fill" : ⟨next: state + 1, reply: true⟩
    state = 0 : ⟨wait: ⟨⟩⟩
    ⟨next: state - 1, reply: true⟩
⎕ env Test port ←
    Use ← port.use
    pending ← Use "take"
    expiry ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 6000000⟩, work: pending⟩
    empty ← ⎕ Use "read"
    filled ← ⎕ Use "fill"
    got ← ⎕ pending
    now ← ⎕ Use "read"
    ⎕ std.io.console.Print (expiry ≡ ⟨expired: ⟨⟩⟩) ∧ got ∧ (empty = 0) ∧ now = 0
⎕ Fail x ← ↯ "failed sibling"
⎕ Cancel port ←
    Use ← port.use
    ⎕ std.task.All [(Use "take") ⋄ (Fail 0)]
⎕ Main env ⇐
    env.argv[0] ≡ "cancel" : ⎕ 0 std.task.WithMonitor ⟨step: Take, run: Cancel⟩
    result ← ⎕ 0 std.task.WithMonitor ⟨step: Take, run: {env Test ⍵}⟩
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("waiting%d", k), append([]string{"--grant", "argv", "--grant", "timer"}, mode...)...)
		out, err := i.invoke(t, exe, "", 0, "deadline")
		if out != "true\n" || err != "" {
			t.Fatalf("timeout must leave state intact, got %q %q", out, err)
		}
		_, msg := i.invoke(t, exe, "", 1, "cancel")
		requireText(t, msg, "failed sibling")
	}
}
