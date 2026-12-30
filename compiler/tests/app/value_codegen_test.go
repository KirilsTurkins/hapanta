package app

import (
	"fmt"
	"strings"
	"testing"
)

func testForwardedValues(t *testing.T) {
	const helpers = `Scale x ← 7 × ≢ x
Minus x ← 13 - x.n
Both x ←
    n ← ≢ x
    ⟨twice: (2 × n), power: (n × n)⟩
Keep x ←
    y ← x.a
    ⟨sum: (1 + y), old: y⟩
Accept x ←
    0 < ≢ x : 1 + x[0]
    0
⎕ Saved item ←
    first ← item.a
    _ ← ⎕ std.io.console.Print "entered"
    ⟨previous: first, total: (1 + item.b)⟩
`
	app := source(t, helpers+`⎕ std.io.console.Print (Scale b"abc") ≡ 21
⎕ std.io.console.Print (Scale b"") ≡ 0
⎕ std.io.console.Print (Minus ⟨n: 9⟩) ≡ 4
⎕ std.io.console.Print (Minus ⟨n: 9‿12⟩) ≡ 4‿1
⎕ std.io.console.Print (Minus ⟨n: ¯1152921504606846976⟩) ≡ 1152921504606846989
⎕ std.io.console.Print (Both b"abcd") ≡ ⟨twice: 8, power: 16⟩
⎕ std.io.console.Print (Keep ⟨a: 8⟩) ≡ ⟨sum: 9, old: 8⟩
⎕ std.io.console.Print (Accept 4‿8) ≡ 5
⎕ std.io.console.Print (Accept ⍳ 0) ≡ 0
reply ← ⎕ Saved ⟨a: "old", b: 1152921504606846975⟩
⎕ std.io.console.Print reply ≡ ⟨previous: "old", total: 1152921504606846976⟩
`)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Scale  forwarded across elided steps=", "Minus  forwarded across elided steps=")
	want := strings.Fields(strings.Repeat("true ", 9) + "entered true")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	compareFaults(t, helpers+`⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Minus ⟨n: "text"⟩
`, 1, "program.hap")
}

func testValueRegisters(t *testing.T) {
	// Reuse both operands across cold paths and nested calls. The
	// continuation needs the old left and right arguments as well as a
	// computed result when the last addition leaves the compact range.
	plan := verifyCells(t, `Shift x ←
    x < 0 : x - 1
    x + 1
Mix row ←
    s ← row.seed
    n ← ≢ row.items
    a ← n + s
    b ← a + s
    c ← a + b
    u ← c - a
    d ← Shift u
    e ← Shift b
    answer ← c + d - e
    ⟨sum: answer, large: a < b⟩
n Spin data ←
    n = 0 : data.total
    next ← data.total + n
    p ← ⟨total: next, word: data.word⟩
    (n - 1) Spin p
⎕ row Finish state ←
    left ← Mix row
    count ← state.limit Spin ⟨total: state.initial, word: "next"⟩
    _ ← ⎕ std.io.console.Print count = state.expected
    after ← state.extra + count
    ⟨left: left, total: after, again: (Mix row).sum, count: count⟩
⎕ Check row ←
    r ← ⎕ row Finish ⟨initial: 3, limit: 10, expected: 58, extra: 1152921504606846975⟩
    ⎕ std.io.console.Print r ≡ ⟨left: ⟨sum: 33, large: true⟩, total: 1152921504606847033, again: 33, count: 58⟩
⎕ std.io.console.Print (Mix ⟨seed: 9, items: b"xyz"⟩) ≡ ⟨sum: 33, large: true⟩
⎕ std.io.console.Print (Mix ⟨seed: ¯9, items: b"xyz"⟩) ≡ ⟨sum: ¯21, large: false⟩
⎕ std.io.console.Print (Mix ⟨seed: 0, items: 1‿2‿3‿4⟩) ≡ ⟨sum: 8, large: false⟩
⎕ std.io.console.Print (Mix ⟨seed: 1152921504606846975, items: b""⟩) ≡ ⟨sum: 3458764513820540925, large: true⟩
⎕ std.io.console.Print (100 Spin ⟨total: 0, word: "test"⟩) = 5050
⎕ std.io.console.Print (1500 Spin ⟨total: 7, word: "long"⟩) = 1125757
⎕ Check ⟨seed: 9, items: b"xyz"⟩
`, 8)
	requireText(t, plan, "Mix  value register assignments=", "Mix  preserved value registers=", "Finish  request continuations=1")
	compareFaults(t, `Select state ←
    first ← state.n + 1
    second ← state.n + first
    third ← second - first
    index ← second + third + first
    state.data[index]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    _ ← ⎕ std.io.console.Print Select ⟨n: 9, data: env.argv⟩
    0
`, 1, "")
}

