package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestSharedCells(t *testing.T) {
	t.Run("vectors", testCellVectors)
	t.Run("observation", testCellObservations)
	t.Run("requests", testCellRequests)
	t.Run("forms", testCellForms)
	t.Run("tiers", testCellTiers)
	t.Run("races", testCellRaces)
	t.Run("faults", testCellFaults)
	t.Run("update", testCellUpdate)
	t.Run("transactions", testCellTransactions)
}

func verifyCells(t *testing.T, body string, n int) string {
	t.Helper()
	return verifyCellModes(t, body, n, bothModes)
}

func verifyCellModes(t *testing.T, body string, n int, modes [][]string) string {
	t.Helper()
	app := source(t, body)
	plan := run(t, "explain", app, "--ir")
	answers := make([]string, n)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range modes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), answers)
	}
	return plan
}

func testCellRequests(t *testing.T) {
	plan := verifyCells(t, `⎕ Check _ ←
    create ← ⍞ 4i32
    left ← ⎕ create
    right ← ⎕ create
    read ← left ⍞ ⟨⟩
    first ← ⎕ read
    snapshot ← ⎕ right ⍞ ⟨⟩
    edit ← left ⍞ ⟨revision: first.revision, value: 9i32⟩
    before ← ⎕ read
    foreign ← ⎕ right ⍞ ⟨revision: first.revision, value: 9i32⟩
    invalid ← ⎕ left ⍞ ⟨revision: 0, value: 9i32⟩
    wrong ← ⎕ left ⍞ ⟨revision: first.revision, value: 4⟩
    replaced ← ⎕ edit
    repeat ← ⎕ edit
    after ← ⎕ read
    restored ← ⎕ left ⍞ ⟨revision: after.revision, value: 4i32⟩
    stale ← ⎕ edit
    final ← ⎕ read
    untouched ← ⎕ right ⍞ ⟨⟩
    p ← ⎕ std.io.console.Print first ≡ before
    q ← ⎕ std.io.console.Print first.value ≡ 4i32
    r ← ⎕ std.io.console.Print snapshot.revision ≢ first.revision
    s ← ⎕ std.io.console.Print foreign ≡ ⟨rejected: ⟨⟩⟩
    u ← ⎕ std.io.console.Print invalid ≡ foreign
    v ← ⎕ std.io.console.Print wrong ≡ foreign
    w ← ⎕ std.io.console.Print after ≡ ⟨value: 9i32, revision: replaced.committed.revision⟩
    x ← ⎕ std.io.console.Print repeat ≡ ⟨conflict: ⟨⟩⟩
    y ← ⎕ std.io.console.Print stale ≡ repeat
    z ← ⎕ std.io.console.Print first.revision ≢ final.revision
    a ← ⎕ std.io.console.Print final ≡ ⟨value: 4i32, revision: restored.committed.revision⟩
    ⎕ std.io.console.Print untouched ≡ snapshot
⎕ Check 0
`, 12)
	requireText(t, plan, "hp_shared_now", "hp_shared ")
}

