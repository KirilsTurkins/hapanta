package app

import (
	"fmt"
	"strings"
	"testing"
)

func testPureTails(t *testing.T) {
	// Loop needs many times the entire scratch region without reclamation.
	// Old input and captured values must survive. Carry new values in either
	// argument and in a nested child so the entry mark cannot be shared.
	pad := strings.Repeat("q", 2048)
	plan := verifyCells(t, fmt.Sprintf(`spec Loop n ←
    n = 0 : spec.label
    joined ← spec.pad , spec.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ spec.expected : ↯ "lost input"
    n = 1 : spec Loop 0
    spec Loop n - 1
Carry item ←
    item.n = 0 : item.word
    Carry ⟨n: item.n - 1, word: (item.word , "x")⟩
data Shift n ←
    n = 0 : data
    n = 1 : 1 ↓ data
    (2 ↓ data) Shift n - 2
n Move data ←
    n = 0 : data
    (n - 1) Move 1 ↓ data
Nest spec ←
    base ← spec.name , ":"
    Repeat state ←
        state.n = 0 : state.words
        label ← spec Loop 13
        Repeat ⟨n: state.n - 1, words: (state.words , label)⟩
    Repeat ⟨n: 7, words: base⟩
Typed n∷ℤ ←
    n = 0 : 7
    Typed n - 1
Down 0 ← 9
Down …n ← Down n - 1
⎕ spec Invoke n ←
    _ ← ⎕ std.io.console.Print true
    (spec Loop n) ≡ "xy"
spec ← ⟨pad: "%s", expected: "%s", label: "xy", name: "test"⟩
⎕ std.io.console.Print (spec Loop 200) ≡ "xy"
⎕ std.io.console.Print (spec Loop 0) ≡ "xy"
⎕ std.io.console.Print (Carry ⟨n: 7, word: "a"⟩) ≡ "axxxxxxx"
⎕ std.io.console.Print (b"abcdefghij" Shift 6) ≡ b"ghij"
⎕ std.io.console.Print (6 Move b"abcdefghij") ≡ b"ghij"
⎕ std.io.console.Print (Nest spec) ≡ "test:xyxyxyxyxyxyxy"
⎕ std.io.console.Print (Down 11) ≡ 9
⎕ std.io.console.Print (Typed 99) ≡ 7
observed ← ⎕ spec Invoke 25
⎕ std.io.console.Print observed
`, pad, pad+pad), 10)
	requireText(t, plan, "Loop  pure tail loops=2", "Carry  pure tail loops=1", "Shift  pure tail loops=1", "Move  pure tail loops=1", "Repeat  pure tail loops=1")
	excludeText(t, plan, "Loop  join observations=", "Typed  pure tail loops=", "Invoke  pure tail loops=", "Loop  tail scratch bytes=")
	// A decline on a later iteration must resume the surrounding request
	// after its last write, with the original error location.
	compareFaults(t, `data Run n ←
    n = 0 : data[99]
    copy ← data , data
    copy ≢ data , data : ↯ "lost scratch"
    data Run n - 1
⎕ Check word ←
    _ ← ⎕ std.io.console.Print "entered"
    (⊤ word) Run 17
⎕ Main env ⇐
    reply ← ⎕ Check env.argv[0]
    ⎕ std.io.console.Print reply
`, 2, "program.hap")
}

func testWordCountdowns(t *testing.T) {
	// A countdown can still observe its current index, finish the call
	// early, capture an outside value or retain a slice across iterations.
	plan := verifyCells(t, `data Slide n ←
    n = 0 : data
    (1 ↓ data) Slide n - 1
s Trace n ←
    n = 0 : s
    n = 13 : 11
    (s + n) Trace n - 1
data Clip n ←
    n ≤ 0 : data
    (¯1 ↓ data) Clip n - 1
Hold n ←
    n = 0 : "done"
    Hold n - 1
Drop spec ←
    last ← spec.keep
    data Down n ←
        n = 0 : data
        (last ↓ data) Down n - 1
    spec.word Down spec.n
Typed n∷ℤ ←
    n = 0 : 7
    Typed n - 1
⎕ std.io.console.Print ((b"abcdefghij" Slide 6) ≡ b"ghij")
⎕ std.io.console.Print (b"abc" Slide 0) ≡ b"abc"
⎕ std.io.console.Print (b"abc" Slide 3) ≡ b""
⎕ std.io.console.Print (b"abcdefghij" Clip 3) ≡ b"abcdefg"
⎕ std.io.console.Print (b"xyz" Clip ¯3) ≡ b"xyz"
⎕ std.io.console.Print (2 Trace 5) ≡ 17
⎕ std.io.console.Print (100 Trace 23) ≡ 11
⎕ std.io.console.Print (Hold 1023) ≡ "done"
⎕ std.io.console.Print (Hold 1024) ≡ "done"
⎕ std.io.console.Print (Hold 1025) ≡ "done"
⎕ std.io.console.Print (Drop ⟨keep: 2, word: b"abcdefghij", n: 3⟩) ≡ b"ghij"
⎕ std.io.console.Print (Drop ⟨keep: 1, word: b"abcdefghij", n: 3⟩) ≡ b"defghij"
⎕ std.io.console.Print (Typed 24) ≡ 7
`, 13)
	for _, name := range []string{"Slide", "Clip", "Trace", "Hold", "Down"} {
		requireText(t, plan, name+"  counted tail loop with compiled body", name+"  bounded word countdowns=1", name+"  pure tail loops=1")
	}
	excludeText(t, plan, "Typed  bounded word countdowns=")
	// An ordinary bounds fault may occur after several successful
	// drops. Preserve its original index and source site in both modes.
	compareFaults(t, `data Slide n ←
    n = 0 : data[3]
    (1 ↓ data) Slide n - 1
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print ((⊤ env.argv[0]) , b"abc") Slide 3
`, 2, "program.hap")
}