func testStorageReturns(t *testing.T) {
	plan := verifyCells(t, `Render word∷text ←
    word ≡ "!" : ⟨⟩
    word ≡ "." : false
    word ≡ "x" : ⟨letter: word⟩
    ⟨label: ("[" , word , "]"), data: ⟨raw: std.text.Utf8 word⟩⟩
Size word∷text ← ≢ std.text.Utf8 "[" , word , "]"
Tail word∷text ← 1 ↓ std.text.Utf8 word
Borrow word∷text ← Tail word
Combined row ←
    a ← Render row.a , ""
    n ← Size row.b , ""
    b ← Render row.b , ""
    ⟨a: a, n: n, b: b⟩
Views row ←
    first ← Borrow row.a , ""
    second ← Borrow row.b , ""
    ⟨first: first, second: second⟩
⎕ Save row ←
    data ← Combined row
    _ ← ⎕ std.io.console.Print data.n ≡ 5
    ⟨first: data.a, next: row.base + 1⟩
⎕ Test row ←
    result ← ⎕ Save row
    ⎕ std.io.console.Print result ≡ ⟨first: ⟨letter: "x"⟩, next: 1152921504606846976⟩
⎕ std.io.console.Print (Combined ⟨a: "!", b: "."⟩) ≡ ⟨a: ⟨⟩, n: 3, b: false⟩
⎕ std.io.console.Print (Combined ⟨a: "x", b: "abc"⟩) ≡ ⟨a: ⟨letter: "x"⟩, n: 5, b: ⟨label: "[abc]", data: ⟨raw: b"abc"⟩⟩⟩
⎕ std.io.console.Print (Combined ⟨a: "abc", b: "x"⟩).a.data.raw ≡ b"abc"
⎕ std.io.console.Print (Combined ⟨a: "abc", b: "zxy"⟩).a.label ≡ "[abc]"
⎕ std.io.console.Print (Views ⟨a: "abcdef", b: "Z01954"⟩) ≡ ⟨first: b"bcdef", second: b"01954"⟩
⎕ Test ⟨a: "x", b: "abc", base: 1152921504606846975⟩
`, 7)
	requireText(t, plan, "Combined  direct machine calls=2", "Combined  direct storage returns=2",
		"Combined  inlined guarded calls=1", "Combined  direct UTF-8 sizes=1", "Views  guarded parameter calls=2",
		"Views  direct machine calls=2", "Borrow  inlined guarded calls=1")
	excludeText(t, plan, "Views  direct storage returns=")

	// Both pooled and fresh answers are tagged descriptors. Allocate a
	// private string before deciding, then keep reading previous results
	// across further allocations, a request and an ordinary selection.
	const ops = `Build item∷text ←
    prefix ← "[" , item , "]"
    prefix ≡ "[a]" : ⟨error: ⟨⟩⟩
    prefix ≡ "[b]" : "literal"
    prefix ≡ "[c]" : 42
    prefix ≡ "[d]" : ⟨message: prefix, value: ⊤ item⟩
    ⟨name: item, nested: ⟨raw: ⊤ prefix⟩⟩
Keep row ←
    a ← Build row.a , ""
    b ← Build row.b , ""
    c ← Build row.c , ""
    ⟨a: a, b: b, c: c⟩
View item∷text ←
    item ≡ "x" : ⟨error: ⟨⟩⟩
    item ≡ "y" : ⟨data: ⊤ item⟩
    1 ↓ ⊤ item
Observe row ←
    v ← View row.a , ""
    m ← View row.b , ""
    ⟨first: v, second: m⟩
⎕ Hold row ←
    r ← Keep row
    _ ← ⎕ std.io.console.Print r.b ≡ ⟨error: ⟨⟩⟩
    r
`
	var cases strings.Builder
	cases.WriteString(ops)
	items := []string{"a", "b", "c", "d", "λ"}
	replies := []string{`⟨error: ⟨⟩⟩`, `"literal"`, "42", `⟨message: "[d]", value: b"d"⟩`, `⟨name: "λ", nested: ⟨raw: b"[λ]"⟩⟩`}
	n := 0
	for i, x := range items {
		for j, y := range items {
			for k, z := range items {
				fmt.Fprintf(&cases, "⎕ std.io.console.Print (Keep ⟨a: %q, b: %q, c: %q⟩) ≡ ⟨a: %s, b: %s, c: %s⟩\n", x, y, z, replies[i], replies[j], replies[k])
				n++
			}
		}
	}
	cases.WriteString(`⎕ std.io.console.Print (Observe ⟨a: "car", b: "y"⟩) ≡ ⟨first: b"ar", second: ⟨data: b"y"⟩⟩
⎕ std.io.console.Print (Observe ⟨a: "x", b: "hat"⟩) ≡ ⟨first: ⟨error: ⟨⟩⟩, second: b"at"⟩
kept ← ⎕ Hold ⟨a: "d", b: "a", c: "c"⟩
⎕ std.io.console.Print kept.a.message ≡ "[d]"
⎕ std.io.console.Print kept.c ≡ 42
`)
	mixed := verifyCellModes(t, cases.String(), n+5, cpuModes)
	requireText(t, mixed, "Keep  mixed record returns=3")
	excludeText(t, mixed, "Observe  mixed record returns=", "Observe  direct storage returns=")
}

