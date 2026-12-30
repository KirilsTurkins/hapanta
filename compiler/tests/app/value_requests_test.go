package app

import (
	"fmt"
	"strings"
	"testing"
)

func testValuePorts(t *testing.T) {
	// All earlier replies must survive both later commits and a transfer
	// to the ordinary suffix. Including the prior state tests aliasing.
	plan := verifyCells(t, `⎕ state Shift data ←
    0 = ≢ state.bytes : ⟨reply: ⟨end: ⟨⟩⟩⟩
    next ← ⟨count: state.count + 1, bytes: data.bytes⟩
    body ← state.bytes[1 … ≢ state.bytes]
    ⟨reply: ⟨prior: state, body: body⟩, next: next⟩
⎕ key Use service ←
    Call ← service.send
    first ← ⎕ Call ⟨bytes: b"abcd"⟩
    second ← ⎕ Call ⟨bytes: b"xyz"⟩
    last ← ⎕ Call ⟨bytes: b"final"⟩
    wide ← key + last.prior.count
    ok ← (first.body ≡ b"23") ∧ second.body ≡ b"bcd"
    ok ∧ (last.body ≡ b"yz") ∧ (first.prior.bytes ≡ b"123") ∧ (second.prior.count ≡ 1) ∧ wide = key + 2
⎕ Check key ←
    Call ← ⟨count: 0, bytes: b"123"⟩ ⍠ Shift
    ok ← ⎕ key Use ⟨send: Call⟩
    after ← ⎕ Call ⟨bytes: b"!"⟩
    ⎕ std.io.console.Print ok ∧ (after.body ≡ b"inal") ∧ after.prior.count = 3
⎕ Check 12
⎕ Check 1152921504606846975
`, 2)
	requireText(t, plan, "Use  request continuations=3", "Shift  native temporary values")
}

func testValueSnapshots(t *testing.T) {
	// Change the keys, overwrite the whole state with a scalar, then use
	// a delayed request. All earlier records still belong to their callers.
	plan := verifyCells(t, `⎕ previous Advance message ←
    message.n = 0 : ⟨reply: previous, next: 0⟩
    message.n = 9 : ⟨reply: previous, next: ⟨nested: ⟨value: message.n⟩⟩⟩
    next ← ⟨(message.key): message.n, active: message.n < 2, byte: 11u8, fixed: 3i64⟩
    ⟨reply: previous, next: next⟩
⎕ Cycle client ←
    Update ← client.send
    a ← ⎕ Update ⟨key: "一", n: 1⟩
    b ← ⎕ Update ⟨key: "β", n: 2⟩
    c ← ⎕ Update ⟨key: "gone", n: 0⟩
    d ← ⎕ Update ⟨key: "new", n: 3⟩
    ⟨a: a, b: b, c: c, d: d⟩
⎕ Check start ←
    AdvanceState ← start ⍠ Advance
    later ← AdvanceState ⟨key: "later", n: 9⟩
    replies ← ⎕ Cycle ⟨send: AdvanceState⟩
    before ← ⎕ later
    after ← ⎕ AdvanceState ⟨key: "last", n: 0⟩
    _ ← ⎕ std.io.console.Print (replies.a ≡ start) ∧ replies.d ≡ 0
    _ ← ⎕ std.io.console.Print replies.b ≡ ⟨("一"): 1, active: true, byte: 11u8, fixed: 3i64⟩
    _ ← ⎕ std.io.console.Print replies.c ≡ ⟨β: 2, active: false, byte: 11u8, fixed: 3i64⟩
    _ ← ⎕ std.io.console.Print before ≡ ⟨new: 3, active: false, byte: 11u8, fixed: 3i64⟩
    ⎕ std.io.console.Print after ≡ ⟨nested: ⟨value: 9⟩⟩
⎕ Check 12
`, 5)
	requireText(t, plan, "Cycle  request continuations=4", "Advance  native temporary values")
}