func testRequestCountdowns(t *testing.T) {
	// The mutable counter is an independent observer. Skipping or
	// replaying any iteration changes its final value.
	plan := verifyCells(t, `state Add amount ← ⟨next: state + amount, reply: state⟩
⎕ client Loop n ←
    n = 0 : 0
    Send ← client.send
    _ ← ⎕ Send 1
    ⎕ client Loop n - 1
⎕ client Indexed n ←
    n ≤ 0 : 0
    Send ← client.send
    _ ← ⎕ Send n
    ⎕ client Indexed n - 1
⎕ client Stop n ←
    n = 0 : 0
    Send ← client.send
    old ← ⎕ Send 1
    client.limit < client.limit + old : old
    ⎕ client Stop n - 1
⎕ client Typed n∷ℤ ←
    n = 0 : 0
    Send ← client.send
    _ ← ⎕ Send 1
    ⎕ client Typed n - 1
⎕ Check n ←
    Send ← 0 ⍠ Add
    _ ← ⎕ ⟨send: Send⟩ Loop n
    seen ← ⎕ Send 0
    ⎕ std.io.console.Print seen = n
⎕ Check 0
⎕ Check 1
⎕ Check 96
⎕ Check 511
⎕ Check 1023
⎕ Check 1024
⎕ Check 1025
⎕ Sum n ←
    Send ← 0 ⍠ Add
    _ ← ⎕ ⟨send: Send⟩ Indexed n
    _ ← ⎕ ⟨send: Send⟩ Indexed ¯2
    _ ← ⎕ ⟨send: Send⟩ Typed 5
    seen ← ⎕ Send 0
    ⎕ std.io.console.Print seen = 5 + +/ 1 + ⍳ n
⎕ Sum 84
⎕ Sum 1024
⎕ Overflow limit ←
    Send ← 0 ⍠ Add
    result ← ⎕ ⟨send: Send, limit: limit⟩ Stop 21
    seen ← ⎕ Send 0
    ⎕ std.io.console.Print (seen = 2) ∧ result = 1
⎕ Overflow 1152921504606846975
⎕ Tick n ←
    n = 0 : 0
    _ ← ⎕ std.io.console.Print n > 0
    ⎕ Tick n - 1
⎕ Tick 3
`, 13)
	for _, name := range []string{"Loop", "Indexed", "Stop", "Tick"} {
		requireText(t, plan, name+"  bounded request countdowns=1", name+"  request continuations=1")
	}
	compareFaults(t, `⎕ Count n ←
    n = 0 : 0
    _ ← ⎕ std.io.console.Print n
    n = 2 : ↯ "iteration stopped"
    ⎕ Count n - 1
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ Count 5
`, 1, "iteration stopped")
}