func testBranchLeaves(t *testing.T) {
	// All exits of an expanded body feed one value. Two expansions
	// need different labels and an untaken arm must not read its data.
	plan := verifyCells(t, `First xs ←
    0 = ≢ xs : "empty"
    1 = ≢ xs : xs[0]
    xs[1]
a Choose row ←
    a : row.yes
    row.no
Amount n ←
    n < 0 : ↯ "negative amount"
    n + 1
Both row ← ⟨a: First row.left, b: First row.right⟩
Select row ← (row.test Choose row) + row.offset
Increment n ← (Amount n) + 1
⎕ Save row ←
    answer ← First row.old
    _ ← ⎕ std.io.console.Print answer ≡ 9
    next ← First row.new
    answer + next
⎕ Check n ←
    value ← ⎕ Save ⟨old: 2‿9, new: [n]⟩
    ⎕ std.io.console.Print value = 9 + n
⎕ std.io.console.Print (Both ⟨left: [], right: 2‿3⟩) ≡ ⟨a: "empty", b: 3⟩
⎕ std.io.console.Print (Both ⟨left: [false], right: []⟩) ≡ ⟨a: false, b: "empty"⟩
⎕ std.io.console.Print (Both ⟨left: 0‿1, right: [4]⟩) ≡ ⟨a: 1, b: 4⟩
⎕ std.io.console.Print (Select ⟨test: true, yes: 2, offset: 7⟩) ≡ 9
⎕ std.io.console.Print (Select ⟨test: false, no: 3‿5, offset: 1⟩) ≡ 4‿6
⎕ std.io.console.Print (Increment 2) ≡ 4
⎕ std.io.console.Print (Increment 1152921504606846975) ≡ 1152921504606846977
⎕ Check 1
⎕ Check 1152921504606846975
`, 11)
	requireText(t, plan, "Both  inlined branching calls=2", "Select  inlined branching calls=1", "Save  inlined branching calls=2")
	compareFaults(t, `Amount n ←
    n < 0 : ↯ "negative amount"
    n + 1
⎕ Save n ←
    _ ← ⎕ std.io.console.Print "entered"
    Amount n
⎕ Main env ⇐
    reply ← ⎕ Save ¯1
    ⎕ std.io.console.Print reply
`, 1, "negative amount")
}

func testGuardedReads(t *testing.T) {
	// Strings and records can carry a nonzero byte or field count and
	// are still scalars. A matrix contributes only its leading extent.
	plan := verifyCells(t, `Measure x ← ≢ x
Open x ← ≢ ⊃ x
Count x ← ≢ ⍙ x
Blank x ←
    0 = ≢ x : "empty"
    "some"
Filled x ←
    0 ≠ ≢ x : "some"
    "empty"
Inspect s ←
    data ← ⊤ s
    mask ← data > 97u8
    n ← ≢ data
    bundle ← ⟨plain: Measure data, flags: Measure mask, positions: Measure ⍸ mask, boxed: Open ⊂ data⟩
    (4 = Count bundle) ∧ (n = bundle.plain) ∧ (n = bundle.flags) ∧ (n = bundle.boxed) ∧ bundle.positions = ≢ ⍸ mask
⎕ std.io.console.Print Inspect ""
⎕ std.io.console.Print Inspect "az"
⎕ std.io.console.Print Inspect "éλ"
⎕ std.io.console.Print (Measure b"") ≡ 0
⎕ std.io.console.Print (Measure 0) ≡ 1
⎕ std.io.console.Print (Measure "") ≡ 1
⎕ std.io.console.Print (Measure "apples") ≡ 1
⎕ std.io.console.Print (Measure ⟨u: 1, v: 2⟩) ≡ 1
⎕ std.io.console.Print (Measure [1‿2‿3 ⋄ 4‿5‿6]) ≡ 2
⎕ std.io.console.Print (Open ⊂ b"abc") ≡ 3
⎕ std.io.console.Print (Open ⊂ false) ≡ 1
⎕ std.io.console.Print (Count ⟨⟩) ≡ 0
⎕ std.io.console.Print (Blank b"") ≡ "empty"
⎕ std.io.console.Print (Blank "") ≡ "some"
⎕ std.io.console.Print (Filled b"X") ≡ "some"
⎕ std.io.console.Print (Filled 0 ↑ b"X") ≡ "empty"
`, 16)
	requireText(t, plan, "Measure  guarded value reads=", "Open  guarded value reads=", "Blank  guarded value reads=", "Count  guarded value reads=")
}

