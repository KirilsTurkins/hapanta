package app

import (
	"fmt"
	"testing"
)

// Use a real outer limit to make a stalled simulated deadline observable.
func TestVirtualWait(t *testing.T) {
	code := source(t, `⎕ time Exercise q ←
    take ← q std.task.channel.Receive ⟨⟩
    send ← q std.task.channel.Send 1
    short ← ⟨nanoseconds: 37⟩
    blocked ← ⎕ time.timer std.task.Within ⟨duration: short, work: take⟩
    pair ← std.task.All [take ⋄ take]
    twice ← ⎕ time.timer std.task.Within ⟨duration: short, work: pair⟩
    waking ← std.task.All [take ⋄ send]
    ready ← ⎕ time.timer std.task.Within ⟨duration: short, work: waking⟩
    now ← ⎕ time.timer std.time.Counter ⟨⟩
    (blocked ≡ ⟨expired: ⟨⟩⟩) ∧ (twice ≡ blocked) ∧ ("completed" ⍙ ready).exists ∧ now.ticks = 74
⎕ Simulate time ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: {time Exercise ⍵}⟩
⎕ Main env ⇐
    simulated ← std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Simulate⟩
    seen ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 1000000000⟩, work: simulated⟩
    ⎕ std.io.console.Print seen.completed.observed.reply
`)
	i := installed(t)
	for k, mode := range bothModes {
		exe := i.build(t, code, fmt.Sprintf("virtual%d", k), append([]string{"--grant", "timer"}, mode...)...)
		for range 6 {
			i.success(t, exe, "", "true")
		}
	}
}
