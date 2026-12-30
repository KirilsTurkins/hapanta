package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func testValueDispatch(t *testing.T) {
	plan := verifyCells(t, `Apply config ←
    offset ← config.offset
    times ← config.times
    suffix ← config.suffix
    Plus value ← (offset + value) × times
    Label value ← (std.text.Show Plus value) , suffix
    Label config.value
Calculate x∷i64 ← x + 1i64
Use data ←
    F ← data.f
    F data.x
Valid true ← false
⎕ std.io.console.Print (Apply ⟨offset: 10, times: 7, suffix: "λ", value: 4⟩) ≡ "98λ"
⎕ std.io.console.Print (Apply ⟨offset: ¯9, times: 2, suffix: "!", value: ¯8⟩) ≡ "-34!"
⎕ std.io.console.Print (Use ⟨f: Calculate, x: 1i64⟩) ≡ 2i64
⎕ std.io.console.Print (Use ⟨f: Calculate, x: 1i64‿2i64⟩) ≡ 2i64‿3i64
⎕ std.io.console.Print (Use ⟨f: Calculate, x: 1152921504606846975i64⟩) ≡ 1152921504606846976i64
⎕ std.io.console.Print (Use ⟨f: Valid, x: true⟩) ≡ false
`, 6)
	requireText(t, plan, "Label  native temporary values", "Use  native temporary values")
}

func testValueParameters(t *testing.T) {
	plan := verifyCells(t, `Adjust n∷ℤ ← n + 4
Size digits∷u8[·] ← ≢ digits
∷target Accept x ← x ⍰ target
Combine word∷text ← word , "!"
Count names∷text[·] ← ≢ names
⎕ Emit n∷ℤ ←
    _ ← ⎕ std.io.console.Print 4 = n
    n
⎕ Send x ←
    n ← ⎕ Emit x
    ⎕ std.io.console.Print 8 = Adjust n
Transform x ← Adjust x
Length input ← Size input
Fits input ← input.type Accept input.value
Present x ← Combine x
Names x ← Count x
⎕ std.io.console.Print 6 = Transform 2
⎕ std.io.console.Print (Transform 2‿3) ≡ 6‿7
⎕ std.io.console.Print (Transform (2‿3)@[key]) ≡ (6‿7)@[key]
⎕ std.io.console.Print 4 = Length b"1234"
⎕ std.io.console.Print 0 = Length b""
⎕ std.io.console.Print Fits ⟨type: ℤ, value: 4⟩
⎕ std.io.console.Print ¬ Fits ⟨type: text, value: 4⟩
⎕ std.io.console.Print (Present "test") ≡ "test!"
⎕ std.io.console.Print (Present "a"‿"β") ≡ "a!"‿"β!"
⎕ std.io.console.Print 2 = Names "a"‿"β"
⎕ Send 4
`, 12)
	requireText(t, plan, "Transform  native temporary values", "Fits  native temporary values", "Send  request continuations=",
		"Transform  guarded parameter calls=1", "Fits  guarded parameter calls=1",
		"Length  guarded parameter calls=1", "Present  guarded parameter calls=1")
	compareFaults(t, `Only x∷ℤ ← 1
Test input ← Only input.value
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Test ⟨value: env.argv[0]⟩
`, 2, "program.hap")
}