func testUTF8Size(t *testing.T) {
	plan := verifyCells(t, `Width word ← ≢ std.text.Utf8 word
Both word ←
    bytes ← std.text.Utf8 word
    ⟨size: ≢ bytes, data: bytes⟩
Next n ← 1 + (n ∷ ℤ)
Increment n ← 1i64 + (n ∷ i64)
Byte n ← (n ∷ u8) = 65u8
⎕ Save word ←
    size ← Width word
    _ ← ⎕ std.io.console.Print size = 4
    (Next 1152921504606846975) + size
⎕ Check word ←
    n ← ⎕ Save word
    ⎕ std.io.console.Print n = 1152921504606846980
⎕ std.io.console.Print (Width "") ≡ 0
⎕ std.io.console.Print (Width "πλ") ≡ 4
⎕ std.io.console.Print (Width "😀Z") ≡ 5
⎕ std.io.console.Print (Width text ⊥ 97u8‿0u8‿98u8) ≡ 3
⎕ std.io.console.Print (Both "α") ≡ ⟨data: 206u8‿177u8, size: 2⟩
⎕ std.io.console.Print (Next 7) ≡ 8
⎕ std.io.console.Print (Increment 1152921504606846975i64) ≡ 1152921504606846976i64
⎕ std.io.console.Print Byte 65u8
⎕ Check "🦊"
`, 10)
	requireText(t, plan, "Width  direct UTF-8 sizes=1")
	if strings.Contains(plan, "Both  direct UTF-8 sizes=") {
		t.Fatal("discarded live byte sequence")
	}
	compareFaults(t, `Width word ← ≢ std.text.Utf8 word
Number x ← 1 + (x ∷ ℤ)
Run word ←
    word ≡ "0" : Width 1
    word ≡ "1" : Width ["x"]
    word ≡ "2" : Number 5i64
    Number "42"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "begin"
    ⎕ std.io.console.Print Run env.argv[0]
`, 4, "expected ")
}

func testValueSlots(t *testing.T) {
	// Twelve independent values straddle two requests. Adding one to
	// the largest compact integer must resume with all twelve intact.
	var body strings.Builder
	body.WriteString(`⎕ Emit value ←
    _ ← ⎕ std.io.console.Print true
    value
⎕ Collect sample ←
`)
	var names []string
	for i := 1; i <= 12; i++ {
		name := fmt.Sprintf("p%d", i)
		names = append(names, name)
		fmt.Fprintf(&body, "    %s ← sample.start + %d\n", name, i)
	}
	fmt.Fprintf(&body, `    first ← ⎕ Emit sample.total
    second ← ⎕ Emit 1
    total ← first + second
    ⟨parts: %s, total: total⟩
⎕ Test n ←
    result ← ⎕ Collect ⟨start: 10, total: n⟩
    ⎕ std.io.console.Print (result.parts ≡ 11 + ⍳ 12) ∧ result.total = n + 1
⎕ Test 18
⎕ Test 1152921504606846975
`, strings.Join(names, "‿"))
	plan := verifyCells(t, body.String(), 6)
	requireText(t, plan, "Collect  request continuations=2", "Collect  native temporary values slots=")
}

func testValueGroups(t *testing.T) {
	// The string and byte paths must preserve leaf order, empty slices
	// and duplicate uses. Sorted metadata must leave field values paired
	// with their original names, even on the first failure.
	plan := verifyCells(t, `Row record ←
    ⟨z: record.last, a: record.first, x: record.last, p: true, μ: record.middle, d: 3⟩
Join record ←
    "<" , record.first , ":" , record.middle , ":" , record.last , ">"
Merge record ←
    (b"[" , record.first) , record.middle , (record.last , b"]")
Twice record ←
    prefix ← b"#" , record.first
    prefix , b"/" , prefix , record.last
Empty bytes ← b"" , bytes , b""
data ← ⟨first: "λ", middle: "", last: "🐚"⟩
raw ← ⟨first: b"ax", middle: b"", last: b"by"⟩
⎕ std.io.console.Print (Row data) ≡ ⟨p: true, z: "🐚", μ: "", a: "λ", x: "🐚", d: 3⟩
⎕ std.io.console.Print (Join data) ≡ "<λ::🐚>"
⎕ std.io.console.Print (Merge raw) ≡ b"[axby]"
⎕ std.io.console.Print (Twice raw) ≡ b"#ax/#axby"
⎕ std.io.console.Print (Empty b"") ≡ b""
large ← b"`+strings.Repeat("z", 40000)+`"
⎕ std.io.console.Print (Empty large) ≡ large
`, 6)
	requireText(t, plan, "Row  grouped constructions=1", "Join  grouped constructions=1", "Merge  grouped constructions=1")
}

