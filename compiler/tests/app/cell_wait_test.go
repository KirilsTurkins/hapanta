package app

import (
	"fmt"
	"testing"
)

func TestCellWait(t *testing.T) {
	t.Run("revisions", testAwaitRevisions)
	t.Run("races", testAwaitRaces)
	t.Run("deadline", testAwaitDeadline)
}

func testAwaitRevisions(t *testing.T) {
	verifyCells(t, `⎕ Check _ ←
    cell ← ⎕ ⍞ 4
    other ← ⎕ ⍞ 4
    first ← ⎕ cell ⍞ ⟨⟩
    saved ← cell ⍞ ⟨after: first.revision⟩
    denied ← ⎕ other ⍞ ⟨after: first.revision⟩
    bogus ← ⎕ cell ⍞ ⟨after: "invalid"⟩
    unchanged ← ⎕ cell ⍞ ⟨revision: first.revision, value: 4⟩
    same ← ⎕ saved
    next ← ⎕ cell std.task.Update {⍵ + 1}
    after ← ⎕ cell ⍞ ⟨after: first.revision⟩
    restored ← ⎕ cell std.task.Update {⍵ - 1}
    last ← ⎕ saved
    a ← ⎕ std.io.console.Print denied ≡ ⟨rejected: ⟨⟩⟩
    b ← ⎕ std.io.console.Print denied ≡ bogus
    c ← ⎕ std.io.console.Print same.changed ≡ unchanged.committed
    d ← ⎕ std.io.console.Print after.changed ≡ next.committed
    e ← ⎕ std.io.console.Print last.changed ≡ restored.committed
    f ← ⎕ std.io.console.Print (first.value = last.changed.value) ∧ first.revision ≢ last.changed.revision
    ⎕ std.io.console.Print same.changed.value ≠ after.changed.value
⎕ Check 0
`, 7)
}

func testAwaitRaces(t *testing.T) {
	verifyCells(t, `⎕ round Change i ←
    ⟨committed: next⟩ ↞ ⎕ round.cell ⍞ ⟨revision: round.revision, value: round.value⟩
    next
⎕ round Worker i ←
    i = round.writer : ⎕ round Change i
    ⟨changed: result⟩ ↞ ⎕ round.cell ⍞ ⟨after: round.revision⟩
    result
⎕ cell Repeat n ←
    n = 0 : true
    start ← ⎕ cell ⍞ ⟨⟩
    round ← ⟨cell: cell, revision: start.revision, writer: 2 ∣ n, value: n⟩
    seen ← ⎕ std.task.EachBounded ⟨items: ⍳ 12, limit: 8, run: {round Worker ⍵}⟩
    latest ← ⎕ cell ⍞ ⟨⟩
    Right ticket ← ticket ≡ latest.revision
    ¬ ∧/ Right¨ seen.revision : false
    ¬ ∧/ seen.value = n : false
    ⎕ cell Repeat n - 1
⎕ Check _ ←
    cell ← ⎕ ⍞ 0
    ok ← ⎕ cell Repeat 73
    ⎕ std.io.console.Print ok
⎕ Check 0
`, 1)
}

func testAwaitDeadline(t *testing.T) {
	i := installed(t)
	app := i.write(t, `⎕ Fail x ← ↯ "child rejected"
⎕ env Exercise t ←
    cell ← ⎕ ⍞ 1
    snapshot ← ⎕ cell ⍞ ⟨⟩
    read ← cell ⍞ ⟨after: snapshot.revision⟩
    blocked ← ⎕ t.timer std.task.Within ⟨duration: ⟨nanoseconds: 3000000⟩, work: read⟩
    delayed ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 3000000⟩, work: read⟩
    same ← ⎕ cell ⍞ ⟨⟩
    new ← ⎕ cell std.task.Update {⍵ + 2}
    ready ← ⎕ read
    now ← ⎕ t.timer std.time.Counter ⟨⟩
    (blocked ≡ ⟨expired: ⟨⟩⟩) ∧ (delayed ≡ blocked) ∧ (snapshot ≡ same) ∧ (ready.changed ≡ new.committed) ∧ now.ticks = 3000000
⎕ Cancel _ ←
    cell ← ⎕ ⍞ 1
    start ← ⎕ cell ⍞ ⟨⟩
    read ← cell ⍞ ⟨after: start.revision⟩
    ⎕ std.task.All [read ⋄ (Fail 0)]
⎕ Main env ⇐
    env.argv[0] ≡ "cancel" : ⎕ Cancel 0
    simulation ← std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: {env Exercise ⍵}⟩
    ⟨completed: test⟩ ↞ ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 1000000000⟩, work: simulation⟩
    ⎕ std.io.console.Print test.observed.reply
`)
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("wait%d", k), append([]string{"--grant", "argv", "--grant", "timer"}, mode...)...)
		out, msg := i.invoke(t, exe, "", 0, "deadline")
		if out != "true\n" || msg != "" {
			t.Fatalf("after deadline, got %q %q", out, msg)
		}
		_, msg = i.invoke(t, exe, "", 1, "cancel")
		requireText(t, msg, "child rejected")
	}
}