func testScalarDyads(t *testing.T) {
	// All sixteen orientations use the same compact binding discriminator.
	cells := []struct{ form, value string }{{"ℤ", "¯19"}, {"u8", "211u8"}, {"i64", "¯17i64"}, {"flag", "true"}}
	var code strings.Builder
	var names []string
	for i, a := range cells {
		for j, b := range cells {
			name := fmt.Sprintf("Pair%d%d", i, j)
			fmt.Fprintf(&code, "x∷%s %s y∷%s ← ⟨first: x, second: y⟩\n", a.form, name, b.form)
			fmt.Fprintf(&code, "Read%s p ← p.x %s p.y\n", name, name)
			fmt.Fprintf(&code, "⎕ std.io.console.Print (Read%s ⟨x: %s, y: %s⟩) ≡ ⟨first: %s, second: %s⟩\n", name, a.value, b.value, a.value, b.value)
			names = append(names, "Read"+name+"  guarded scalar dyads=1")
		}
	}
	code.WriteString(`s∷flag Signed n∷i64 ←
    s : 0i64 - n
    n
Apply p ← p.s Signed p.n
x∷ℤ Difference y∷ℤ ←
    x = y : 0
    x - y
Diff p ← p.x Difference p.y
xs∷u8[·] Item y∷ℤ ← xs[y]
Index p ← p.bytes Item p.i
⎕ std.io.console.Print (Apply ⟨s: false, n: 9i64⟩) ≡ 9i64
⎕ std.io.console.Print (Apply ⟨s: true, n: 1152921504606846976i64⟩) ≡ ¯1152921504606846976i64
⎕ std.io.console.Print (Apply ⟨s: false‿true, n: 4i64⟩) ≡ 4i64‿¯4i64
⎕ std.io.console.Print (Apply ⟨s: true, n: 1i64‿2i64⟩) ≡ ¯1i64‿¯2i64
⎕ std.io.console.Print (Diff ⟨x: 2‿3, y: 7‿3⟩) ≡ ¯5‿0
⎕ std.io.console.Print (Diff ⟨x: (2‿3)@[key], y: 1⟩) ≡ (1‿2)@[key]
⎕ std.io.console.Print (Diff ⟨x: 9223372036854775808, y: ¯1⟩) ≡ 9223372036854775809
⎕ std.io.console.Print (Index ⟨bytes: b"xyz", i: 1⟩) ≡ 121u8
`)
	plan := verifyCells(t, code.String(), len(names)+8)
	requireText(t, plan, names...)
	requireText(t, plan, "Apply  guarded scalar dyads=1", "Diff  guarded scalar dyads=1",
		"Signed  independent fixed-width cells", "Pair00  shared record columns")
	if strings.Contains(plan, "Index  guarded scalar dyads=") {
		t.Fatal("vector cell treated as a scalar")
	}
	compareFaults(t, `f∷flag Check v∷ℤ ← 1
Pass p ← p.f Check p.v
Bad x ←
    x ≡ "0" : Pass ⟨f: ⟨⟩, v: 9⟩
    x ≡ "1" : Pass ⟨f: u8, v: 9⟩
    x ≡ "2" : Pass ⟨f: true, v: 9i64⟩
    Pass ⟨f: true‿false, v: 1‿2‿3⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}

func testGuardedCalls(t *testing.T) {
	plan := verifyCells(t, `Increment n∷ℤ ← 1 + n
Upper word∷text ← word , "!"
Width data∷u8[·] ← ≢ data
Fixed data∷u8[2] ← ≢ data
Label data∷u8[key:·] ← ≢ data
IsText ∷shape ← shape ≡ text
∷shape Match input ← input ⍰ shape
Count item ← Increment item + 1
Display item ← Upper "Hi " , item
Size item ← Width std.text.Utf8 item
Check item ← (IsText text) ∧ (text Match item) ∧ ¬ IsText ℤ
Other item ← (IsText text[·]) ∨ ℤ[·] Match item
Sized item ← Fixed item
ByKey item ← Label item
Recur n∷ℤ ←
    n = 0 : 7
    Recur n - 1
Repeat n ← Recur n + 1
⎕ Save item ←
    _ ← ⎕ std.io.console.Print item ≡ item
    Count item
⎕ Run item ←
    x ← ⎕ Save item
    ⎕ std.io.console.Print x = 1152921504606846976
⎕ std.io.console.Print (Count 9) ≡ 11
⎕ std.io.console.Print (Count 1‿3) ≡ 3‿5
⎕ std.io.console.Print (Count (1‿3)@[key]) ≡ (3‿5)@[key]
⎕ std.io.console.Print (Display "λ") ≡ "Hi λ!"
⎕ std.io.console.Print (Size "Aλ") ≡ 3
⎕ std.io.console.Print (Size "") ≡ 0
⎕ std.io.console.Print Check "λ"
⎕ std.io.console.Print ¬ Check 17
⎕ std.io.console.Print Other 1‿2
⎕ std.io.console.Print ¬ Other "λ"
⎕ std.io.console.Print (Sized b"ab") ≡ 2
⎕ std.io.console.Print (ByKey (b"abc")@[key]) ≡ 3
⎕ std.io.console.Print (Repeat 49) ≡ 7
⎕ Run 1152921504606846974
`, 15)
	requireText(t, plan, "Count  guarded parameter calls=1", "Display  guarded parameter calls=1",
		"Size  guarded parameter calls=1", "Check  guarded parameter calls=3")
	for _, name := range []string{"Sized", "ByKey", "Repeat"} {
		if strings.Contains(plan, name+"  guarded parameter calls=") {
			t.Fatalf("unexpected guarded entry for %s", name)
		}
	}
	compareFaults(t, `Bytes data∷u8[·] ← ≢ data
Sized data∷u8[2] ← ≢ data
Test item ←
    item.which ≡ "0" : Bytes item.labelled
    Sized item.short
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Test ⟨which: env.argv[0], labelled: (b"ab")@[key], short: b"a"⟩
`, 2, "program.hap")
}

func testTypedLeaves(t *testing.T) {
	plan := verifyCells(t, `Increment n∷ℤ ← 1 + n
Width data∷u8[·] ← ≢ data
Empty word∷text ← word ≡ ""
IsByte ∷shape ← shape ≡ u8
∷shape Match input ← input ⍰ shape
Count item ← Increment item
Describe row ← ⟨width: Width row.data, empty: Empty row.label⟩
Check item ← (IsByte u8) ∧ text Match item
origin Shift data ←
    Change n∷ℤ ←
        n < 0 : origin
        n + origin
    Change data
row Adjust data ←
    anchor ← row.anchor
    delta ← row.delta
    scale ← row.scale
    Offset n∷ℤ ← ((n - anchor) × scale) + delta
    Offset data
Retain base ←
    Add n∷ℤ ← n + base
    ⟨entry: Add, value: Add 3⟩
Repeat base ←
    retained ← Retain base
    Add ← retained.entry
    (retained.value ≡ 3 + base) ∧ (Add 5) ≡ 5 + base
⎕ Save item ←
    _ ← ⎕ std.io.console.Print item ≡ item
    Increment item
⎕ Run item ←
    x ← ⎕ Save item
    ⎕ std.io.console.Print x ≡ 1152921504606846976
⎕ std.io.console.Print (Count 4) ≡ 5
⎕ std.io.console.Print (Count (0‿4)@[key]) ≡ (1‿5)@[key]
⎕ std.io.console.Print (Count [0‿1 ⋄ 2‿3]) ≡ [1‿2 ⋄ 3‿4]
⎕ std.io.console.Print (Describe ⟨data: b"xyz", label: "λ"⟩) ≡ ⟨width: 3, empty: false⟩
⎕ std.io.console.Print (Describe ⟨data: b"", label: ""⟩) ≡ ⟨width: 0, empty: true⟩
⎕ std.io.console.Print Check "λ"
⎕ std.io.console.Print ¬ Check 1
⎕ std.io.console.Print (7 Shift ¯1) ≡ 7
⎕ std.io.console.Print (¯5 Shift 7) ≡ 2
⎕ std.io.console.Print (3 Shift (¯1‿2)) ≡ 3‿5
⎕ std.io.console.Print (⟨anchor: 3, scale: ¯2, delta: 19⟩ Adjust 10) ≡ 5
⎕ std.io.console.Print Repeat 7
⎕ Run 1152921504606846975
`, 14)
	requireText(t, plan, "Count  inlined guarded calls=1", "Describe  inlined guarded calls=2",
		"Check  inlined guarded calls=2", "Shift  inlined guarded calls=1", "Shift  inlined branching calls=1",
		"Save  inlined guarded calls=1", "Save  request continuations=1", "Adjust  inlined guarded calls=1")
	excludeText(t, plan, "Retain  inlined guarded calls=")
	compareFaults(t, `Width data∷u8[·] ← ≢ data
Increment n∷ℤ ← 1 + n
IsText ∷shape ← shape ≡ text
Empty word∷text ← word ≡ ""
⎕ Send item ←
    _ ← ⎕ std.io.console.Print "entered"
    item.i ≡ "0" : Width item.axis
    item.i ≡ "1" : Increment item.label
    item.i ≡ "2" : IsText item.flag
    item.i ≡ "3" : IsText item.unit
    Empty item.number
⎕ Main env ⇐
    reply ← ⎕ Send ⟨i: env.argv[0], axis: (b"ax")@[key], label: "a", flag: true, unit: ⟨⟩, number: 7⟩
    ⎕ std.io.console.Print reply
`, 5, "program.hap")
}

// Build the schemas inside the caller. A literal at module scope can arrive
// as an owned handle and would miss the temporary descriptor guard.
func testStructuralForms(t *testing.T) {
	plan := verifyCells(t, `Kind ∷shape ← (⍰ shape).kind
∷shape Size extra ← extra + ≢ ⍙ shape
Rank ∷shape ← (⍰ shape).rank
Shared n ←
    a ← ⟨l: ℤ, r: ∷ n⟩
    b ← ⟨l: a, r: a⟩
    c ← ⟨l: b, r: b⟩
    d ← ⟨l: c, r: c⟩
    e ← ⟨l: d, r: d⟩
    f ← ⟨l: e, r: e⟩
    g ← ⟨l: f, r: f⟩
    (Rank f) + Rank g
Describe n ←
    schema ← ⟨id: ∷ n, label: text⟩
    ((Kind schema) ≡ "record") ∧ (schema Size n) = 2 + n
Nested n ←
    inner ← ⟨name: text, units: ∷ n⟩
    schema ← ⟨item: inner, columns: ℤ[·]⟩
    ((Kind schema) ≡ "record") ∧ (schema Size n) = 2 + n
Wide n ←
    schema ← ⟨a: flag, b: ℤ[·], c: text, d: u8, e: ∷ n, f: ⟨nested: ∷ n⟩⟩
    ((Kind schema) ≡ "record") ∧ (schema Size n) = 6 + n
Dynamic input ←
    ((Kind input.schema) ≡ "record") ∧ (input.schema Size input.n) = 2 + input.n
Wrap n ← Dynamic ⟨schema: ⟨id: ∷ n, label: text⟩, n: n⟩
Read n ←
    schema ← ⟨config: ⟨id: ∷ n⟩, tags: text[·]⟩
    (Rank schema.config) + Rank schema.tags
Primitive n ← ((⍰ ℤ).form) ∧ ((⍰ text[·]).element ≡ text) ∧ n = Rank ℤ
Private n ←
    offset ← n + 4
    Number ∷shape ← offset + (⍰ shape).rank
    Number ⟨count: ∷ n⟩
Vector n ← (Rank u8[·]) + (Rank text[·]) + n
⎕ Later n ←
    schema ← ⟨count: ∷ n, tags: text[·]⟩
    _ ← ⎕ std.io.console.Print n ≡ n
    schema Size (Private n) + Vector n
⎕ Run n ←
    reply ← ⎕ Later n
    ⎕ std.io.console.Print reply = 8 + n + n
⎕ std.io.console.Print Describe 7
⎕ std.io.console.Print Describe ¯5
⎕ std.io.console.Print Nested 12
⎕ std.io.console.Print Wide 8
⎕ std.io.console.Print (Shared 2) = 0
⎕ std.io.console.Print Wrap 21
⎕ std.io.console.Print (Read 41) = 1
⎕ std.io.console.Print Primitive 0
⎕ std.io.console.Print (Private 9) = 13
⎕ std.io.console.Print (Vector 4) = 6
⎕ Run 21
⎕ Run 1152921504606846975
`, 14)
	requireText(t, plan, "Private  elided closure calls=1", "Private  proved form arguments=1", "Describe  proved form arguments=2", "Nested  proved form arguments=2",
		"Wide  proved form arguments=2", "Dynamic  structural form guards=2",
		"Shared  proved form arguments=1", "Shared  structural form guards=1",
		"Read  proved form arguments=2", "Read  folded form inspections=2",
		"Later  proved form arguments=1", "Vector  proved form arguments=2",
		"Vector  folded form inspections=2",
		"Later  request continuations=1")
	excludeText(t, plan, "Describe  structural form guards=", "Wide  structural form guards=", "Dynamic  proved form arguments=")
	compareFaults(t, `Kind ∷shape ← (⍰ shape).kind
∷shape Size extra ← extra + ≢ ⍙ shape
Rank ∷shape ← (⍰ shape).rank
Maybe input ←
    input.i ≡ "none" : ℤ
    input.row
⎕ Send item ←
    _ ← ⎕ std.io.console.Print "entered"
    item.i ≡ "0" : Kind item.row
    item.i ≡ "1" : item.row Size 2
    item.i ≡ "2" : Kind item.nested
    item.i ≡ "3" : Kind item.bytes
    item.i ≡ "4" : Kind item.enclosed
    item.i ≡ "5" : Rank ⟨discarded: ∷ item.bytes[3]⟩
    Kind Maybe item
⎕ Run i ←
    row ← ⟨id: 1, label: i⟩
    ⎕ Send ⟨i: i, row: row, nested: ⟨payload: row⟩, bytes: std.text.Utf8 i, enclosed: ⊂ row⟩
⎕ Main env ⇐
    reply ← ⎕ Run env.argv[0]
    ⎕ std.io.console.Print reply
`, 7, "program.hap")
}

// Every use has to be in the expansion set. The expression after a
// declaration can still fault or require normal array lifting.
func testPrivateCalls(t *testing.T) {
	var program strings.Builder
	program.WriteString(`Reuse data ←
    anchor ← data.a
    offset ← data.b
    Adjust x ← (x - anchor) + offset
    first ← Adjust data.left + 1
    second ← Adjust data.right - 1
    first - second
a Two x ←
    b Scale c ← (b × c) - a
    (2 Scale x) + (3 Scale x + 1)
Cell data ←
    offset ← data.offset
    Add n∷ℤ ← offset + n
    Add data.values + 1
Shape data ←
    offset ← data.offset
    ∷schema Count n ← offset + n + ≢ ⍙ schema
    ⟨id: ∷ data.n, label: text⟩ Count data.n
ShapeAt data ←
    offset ← data.offset
    Rank ∷shape ← offset + (⍰ shape).rank
    Rank data.model
Through n ←
    Inc x ← x + n
    ⟨run: Inc, initial: Inc 3⟩
Escape n ←
    item ← Through n
    Act ← item.run
    (Act 2) + item.initial
⎕ Across n ←
    Add x ← n + x
    first ← Add 1
    _ ← ⎕ std.io.console.Print first = n + 1
    Add 3
⎕ Run n ←
    result ← ⎕ Across n
    ⎕ std.io.console.Print result = n + 3
Many n ←
    Add x ← n + x
    `)
	// Keep at least one unexpanded caller under the normal growth limit.
	for i := 1; i <= 20; i++ {
		if i > 1 {
			program.WriteString(" + ")
		}
		fmt.Fprintf(&program, "(Add %d)", i)
	}
	program.WriteString(`
⎕ std.io.console.Print (Reuse ⟨a: 11, b: ¯9, left: 7, right: ¯1⟩) = 10
⎕ std.io.console.Print (4 Two 5) = 20
⎕ std.io.console.Print (Cell ⟨offset: 3, values: 1‿4⟩) ≡ 5‿8
⎕ std.io.console.Print (Cell ⟨offset: 3, values: 7⟩) ≡ 11
⎕ std.io.console.Print (Shape ⟨offset: 4, n: 5⟩) = 11
⎕ std.io.console.Print (ShapeAt ⟨offset: 4, model: ⟨id: ℤ⟩⟩) = 4
⎕ std.io.console.Print (ShapeAt ⟨offset: 4, model: text[·]⟩) = 5
⎕ std.io.console.Print (Escape 6) = 17
⎕ std.io.console.Print (Many 3) = 270
⎕ Run 21
⎕ Run 1152921504606846975
`)
	plan := verifyCells(t, program.String(), 13)
	requireText(t, plan, "Reuse  elided closure calls=2", "Two  elided closure calls=2",
		"Cell  elided closure calls=1", "Shape  elided closure calls=1", "ShapeAt  elided closure calls=1",
		"Shape  proved form arguments=1", "ShapeAt  structural form guards=1")
	excludeText(t, plan, "Through  elided closure calls=", "Across  elided closure calls=", "Many  elided closure calls=")
	compareFaults(t, `Guard item ←
    offset ← item.offset
    Constant n∷ℤ ← offset
    Constant item.bad
Form item ←
    offset ← item.offset
    Constant ∷shape ← offset
    Constant item.bad
Compute item ←
    offset ← item.offset
    Constant x ← offset
    Constant item.bad[17]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    i ← env.argv[0]
    item ← ⟨offset: 4, bad: std.text.Utf8 i⟩
    i ≡ "0" : ⎕ std.io.console.Print Guard item
    i ≡ "1" : ⎕ std.io.console.Print Form item
    ⎕ std.io.console.Print Compute item
`, 3, "program.hap")
}

func testCapturedData(t *testing.T) {
	plan := verifyCells(t, `schema ← ⟨id: ℤ, label: text⟩
Kind ∷shape ← (⍰ shape).kind
∷shape Width extra ← extra + ≢ ⍙ shape
Check x ←
    ((Kind schema) ≡ "record") ∧ (schema Width x) = 2 + x
Make row ←
    data ← row.data
    textValue ← row.label
    suffix ← row.suffix
    Read i ← ⟨view: i ↓ data, label: (textValue , suffix)⟩
    ⟨read: Read⟩
Use state ←
    Read ← state.read
    Read state.start
⎕ Later state ←
    Read ← state.read
    first ← Read 0
    _ ← ⎕ std.io.console.Print first ≡ state.expected
    ⟨bytes: first.view, total: state.n + 1⟩
⎕ Run n ←
    client ← Make ⟨data: b"xyz", label: "λ", suffix: "🙂"⟩
    other ← Make ⟨data: b"", label: "", suffix: ""⟩
    _ ← ⎕ std.io.console.Print (Use other ∪ ⟨start: 0⟩) ≡ ⟨view: b"", label: ""⟩
    _ ← ⎕ std.io.console.Print (Use client ∪ ⟨start: 1⟩) ≡ ⟨view: b"yz", label: "λ🙂"⟩
    expected ← ⟨view: b"xyz", label: "λ🙂"⟩
    reply ← ⎕ Later client ∪ ⟨expected: expected, n: n⟩
    ⎕ std.io.console.Print reply ≡ ⟨bytes: b"xyz", total: 1152921504606846976⟩
⎕ std.io.console.Print Check 9
⎕ Run 1152921504606846975
⎕ std.io.console.Print (Use (Make ⟨data: (b"xy")@[sample], label: "x", suffix: "y"⟩) ∪ ⟨start: 1⟩) ≡ ⟨view: (b"y")@[sample], label: "xy"⟩
`, 6)
	requireText(t, plan, "Check  guarded parameter calls=2", "Read  native temporary values")
	compareFaults(t, `Kind ∷shape ← (⍰ shape).kind
∷shape Width x ← x + ≢ ⍙ shape
Check row ←
    row.i ≡ "0" : Kind row.concrete
    row.concrete Width 1
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print Check ⟨i: env.argv[0], concrete: ⟨id: 1⟩⟩
    0
`, 2, "")
}

func testValueCaptures(t *testing.T) {
	plan := verifyCells(t, `Apply data ←
    names ← ⍙ data.defaults
    keys ← data.keys
    values ← data.values
    n ← ≢ names
    Next out ←
        i ← ≢ ⍙ out
        i = n : out
        key ← names[i]
        chosen ← ⍸ keys = key
        Next out ∪ ⟨(key): values[chosen]⟩
    Next ⟨⟩
Scale config ←
    offset ← config.offset
    a Compute b ← a × b + offset
    config.x Compute config.y
Sum n ←
    Count i ←
        i ≥ n : i
        Count i + 1
    Count 0
Save x ←
    Add y ← x + y
    ⟨f: Add⟩
Run op ←
    F ← op.f
    F 17
Kind x ← x ≡ text[·]
⎕ std.io.console.Print (Apply ⟨defaults: ⟨a: 1, b: 2⟩, keys: "b"‿"a"‿"b", values: "✓"‿"λ"‿"π"⟩) ≡ ⟨a: ["λ"], b: "✓"‿"π"⟩
⎕ std.io.console.Print (Apply ⟨defaults: ⟨a: 1, b: 2⟩, keys: ["b"], values: ["x"]⟩) ≡ ⟨a: 0 ↑ [""], b: ["x"]⟩
⎕ std.io.console.Print (Scale ⟨x: 2, y: 7, offset: 3⟩) ≡ 20
⎕ std.io.console.Print (Sum 0) ≡ 0
⎕ std.io.console.Print (Sum 32) ≡ 32
⎕ std.io.console.Print (Sum 250) ≡ 250
⎕ std.io.console.Print (Run Save 41) ≡ 58
⎕ std.io.console.Print (Kind text[·]) ≡ true
⎕ std.io.console.Print (Kind text[2]) ≡ false
⎕ std.io.console.Print (Kind text[row:·]) ≡ false
`, 10)
	requireText(t, plan, "Apply  native temporary values", "Next  native temporary values", "Scale  native temporary values", "Sum  native temporary values")
}

func testPackedClosures(t *testing.T) {
	var body strings.Builder
	body.WriteString(`Compose base ←
    offset ← base - 2
    Add n ← offset + n
    a Join b ← (a + base) - b
    Both n ← (Add n) Join offset
    Both 7
Choose base ←
    Pick true ← base
    Pick false ← base - 1
    Pick false
⎕ std.io.console.Print (Compose 40) ≡ 47
⎕ std.io.console.Print (Compose ¯8) ≡ ¯1
⎕ std.io.console.Print (Compose 1152921504606846975) ≡ 1152921504606846982
⎕ std.io.console.Print (Choose 7) ≡ 6
`)
	for _, width := range []int{1, 2, 8, 31, 32, 33} {
		fmt.Fprintf(&body, "Width%d base ←\n", width)
		for i := 1; i <= width; i++ {
			fmt.Fprintf(&body, "    item%d ← base + %d\n", i, i)
		}
		// Subtraction in a fixed order catches swapped capture slots.
		body.WriteString("    Total seed ← seed")
		expected := 0
		for i := width; i > 0; i-- {
			expected = 3 + i - expected
		}
		for i := 1; i <= width; i++ {
			fmt.Fprintf(&body, " - item%d", i)
		}
		fmt.Fprintf(&body, "\n    Total 100\n⎕ std.io.console.Print (Width%d 3) ≡ %d\n", width, 100-expected)
	}
	plan := verifyCells(t, body.String(), 10)
	requireText(t, plan, "Compose  packed closure environments=3", "Width1  elided closure calls=1", "Width32  packed closure environments=1")
	if strings.Contains(plan, "Width33  packed closure environments=") {
		t.Fatal("selected a closure outside the compact width limit")
	}
}

func testValueEnvironments(t *testing.T) {
	// The returned verb outlives the equation and is then captured again.
	// Keep references into two independent environments alive together.
	var body strings.Builder
	body.WriteString(`Package base ←
    Add n ← base + n
    a Combine b ← (Add a) - b
    Select true ← Add 1
    Select false ← Add 3
    Return item ← ⟨step: Add, combine: Combine, pick: Select, value: Add item⟩
    Return 8
Apply state ←
    F ← state.step
    G ← state.combine
    H ← state.pick
    Invoke n ← ⟨a: F n, b: n G 1, c: H true, d: H false⟩
    Invoke state.value
left ← Package 3
right ← Package 27
⎕ std.io.console.Print (Apply right) ≡ ⟨a: 62, b: 61, c: 28, d: 30⟩
⎕ std.io.console.Print (Apply left) ≡ ⟨a: 14, b: 13, c: 4, d: 6⟩
⎕ std.io.console.Print (Apply Package 1152921504606846975).b ≡ 2305843009213693957
Wide seed ←
`)
	for i := 1; i <= 24; i++ {
		fmt.Fprintf(&body, "    item%d ← seed + %d\n", i, i)
	}
	body.WriteString("    Total n ← n")
	for i := 1; i <= 24; i++ {
		fmt.Fprintf(&body, " + item%d", i)
	}
	body.WriteString(`
    ⟨sum: Total⟩
Use config ←
    Sum ← config.sum
    Sum 9
⎕ std.io.console.Print (Use Wide 2) ≡ 357
⎕ std.io.console.Print (Use Wide ¯1) ≡ 285
`)
	plan := verifyCells(t, body.String(), 5)
	// All 24 additions have register guards. The fast path keeps the
	// environment pointer and reloads the scratch base only on a miss.
	requireText(t, plan, "Return  native temporary values", "Invoke  native temporary values", "Total  native temporary values",
		"Total  direct environment reads=24 kept registers=1", "Total  guarded primitive pairs=24")
}

func testValueDirect(t *testing.T) {
	plan := verifyCells(t, `Increment n ← n + 1
AddPair pair ← (Increment pair.a) + Increment pair.b
Apply config ←
    AddBase n ← config.base + Increment n
    AddBase config.delta
Limit true ← 1
Limit false ← 5
Both pair ← (Limit pair.flag) + AddPair pair
Run method ←
    Call ← method.step
    Call ⟨a: 8, b: 4, flag: false⟩
⎕ std.io.console.Print (AddPair ⟨a: 2, b: 4⟩) ≡ 8
⎕ std.io.console.Print (AddPair ⟨a: 2, b: 1152921504606846975⟩) ≡ 1152921504606846979
⎕ std.io.console.Print (Apply ⟨base: 10, delta: 3⟩) ≡ 14
⎕ std.io.console.Print (Apply ⟨base: 8, delta: 6⟩) ≡ 15
⎕ std.io.console.Print (Run ⟨step: Both⟩) ≡ 19
⎕ std.io.console.Print (Run ⟨step: AddPair⟩) ≡ 14
`, 6)
	requireText(t, plan, "AddPair  direct value calls=2", "Apply  direct value calls=1", "AddPair  inlined closed calls=2")
}

func testWrapperCalls(t *testing.T) {
	// The guarded child exceeds the inline budget. Its small parent
	// can be expanded but must keep lifting, guard order and call depth.
	const verbs = `offset ← 10
Large n∷ℤ ←
    n = 0 : offset
    n = 1 : 11
    n = 2 : 12
    n = 3 : 13
    n = 4 : 14
    n = 5 : 15
    n = 6 : 16
    n = 7 : ↯ "child rejected value"
    n + offset
bias ← 1
Pass value ←
    value ≡ ⟨⟩ : 0
    bias + Large value
Pair row ← (Pass row.a) + Pass row.b
Descend row ←
    row.n = 0 : Pass row.value
    1 + Descend ⟨n: row.n - 1, value: row.value⟩
⎕ Save v ←
    _ ← ⎕ std.io.console.Print true
    Pass v
`
	plan := verifyCells(t, verbs+`⎕ Check value ←
    result ← ⎕ Save value
    ⎕ std.io.console.Print result ≡ 1152921504606846986
⎕ std.io.console.Print (Pair ⟨a: ⟨⟩, b: 4⟩) ≡ 15
⎕ std.io.console.Print (Pair ⟨a: 5, b: 9⟩) ≡ 36
⎕ std.io.console.Print (Pair ⟨a: (0‿4)@[key], b: 3⟩) ≡ (25‿29)@[key]
⎕ std.io.console.Print (Pair ⟨a: [0‿2 ⋄ 1‿3], b: ⟨⟩⟩) ≡ [11‿13 ⋄ 12‿14]
⎕ std.io.console.Print (Descend ⟨n: 180, value: 3⟩) ≡ 194
⎕ Check 1152921504606846975
`, 7)
	requireText(t, plan, "Pair  calls inside expansions=2", "Pair  direct machine calls=2",
		"Descend  calls inside expansions=1", "Save  calls inside expansions=1")
	app := source(t, verbs+`⎕ Main env ⇐
    ix ← env.argv[0]
    ix ≡ "2" : ⎕ std.io.console.Print Descend ⟨n: 210, value: 3⟩
    ix ≡ "0" : ⎕ Save 7
    value ← ⎕ Save ix
    ⎕ std.io.console.Print value
`)
	cases := []struct{ fragment, stdout string }{
		{"child rejected value", "true\n"},
		{"program.hap", "true\n"},
		{"native call depth", ""},
	}
	diagnostics := make([]string, len(cases))
	for i, mode := range bothModes {
		bin := filepath.Join(t.TempDir(), "wrapper.exe")
		run(t, append([]string{"build", app, "--grant", "argv", "-o", bin}, mode...)...)
		for j, sample := range cases {
			out := command{failure: true}.execute(t, bin, fmt.Sprint(j))
			got := strings.ReplaceAll(string(out.stdout), "\r\n", "\n")
			if got != sample.stdout || !strings.Contains(string(out.stderr), sample.fragment) {
				t.Fatalf("case %d stdout %q stderr %q", j, got, out.stderr)
			}
			if i > 0 && diagnostics[j] != string(out.stderr) {
				t.Fatalf("case %d diagnostics changed\n%s\n%s", j, diagnostics[j], out.stderr)
			}
			diagnostics[j] = string(out.stderr)
		}
	}
}

func testMachineCalls(t *testing.T) {
	// The branchy leaf stays outside the expansion budget. Shift depends
	// on a captured value and another equation. Local has a fresh binding
	// at each evaluation. The failing child must consume no extra writes.
	plan := verifyCells(t, `Large n ←
    n = 0 : 20
    n = 1 : 21
    n = 2 : 22
    n = 3 : 23
    n = 4 : 24
    n = 5 : 25
    n = 6 : 26
    n = 7 : 27
    n + 20
Scalar n ← 1 + Large n
base ← 9
left Shift right ← base + left + Large right
Offsets d ← (d.x Shift d.y) - d.y Shift d.x
Work d ← (d.x Shift d.y) + 2 Shift d.z
Make row ←
    Local n ← row.base Shift n
    Local row.x
Record d ←
    word ← d.x , d.y
    ⟨words: word, size: ≢ std.text.Utf8 word⟩
Store d ←
    a ← Record d
    ⟨first: a.words, second: Record ⟨x: a.words, y: d.x⟩⟩
Loop d ←
    d.n = 0 : d.x
    Loop ⟨x: Scalar d.x, n: d.n - 1⟩
⎕ Finish x ←
    _ ← ⎕ std.io.console.Print x = x
    (x - 1) Shift x + 1
⎕ Check x ←
    y ← ⎕ Finish x
    ⎕ std.io.console.Print y = 29 + 2 × x
⎕ std.io.console.Print (Scalar 3) ≡ 24
⎕ std.io.console.Print (Scalar 40) ≡ 61
⎕ std.io.console.Print (Offsets ⟨x: 7, y: 17⟩) ≡ 0
⎕ std.io.console.Print (Work ⟨x: 10, y: 4, z: 8⟩) ≡ 82
⎕ std.io.console.Print (Make ⟨x: 12, base: 4⟩) ≡ 45
⎕ std.io.console.Print (Make ⟨x: 12, base: ¯9⟩) ≡ 32
⎕ std.io.console.Print (Store ⟨x: "a", y: "bc"⟩) ≡ ⟨first: "abc", second: ⟨words: "abca", size: 4⟩⟩
⎕ std.io.console.Print (Loop ⟨x: 8, n: 9⟩) ≡ 197
⎕ Check 4
⎕ Check 1152921504606846974
`, 12)
	requireText(t, plan, "Scalar  direct machine calls=1", "Work  direct machine calls=2", "Make  direct machine calls=1", "Finish  direct machine calls=1", "Loop  direct machine calls=1")
	compareFaults(t, `offset ← 1
Length s ← ≢ s
Read x ← x.data[offset + Length x.prefix]
⎕ Run x ←
    _ ← ⎕ std.io.console.Print "entered"
    Read x
⎕ Main env ⇐
    n ← ⎕ Run ⟨data: b"x", prefix: env.argv[0]⟩
    ⎕ std.io.console.Print n
`, 2, "program.hap")
}

func testRepeatedBindings(t *testing.T) {
	plan := verifyCells(t, `base ← 7
Plus x ← x + base
Offset x∷ℤ ← x + base
a Scale b ← (a × b) + base
Wide word∷text ← base + ≢ ⊤ word
Clamp x ←
    x < 0 : base
    x + base
Twice r ← (Plus r.x) + Plus r.y
Triple r ← (Plus r.z) + (Plus r.x) + Plus r.y
Pairs r ← (r.x Scale 2) + r.y Scale 3
Typed r ← ⟨a: Offset r.x, b: Offset r.y⟩
Lengths r ← (Wide r.x) + Wide r.y
Branches r ← (Clamp r.x) + Clamp r.y
Different r ← (Plus r.x) + Offset r.y
Make bias ←
    Add n ← bias + n
    Both r ← (Add r.x) + Add r.y
    ⟨run: Both⟩
Use spec ←
    Call ← spec.op.run
    Call spec.input
⎕ Save r ←
    first ← Plus r.x
    _ ← ⎕ std.io.console.Print first ≡ 8
    first + Plus r.y
⎕ Run r ←
    reply ← ⎕ Save r
    ⎕ std.io.console.Print reply ≡ 19
⎕ std.io.console.Print 19 ≡ Twice ⟨x: 1, y: 4⟩
⎕ std.io.console.Print 30 ≡ Triple ⟨x: 1, y: 4, z: 4⟩
⎕ std.io.console.Print 28 ≡ Pairs ⟨x: 1, y: 4⟩
⎕ std.io.console.Print ⟨a: 8, b: 11⟩ ≡ Typed ⟨x: 1, y: 4⟩
⎕ std.io.console.Print ⟨a: 8, b: 8‿10⟩ ≡ Typed ⟨x: 1, y: 1‿3⟩
⎕ std.io.console.Print ⟨a: 8, b: 1152921504606846976⟩ ≡ Typed ⟨x: 1, y: 1152921504606846969⟩
⎕ std.io.console.Print 17 ≡ Lengths ⟨x: "a", y: "bc"⟩
⎕ std.io.console.Print 15 ≡ Branches ⟨x: 1, y: ¯1⟩
⎕ std.io.console.Print 18 ≡ Branches ⟨x: ¯1, y: 4⟩
⎕ std.io.console.Print 19 ≡ Different ⟨x: 1, y: 4⟩
⎕ std.io.console.Print 25 ≡ Use ⟨op: Make 10, input: ⟨x: 1, y: 4⟩⟩
⎕ std.io.console.Print ¯15 ≡ Use ⟨op: Make ¯10, input: ⟨x: 1, y: 4⟩⟩
⎕ Run ⟨x: 1, y: 4⟩
`, 14)
	for _, name := range []string{"Twice", "Pairs", "Typed", "Lengths", "Branches", "Both"} {
		requireText(t, plan, name+"  reused inline environments=1", name+"  inline frame operations=2", name+"  reused depth checks=1")
	}
	requireText(t, plan, "Triple  reused inline environments=2", "Triple  inline frame operations=3", "Triple  reused depth checks=2", "Different  reused depth checks=1")
	excludeText(t, plan, "Save  reused inline environments=", "Different  reused inline environments=", "Save  reused depth checks=")
	compareFaults(t, `base ← 7
Offset x∷ℤ ← x + base
Wide word∷text ← base + ≢ ⊤ word
Typed r ← ⟨a: Offset r.x, b: Offset r.y⟩
Lengths r ← (Wide r.x) + Wide r.y
⎕ Apply r ←
    _ ← ⎕ std.io.console.Print "entered"
    r.kind ≡ "0" : Typed ⟨x: 1, y: r.wrong⟩
    r.kind ≡ "1" : Typed ⟨x: r.wrong, y: 1⟩
    Lengths ⟨x: r.wrong, y: 1⟩
⎕ Main env ⇐
    reply ← ⎕ Apply ⟨kind: env.argv[0], wrong: "bad"⟩
    ⎕ std.io.console.Print reply
`, 3, "program.hap")
}

func testBoundLeaves(t *testing.T) {
	plan := verifyCells(t, `zero ← 0
step ← 7
limit ← 30
Bump n ←
    n < zero : step
    n ≥ limit : limit
    n + step
Levels row ← ⟨left: Bump row.low, right: Bump row.high⟩
origin Shift data ←
    a Adjust b ← (b - a) + origin
    2 Adjust data
spread Pair row ←
    anchor ← row.left
    Move x ←
        x = anchor : spread
        x + spread
    ⟨left: Move anchor, right: Move row.right⟩
Make delta ←
    factor Apply input ← delta + (factor × input)
    Scale row ← row.factor Apply row.input
    ⟨run: Scale⟩
CheckBoth row ←
    First ← row.first.run
    Second ← row.second.run
    data ← ⟨factor: 3, input: 5⟩
    ((First data) = 17) ∧ ((Second data) = 10) ∧ (First data) = 17
⎕ Save data ←
    first ← Bump data.left
    _ ← ⎕ std.io.console.Print first = 8
    second ← Bump data.right
    first + second
⎕ Check n ←
    result ← ⎕ Save ⟨left: 1, right: n⟩
    ⎕ std.io.console.Print result = 8 + Bump n
⎕ std.io.console.Print (Levels ⟨low: ¯1, high: 40⟩) ≡ ⟨left: 7, right: 30⟩
⎕ std.io.console.Print (Levels ⟨low: 0, high: 15⟩) ≡ ⟨left: 7, right: 22⟩
⎕ std.io.console.Print (5 Shift 7) ≡ 10
⎕ std.io.console.Print (¯3 Shift 7) ≡ 2
⎕ std.io.console.Print (3 Pair ⟨left: 5, right: 6⟩) ≡ ⟨left: 3, right: 9⟩
⎕ std.io.console.Print (8 Pair ⟨left: 3, right: 3⟩) ≡ ⟨left: 8, right: 8⟩
⎕ std.io.console.Print (1152921504606846975 Shift 3) ≡ 1152921504606846976
⎕ std.io.console.Print CheckBoth ⟨first: Make 2, second: Make ¯5⟩
⎕ Check 4
⎕ Check 1152921504606846977
`, 12)
	requireText(t, plan, "Levels  inlined captured calls=2", "Save  inlined captured calls=2", "Shift  inlined captured calls=1", "Pair  inlined captured calls=2",
		"Scale  inlined captured calls=1", "Scale  inline frame operations=1", "Levels  inline frame operations=2")
}

func testInlineLeaves(t *testing.T) {
	// Scalar facts can now cross an equation boundary. Check argument
	// order, reuse across two expansions and recovery into the original
	// caller when the result no longer fits a temporary word.
	plan := verifyCells(t, `Count xs ← ≢ xs
a Offset b ← a - b
Sizes row ← (Count row.left) Offset Count row.right
Quantity entry ← entry.amount
Twice entry ← (Quantity entry) + Quantity entry
First xs ← xs[0]
Maybe xs ←
    0 = Count xs : 42
    First xs
Describe n ← ⟨step: n + 1, n: n, other: 2 × n⟩
Parts n ←
    d ← Describe n
    ⟨s: d.step, p: d.other, q: d.n⟩
⎕ After n ←
    before ← Quantity ⟨amount: n⟩
    _ ← ⎕ std.io.console.Print before = n
    next ← before Offset ¯1
    next
⎕ Check n ←
    value ← ⎕ After n
    ⎕ std.io.console.Print value = n + 1
⎕ std.io.console.Print (Sizes ⟨left: 1‿2, right: 3‿4‿5⟩) ≡ ¯1
⎕ std.io.console.Print (Sizes ⟨left: 2‿3‿4, right: []⟩) ≡ 3
⎕ std.io.console.Print (Twice ⟨amount: 2‿3⟩) ≡ 4‿6
⎕ std.io.console.Print (Twice ⟨amount: 1152921504606846975⟩) ≡ 2305843009213693950
⎕ std.io.console.Print (Maybe []) ≡ 42
⎕ std.io.console.Print (Maybe 7‿3) ≡ 7
⎕ std.io.console.Print (Parts 41) ≡ ⟨q: 41, s: 42, p: 82⟩
⎕ Check 4
⎕ Check 1152921504606846975
`, 11)
	requireText(t, plan, "Sizes  inlined closed calls=3", "Sizes  inline frame operations=3", "Sizes  inline scalar operations=",
		"Twice  reused value reads=", "Maybe  inlined closed calls=", "After  inlined closed calls=")
}

func testFormRecovery(t *testing.T) {
	// Overflow the compact integer inside a pure child. The caller
	// can keep its prefix only when the live verb and both descriptor
	// arguments still meet the ordinary selector's requirements.
	plan := verifyCells(t, `∷shape Left n ← n + ≢ ⍙ shape
n Right ∷shape ← n + ≢ ⍙ shape
∷a Both ∷b ← (≢ ⍙ a) + ≢ ⍙ b
∷shape Lift n∷ℤ ← n + ≢ ⍙ shape
Look ∷shape ← (⍰ shape).kind
Apply input ←
    A ← input.first
    B ← input.second
    model ← input.shape
    x ← model A input.n
    y ← input.n B model
    ⟨x: x, y: y, label: Look model⟩
Join spec ←
    F ← spec.fn
    spec.a F spec.b
⎕ Report input ←
    _ ← ⎕ std.io.console.Print true
    Apply input
big ← 1152921504606846975
row ← ⟨id: ℤ, label: text, raw: u8[·]⟩
other ← ⟨address: ⟨x: ℤ, y: ℤ⟩⟩
spec ← ⟨first: Left, second: Right, shape: row, n: big⟩
small ← Apply ⟨first: Left, second: Right, shape: row, n: 9⟩
actual ← ⎕ Report spec
⎕ std.io.console.Print small ≡ ⟨x: 12, y: 12, label: "record"⟩
⎕ std.io.console.Print actual ≡ ⟨x: big + 3, y: big + 3, label: "record"⟩
⎕ std.io.console.Print (Join ⟨fn: Both, a: row, b: other⟩) = 4
⎕ std.io.console.Print (row Lift 3‿4‿5) ≡ 6‿7‿8
`, 5)
	requireText(t, plan, "Apply  native temporary values", "Join  native temporary values")
	compareFaults(t, `∷a First n ← n
n Second ∷b ← n
∷a Pair ∷b ← 7
Name ∷a ← 1
Choose x ←
    x ≡ "form" : ℤ
    ⟨id: x⟩
⎕ Report input ←
    _ ← ⎕ std.io.console.Print "entered"
    model ← Choose input.i
    input.i ≡ "0" : model First 1
    input.i ≡ "1" : 1 Second model
    input.i ≡ "2" : model Pair text
    input.i ≡ "3" : text Pair model
    F ← input.fn
    F model
⎕ Main env ⇐
    reply ← ⎕ Report ⟨i: env.argv[0], fn: Name⟩
    ⎕ std.io.console.Print reply
`, 5, "expected a form argument")
}