func testValueScalars(t *testing.T) {
	plan := verifyCells(t, `Measure data ←
    n ← ≢ data
    n < 2 : 3 - n
    n ≤ 3 : n + 4
    n > 6 : 12 ⌊ n
    n ≥ 5 : 6 ⌈ n
    10 - n
Flags parts ←
    a ← ≢ parts.a
    b ← ≢ parts.b
    (a = b)‿(a ≠ b)‿(a < b)‿(a ≤ b)‿(a > b)‿(a ≥ b)
Truth parts ←
    a ← parts.a ≡ "x"
    b ← parts.b ≡ "y"
    (a ∧ b)‿(a ∨ b)‿(¬ a)‿(a ≡ b)‿(a ≢ b)
Large data ← 1152921504606846975 + ≢ data
Small data ← ¯1152921504606846976 - ≢ data
Subtract data ← (≢ data) - ¯1152921504606846976
⎕ std.io.console.Print (Measure b"") ≡ 3
⎕ std.io.console.Print (Measure b"a") ≡ 2
⎕ std.io.console.Print (Measure b"ab") ≡ 6
⎕ std.io.console.Print (Measure b"abcd") ≡ 6
⎕ std.io.console.Print (Measure b"abcdef") ≡ 6
⎕ std.io.console.Print (Measure b"abcdefghij") ≡ 10
⎕ std.io.console.Print (Measure b"abcdefghijklmnop") ≡ 12
⎕ std.io.console.Print (Flags ⟨a: b"", b: b"a"⟩) ≡ false‿true‿true‿true‿false‿false
⎕ std.io.console.Print (Flags ⟨a: b"aa", b: b"a"⟩) ≡ false‿true‿false‿false‿true‿true
⎕ std.io.console.Print (Flags ⟨a: b"a", b: b"a"⟩) ≡ true‿false‿false‿true‿false‿true
⎕ std.io.console.Print (Truth ⟨a: "x", b: "y"⟩) ≡ true‿true‿false‿true‿false
⎕ std.io.console.Print (Truth ⟨a: "w", b: "z"⟩) ≡ false‿false‿true‿true‿false
⎕ std.io.console.Print (Truth ⟨a: "x", b: "z"⟩) ≡ false‿true‿false‿false‿true
⎕ std.io.console.Print (Large b"x") ≡ 1152921504606846976
⎕ std.io.console.Print (Small b"x") ≡ ¯1152921504606846977
⎕ std.io.console.Print (Subtract b"") ≡ 1152921504606846976
`, 16)
	requireText(t, plan, "Measure  inline scalar operations=", "Large  inline scalar operations=", "Flags  inline scalar operations=")
}

func testValueLiterals(t *testing.T) {
	var body strings.Builder
	const count = 280
	for i := 0; i < count; i++ {
		word := fmt.Sprint(i) + strings.Repeat("x", i%58)
		fmt.Fprintf(&body, "Pick%d input ← ⟨bytes: b%q, text: %q, same: input ≡ %q⟩\n", i, word, word, word)
		fmt.Fprintf(&body, "⎕ std.io.console.Print (Pick%d %q) ≡ ⟨bytes: b%q, text: %q, same: true⟩\n", i, word, word, word)
	}
	body.WriteString(`Literal _ ← ⟨form: text, word: "text", integer: ℤ, glyph: "ℤ", empty: "", bytes: b""⟩
⎕ std.io.console.Print (Literal 0) ≡ ⟨form: text, word: "text", integer: ℤ, glyph: "ℤ", empty: "", bytes: b""⟩
`)
	verifyCells(t, body.String(), count+1)
}