func testSnapshotSpans(t *testing.T) {
	// All replies alias the old input. Read them only after a second
	// update, an exact-integer overflow and an ordinary delayed request.
	plan := verifyCells(t, `⎕ previous Advance message ←
    bytes ← message.data[1…(≢ message.data) - 1]
    next ← ⟨(message.name): bytes, offset: previous.offset + 1, caption: (message.label , "λ")⟩
    ⟨next: next, reply: previous⟩
⎕ Cycle client ←
    Send ← client.send
    a ← ⎕ Send ⟨name: "data", data: b"!abc?", label: "α"⟩
    b ← ⎕ Send ⟨name: "字", data: b"!!", label: ""⟩
    c ← ⎕ Send ⟨name: "long member name", data: 120u8‿0u8‿121u8‿122u8, label: "old"⟩
    large ← client.value + c.offset
    ⟨a: a, b: b, c: c, total: large⟩
⎕ Check start ←
    Send ← start ⍠ Advance
    later ← Send ⟨name: "next", data: b"?tail!", label: "next"⟩
    captured ← ⎕ Cycle ⟨send: Send, value: 1152921504606846975⟩
    old ← ⎕ later
    last ← ⎕ Send ⟨name: "final", data: b"!end!", label: "end"⟩
    _ ← ⎕ std.io.console.Print captured.a ≡ start
    _ ← ⎕ std.io.console.Print captured.b ≡ ⟨data: b"abc", caption: "αλ", offset: 1⟩
    _ ← ⎕ std.io.console.Print captured.c ≡ ⟨("字"): b"", caption: "λ", offset: 2⟩
    _ ← ⎕ std.io.console.Print captured.total = 1152921504606846977
    _ ← ⎕ std.io.console.Print old ≡ ⟨("long member name"): 0u8‿121u8, caption: "oldλ", offset: 3⟩
    ⎕ std.io.console.Print last ≡ ⟨next: b"tail", caption: "nextλ", offset: 4⟩
⎕ Check ⟨data: b"", offset: 0, caption: "seed"⟩
⎕ Check ⟨data: b"xy"@[axis], offset: 0, caption: "labelled"⟩
`, 12)
	requireText(t, plan, "Cycle  request continuations=3", "Advance  native temporary values")
}

func testTailRecovery(t *testing.T) {
	// Each concatenation fills the largest permitted request batch.
	// The large addition declines at the start of a later iteration,
	// before its next effect. Repeating an earlier effect breaks seen=i.
	prefix := strings.Repeat("x", 16384)
	plan := verifyCells(t, fmt.Sprintf(`⎕ state Next ignored ← ⟨reply: state, next: state + 1⟩
⎕ spec Pump i ←
    sum ← spec.offset + i
    i > spec.stop : sum
    Advance ← spec.advance
    seen ← ⎕ Advance i
    i ≠ seen : ↯ "replayed transition"
    joined ← spec.prefix , spec.prefix
    joined ≢ spec.expected : ↯ "corrupt scratch"
    ⎕ spec Pump i + 1
⎕ Check n ←
    Advance ← 0 ⍠ Next
    big ← 1152921504606846975
    spec ← ⟨advance: Advance, offset: big - n, stop: n, prefix: "%s", expected: "%s"⟩
    sum ← ⎕ spec Pump 0
    count ← ⎕ Advance 0
    ⎕ std.io.console.Print (sum = big + 1) ∧ count = n + 1
⎕ Check 0
⎕ Check 1
⎕ Check 11
⎕ Check 300
`, prefix, prefix+prefix), 4)
	requireText(t, plan, "Pump  request continuations=1")
}

func testValueBatches(t *testing.T) {
	// Each observed counter value must equal the iteration number. A
	// replayed prefix or a missed transition is visible even if the
	// final addition transfers back to arbitrary-precision arithmetic.
	plan := verifyCells(t, `⎕ n Advance i ← ⟨reply: n, next: n + 1⟩
⎕ spec Loop i ←
    Next ← spec.step
    seen ← ⎕ Next i
    seen ≠ i : ↯ "lost transition"
    i = spec.stop : spec.offset + i
    ⎕ spec Loop i + 1
⎕ Check stop ←
    Next ← 0 ⍠ Advance
    big ← 1152921504606846975
    sum ← ⎕ ⟨step: Next, offset: big, stop: stop⟩ Loop 0
    count ← ⎕ Next 0
    ⎕ std.io.console.Print (sum = big + stop) ∧ count = stop + 1
⎕ Check 0
⎕ Check 320
⎕ Check 4096
`, 3)
	requireText(t, plan, "Loop  request continuations=1", "Loop  inline frame operations=")
}

