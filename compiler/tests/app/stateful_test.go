package app

import (
	"fmt"
	"testing"
)

func TestStateful(t *testing.T) {
	t.Run("lifetime", testPrivateLifetime)
	t.Run("compiled", testCompiledState)
	t.Run("windows", testPrivateWindows)
	t.Run("comparison", testPrivateComparison)
	t.Run("effects", testPrivateEffects)
	t.Run("faults", testPrivateFaults)
	t.Run("transactions", testPrivateTransaction)
}

func testCompiledState(t *testing.T) {
	// All four replies alias old states. The third update changes an
	// offset, and the final reply observes that change. Exercise both
	// the word path and deoptimization after the first committed call.
	plan := verifyCells(t, `state Advance amount∷ℤ ←
    amount = 0 : ⟨next: state, reply: state⟩
    next ← ⟨offset: state.offset + amount, retainedBuffer: state.retainedBuffer, label: state.label⟩
    ⟨reply: state, next: next⟩
⎕ Cycle input ←
    Move ← input.state ⍠ Advance
    a ← ⎕ Move 1
    b ← ⎕ Move 0
    large ← input.number + b.offset
    c ← ⎕ Move 2
    d ← ⎕ Move 4
    ⟨a: a, b: b, c: c, d: d, number: large⟩
⎕ Check n ←
    state ← ⟨offset: 0, retainedBuffer: b"abcd", label: "Málaga"⟩
    result ← ⎕ Cycle ⟨state: state, number: n⟩
    _ ← ⎕ std.io.console.Print (result.a ≡ state) ∧ result.b ≡ result.c
    _ ← ⎕ std.io.console.Print result.c ≡ ⟨offset: 1, retainedBuffer: b"abcd", label: "Málaga"⟩
    ⎕ std.io.console.Print (result.d.offset = 3) ∧ result.number = n + 1
⎕ Check 4
⎕ Check 1152921504606846975
n Add k ← ⟨next: n + k, reply: n⟩
Make n ← n ⍠ Add
⎕ Old n ←
    Send ← Make n
    first ← ⎕ Send 1
    second ← ⎕ Send 2
    ⎕ std.io.console.Print (first = n) ∧ second = n + 1
⎕ Old 1152921504606846975
⎕ n Tick k ←
    _ ← ⎕ std.io.console.Print k = n
    ⟨next: n + 1, reply: n⟩
n Select k ←
    k = 0 : ⟨next: n, reply: n⟩
    n Tick k
⎕ Deferred seed ←
    Step ← seed ⍠ Select
    a ← ⎕ Step 1
    b ← ⎕ Step 0
    c ← ⎕ Step 2
    ⎕ std.io.console.Print (a‿b‿c) ≡ 1‿2‿2
⎕ Deferred 1
`, 10)
	requireText(t, plan, "Cycle  private state constructors=1", "Make  private state constructors=1",
		"Cycle  request continuations=4", "Advance  native temporary values")
}