func testCellForms(t *testing.T) {
	verifyCells(t, `id ← ⍠ ℤ
other ← ⍠ ℤ
square ← ⟨id: id ⊂ ℤ, pixels: i32[row:n,col:n]⟩
⎕ ref Set value ←
    s ← ⎕ ref ⍞ ⟨⟩
    ⎕ ref ⍞ ⟨revision: s.revision, value: value⟩
⎕ Check _ ←
    ref ← ⎕ i32[·] ⍞ []
    empty ← ⎕ ref ⍞ ⟨⟩
    push ← ⎕ ref Set 10i32‿12i32
    snapshot ← ⎕ ref ⍞ ⟨⟩
    changed ← {⍵ + 1i32}⌾_[1] snapshot.value
    prior ← ⎕ ref ⍞ ⟨⟩
    again ← ⎕ ref Set changed
    updated ← ⎕ ref ⍞ ⟨⟩
    clear ← ⎕ ref Set []
    reset ← ⎕ ref ⍞ ⟨⟩
    fixed ← ⎕ ⍞ b"abc"
    longer ← ⎕ fixed Set b"abcd"
    pixels ← ⎕ square ⍞ ⟨id: id ⊂ 7, pixels: (1‿1 ⍴ 5i32)@[row,col]⟩
    mismatch ← ⎕ pixels Set ⟨id: id ⊂ 8, pixels: (2‿3 std.array.Fill 6i32)@[row,col]⟩
    nominal ← ⎕ pixels Set ⟨id: other ⊂ 9, pixels: (2‿2 std.array.Fill 7i32)@[row,col]⟩
    correct ← ⎕ pixels Set ⟨id: id ⊂ 10, pixels: (2‿2 std.array.Fill 8i32)@[row,col]⟩
    frame ← ⎕ pixels ⍞ ⟨⟩
    rows ← ↑ ⟨key: "x"‿"y", weight: 1.5f32‿0f32⟩
    table ← ⎕ ⍞ rows
    data ← ⎕ table ⍞ ⟨⟩
    union ← ⎕ (⟨ok: ℤ⟩ ∪ ⟨error: text⟩) ⍞ ⟨ok: 42⟩
    b ← ⎕ union Set ⟨error: "oops"⟩
    c ← ⎕ union Set ⟨missing: ⟨⟩⟩
    d ← ⎕ union ⍞ ⟨⟩
    e ← ⎕ std.io.console.Print (∷ empty.value) ≡ i32[0]
    f ← ⎕ std.io.console.Print snapshot ≡ prior
    g ← ⎕ std.io.console.Print updated ≡ ⟨revision: again.committed.revision, value: 10i32‿13i32⟩
    h ← ⎕ std.io.console.Print prior ≡ ⟨revision: push.committed.revision, value: 10i32‿12i32⟩
    i ← ⎕ std.io.console.Print reset ≡ ⟨revision: clear.committed.revision, value: empty.value⟩
    j ← ⎕ std.io.console.Print longer ≡ ⟨rejected: ⟨⟩⟩
    k ← ⎕ std.io.console.Print mismatch ≡ longer
    l ← ⎕ std.io.console.Print nominal ≡ longer
    m ← ⎕ std.io.console.Print (id ⊃ frame.value.id) = 10
    n ← ⎕ std.io.console.Print frame.revision ≡ correct.committed.revision
    o ← ⎕ std.io.console.Print data.value ≡ rows
    p ← ⎕ std.io.console.Print c ≡ longer
    ⎕ std.io.console.Print d ≡ ⟨revision: b.committed.revision, value: ⟨error: "oops"⟩⟩
⎕ Check 0
`, 13)
}

func testCellRaces(t *testing.T) {
	verifyCells(t, `⎕ race Claim n ←
    reply ← ⎕ race.ref ⍞ ⟨revision: race.initial, value: n⟩
    ("committed" ⍙ reply).exists
⎕ ref Increment id ←
    before ← ⎕ ref ⍞ ⟨⟩
    next ← before.value.number + 1
    edit ← ⟨revision: before.revision, value: ⟨number: next, square: next × next⟩⟩
    result ← ⎕ ref ⍞ edit
    result ≡ ⟨conflict: ⟨⟩⟩ : ⎕ ref Increment id
    ⟨committed: ticket⟩ ↞ result
    ⟨count: next, valid: before.value.square = before.value.number × before.value.number⟩
⎕ Check n ←
    ref ← ⎕ ⍞ ¯1
    first ← ⎕ ref ⍞ ⟨⟩
    race ← ⟨ref: ref, initial: first.revision⟩
    winners ← ⎕ std.task.EachBounded ⟨items: ⍳ 64, run: {race Claim ⍵}, limit: 8⟩
    chosen ← ⎕ ref ⍞ ⟨⟩
    counter ← ⎕ ⍞ ⟨number: 0, square: 0⟩
    replies ← ⎕ std.task.EachBounded ⟨items: ⍳ n, run: {counter Increment ⍵}, limit: 6⟩
    last ← ⎕ counter ⍞ ⟨⟩
    a ← ⎕ std.io.console.Print (≢ ⍸ winners) = 1
    b ← ⎕ std.io.console.Print chosen.value = (⍸ winners)[0]
    c ← ⎕ std.io.console.Print ∧/ replies.valid
    d ← ⎕ std.io.console.Print replies.count[⍋ replies.count] ≡ 1 + ⍳ n
    ⎕ std.io.console.Print last.value ≡ ⟨number: n, square: n × n⟩
⎕ Check 512
`, 5)
}