func testLiteralComparison(t *testing.T) {
	// Exercise every comparison width, both operand orders and a
	// mismatch at every position. The right edge is never padded.
	var body strings.Builder
	count := 0
	for n := 0; n <= 17; n++ {
		word := "abcdefghijklmnopqr"[:n]
		fmt.Fprintf(&body, "Same%d x ← x ≡ %q\nOther%d x ← b%q ≢ x\n", n, word, n, word)
		check := func(input string, equal bool) {
			fmt.Fprintf(&body, "⎕ std.io.console.Print (Same%d %q) ≡ %t\n", n, input, equal)
			fmt.Fprintf(&body, "⎕ std.io.console.Print (Other%d std.text.Utf8 %q) ≡ %t\n", n, input, !equal)
			count += 2
		}
		check(word, true)
		check(word+"x", false)
		for j := 0; j < n; j++ {
			check(word[:j]+"x"+word[j+1:], false)
		}
	}
	body.WriteString(`Equal input ← "μ🦊" ≡ input
Match x ← x ≡ 97u8‿0u8‿98u8
⎕ std.io.console.Print Equal "μ🦊"
⎕ std.io.console.Print ¬ Equal "μ🦄"
⎕ std.io.console.Print Match 97u8‿0u8‿98u8
⎕ std.io.console.Print ¬ Match 97u8‿0u8‿99u8
⎕ std.io.console.Print ¬ Same3 b"abc"
⎕ std.io.console.Print Other3 "abc"
⎕ std.io.console.Print ¬ Same1 "a"‿"b"
⎕ std.io.console.Print ¬ Same0 ⟨⟩
`)
	plan := verifyCells(t, body.String(), count+8)
	requireText(t, plan, "Same0  short literal comparisons=1", "Other3  short literal comparisons=1", "Same16  short literal comparisons=1")
	if strings.Contains(plan, "Other17  short literal comparisons=") {
		t.Fatal("comparison over the inline width")
	}
}

func testValueGuards(t *testing.T) {
	plan := verifyCells(t, `Accept true ← ⟨⟩
Inspect x ←
    _ ← Accept x.flag
    Accept x.value > 0
Over true ← ⟨⟩
Over false ← 5
Other x ← Over x
⎕ Emit n ←
    _ ← ⎕ std.io.console.Print n ≡ 8
    n + 4
⎕ Use x ←
    first ← ⎕ Emit x
    _ ← Accept first = 12
    first
⎕ std.io.console.Print (Inspect ⟨flag: true, value: 1⟩) ≡ ⟨⟩
⎕ std.io.console.Print (Other false) ≡ 5
⎕ std.io.console.Print (Other true) ≡ ⟨⟩
checked ← ⎕ Use 8
⎕ std.io.console.Print checked ≡ 12
`, 5)
	requireText(t, plan, "Inspect  inline truth checks=2")
	compareFaults(t, `Accept true ← ⟨⟩
Inspect x ←
    _ ← Accept x ≢ "0"
    Accept x ≡ "2"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Inspect env.argv[0]
`, 2, "program.hap")
}

func testGuardedScalars(t *testing.T) {
	plan := verifyCells(t, `High x ← x > 12
Lower x ← ¯7 ≥ x
Outer x ← (3 > x) ∨ x ≥ 7
Middle x ← (3 ≤ x) ∧ x < 7
Empty x ← x ≡ ⟨⟩
Whole x ← x ≡ 5
Narrow x ← x ≢ 5i64
Right x ← x ≤ 12u8
Left x ← 12u8 ≤ x
Inside x ← ¬ (x < 32u8) ∨ x > 126u8
⎕ Replay x ←
    _ ← ⎕ std.io.console.Print true
    x ≤ 31u8
⎕ std.io.console.Print High 13
⎕ std.io.console.Print ¬ High 12
⎕ std.io.console.Print High 1152921504606846976
⎕ std.io.console.Print (High 12‿13) ≡ false‿true
⎕ std.io.console.Print Lower ¯7
⎕ std.io.console.Print ¬ Lower ¯6
⎕ std.io.console.Print Outer 7
⎕ std.io.console.Print ¬ Outer 6
⎕ std.io.console.Print Middle 4
⎕ std.io.console.Print ¬ Middle 2
⎕ std.io.console.Print Empty ⟨⟩
⎕ std.io.console.Print ¬ Empty 0
⎕ std.io.console.Print Whole 5
⎕ std.io.console.Print ¬ Whole [5]
⎕ std.io.console.Print Narrow 5
⎕ std.io.console.Print ¬ Narrow 5i64
⎕ std.io.console.Print Right 12u8
⎕ std.io.console.Print ¬ Right 250u8
⎕ std.io.console.Print Left 250u8
⎕ std.io.console.Print ¬ Left 11u8
⎕ std.io.console.Print (Left 0u8‿12u8‿255u8) ≡ false‿true‿true
⎕ std.io.console.Print (Inside 31u8‿32u8‿127u8) ≡ false‿true‿false
⎕ std.io.console.Print Inside 123u8
flags ← ⎕ Replay 30u8‿32u8
⎕ std.io.console.Print flags ≡ true‿false
`, 25)
	for _, n := range []string{"High", "Lower", "Outer", "Middle", "Empty", "Whole", "Right", "Left", "Inside", "Replay"} {
		requireText(t, plan, n+"  guarded scalar operations=")
	}
}