func testPrivateWindows(t *testing.T) {
	// Keep every prior reply live as the same owner is sliced at
	// both ends. The delayed request also exercises the owned ABI.
	plan := verifyCells(t, `state Change value ← ⟨reply: state, next: ⟨buffer: (1 ↓ state.buffer), offset: state.offset + value⟩⟩
⎕ Cursor initial ←
    Read ← initial ⍠ Change
    a ← ⎕ Read 1
    b ← ⎕ Read 1
    c ← ⎕ Read 1
    d ← ⎕ Read 1
    ⟨a: a, b: b, c: c, d: d⟩
⎕ Check data ←
    seed ← ⟨buffer: data, offset: 0⟩
    got ← ⎕ Cursor seed
    _ ← ⎕ std.io.console.Print got.a ≡ seed
    _ ← ⎕ std.io.console.Print got.b ≡ ⟨offset: 1, buffer: (1 ↓ data)⟩
    _ ← ⎕ std.io.console.Print got.c ≡ ⟨offset: 2, buffer: (2 ↓ data)⟩
    ⎕ std.io.console.Print got.d ≡ ⟨offset: 3, buffer: (3 ↓ data)⟩
⎕ Check b"abcdefghij"
⎕ Check b"abcd"@[axis]
state Trim n ←
    raw ← n ↓ state.payload
    label ← text ⊥ n ↓ ⊤ state.retainedLabel
    ⟨reply: state, next: ⟨retainedLabel: label, payload: raw⟩⟩
⎕ Chop word ←
    seed ← ⟨retainedLabel: word, payload: (⊤ word)⟩
    Cut ← seed ⍠ Trim
    a ← ⎕ Cut 1
    b ← ⎕ Cut ¯1
    c ← ⎕ Cut 1
    later ← Cut 2
    d ← ⎕ later
    e ← ⎕ Cut 3
    f ← ⎕ Cut 0
    _ ← ⎕ std.io.console.Print a ≡ seed
    _ ← ⎕ std.io.console.Print (b.retainedLabel ≡ "bπcdxx") ∧ b.payload ≡ ⊤ "bπcdxx"
    _ ← ⎕ std.io.console.Print (c.retainedLabel ≡ "bπcdx") ∧ c.payload ≡ ⊤ "bπcdx"
    _ ← ⎕ std.io.console.Print (d.retainedLabel ≡ "πcdx") ∧ d.payload ≡ ⊤ "πcdx"
    _ ← ⎕ std.io.console.Print (e.retainedLabel ≡ "cdx") ∧ e.payload ≡ b"cdx"
    ⎕ std.io.console.Print (f.retainedLabel ≡ "") ∧ f.payload ≡ b""
⎕ Chop "abπcdxx"
`, 14)
	requireText(t, plan, "Cursor  private state constructors=1", "Change  native temporary values")
	excludeText(t, plan, "Change  native vector result")
	compareFaults(t, `state Trim n ←
    part ← text ⊥ n ↓ ⊤ state.label
    ⟨reply: state.label, next: ⟨label: part⟩⟩
⎕ Read word ←
    Cut ← ⟨label: word⟩ ⍠ Trim
    a ← ⎕ Cut 1
    _ ← ⎕ std.io.console.Print a
    ⎕ Cut 1
⎕ Main env ⇐
    textValue ← env.argv[0] , "πx"
    result ← ⎕ Read textValue
    ⎕ std.io.console.Print result
`, 1, "program.hap")
}

func testPrivateComparison(t *testing.T) {
	compareFaults(t, `Identity x ← x
n Compare arg ← ⟨next: n + 1, reply: arg.first ≡ arg.second⟩
⎕ Run seed ←
    Check ← seed ⍠ Compare
    _ ← ⎕ Check ⟨first: 7, second: 7⟩
    ⎕ Check ⟨first: Identity, second: Identity⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    result ← ⎕ Run 0
    ⎕ std.io.console.Print result
`, 1, "structural equality")
}

func testPrivateLifetime(t *testing.T) {
	plan := verifyCells(t, `balance Change delta ←
    delta = 0 : ⟨reply: balance⟩
    next ← balance + delta
    ⟨next: next, reply: next⟩
Make start ← start ⍠ Change
⎕ Check _ ←
    Debit ← 10 ⍠ Change
    Other ← Make 10
    Alias ← Debit
    later ← Debit ¯3
    before ← ⎕ Alias 0
    visible ← ⎕ Debit 2
    first ← ⎕ later
    second ← ⎕ later
    third ← ⎕ Alias 0
    separate ← ⎕ Other 0
    ⎕ std.io.console.Print (before‿visible‿first‿second‿third‿separate) ≡ 10‿12‿9‿6‿6‿10
xs Add amount ← ⟨reply: xs, next: (xs , [amount])⟩
⎕ Data _ ←
    Store ← b"" ⍠ Add
    a ← ⎕ Store 97u8
    b ← ⎕ Store 98u8
    c ← ⎕ Store 99u8
    ⎕ std.io.console.Print (a ≡ b"") ∧ (b ≡ b"a") ∧ c ≡ b"ab"
⎕ Check 0
⎕ Data 0
`, 2)
	requireText(t, plan, "hp_stateful", "hp_call_now")
}

