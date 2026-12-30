package app

import (
	"flag"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

var streamBaseline = flag.String("stream-baseline", "", "previous compiler for comparing scripted sources and sinks")

func TestStreams(t *testing.T) {
	t.Run("source", testSourceScript)
	t.Run("sink", testSinkScript)
	t.Run("generator", testGenerator)
	t.Run("faults", testStreamFaults)
}

func verifyStreams(t *testing.T, body string, n int) {
	t.Helper()
	plan := verifyCells(t, body, n)
	requireText(t, plan, "hp_std_scope_Bound", "hp_std_scope_Bracket")
	excludeText(t, plan, "hp_std_stream_", "hp_std_test_WithSource", "hp_std_test_WithSink")
	if *streamBaseline == "" {
		return
	}
	app := source(t, body)
	want := make([]string, n)
	for k := range want {
		want[k] = "true"
	}
	for _, mode := range bothModes {
		checkLines(t, execute(t, false, *streamBaseline, append([]string{"run", app}, mode...)...), want)
	}
}

func testSourceScript(t *testing.T) {
	// Keep the terminal intentionally inaccurate. Each view must report
	// the number of items visible at its own boundary.
	body := `stop ← ⊂ ⟨readFailed: ⟨position: 99, reason: "closed"⟩⟩
end ← ⊂ ⟨end: ⟨⟩⟩
Script values ← {⊂ ⟨item: ⍵⟩}¨ values
Double x ← x × 2
Pass x ← 1 = 3 ∣ x
⎕ Pull s ←
    first ← ⎕ (s std.task.stream.Take 0) std.task.stream.Collect 8
    filtered ← s std.task.stream.Filter ⟨keep: Pass⟩
    view ← (filtered std.task.stream.Map ⟨apply: Double⟩) std.task.stream.Batch 3
    block ← ⎕ view std.task.stream.Next ⟨⟩
    failed ← ⎕ view std.task.stream.Next ⟨⟩
    same ← ⎕ view std.task.stream.Next ⟨⟩
    middle ← ⎕ filtered std.task.stream.Next ⟨⟩
    last ← ⎕ s std.task.stream.Next ⟨⟩
    again ← ⎕ s std.task.stream.Next ⟨⟩
    (failed ≡ same) ∧ (again ≡ last) ∧ (first ≡ ⟨collected: []⟩) ∧ (block.item ≡ 2‿8‿14) ∧ (failed ≡ ⟨readFailed: ⟨position: 1, reason: "closed"⟩⟩) ∧ (middle.readFailed.position = 5) ∧ last.readFailed.position = 14
⎕ Collect s ← ⎕ s std.task.stream.Collect 9223372036854775807
⎕ Skip s ← ⎕ s std.task.stream.Collect 0
⎕ Replay _ ←
    input ← (Script ⍳ 14) , [stop]
    ⟨observed: a⟩ ↞ ⎕ std.dev.test.WithSource ⟨events: input, run: Pull, traceLimit: 17⟩
    one ← ⎕ std.io.console.Print a.reply ∧ (a.trace.sequence ≡ ⍳ 17) ∧ (a.trace[1].detail = 0) ∧ a.trace[15].detail = 14
    empty ← [end]
    ⟨observed: b⟩ ↞ ⎕ std.dev.test.WithSource ⟨events: empty, run: Skip⟩
    two ← ⎕ std.io.console.Print (b.reply ≡ ⟨collected: []⟩) ∧ b.trace.event ≡ "acquire"‿"pull"‿"release"
    many ← (Script ⍳ 1033) , [end]
    ⟨observed: c⟩ ↞ ⎕ std.dev.test.WithSource ⟨events: many, run: Collect⟩
    three ← ⎕ std.io.console.Print (c.reply.collected ≡ ⍳ 1033) ∧ (c.trace.sequence ≡ ⍳ 1036) ∧ c.trace[1034].detail = 1033
    partial ← (Script 0‿1‿2) , [stop]
    ⟨observed: d⟩ ↞ ⎕ std.dev.test.WithSource ⟨events: partial, run: Collect⟩
    ⎕ std.io.console.Print d.reply ≡ ⟨readFailed: ⟨position: 3, reason: "closed"⟩⟩
⎕ Replay 0
`
	verifyStreams(t, body, 4)
}

func testSinkScript(t *testing.T) {
	var body strings.Builder
	body.WriteString(`⎕ Output sink ←
`)
	rng := rand.New(rand.NewSource(4002))
	const capacity = 1001
	room := capacity
	var checks []string
	var details []string
	for k := 1; k <= 137; k++ {
		if k%11 == 0 {
			fmt.Fprintf(&body, "    r%d ← ⎕ sink std.io.Flush ⟨⟩\n", k)
			checks = append(checks, fmt.Sprintf("r%d ≡ ⟨flushed: ⟨⟩⟩", k))
			details = append(details, fmt.Sprintf("trace[%d].event ≡ \"flush\"", k))
			continue
		}
		data := strings.Repeat("x", rng.Intn(29))
		n := min(len(data), room)
		room -= n
		fmt.Fprintf(&body, "    r%d ← ⎕ sink std.io.Write b%q\n", k, data)
		if n == len(data) {
			checks = append(checks, fmt.Sprintf("r%d ≡ ⟨written: %d⟩", k, n))
		} else {
			checks = append(checks, fmt.Sprintf("r%d ≡ ⟨writeFailed: ⟨accepted: %d, reason: \"capacity\"⟩⟩", k, n))
		}
		details = append(details, fmt.Sprintf("trace[%d].detail ≡ b%q", k, data[:n]))
	}
	if room != 0 {
		t.Fatal("the test must cross capacity")
	}
	fmt.Fprintf(&body, "    (%s)\n", strings.Join(checks, ") ∧ ("))
	fmt.Fprintf(&body, `⎕ Check _ ←
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithSink ⟨capacity: %d, run: Output⟩
    trace ← session.trace
    ok ← ⎕ std.io.console.Print session.reply ∧ trace.sequence ≡ ⍳ 139
    ⎕ std.io.console.Print (%s)
⎕ Check 0
`, capacity, strings.Join(details, ") ∧ ("))
	verifyStreams(t, body.String(), 2)
}

func testGenerator(t *testing.T) {
	plan := verifyCells(t, `Count n ←
    n < 8000 : ⟨skip: n + 1⟩
    n = 9025 : ⟨end: ⟨⟩⟩
    ⟨item: ⟨value: n, state: n + 1⟩⟩
⎕ Check _ ←
    cursor ← std.task.stream.Unfold ⟨initial: 0, step: Count⟩
    other ← std.task.stream.Unfold ⟨initial: 0, step: Count⟩
    first ← ⎕ cursor std.task.stream.Next ⟨⟩
    second ← ⎕ cursor std.task.stream.Next ⟨⟩
    independent ← ⎕ other std.task.stream.Next ⟨⟩
    data ← ⎕ cursor std.task.stream.Collect 1023
    one ← ⎕ std.io.console.Print (first ≡ independent) ∧ (first.item = 8000) ∧ (second.item = 8001) ∧ data.collected ≡ 8002 + ⍳ 1023
    pulls ← ⎕ ⍞ 0
    ⎕ Produce state ←
        ignore ← ⎕ pulls std.task.Update {⍵ + 1}
        state = 0 : ⟨readFailed: ⟨reason: "read"⟩⟩
        0 = 2 ∣ state : ⟨skip: state - 1⟩
        ⟨item: ⟨state: state - 1, value: state⟩⟩
    events ← std.task.stream.Unfold ⟨initial: 9, step: Produce⟩
    saved ← events std.task.stream.Next ⟨⟩
    before ← ⎕ pulls ⍞ ⟨⟩
    head ← ⎕ saved
    fail ← ⎕ events std.task.stream.Collect 5
    same ← ⎕ saved
    after ← ⎕ pulls ⍞ ⟨⟩
    ⎕ std.io.console.Print (head.item = 9) ∧ (before.value = 0) ∧ (after.value = 10) ∧ (same ≡ fail) ∧ fail ≡ ⟨readFailed: ⟨position: 5, reason: "read"⟩⟩
⎕ Check 0
`, 2)
	requireText(t, plan, "hp_stateful", "hp_recur", "hp_tail_join")
	excludeText(t, plan, "hp_std_stream_")
}

func testStreamFaults(t *testing.T) {
	env := installed(t)
	app := env.write(t, `Keep s ← s
⎕ SaveRead s ← ⟨later: s std.task.stream.Next ⟨⟩⟩
⎕ SaveWrite s ← ⟨later: s std.io.Write b""⟩
⎕ SaveFlush s ← ⟨later: s std.io.Flush ⟨⟩⟩
⎕ One s ← ⎕ s std.task.stream.Next ⟨⟩
⎕ Collect s ← ⎕ s std.task.stream.Collect 4
⎕ Action x ← x
⎕ Bad s ← ⎕ (s std.task.stream.Map ⟨apply: Action⟩) std.task.stream.Next ⟨⟩
Invalid x ← ⟨unknown: x⟩
Always x ← ⟨skip: x⟩
⎕ Endless _ ← ⎕ (std.task.stream.Unfold ⟨initial: ⟨⟩, step: Always⟩) std.task.stream.Next ⟨⟩
end ← ⊂ ⟨end: ⟨⟩⟩
item ← ⊂ ⟨item: 42⟩
events ← item‿end
⎕ Saved mode ←
    mode ≡ "read" : ⎕ std.dev.test.WithSource ⟨events: events, run: SaveRead⟩
    mode ≡ "write" : ⎕ std.dev.test.WithSink ⟨capacity: 0, run: SaveWrite⟩
    ⎕ std.dev.test.WithSink ⟨capacity: 0, run: SaveFlush⟩
⎕ Check mode ←
    mode ≡ "empty" : ⎕ std.dev.test.WithSource ⟨events: [], run: Keep⟩
    mode ≡ "early" : ⎕ std.dev.test.WithSource ⟨events: end‿end, run: Keep⟩
    mode ≡ "missing" : ⎕ std.dev.test.WithSource ⟨events: [item], run: Keep⟩
    mode ≡ "invalid" : ⎕ std.dev.test.WithSource ⟨events: [1], run: Keep⟩
    mode ≡ "nested" : ⎕ std.dev.test.WithSource ⟨events: (⊂ ⟨item: b"abc"⟩)‿end, run: Collect⟩
    mode ≡ "bad" : ⎕ std.dev.test.WithSource ⟨events: events, run: Bad⟩
    mode ≡ "budget" : ⎕ std.dev.test.WithSource ⟨events: events, run: One, traceLimit: 2⟩
    mode ≡ "full" : ⎕ std.dev.test.WithSink ⟨capacity: 0, run: Keep, traceLimit: 0⟩
    mode ≡ "negative" : ⎕ std.dev.test.WithSink ⟨capacity: ¯1, run: Keep⟩
    mode ≡ "timeout" : ⎕ std.dev.test.WithSink ⟨capacity: 0, run: Endless, timeoutMs: 30⟩
    mode ≡ "day" : ⎕ std.dev.test.WithSink ⟨capacity: 0, run: Keep, timeoutMs: 86400001⟩
    mode ≡ "event" : ⎕ One std.task.stream.Unfold ⟨initial: 1, step: Invalid⟩
    saved ← ⎕ Saved mode
    ⎕ saved.observed.reply.later
⎕ Main env ⇐
    reply ← ⎕ Check env.argv[0]
    printed ← ⎕ std.io.console.Print reply
    0
`)
	for k, mode := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("stream%d", k), append([]string{"--grant", "argv"}, mode...)...)
		for kind, why := range map[string]string{
			"read": "outside its scope", "write": "outside its scope", "flush": "outside its scope",
			"empty": "missing source terminal", "early": "early source terminal", "missing": "missing source terminal", "invalid": "invalid source script", "nested": "stream of scalar items", "bad": "pure verb",
			"budget": "test trace budget exceeded", "full": "test trace budget exceeded", "negative": "nonnegative length", "timeout": "request cancelled", "day": "test deadline exceeds one day", "event": "invalid source event",
		} {
			out, err := env.invoke(t, exe, "", 1, kind)
			if out != "" || !strings.Contains(err, why) {
				t.Fatalf("%v %s expected %q, got %q %q", mode, kind, why, out, err)
			}
		}
	}
}