func testValueRequests(t *testing.T) {
	env := installed(t)
	app := env.write(t, `⎕ Write job ←
    _ ← ⎕ std.io.console.Print job.text
    job.fail : ↯ "after publication"
    job.text
⎕ input Submit config ←
    Call ← config.send
    ⎕ Call ⟨text: (input , config.suffix), fail: config.fail⟩
⎕ Forward action ←
    job ← ⟨send: Write, suffix: " λ", fail: action ≡ "fault"⟩
    ⎕ action Submit job
⎕ Main settings ⇐
    reply ← ⎕ Forward settings.argv[0]
    _ ← ⎕ std.io.console.Print reply
    0
`)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Submit  native temporary values", "Forward  native temporary values", "hp_call_now")
	var fault string
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("forward%d", i), append([]string{"--grant", "argv"}, opts...)...)
		checkLines(t, execute(t, false, exe, "ok"), []string{"ok λ", "ok λ"})
		out := command{failure: true}.execute(t, exe, "fault")
		checkLines(t, strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), []string{"fault λ"})
		requireText(t, string(out.stderr), "after publication")
		if i > 0 && fault != string(out.stderr) {
			t.Fatalf("request diagnostic changed\n%s\n%s", fault, out.stderr)
		}
		fault = string(out.stderr)
	}
}

func testValueContinuations(t *testing.T) {
	env := installed(t)
	app := env.write(t, `⎕ Emit data ←
    _ ← ⎕ std.io.console.Print data.label
    data.value
⎕ prefix Twice input ←
    saved ← ⟨suffix: input.suffix, label: (prefix , input.label)⟩
    first ← ⎕ Emit ⟨label: saved.label, value: input.start⟩
    second ← ⎕ Emit ⟨label: ("second " , saved.suffix), value: input.end⟩
    n ← first + second
    input.fail : ↯ "after second"
    ⟨label: saved.label, sum: n, suffix: saved.suffix⟩
Size "wide" ← 1152921504606846975
Size "fault" ← 1152921504606846975
Size "small" ← 2
⎕ Main settings ⇐
    key ← settings.argv[0]
    reply ← ⎕ "first " Twice ⟨label: key, suffix: "λ", start: 5, end: Size key, fail: key ≡ "fault"⟩
    _ ← ⎕ std.io.console.Print reply ≡ ⟨label: ("first " , key), sum: 5 + Size key, suffix: "λ"⟩
    0
`)
	requireText(t, run(t, "explain", app, "--ir"), "Twice  request continuations=2")
	var fault string
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("twice%d", i), append([]string{"--grant", "argv"}, opts...)...)
		for _, key := range []string{"small", "wide"} {
			checkLines(t, execute(t, false, exe, key), []string{"first " + key, "second λ", "true"})
		}
		out := command{failure: true}.execute(t, exe, "fault")
		checkLines(t, strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), []string{"first fault", "second λ"})
		requireText(t, string(out.stderr), "after second")
		if i > 0 && fault != string(out.stderr) {
			t.Fatalf("resumed diagnostic changed\n%s\n%s", fault, out.stderr)
		}
		fault = string(out.stderr)
	}
}

