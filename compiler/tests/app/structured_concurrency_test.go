package app

import (
	"fmt"
	"testing"
)

// Use real parked monitor operations. No sleep is used to establish a
// scheduling order. The outer deadline also bounds broken implementations.
func TestStructuredConcurrency(t *testing.T) {
	i := installed(t)
	app := i.write(t, `⎕ Save port ←
    Get ← port.use
    ⟨later: Get ⟨⟩⟩
⎕ SaveQueue q ← ⟨later: std.task.channel.Select [q]⟩
⎕ Echo x ← x
⎕ Abort _ ← ↯ "child fault"
⎕ Fault q ← ⎕ std.task.Race [(q std.task.channel.Receive ⟨⟩) ⋄ (Abort 0)]
⎕ timer Interrupt q ←
    ⎕ Client port ←
        Get ← port.use
        _ ← ⎕ timer std.task.Within ⟨duration: ⟨nanoseconds: 100000000⟩, work: Get ⟨⟩⟩
        ⎕ Get ⟨⟩
    ⎕ std.task.Once ⟨work: q std.task.channel.Receive ⟨⟩, run: Client⟩
⎕ Mark _ ← ⎕ std.io.console.Print 77
⎕ Wrong q ←
    _ ← ⎕ q std.task.channel.TrySend 1
    ⎕ q std.task.channel.TrySend "bad"
⎕ a SelectBoth b ←
    _ ← ⎕ a std.task.channel.Send 2
    _ ← ⎕ b std.task.channel.Send 3
    queues ← a‿b
    chosen ← ⎕ std.task.channel.Select queues
    other ← ⎕ queues[1 - chosen.index] std.task.channel.TryReceive ⟨⟩
    5 = chosen.reply.item + other.item
⎕ timer Test q ←
    blocked ← q std.task.channel.Receive ⟨⟩
    winner ← ⎕ std.task.Race [blocked ⋄ (Echo 41)]
    later ← ⎕ std.task.FirstSuccess ⟨jobs: [blocked ⋄ (Echo 0) ⋄ (Echo 42)], accept: {⍵ ≡ 42}⟩
    span ← ⟨nanoseconds: 30000000⟩
    expired ← ⎕ timer std.task.Within ⟨duration: span, work: std.task.channel.Select [q]⟩
    both ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: {q SelectBoth ⍵}⟩
    ⎕ Step n ←
        n < 2 : ⟨item: ⟨state: n + 1, value: n⟩⟩
        ⎕ blocked
    Source n ← std.task.stream.Unfold ⟨initial: n, step: Step⟩
    First s ← s std.task.stream.Next ⟨⟩
    timing ← ⟨timer: timer, duration: span, run: First⟩
    batch ← ⎕ (Source 1) std.task.stream.Window timing
    quiet ← ⎕ (Source 1) std.task.stream.Debounce timing
    flush ← ⎕ (std.task.stream.From 1‿2‿3) std.task.stream.Debounce timing ∪ ⟨duration: ⟨nanoseconds: 5000000000⟩⟩
    merged ← ⎕ std.task.stream.Merge ⟨left: Source 2, right: std.task.stream.From [8], run: First⟩
    races ← (winner ≡ ⟨index: 1, reply: 41⟩) ∧ later ≡ ⟨index: 2, reply: 42⟩
    timed ← (batch ≡ ⟨item: [1]⟩) ∧ (quiet ≡ ⟨item: 1⟩) ∧ flush ≡ ⟨item: 3⟩
    races ∧ timed ∧ both ∧ (expired ≡ ⟨expired: ⟨⟩⟩) ∧ merged ≡ ⟨item: 8⟩
⎕ timer TestScope _ ←
    job ← std.task.channel.WithChannel ⟨capacity: 1, run: {timer Test ⍵}⟩
    reply ← ⎕ timer std.task.Within ⟨duration: ⟨nanoseconds: 10000000000⟩, work: job⟩
    ⎕ std.io.console.Print reply ≡ ⟨completed: true⟩
⎕ Run env ←
    code ← env.argv[0]
    code ≡ "empty" : ⎕ std.task.Race []
    code ≡ "invalid" : ⎕ std.task.Race (⊂ Mark 0)‿(⊂ 1)
    code ≡ "wide" : ⎕ std.task.Race Mark¨ ⍳ 65
    code ≡ "interrupt" : ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: {env.timer Interrupt ⍵}⟩
    code ≡ "fault" : ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Fault⟩
    code ≡ "type" : ⎕ std.task.channel.WithChannel ⟨capacity: 2, run: Wrong⟩
    code ≡ "map" : ⎕ (std.task.stream.From []) std.task.stream.ParallelMap ⟨limit: 0, apply: Echo⟩
    code ≡ "window" : ⎕ (std.task.stream.From []) std.task.stream.Window ⟨count: 0, run: Echo⟩
    code ≡ "time" : ⎕ (std.task.stream.From []) std.task.stream.Debounce ⟨timer: env.timer, duration: ⟨nanoseconds: 0⟩, run: Echo⟩
    code ≡ "retry" : ⎕ env.timer std.task.Retry ⟨attempts: 0⟩
    code ≡ "ok" : ⎕ env.timer TestScope ⟨⟩
    once ← ⎕ std.task.Once ⟨work: Mark 0, run: Save⟩
    code ≡ "once" : ⎕ once.later
    saved ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: SaveQueue⟩
    ⎕ saved.later
⎕ Main env ⇐
    _ ← ⎕ Run env
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("structured%d", k), append([]string{"--grant", "argv", "--grant", "timer"}, mode...)...)
		out, msg := i.invoke(t, exe, "", 0, "ok")
		if out != "true\n" || msg != "" {
			t.Fatalf("scope checks returned %q %q", out, msg)
		}
		for id, want := range map[string]string{
			"interrupt": "once initialization aborted",
			"empty":     "at least one request", "wide": "at most 64", "invalid": "expected a request description",
			"fault": "child fault", "type": "channel message form changed", "once": "outside its scope", "select": "outside its scope",
			"map": "positive concurrency", "window": "positive count", "time": "positive stream duration", "retry": "positive attempt",
		} {
			out, msg := i.invoke(t, exe, "", 1, id)
			if out != "" {
				t.Fatalf("%s had unexpected effects: %q", id, out)
			}
			requireText(t, msg, want)
		}
	}
}