func testCellUpdate(t *testing.T) {
	plan := verifyCells(t, `⎕ ref Increment id ←
    ⟨committed: snapshot⟩ ↞ ⎕ ref std.task.Update {⍵ + 1}
    snapshot.value
⎕ Check n ←
    ref ← ⎕ ⍞ 0
    updates ← ⎕ std.task.EachBounded ⟨items: ⍳ n, run: {ref Increment ⍵}, limit: 6⟩
    rejected ← ⎕ ref std.task.Update {"bad"}
    final ← ⎕ ref ⍞ ⟨⟩
    entries ← ⎕ i32[·] ⍞ 2i32‿3i32
    empty ← ⎕ entries std.task.Update {[]}
    seen ← ⎕ entries ⍞ ⟨⟩
    a ← ⎕ std.io.console.Print updates[⍋ updates] ≡ 1 + ⍳ n
    b ← ⎕ std.io.console.Print final.value = n
    c ← ⎕ std.io.console.Print rejected ≡ ⟨rejected: ⟨⟩⟩
    d ← ⎕ std.io.console.Print empty.committed ≡ seen
    ⎕ std.io.console.Print (∷ seen.value) ≡ i32[0]
⎕ Check 768
`, 5)
	requireText(t, plan, "hp_recur")
}

func testCellTiers(t *testing.T) {
	verifyCells(t, `hidden ← ⍠ ⟨item: ·⟩
⎕ cell Set value ←
    snapshot ← ⎕ cell ⍞ ⟨⟩
    ⎕ cell ⍞ ⟨revision: snapshot.revision, value: value⟩
⎕ Check _ ←
    x ← ⎕ ⍞ 1
    y ← ⎕ ⍞ b"abc"
    empty ← ⎕ (∷ x)[·] ⍞ []
    old ← ⎕ empty ⍞ ⟨⟩
    set ← ⎕ empty Set x‿y
    directory ← ⎕ (∷ empty) ⍞ empty
    branch ← ⎕ directory ⍞ ⟨⟩
    items ← ⎕ branch.value ⍞ ⟨⟩
    a ← ⎕ items.value[1] ⍞ ⟨⟩
    b ← ⎕ y Set b"xyz"
    c ← ⎕ items.value[1] ⍞ ⟨⟩
    self ← ⎕ empty Set [empty]
    cycle ← ⎕ empty Set [directory]
    wide ← ⎕ ⟨child: ∷ x, extra: ·⟩ ⍞ ⟨child: y, extra: 0⟩
    unsafe ← ⎕ wide Set ⟨child: x, extra: hidden ⊂ ⟨item: wide⟩⟩
    borrowed ← ⎕ wide Set ⟨child: x, extra: ⊂ x ⍞ ⟨⟩⟩
    reject ← ⟨rejected: ⟨⟩⟩
    first ← ⎕ std.io.console.Print 0 = ≢ old.value
    next ← ⎕ std.io.console.Print items.revision ≡ set.committed.revision
    one ← ⎕ std.io.console.Print a.value ≡ b"abc"
    two ← ⎕ std.io.console.Print c.value ≡ b"xyz"
    three ← ⎕ std.io.console.Print self ≡ reject
    four ← ⎕ std.io.console.Print cycle ≡ reject
    five ← ⎕ std.io.console.Print unsafe ≡ reject
    six ← ⎕ std.io.console.Print borrowed ≡ reject
    seven ← ⎕ std.io.console.Print (⍰ c).shareable
    eight ← ⎕ std.io.console.Print ¬ (⍰ ⊂ ⟨ref: y⟩).shareable
    nine ← ⎕ std.io.console.Print ¬ (⍰ hidden ⊂ ⟨item: wide⟩).shareable
    ⎕ std.io.console.Print (∷ empty) ≢ (∷ directory)
⎕ Check 0
`, 12)
}