func testRequestChains(t *testing.T) {
	var chain strings.Builder
	chain.WriteString(`⎕ Hop0 x ←
    _ ← ⎕ std.io.console.Print x
    x
`)
	for i := 1; i <= 180; i++ {
		fmt.Fprintf(&chain, "⎕ Hop%d x ← ⎕ Hop%d x\n", i, i-1)
	}
	prefix := chain.String()
	chain.WriteString(`⎕ a Subtract b ← a - b
⎕ a Forward b ← ⎕ a Subtract b
⎕ a Flip b ← ⎕ b Subtract a
⎕ a Both b ← ⎕ a Forward b
⎕ a Swap b ← ⎕ a Flip b
⎕ Put x ← ⎕ Hop0 true
⎕ Check n ←
    x ← ⎕ n Both 7
    y ← ⎕ n Swap 7
    call ← Hop180 n
    _ ← ⎕ std.io.console.Print (x = 4) ∧ y = ¯4
    _ ← ⎕ Put false
    a ← ⎕ call
    b ← ⎕ Hop180 n
    ⎕ std.io.console.Print (a = n) ∧ b = n
⎕ Check 11
`)
	app := source(t, chain.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Hop180  unchanged request arguments=1", "Both  unchanged request arguments=1")
	excludeText(t, plan, "Put  unchanged request arguments=", "Flip  unchanged request arguments=")
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), []string{"true", "true", "11", "11", "true"})
	}

	// Skipped delegates still count against the normal call limit.
	chain.Reset()
	chain.WriteString(prefix)
	for i := 181; i <= 196; i++ {
		fmt.Fprintf(&chain, "⎕ Hop%d x ← ⎕ Hop%d x\n", i, i-1)
	}
	chain.WriteString(`⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ Hop196 env.argv[0]
`)
	compareFaults(t, chain.String(), 1, "call depth")

	// A type restriction on a middle equation blocks flattening.
	compareFaults(t, `⎕ Leaf x ← x
⎕ Typed x∷ℤ ← ⎕ Leaf x
⎕ Forward x ← ⎕ Typed x
⎕ Outer x ← ⎕ Forward x
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ Outer env.argv[0]
`, 1, "program.hap")
}

func testRequestTransfers(t *testing.T) {
	// A transfer can cross either a captured verb or a verb supplied
	// in the request. The older checkpoint must survive all the way
	// through the child when the addition afterwards overflows.
	plan := verifyCells(t, `⎕ client Send x ←
    Push ← client.action
    ⎕ Push x
⎕ client Pipe x ← ⎕ client Send x
⎕ client Wrap x ← ⎕ client Send ⟨name: client.name, value: x⟩
⎕ Next x ← x
⎕ state Count k ← ⟨reply: state, next: state + k⟩
⎕ client Read top ←
    first ← ⎕ client Pipe 1
    second ← ⎕ client Pipe 2
    wide ← top + second
    third ← ⎕ client Pipe 0
    (first = 0) ∧ (second = 1) ∧ (third = 3) ∧ wide > top
⎕ Check n ←
    Advance ← 0 ⍠ Count
    ok ← ⎕ ⟨action: Advance⟩ Read n
    last ← ⎕ Advance 1
    _ ← ⎕ std.io.console.Print ok ∧ last = 3
    reply ← ⎕ ⟨action: Next, name: "λ"⟩ Wrap b"abcd"
    ⎕ std.io.console.Print reply ≡ ⟨value: b"abcd", name: "λ"⟩
⎕ Check 4
⎕ Check 1152921504606846975
⎕ Make prefix ←
    ⎕ Tag suffix ← prefix , suffix
    ⎕ Relay x ← ⎕ Tag x
    ⟨action: Relay⟩
⎕ Select _ ←
    a ← ⎕ Make "first"
    b ← ⎕ Make "second"
    one ← ⎕ a Pipe "!"
    two ← ⎕ b Pipe "?"
    ⎕ std.io.console.Print (one ≡ "first!") ∧ two ≡ "second?"
⎕ Select 0
⎕ Print n ←
    _ ← ⎕ std.io.console.Print n
    n
Delayed n ← Print n
⎕ CheckDelayed _ ←
    reply ← ⎕ ⟨action: Delayed⟩ Pipe true
    ⎕ std.io.console.Print reply
⎕ CheckDelayed 0
`, 7)
	requireText(t, plan, "Send  terminal request transfers=1", "Pipe  terminal request transfers=1",
		"Next  request calculations=1", "Relay  terminal request transfers=1")
	excludeText(t, plan, "Read  terminal request transfers", "Print  request calculations", "Read  request calculations")

	compareFaults(t, `⎕ client Send x ←
    Push ← client.action
    ⎕ Push x
⎕ client Pipe x ← ⎕ client Send x
⎕ Raise n ←
    _ ← ⎕ std.io.console.Print n
    ↯ "inside transfer"
⎕ Number x ← x + 1
Choose k ←
    k ≡ "3" : ℤ
    0
⎕ Run k ←
    _ ← ⎕ std.io.console.Print "entered"
    k ≡ "0" : ⎕ ⟨action: Number⟩ Pipe "bad"
    k ≡ "1" : ⎕ ⟨action: Raise⟩ Pipe k
    k ≡ "2" : ⎕ ⟨other: Raise⟩ Pipe k
    k ≡ "3" : ⎕ ⟨action: Number⟩ Pipe (Choose k)
    ⎕ ⟨action: 7⟩ Pipe k
⎕ Main env ⇐
    n ← ⎕ Run env.argv[0]
    ⎕ std.io.console.Print n
`, 5, "program.hap")
}