func testWordArithmetic(t *testing.T) {
	// A scalar guard applies only to the successful branch. A vector
	// must keep its shape even when a subsequent operation uses a literal.
	plan := verifyCells(t, `Increment x ← x + 7
Difference x ← 10 - x
Scale x ← x × ¯3
Clip x ← (x ⌊ 7) ⌈ ¯4
Width x ← (≢ x) × ¯12
Boundary x ← (≢ x) × 576460752303423488
Reverse x ← ¯1 × x
Adjust x ← (20 - x) + 1
Times x ← 3i64 × x
Double x ← x × 2u8
Distance x ← 250u8 - x
state∷u8 Peak c∷u8 ←
    c < state : state
    c
n∷i64 Sum c∷u8 ← n + (i64 std.math.number.Convert c).converted
PeakPlus data ← (0u8 Peak/ data) + 1u8
Total data ← 5i64 × (0i64 Sum/ data)
Steps data ← (0u8 Peak\ data) + 1u8
⎕ std.io.console.Print (Increment ¯8) ≡ ¯1
⎕ std.io.console.Print (Increment 1152921504606846975) ≡ 1152921504606846982
⎕ std.io.console.Print (Increment 1‿2) ≡ 8‿9
⎕ std.io.console.Print (Difference ¯1152921504606846976) ≡ 1152921504606846986
⎕ std.io.console.Print (Difference 11) ≡ ¯1
⎕ std.io.console.Print (Scale ¯6) ≡ 18
⎕ std.io.console.Print (Scale 7‿¯8) ≡ ¯21‿24
⎕ std.io.console.Print (Clip 10) ≡ 7
⎕ std.io.console.Print (Clip ¯9) ≡ ¯4
⎕ std.io.console.Print (Width b"abc") ≡ ¯36
⎕ std.io.console.Print (Boundary b"ab") ≡ 1152921504606846976
⎕ std.io.console.Print (Reverse ¯1152921504606846976) ≡ 1152921504606846976
⎕ std.io.console.Print (Adjust [30]) ≡ [¯9]
⎕ std.io.console.Print (Adjust 2‿3) ≡ 19‿18
⎕ std.io.console.Print (Times ¯10i64) ≡ ¯30i64
⎕ std.io.console.Print (Times 1152921504606846975i64) ≡ 3458764513820540925i64
⎕ std.io.console.Print (Double 127u8) ≡ 254u8
⎕ std.io.console.Print (Distance 250u8) ≡ 0u8
⎕ std.io.console.Print (PeakPlus 1u8‿254u8‿10u8) ≡ 255u8
⎕ std.io.console.Print (PeakPlus b"") ≡ 1u8
⎕ std.io.console.Print (Total 2u8‿12u8) ≡ 70i64
⎕ std.io.console.Print (Total b"") ≡ 0i64
⎕ std.io.console.Print (Steps 1u8‿4u8‿2u8) ≡ 2u8‿5u8‿5u8
`, 23)
	for _, name := range []string{"Increment", "Difference", "Scale", "Clip", "Reverse", "Adjust", "Times", "Double", "Distance", "Steps"} {
		requireText(t, plan, name+"  guarded arithmetic=")
	}
	for _, name := range []string{"Width", "Boundary", "PeakPlus", "Total"} {
		requireText(t, plan, name+"  inline scalar operations=")
		excludeText(t, plan, name+"  guarded arithmetic=")
	}
	// The effect before a fault must occur exactly once. The original
	// argument and expression position must survive an out-of-range value.
	compareFaults(t, `Double x ← x × 2u8
Distance x ← 3u8 - x
Increment x ← x + 1u8
Triple x ← 3i64 × x
Bad mode ←
    mode ≡ "0" : Double 128u8
    mode ≡ "1" : Distance 4u8
    mode ≡ "2" : Increment 255u8
    Triple 4000000000000000000i64
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}

func testValueMasks(t *testing.T) {
	plan := verifyCells(t, `Accept x ←
    x = 1 : 7
    x < 0 : 8
    9
Marked x ←
    ¬ x ∊ "a"‿"b" : 11
    12
Byte x ←
    (x < 7u8) ∨ x > 40u8 : 13
    14
Match x ← (x > 0) ≡ (x ≥ 1)
Same x ← (x > 0) ≡ true
⎕ std.io.console.Print (Accept 1) ≡ 7
⎕ std.io.console.Print (Accept ¯9) ≡ 8
⎕ std.io.console.Print (Accept 2) ≡ 9
⎕ std.io.console.Print (Marked "x") ≡ 11
⎕ std.io.console.Print (Marked "a") ≡ 12
⎕ std.io.console.Print (Byte 1u8) ≡ 13
⎕ std.io.console.Print (Byte 20u8) ≡ 14
⎕ std.io.console.Print Match 2
⎕ std.io.console.Print Match 2‿¯2
⎕ std.io.console.Print Same 1
⎕ std.io.console.Print ¬ Same [1]
`, 11)
	requireText(t, plan, "Accept  inline mask guards=", "Marked  inline mask guards=")
	// A vector with one element is still a non-scalar. The checked
	// entry must diagnose every vector branch at its original guard.
	compareFaults(t, `Negative x ←
    ¬ x : 1
    0
Member x ←
    x ∊ "a"‿"b" : 1
    0
Lower x ←
    x < 96u8 : 1
    0
One x ←
    x = 1 : 1
    0
Bad mode ←
    mode ≡ "0" : Negative true‿false
    mode ≡ "1" : Negative [true]
    mode ≡ "2" : Member "a"‿"b"
    mode ≡ "3" : Lower b"az"
    One 1‿3
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
}

func testDecisionFlags(t *testing.T) {
	// All ten branch conditions, both directions, negation, and a
	// helper return from a boxed input must agree with the reference.
	var body, checks strings.Builder
	var names []string
	count := 0
	check := func(expr string) {
		fmt.Fprintf(&checks, "⎕ std.io.console.Print %s\n", expr)
		count++
	}
	for i, op := range []string{"=", "≠", "<", "≤", ">", "≥"} {
		for _, suffix := range []string{"", "u8", "i64"} {
			name := fmt.Sprintf("Decide%d", len(names))
			names = append(names, name)
			condition := "x " + op + " 5" + suffix
			invert := i%2 == 1
			if invert {
				condition = "¬ " + condition
			}
			fmt.Fprintf(&body, "%s x ←\n    %s : 7\n    11\n", name, condition)
			for _, x := range []int{2, 5, 8} {
				answer := []bool{x == 5, x != 5, x < 5, x <= 5, x > 5, x >= 5}[i]
				value := 11
				if answer != invert {
					value = 7
				}
				check(fmt.Sprintf("(%s %d%s) ≡ %d", name, x, suffix, value))
			}
		}
	}
	body.WriteString(`Literal x ←
    x ≡ "abcdefghijklm" : 11
    x ≢ "xyz" : 12
    13
Blank x ←
    x ≡ "" : true
    false
Identity x ←
    ¬ x ≡ 5 : 2
    4
Flip x ←
    ¬ ¬ x < 5 : 29
    31
Negative x ←
    0 > x : true
    false
Kept x ←
    decision ← x < 5
    decision : ⟨decision: decision, value: 7⟩
    ⟨decision: decision, value: 11⟩
Tally x ←
    ¬ (≢ x) = 0 : 7
    9
⎕ Read x ←
    answer ← x < 5
    _ ← ⎕ std.io.console.Print answer
    answer : 1
    2
`)
	for _, expr := range []string{
		"(Literal \"abcdefghijklm\") ≡ 11",
		"(Literal \"abcdefghijkln\") ≡ 12",
		"(Literal \"bcdefghijklmn\") ≡ 12",
		"(Literal \"abc\") ≡ 12",
		"(Literal \"xyz\") ≡ 13",
		"(Literal b\"abcdefghijklm\") ≡ 12",
		"Blank \"\"", "¬ Blank \"x\"",
		"(Identity 5) ≡ 4", "(Identity 5u8) ≡ 2", "(Identity \"5\") ≡ 2",
		"(Flip 3) ≡ 29", "(Flip 6) ≡ 31",
		"Negative ¯2", "¬ Negative 0", "¬ Negative 7",
		"(Kept 4) ≡ ⟨decision: true, value: 7⟩",
		"(Kept 9) ≡ ⟨decision: false, value: 11⟩",
		"(Tally b\"\") ≡ 9", "(Tally b\"x\") ≡ 7",
	} {
		check(expr)
	}
	checks.WriteString("seen ← ⎕ Read 2\n")
	count++
	check("seen ≡ 1")
	plan := verifyCells(t, body.String()+checks.String(), count)
	for _, name := range append(names, "Literal", "Blank", "Identity", "Flip", "Negative", "Tally") {
		requireText(t, plan, name+"  direct comparison branches=")
	}
	excludeText(t, plan, "Kept  direct comparison branches=", "Read  direct comparison branches=")
	compareFaults(t, `Small x ←
    x < 5 : 1
    2
Large x ←
    ¬ x ≥ 5 : 1
    2
Byte x ←
    x ≤ 5u8 : 1
    2
Select i ←
    i ≡ "0" : Small [2]
    i ≡ "1" : Large 7‿2
    i ≡ "2" : Byte [9u8]
    Small "wrong"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Select env.argv[0]
`, 4, "program.hap")
}