func testPrivateEffects(t *testing.T) {
	verifyCells(t, `⎕ Check _ ←
    writes ← ⎕ ⍞ 0
    ⎕ state Advance n ←
        ignore ← ⎕ writes std.task.Update {⍵ + 1}
        ⟨next: state + n, reply: state⟩
    Next ← 5 ⍠ Advance
    q ← Next 6
    before ← ⎕ writes ⍞ ⟨⟩
    first ← ⎕ q
    second ← ⎕ Next 1
    third ← ⎕ q
    after ← ⎕ writes ⍞ ⟨⟩
    ⎕ std.io.console.Print (before.value‿first‿second‿third‿after.value) ≡ 0‿5‿11‿12‿3
⎕ Check 0
`, 1)
}

func testPrivateFaults(t *testing.T) {
	i := installed(t)
	app := i.write(t, `secret ← ⍠ ⟨data: ·⟩
Echo x ← x
n Wrong x ← n + x
n Missing x ← ⟨next: x⟩
n Extra x ← ⟨reply: x, next: n, other: 0⟩
n Save x ← ⟨reply: n, next: secret ⊂ ⟨data: x⟩⟩
⎕ n Repeat x ←
    Again ← x.step
    next ← ⎕ Again x
    ⟨reply: next⟩
⎕ Run mode ←
    cell ← ⎕ ⍞ 0
    mode ≡ "seed" : cell ⍠ Save
    mode ≡ "action" : 0 ⍠ Echo
    Bad ← 0 ⍠ Wrong
    Incomplete ← 0 ⍠ Missing
    Many ← 0 ⍠ Extra
    Store ← 0 ⍠ Save
    Again ← 0 ⍠ Repeat
    mode ≡ "recursive" : ⎕ Again ⟨step: Again⟩
    mode ≡ "left" : ⎕ 2 Bad 1
    mode ≡ "answer" : ⎕ Bad 0
    mode ≡ "missing" : ⎕ Incomplete 0
    mode ≡ "extra" : ⎕ Many 0
    mode ≡ "port" : ⎕ Store cell
    mode ≡ "closure" : ⎕ Store ⟨step: Store⟩
    mode ≡ "request" : ⎕ Store Store 0
    ⎕ Store _.id
⎕ Main env ⇐
    reply ← ⎕ Run env.argv[0]
    printed ← ⎕ std.io.console.Print reply
    0
`)
	errors := map[string]string{}
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("state%d", k), append([]string{"--grant", "argv"}, mode...)...)
		for kind, why := range map[string]string{
			"seed": "only immutable data", "closure": "only immutable data", "request": "only immutable data", "view": "only immutable data", "port": "only immutable data",
			"left": "one message", "action": "state and message", "recursive": "already in use", "answer": "return reply", "missing": "return reply", "extra": "return reply",
		} {
			out, err := i.invoke(t, exe, "", 1, kind)
			requireText(t, err, why)
			if out != "" || k > 0 && err != errors[kind] {
				t.Fatalf("%s produced %q, error %s vs %s", kind, out, err, errors[kind])
			}
			errors[kind] = err
		}
	}
}

func testPrivateTransaction(t *testing.T) {
	verifyCells(t, `table ← std.storage.db.Table ⟨name: "orders", key: _.id, row: ⟨id: text⟩⟩
schema ← std.storage.db.Schema ⟨version: 1, tables: [table], indexes: [], relations: []⟩
n Sum delta ← ⟨next: n + delta, reply: n⟩
⎕ Writes db ←
    Count ← 10 ⍠ Sum
    pending ← Count 5
    ⎕ Charge tx ←
        n ← ⎕ pending
        ⟨commit: n⟩
    owner ← ⟨tenant: "north", subject: "editor"⟩
    once ← ⟨owner: owner, operation: "add.v1", key: "request-1", input: 1, run: Charge⟩
    result ← ⎕ db std.storage.db.Once once
    after ← ⎕ Count 0
    (result ≡ ⟨externalEffect: ⟨⟩⟩) ∧ after = 10
⎕ Check _ ←
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithDatabase ⟨spec: ⟨schema: schema⟩, run: Writes⟩
    ⎕ std.io.console.Print session.reply
⎕ Check 0
`, 1)
}