// Force recovery at each boundary in a long straight-line handler.
// A small result stays in words, overflow resumes the remaining
// operations, and a type fault must point at the same addition.
func testSharedRecovery(t *testing.T) {
	const count = 34
	var src strings.Builder
	src.WriteString(`⎕ goal Emit index ←
    _ ← ⎕ std.io.console.Print index
    goal.at ≢ index : 3
    goal.fail : "bad"
    1152921504606846975
⎕ goal Chain s0 ←
`)
	var order []string
	for i := 0; i < count; i++ {
		fmt.Fprintf(&src, "    v%d ← ⎕ goal Emit \"%d\"\n    s%d ← v%d + s%d\n", i, i, i+1, i, i)
		order = append(order, fmt.Sprint(i))
	}
	fmt.Fprintf(&src, "    s%d\n", count)
	src.WriteString(`⎕ Main env ⇐
    goal ← ⟨at: env.argv[0], fail: env.argv[1] ≡ "fault"⟩
    total ← ⎕ goal Chain 1
    _ ← ⎕ std.io.console.Print total
    0
`)
	env := installed(t)
	app := env.write(t, src.String())
	requireText(t, run(t, "explain", app, "--ir"), fmt.Sprintf("Chain  shared recovery entries=%d", count))
	faults := make([]string, count)
	for k, mode := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("chain%d", k), append([]string{"--grant", "argv"}, mode...)...)
		checkLines(t, execute(t, false, exe, "none", "ok"), append(order, fmt.Sprint(1+count*3)))
		for i, index := range order {
			want := fmt.Sprint(int64(1<<60) + 3*(count-1))
			checkLines(t, execute(t, false, exe, index, "ok"), append(order, want))
			out := command{failure: true}.execute(t, exe, index, "fault")
			checkLines(t, strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), order[:i+1])
			diagnostic := string(out.stderr)
			if diagnostic == "" || (k != 0 && faults[i] != diagnostic) {
				t.Fatalf("request %d diagnostics differ\n%s\n%s", i, faults[i], diagnostic)
			}
			faults[i] = diagnostic
		}
	}

	// More than fifteen simultaneously live values exercise both
	// short and full displacements in the restore code.
	src.Reset()
	src.WriteString("⎕ Echo x ← x\n⎕ Wide data ←\n")
	for i := 1; i <= 20; i++ {
		fmt.Fprintf(&src, "    a%d ← data.base + %d\n", i, i)
	}
	src.WriteString(`    first ← ⎕ Echo data.one
    left ← first + 1
    second ← ⎕ Echo data.two
    right ← second + 1
    left + right`)
	for i := 1; i <= 20; i++ {
		fmt.Fprintf(&src, " + a%d", i)
	}
	src.WriteString(`
⎕ Check data ←
    got ← ⎕ Wide data
    ⎕ std.io.console.Print got = 1152921504606847190
⎕ Check ⟨base: 0, one: 1152921504606846975, two: 3⟩
⎕ Check ⟨base: 0, one: 3, two: 1152921504606846975⟩
`)
	requireText(t, verifyCells(t, src.String(), 2), "Wide  shared recovery entries=2")
}