func testTailCarries(t *testing.T) {
	// Observe each join twice so it must occupy scratch. Each join
	// spans the largest cache-sized window. Both argument
	// descriptors can be new, aliased or views into an older byte vector.
	// Key and payload bytes allocated by this iteration must stay alive.
	pad := strings.Repeat("x", 16384)
	plan := verifyCells(t, fmt.Sprintf(`left Pair right ←
    left.i = 0 : ⟨left: left.longName, rest: left.data, right: right.n, tag: right.tag⟩
    joined ← right.pad , right.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ right.expected : ↯ "lost pair"
    a ← ⟨i: left.i - 1, longName: left.longName + 3, data: 1 ↓ left.data⟩
    b ← ⟨n: right.n + 5, tag: right.tag, pad: right.pad, expected: right.expected⟩
    a Pair b
a Same b ←
    a.n = 0 : b.data
    joined ← b.pad , b.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ b.expected : ↯ "lost alias"
    next ← ⟨n: a.n - 1, data: 1 ↓ b.data, pad: a.pad, expected: b.expected⟩
    next Same next
spec Build old ←
    old.i = 0 : old
    joined ← spec.pad , spec.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ spec.expected : ↯ "lost input"
    key ← spec.name , "Name"
    next ← ⟨i: old.i - 1, (key): old.longName + 1⟩
    spec Build next
spec Keep old ←
    old.i = 0 : old.data
    joined ← spec.pad , spec.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ spec.expected : ↯ "lost bytes"
    spec Keep ⟨i: old.i - 1, data: (old.data , "!")⟩
⎕ n Advance i ← ⟨reply: n, next: n + 1⟩
⎕ spec Pump state ←
    sum ← spec.offset + state.i
    state.i > spec.stop : ⟨sum: sum, data: state.data⟩
    Next ← spec.step
    seen ← ⎕ Next state.i
    seen ≠ state.i : ↯ "replayed transition"
    joined ← spec.pad , spec.pad
    0 = ≢ ⊤ joined : ↯ "empty scratch"
    joined ≢ spec.expected : ↯ "lost state"
    ⎕ spec Pump ⟨i: state.i + 1, data: 1 ↓ state.data⟩
⎕ Check spec ←
    Next ← 0 ⍠ Advance
    big ← 1152921504606846975
    cfg ← ⟨stop: 11, step: Next, offset: big - 11, pad: spec.pad, expected: spec.expected⟩
    result ← ⎕ cfg Pump ⟨i: 0, data: b"abcdefghijklmno"⟩
    count ← ⎕ Next 0
    ⎕ std.io.console.Print (count = 12) ∧ (result.sum = big + 1) ∧ result.data ≡ b"mno"
spec ← ⟨pad: "%s", expected: "%s", name: "long", n: 12, tag: "ok", data: b"abcdefghijklmno"⟩
seed ← ⟨i: 12, longName: 7, data: spec.data⟩
⎕ std.io.console.Print (seed Pair spec) ≡ ⟨left: 43, rest: b"mno", right: 72, tag: "ok"⟩
⎕ std.io.console.Print (spec Same spec) ≡ b"mno"
⎕ std.io.console.Print (spec Build seed) ≡ ⟨i: 0, longName: 19⟩
⎕ std.io.console.Print (spec Keep ⟨i: 12, data: "ok"⟩) ≡ "ok!!!!!!!!!!!!"
⎕ Check spec
`, pad, pad+pad), 5)
	excludeText(t, plan, "Pair  join observations=", "Same  join observations=", "Pump  join observations=")
	requireText(t, plan, "Pair  tail scratch bytes=", "Same  pure tail loops=1", "Build  pure tail loops=1", "Keep  pure tail loops=1", "Pump  tail scratch bytes=", "Pump  request continuations=1")
}