func testCellTransactions(t *testing.T) {
	verifyCells(t, `table ← std.storage.db.Table ⟨name: "orders", key: _.id, row: ⟨id: text⟩⟩
schema ← std.storage.db.Schema ⟨version: 1, tables: [table], indexes: [], relations: []⟩
⎕ change Publish tx ←
    row ← ⎕ tx std.storage.db.Insert ⟨table: table, value: ⟨id: "x"⟩⟩
    publication ← ⎕ change
    ⟨commit: "done"⟩
⎕ ref Direct tx ←
    read ← ⎕ ref ⍞ ⟨⟩
    ⟨commit: read.value⟩
⎕ New tx ←
    created ← ⎕ ⍞ 1
    ⟨commit: 1⟩
⎕ Writes db ←
    cell ← ⎕ ⍞ 0
    snapshot ← ⎕ cell ⍞ ⟨⟩
    edit ← cell ⍞ ⟨revision: snapshot.revision, value: 7⟩
    owner ← ⟨tenant: "north", subject: "editor"⟩
    once ← ⟨owner: owner, operation: "add.v1", key: "request-1", input: 1, run: {edit Publish ⍵}⟩
    write ← ⎕ db std.storage.db.Once once
    read ← ⎕ db std.storage.db.Once { {cell Direct ⍵} }⌾_.run once
    create ← ⎕ db std.storage.db.Once {New}⌾_.run once
    missing ← ⎕ db std.storage.db.Find ⟨table: table, key: "x"⟩
    after ← ⎕ cell ⍞ ⟨⟩
    ⟨write: write, read: read, create: create, found: missing, unchanged: after ≡ snapshot⟩
⎕ Check n ←
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithDatabase ⟨spec: ⟨schema: schema⟩, run: Writes⟩
    blocked ← ⟨externalEffect: ⟨⟩⟩
    expected ← ⟨write: blocked, read: blocked, create: blocked, found: ⟨absent: "x"⟩, unchanged: true⟩
    ⎕ std.io.console.Print session.reply ≡ expected
⎕ Check 0
`, 1)
}

const cellBuilders = `⎕ slots Build rows ←
    i ← ≢ slots
    i = ≢ rows : slots
    item ← ⎕ ⍞ rows[i].amount
    ⎕ (slots , [item]) Build rows
⎕ slots Fill rows ←
    i ← ≢ slots
    (≢ rows) = i : slots
    item ← ⎕ ⍞ rows[i]
    ⎕ (slots , [item]) Fill rows
⎕ Value slot ←
    r ← ⎕ slot ⍞ ⟨⟩
    r.value
`

func testCellVectors(t *testing.T) {
	plan := verifyCells(t, cellBuilders+`⎕ Check n ←
    sample ← ⎕ ⍞ "saved"
    empty ← [] ∷ (∷ sample)[·]
    ids ← ⍳ n
    rows ← ↑ ⟨index: ids, amount: 3 × ids⟩
    a ← ⎕ empty Build rows
    b ← ⎕ [sample] Build rows
    c ← ⎕ empty Fill (ids@[key])
    d ← ⎕ empty Fill rows
    e ← ⎕ empty Build [⟨amount: ⟨key: 1, pair: ⟨value: "inner"⟩⟩⟩]
    f ← ⎕ b Fill ids
    g ← ⎕ empty Fill []
    left ← ⎕ a[1] ⍞ ⟨⟩
    right ← ⎕ b[1] ⍞ ⟨⟩
    changed ← ⎕ a[1] ⍞ ⟨revision: left.revision, value: 92⟩
    denied ← ⎕ d[1] std.task.Update {⟨index: ⍵.index, amount: 1u8⟩}
    values ← ⎕ std.task.EachBounded ⟨items: c, run: Value, limit: 6⟩
    va ← ⎕ Value a[1]
    vb ← ⎕ Value b[1]
    vd ← ⎕ Value d[1]
    ve ← ⎕ Value e[0]
    vf ← ⎕ Value f[0]
    check ← ⎕ Value f[¯1]
    one ← ⎕ std.io.console.Print (≢ a) = n
    two ← ⎕ std.io.console.Print (left.value = 3) ∧ left.revision ≢ right.revision
    three ← ⎕ std.io.console.Print (va = 92) ∧ vb = 3
    four ← ⎕ std.io.console.Print values ≡ ids
    five ← ⎕ std.io.console.Print vd ≡ rows[1]
    six ← ⎕ std.io.console.Print ve.pair.value ≡ "inner"
    seven ← ⎕ std.io.console.Print vf ≡ "saved"
    eight ← ⎕ std.io.console.Print check = 3 × n - 1
    nine ← ⎕ std.io.console.Print (∷ g) ≡ (∷ empty)
    ⎕ std.io.console.Print denied ≡ ⟨rejected: ⟨⟩⟩
⎕ Check 257
`, 10)
	requireText(t, plan, "hp_shared_value")
	if n := strings.Count(plan, " = hp_cell_vector "); n != 2 {
		t.Fatalf("expected the direct and projected cell builders, got %d\n%s", n, plan)
	}
}