func testCheckpointCaptures(t *testing.T) {
	// Overflow after the print requires the native suffix to restore this
	// activation's captures before a tail call. Never repeat the print.
	app := source(t, `⎕ Run spec ←
    prefix ← spec.label
    delta ← spec.delta
    raw ← spec.bytes
    Decorate name ← prefix , name
    ⎕ Loop state ←
        extra ← state.label , "!"
        _ ← ⎕ std.io.console.Print extra
        n ← state.value + delta
        state.done : ⟨total: n, title: Decorate spec.name, bytes: raw⟩
        ⎕ Loop ⟨value: n, label: spec.again, done: true⟩
    ⎕ Loop ⟨value: spec.start, label: spec.first, done: false⟩
⎕ Check spec ←
    answer ← ⎕ Run spec
    expect ← ⟨total: spec.start + 2 × spec.delta, title: (spec.label , spec.name), bytes: spec.bytes⟩
    ⎕ std.io.console.Print answer ≡ expect
⎕ Check ⟨label: "a", name: "λ", delta: 1, bytes: b"x", start: 5, first: "1", again: "2"⟩
⎕ Check ⟨label: "b", name: "a", delta: 3, bytes: b"yz", start: 1152921504606846975, first: "3", again: "4"⟩
`)
	plan := run(t, "explain", app, "--ir")
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), []string{"1!", "2!", "true", "3!", "4!", "true"})
	}
	requireText(t, plan, "Loop  request continuations=1", "Loop  deferred capture restores=")
}

func testRecoveryCosts(t *testing.T) {
	// At depth six, the shared tree has 127 occurrences. A wrapper
	// consumes the last visit. Repeating the same tree or moving it
	// under another field must still consume its entire logical cost.
	var code strings.Builder
	code.WriteString(`⎕ mark Save item ←
    _ ← ⎕ std.io.console.Print mark
    item
`)
	var calls, want []string
	for _, c := range []struct {
		name         string
		pairs, depth int
		dynamic      bool
	}{
		{"Static", 5, 0, false}, {"Exact", 6, 1, false}, {"Excess", 6, 2, false},
		{"Shared", 6, 0, true}, {"Stack", 0, 16, true}, {"Deep", 0, 17, true},
	} {
		fmt.Fprintf(&code, "⎕ %s n ←\n", c.name)
		if c.dynamic {
			code.WriteString("    leaf ← n\n")
		} else {
			code.WriteString("    leaf ← 7\n")
		}
		value := "leaf"
		for j := 0; j < c.pairs+c.depth; j++ {
			field := "value: " + value
			if j < c.pairs {
				field = "a: " + value + ", b: " + value
			}
			value = fmt.Sprintf("layer%d", j)
			fmt.Fprintf(&code, "    %s ← ⟨%s⟩\n", value, field)
		}
		fmt.Fprintf(&code, `    first ← ⎕ "%s-1" Save %s
    second ← ⎕ "%s-2" Save first
    wide ← n + 1
    (first ≡ second) ∧ (second ≡ %s) ∧ wide > n
`, c.name, value, c.name, value)
		calls = append(calls, fmt.Sprintf("answer%s ← ⎕ %s 1152921504606846975\n⎕ std.io.console.Print answer%s\n", c.name, c.name, c.name))
		want = append(want, c.name+"-1", c.name+"-2", "true")
	}
	app := source(t, code.String()+strings.Join(calls, ""))
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Static  proved recovery costs=", "Static  request continuations=2", "Shared  request continuations=2")
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
}

func testValueReading(t *testing.T) {
	env := installed(t)
	app := env.write(t, `⎕ Record n ←
    _ ← ⎕ std.io.console.Print n
    ⍕ n
⎕ limit Read rows ←
    n ← ≢ rows
    n = limit : rows
    word ← ⎕ Record n
    ⎕ limit Read rows , [⟨value: word, label: "λ"⟩]
⎕ Start count ←
    initial ← 0 ↑ [⟨label: "", value: ""⟩]
    ⎕ count Read initial
⎕ Main env ⇐
    rows ← ⎕ Start 96
    _ ← ⎕ std.io.console.Print rows[95] ≡ ⟨label: "λ", value: "95"⟩
    0
`)
	requireText(t, run(t, "explain", app, "--ir"), "Read  request continuations=1")
	var lines []string
	for i := 0; i < 96; i++ {
		lines = append(lines, fmt.Sprint(i))
	}
	lines = append(lines, "true")
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("read%d", i), opts...)
		checkLines(t, execute(t, false, exe), lines)
	}
}