func testClosedTails(t *testing.T) {
	plan := verifyCells(t, `state Walk n ←
    n = 0 : state
    (state + 3) Walk n - 1
n Move state ←
    n = 0 : state
    (n - 1) Move state - 2
state Sum n ←
    n ≤ 0 : state
    (n + state) Sum n - 1
n Back state ←
    0 ≥ n : state
    (n - 1) Back state - n
data Trim n ←
    n ≡ 0 : data
    (¯2 ↓ data) Trim n - 1
n Cut data ←
    0 = n : data
    (n - 1) Cut 2 ↓ data
state Fixed n ←
    n = 0 : state
    (state + ¯3) Fixed n - 1
state Twice n ←
    n = 0 : state
    (state + state) Twice n - 1
state Diff n ←
    n = 0 : state
    (n - state) Diff n - 1
state Skip n ←
    n ≤ 0 : state
    (state + n) Skip n - 2
state Inspect n ←
    n = 0 : state
    n = 4 : 11
    (state + 3) Inspect n - 1
n Plus x ←
    n = 0 : x
    (n - 1) Plus x + 1
state Increment n ←
    n = 0 : state
    (state + 1) Increment n - 1
state Slide n ←
    n = 0 : state
    (1 ↓ state) Slide n - 1
state Preserve n ←
    n = 0 : state
    (state + 0) Preserve n - 1
state Chunks n ←
    n = 0 : state
    (n ↓ state) Chunks n - 1
state Wide n ←
    n = 0 : state
    (state + 1152921504606846975) Wide n - 1
state Typed n∷ℤ ←
    n = 0 : state
    (state + 3) Typed n - 1
state Ordered n ←
    n = 0 : state
    (3 + state) Ordered n - 1
state Repeat 4 ← 29
state Repeat …n ←
    n = 0 : state
    (state + 3) Repeat n - 1
upper ← 1152921504606846975
lower ← ¯1152921504606846976
row ← ⟨id: 4, name: "exact"⟩
⎕ std.io.console.Print (1 Walk 5) ≡ 16
⎕ std.io.console.Print (4 Move 13) ≡ 5
⎕ std.io.console.Print (1 Sum 5) ≡ 16
⎕ std.io.console.Print (6 Back 25) ≡ 4
⎕ std.io.console.Print (b"abcdefghij" Trim 3) ≡ b"abcd"
⎕ std.io.console.Print (3 Cut b"abcdefghij") ≡ b"ghij"
⎕ std.io.console.Print (10 Fixed 4) ≡ ¯2
⎕ std.io.console.Print (3 Twice 4) ≡ 48
⎕ std.io.console.Print (9 Diff 3) ≡ ¯7
⎕ std.io.console.Print (3 Skip 5) ≡ 12
⎕ std.io.console.Print (1 Inspect 8) ≡ 11
⎕ std.io.console.Print (upper Walk 1) ≡ 1152921504606846978
⎕ std.io.console.Print (lower Fixed 1) ≡ ¯1152921504606846979
⎕ std.io.console.Print (0 Wide 9) ≡ 10376293541461622775
⎕ std.io.console.Print (0 Wide 2) ≡ 2305843009213693950
⎕ std.io.console.Print (lower Wide 2) ≡ 1152921504606846974
⎕ std.io.console.Print (upper Sum 3) ≡ 1152921504606846981
⎕ std.io.console.Print (1 Back lower) ≡ ¯1152921504606846977
⎕ std.io.console.Print (2 Walk 1023) ≡ 3071
⎕ std.io.console.Print (2 Walk 1024) ≡ 3074
⎕ std.io.console.Print (2 Walk 1025) ≡ 3077
⎕ std.io.console.Print (0 Sum 4096) ≡ 8390656
⎕ std.io.console.Print (3 Sum ¯17) ≡ 3
⎕ std.io.console.Print (¯5 Back 3) ≡ 3
⎕ std.io.console.Print (row Sum 0) ≡ row
⎕ std.io.console.Print (0 Move row) ≡ row
⎕ std.io.console.Print (1‿2 Walk 2) ≡ 7‿8
⎕ std.io.console.Print (2 Cut (b"abcdef")@[byte]) ≡ 4 ↓ (b"abcdef")@[byte]
⎕ std.io.console.Print (b"abcd" Trim 2) ≡ b""
⎕ std.io.console.Print (0 Cut "🪁") ≡ "🪁"
⎕ std.io.console.Print (1 Typed 6) ≡ 19
⎕ std.io.console.Print (0 Ordered 6) ≡ 18
⎕ std.io.console.Print (3 Repeat 6) ≡ 29
⎕ std.io.console.Print (512 Plus 0) ≡ 512
⎕ std.io.console.Print (0 Increment 41) ≡ 41
⎕ std.io.console.Print (b"abc" Slide 1) ≡ b"bc"
⎕ std.io.console.Print (99 Preserve 33) ≡ 99
⎕ std.io.console.Print (b"abcdefghij" Chunks 3) ≡ b"ghij"
`, 38)

	for _, name := range []string{"Walk", "Move", "Sum", "Back", "Trim", "Cut", "Fixed", "Wide", "Ordered", "Plus", "Increment", "Slide", "Preserve", "Chunks"} {
		requireText(t, plan, name+"  closed tail series=1")
	}
	for _, name := range []string{"Twice", "Diff", "Skip", "Inspect", "Repeat", "Typed"} {
		excludeText(t, plan, name+"  closed tail series=")
	}
	// A type mismatch or a checked observation inside an otherwise
	// regular loop must still fail at the original call site.
	compareFaults(t, `state Walk n ←
    n = 0 : state
    (state + 3) Walk n - 1
n Move state ←
    n = 0 : state
    (n - 1) Move state - 2
data Cut n ←
    n = 0 : data
    (1 ↓ data) Cut n - 1
state Checked n ←
    n = 0 : state
    n = 3 : ↯ "checked"
    (state + 3) Checked n - 1
Entry i ←
    i ≡ "0" : ⟨id: i⟩ Walk 4
    i ≡ "1" : 8 Move ⟨id: i⟩
    i ≡ "2" : ⟨id: i⟩ Cut 1
    0 Checked 9
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Entry env.argv[0]
`, 4, "program.hap")
}