func testCellObservations(t *testing.T) {
	plan := verifyCells(t, cellBuilders+`⎕ cell Observe _ ←
    snapshot ← ⎕ cell ⍞ ⟨⟩
    snapshot.revision
⎕ Check n ←
    cell ← ⎕ ⍞ ⟨label: "original", data: b"xyz"⟩
    previous ← ⎕ Value cell
    tokens ← ⎕ std.task.EachBounded ⟨items: ⍳ n, run: {cell Observe ⍵}, limit: 12⟩
    first ← tokens[0]
    IsSame ticket ← ticket ≡ first
    wrong ← ⎕ cell ⍞ ⟨revision: first, value: ⟨label: "wrong", data: b"xy"⟩⟩
    right ← ⎕ cell ⍞ ⟨revision: first, value: ⟨label: "new", data: b"abc"⟩⟩
    current ← ⎕ Value cell
    a ← ⎕ std.io.console.Print ∧/ IsSame¨ tokens
    b ← ⎕ std.io.console.Print wrong ≡ ⟨rejected: ⟨⟩⟩
    c ← ⎕ std.io.console.Print current ≡ right.committed.value
    d ← ⎕ std.io.console.Print current.data ≡ b"abc"
    ⎕ std.io.console.Print previous ≡ ⟨label: "original", data: b"xyz"⟩
⎕ Check 384
`, 5)
	requireText(t, plan, "hp_shared_value")
}

func testCellFaults(t *testing.T) {
	code := source(t, cellBuilders+`wrapper ← ⍠ ⟨entry: ·⟩
Echo x ← x
⎕ Check mode ←
    slot ← ⎕ ⍞ 1
    read ← slot ⍞ ⟨⟩
    saved ← 7 ⍞ 1
    empty ← [] ∷ (∷ slot)[·]
    mode ≡ "projection" : ⎕ empty Build [⟨wrong: 2⟩]
    mode ≡ "suffix" : ⎕ slot‿slot Fill [0]
    mode ≡ "reference" : ⎕ empty Fill [slot]
    mode ≡ "badread" : ⎕ Value 7
    mode ≡ "empty" : ⎕ ⍞ []
    mode ≡ "request" : ⎕ ⍞ read
    mode ≡ "closure" : ⎕ ⍞ ⟨op: Echo⟩
    mode ≡ "hidden" : ⎕ ⍞ wrapper ⊂ ⟨entry: slot⟩
    mode ≡ "box" : ⎕ ⍞ ⊂ slot
    mode ≡ "view" : ⎕ ⍞ _.x
    mode ≡ "array" : ⎕ ⍞ [slot]
    mode ≡ "edit" : ⎕ slot ⍞ ⟨revision: 0⟩
    mode ≡ "owner" : ⎕ 2 ⍞ ⟨⟩
    mode ≡ "form" : ⎕ ⍞ i32
    mode ≡ "saved" : ⎕ saved
    mode ≡ "mismatch" : ⎕ i32 ⍞ 1
    0
⎕ Main env ⇐ ⎕ Check env.argv[0]
`)
	env := installed(t)
	first := map[string]string{}
	for i, mode := range bothModes {
		exe := env.build(t, code, fmt.Sprintf("invalidCell%d", i), append([]string{"--grant", "argv"}, mode...)...)
		env.invoke(t, exe, "", 0, "delayed")
		for c, fragment := range map[string]string{
			"reference": "immutable data", "projection": "amount", "suffix": "index", "badread": "shared cell",
			"request": "immutable data", "closure": "immutable data", "hidden": "immutable data",
			"box": "immutable data", "view": "immutable data", "array": "immutable data",
			"edit": "expects ⟨⟩", "owner": "shared cell", "form": "concrete right", "saved": "shared cell", "mismatch": "expected i32", "empty": "element form",
		} {
			_, msg := env.invoke(t, exe, "", 1, c)
			requireText(t, msg, fragment)
			if original, ok := first[c]; ok && original != msg {
				t.Fatalf("%s\n%s\n%s", c, original, msg)
			}
			first[c] = msg
		}
	}
}