func testArgumentReturns(t *testing.T) {
	// Selected calls must preserve the tagged word, both dyadic
	// positions and short-lived descriptors nested in a reply.
	const program = `Identity x ← x
a Left b ← a
a Right b ← b
Allow x∷ℤ ← x
wrapper Use x ←
    F ← wrapper.fn
    F x
box Pick x ←
    F ← box.fn
    x F box.alt
⎕ Echo x ← x
⎕ a Before b ← a
⎕ a After b ← b
⎕ Check n ←
    child ← ⟨index: n, data: b"xyz"⟩
    pair ← ⟨first: child, second: child⟩
    step ← ⎕ Echo pair
    _ ← ⎕ std.io.console.Print "one"
    prior ← ⎕ step Before 0
    last ← ⎕ b"other" After prior
    _ ← ⎕ std.io.console.Print "two"
    wide ← n + 1
    (last ≡ pair) ∧ (prior.first.index ≡ n) ∧ (step.second.data ≡ b"xyz") ∧ wide > n
⎕ std.io.console.Print "ok" ≡ Identity "ok"
⎕ std.io.console.Print 3 ≡ 3 Left "end"
⎕ std.io.console.Print b"end" ≡ 3 Right b"end"
⎕ std.io.console.Print 9 ≡ ⟨fn: Identity⟩ Use 9
⎕ std.io.console.Print 2 ≡ ⟨fn: Left, alt: "ok"⟩ Pick 2
⎕ std.io.console.Print "ok" ≡ ⟨fn: Right, alt: "ok"⟩ Pick 2
⎕ std.io.console.Print 1‿2‿3 ≡ Allow 1‿2‿3
⎕ std.io.console.Print ℤ ≡ Identity ℤ
small ← ⎕ Check 7
⎕ std.io.console.Print small
big ← ⎕ Check 1152921504606846975
⎕ std.io.console.Print big
`
	app := source(t, program)
	plan := run(t, "explain", app, "--ir")
	for _, name := range []string{"Identity", "Left", "Right", "Echo", "Before", "After"} {
		requireText(t, plan, name+"  direct argument returns=1")
	}
	requireText(t, plan, "Check  request continuations=5")
	want := strings.Fields(strings.Repeat("true ", 8) + "one two true one two true")
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}

	// The effect in Giant precedes a reply with 255 logical visits.
	// The child must recover after its print even when the parent
	// can't keep that result in the private return convention.
	plan = verifyCells(t, `⎕ Forward x ← x
⎕ Giant x ←
    _ ← ⎕ std.io.console.Print true
    a ← ⟨left: x, right: x⟩
    b ← ⟨left: a, right: a⟩
    c ← ⟨left: b, right: b⟩
    d ← ⟨left: c, right: c⟩
    e ← ⟨left: d, right: d⟩
    f ← ⟨left: e, right: e⟩
    ⟨left: f, right: f⟩
⎕ Read x ←
    r ← ⎕ Giant x
    a ← ⎕ Forward r
    a.right.left.right.left.right.right.left
y ← ⎕ Read 11
⎕ std.io.console.Print y = 11
`, 2)
	requireText(t, plan, "Giant  request continuations=1", "Read  request continuations=2")

	compareFaults(t, `⎕ Echo x ← x
Select name ←
    name ≡ "0" : ⟨a: ℤ, b: u8⟩
    ⟨a: ⟨nested: ℤ⟩, b: text⟩
⎕ Run name ←
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ Echo Select name
⎕ Main env ⇐
    reply ← ⎕ Run env.argv[0]
    ⎕ std.io.console.Print reply
`, 2, "form query cannot perform")
}
