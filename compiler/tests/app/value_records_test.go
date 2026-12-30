package app

import (
	"fmt"
	"strings"
	"testing"
)

func testInlineRecords(t *testing.T) {
	plan := verifyCells(t, `Small n ← ⟨μ: n - 1, abcdefg: ⟨n: n⟩⟩
Long n ← ⟨μ: n - 1, abcdefgh: n⟩
Two row ← ⟨z: row.word, a: row.data⟩
Read row ←
    keys ← ⍙ row
    ⟨first: row.(keys[0]), second: row.(keys[1])⟩
Walk row ←
    0 = row.n : row
    Walk ⟨v: row.v + 2, n: row.n - 1⟩
⎕ Save row ←
    held ← Small row.start
    _ ← ⎕ std.io.console.Print held.μ = row.start - 1
    walked ← Walk ⟨n: row.n, v: held.μ⟩
    ⟨held: held, walked: walked⟩
⎕ Check row ←
    result ← ⎕ Save row
    ⎕ std.io.console.Print (result.held ≡ Small row.start) ∧ result.walked ≡ ⟨n: 0, v: (row.start - 1) + 2 × row.n⟩
⎕ std.io.console.Print (Small 7) ≡ ⟨abcdefg: ⟨n: 7⟩, μ: 6⟩
⎕ std.io.console.Print (Long 7) ≡ ⟨abcdefgh: 7, μ: 6⟩
⎕ std.io.console.Print (Read Small 9) ≡ ⟨first: ⟨n: 9⟩, second: 8⟩
⎕ std.io.console.Print (Read Two ⟨word: "λ", data: false⟩) ≡ ⟨first: false, second: "λ"⟩
⎕ std.io.console.Print (Two ⟨word: text, data: ℤ⟩) ≡ ⟨z: text, a: ℤ⟩
⎕ Check ⟨n: 0, start: 17⟩
⎕ Check ⟨n: 1, start: 30⟩
⎕ Check ⟨n: 2047, start: 8⟩
⎕ Check ⟨n: 2048, start: 12⟩
⎕ Check ⟨n: 2049, start: 1⟩
⎕ Check ⟨n: 4097, start: ¯9⟩
`, 17)
	requireText(t, plan, "Small  inline record constructions=2", "Walk  inline record constructions=1",
		"Save  request continuations=1")
	requireText(t, plan, "Long  inline record constructions=1")
}

// Read across a call boundary so projections cannot bypass all the
// constructed rows. Mix a borrowed field, an immediate and computed words.
func testWideRecords(t *testing.T) {
	code := source(t, `Three n ← ⟨z: n + 2, a: n, m: n + 1⟩
Four n ← ⟨δ: n + 3, a: n, b: n + 1, seven77: n + 2⟩
Longer n ← ⟨a: n, b: n + 1, eight888: n + 2, δ: n + 3⟩
Make data ← ⟨word: data.name, a: data.n, b: data.n, z: false⟩
Probe data ←
    hit ← "δ" ⍙ data
    ¬ hit.exists : ⟨⟩
    hit.value
Change n ←
    item ← Four n
    keys ← ⍙ item
    next ← item ∪ ⟨(keys[1]): item.(keys[3])⟩
    ⟨original: item, changed: next⟩
n Next row ←
    n ≡ 0 : row
    (n - 1) Next ⟨a: row.b, b: row.c, c: row.d, d: row.a + 1⟩
Read row ← row.a‿row.b‿row.seven77‿row.δ
Names row ← ⍙ row
Check n ← (Four n) ≡ ((Four n) ∪ ⟨b: n + 1⟩)
⎕ Hold n ←
    item ← Four n
    _ ← ⎕ std.io.console.Print item.b ≡ n + 1
    ⟨answer: item, overflow: n + 4⟩
⎕ Verify n ←
    reply ← ⎕ Hold n
    ⎕ std.io.console.Print reply ≡ ⟨answer: Four n, overflow: 1152921504606846976⟩
⎕ std.io.console.Print (Three 10) ≡ ⟨a: 10, m: 11, z: 12⟩
⎕ std.io.console.Print (Read Four 5) ≡ 5‿6‿7‿8
⎕ std.io.console.Print (Longer 5) ≡ ⟨a: 5, b: 6, eight888: 7, δ: 8⟩
⎕ std.io.console.Print (Make ⟨name: "βeta", n: 9⟩) ≡ ⟨word: "βeta", a: 9, b: 9, z: false⟩
⎕ std.io.console.Print (Probe Four 7) ≡ 10
⎕ std.io.console.Print (Probe Three 2) ≡ ⟨⟩
⎕ std.io.console.Print (Names Four 0) ≡ "a"‿"b"‿"seven77"‿"δ"
⎕ std.io.console.Print (Change 5) ≡ ⟨original: Four 5, changed: ⟨a: 5, b: 8, seven77: 7, δ: 8⟩⟩
⎕ std.io.console.Print Check 5
⎕ std.io.console.Print (1023 Next ⟨a: 0, b: 1, c: 2, d: 3⟩) ≡ ⟨a: 258, b: 256, c: 257, d: 258⟩
⎕ Verify 1152921504606846972
`)
	plan := run(t, "explain", code, "--ir")
	for _, name := range []string{"Three", "Four", "Next", "Make", "Longer"} {
		requireText(t, plan, name+"  inline record constructions=1")
	}
	requireText(t, plan, "Hold  request continuations=1")
	answers := make([]string, 12)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", code}, mode...)...), answers)
	}

	// Exercise both encodings of the base-relative displacement, a
	// spelling that starts after byte 255, and all four input registers.
	var tests strings.Builder
	var required []string
	for _, length := range []int{8, 9, 119, 120, 127, 128, 191, 255} {
		a, b, c := "a"+strings.Repeat("x", length-1), "b"+strings.Repeat("s", 126), "c"+strings.Repeat("g", 130)
		fmt.Fprintf(&tests, "Offsets%d row ← ⟨z: row.q, %s: row.q + 1, %s: row.y, %s: row.x⟩\n", length, c, b, a)
		fmt.Fprintf(&tests, "⎕ std.io.console.Print (Offsets%d ⟨x: 41, y: false, q: ¯7⟩) ≡ ⟨%s: 41, %s: false, %s: ¯6, z: ¯7⟩\n", length, a, b, c)
		required = append(required, fmt.Sprintf("Offsets%d  inline record constructions=1", length))
	}
	requireText(t, verifyCells(t, tests.String(), len(required)), required...)
	compareFaults(t, `Make n ← ⟨a: n, b: true, c: 3, d: "x"⟩
⎕ After x ←
    result ← Make x
    _ ← ⎕ std.io.console.Print result.a
    x ≡ "0" : result.e
    result.abcdefghi
⎕ Main env ⇐
    reply ← ⎕ After env.argv[0]
    ⎕ std.io.console.Print reply
`, 2, "program.hap")
}

func testFieldSpellings(t *testing.T) {
	// At equal lengths, a mismatch can occur anywhere in the first
	// or last machine word. Every earlier miss must continue the scan.
	var appText strings.Builder
	checks := 0
	var required, excluded []string
	for _, n := range []int{7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 20, 23, 24, 25, 30, 31, 32, 33, 127, 128, 191, 255} {
		prefix := strings.Repeat("a", n-1)
		key, other := prefix+"z", prefix+"x"
		fmt.Fprintf(&appText, `Build%[1]d n ← ⟨%[2]s: n + 4, %[3]s: n - 1⟩
Read%[1]d row ← row.%[2]s
Probe%[1]d row ←
    hit ← "%[2]s" ⍙ row
    ⟨seen: hit.exists, result: hit.value⟩
⎕ std.io.console.Print (Read%[1]d Build%[1]d 5) = 9
⎕ std.io.console.Print (Probe%[1]d Build%[1]d 5) ≡ ⟨seen: true, result: 9⟩
⎕ std.io.console.Print (Build%[1]d 6) ≡ ⟨%[3]s: 5, %[2]s: 10⟩
⎕ std.io.console.Print (Probe%[1]d ⟨%[3]s: 10⟩) ≡ ⟨seen: false, result: ⟨⟩⟩
`, n, key, other)
		checks += 4
		required = append(required, fmt.Sprintf("Build%d  inline record constructions=1", n))
		for _, name := range []string{"Read", "Probe"} {
			hint := fmt.Sprintf("%s%d  guarded long field reads=", name, n)
			if n >= 8 && n <= 32 {
				required = append(required, hint+"1")
			} else {
				excluded = append(excluded, hint)
			}
		}
		if n < 8 || n > 32 {
			continue
		}

		// The dynamic key produces a fresh field array at the call site.
		fmt.Fprintf(&appText, `Dynamic%[1]d key ←
    row ← ⟨(key): 17⟩
    Probe%[1]d row
`, n)
		for j := 0; j < n; j++ {
			different := key[:j] + "b" + key[j+1:]
			fmt.Fprintf(&appText, `⎕ std.io.console.Print (Dynamic%d "%s") ≡ ⟨seen: false, result: ⟨⟩⟩
`, n, different)
			checks++
		}
	}
	appText.WriteString(`Letters row ← row.αβγδ + row.αβγδαβγδ
Both n ← ⟨αβγδ: n, αβγδαβγδ: n + 1⟩
Later n ← ⟨a: n + 1, lastVersion: n⟩
⎕ Hold n ←
    saved ← Both n
    _ ← ⎕ std.io.console.Print (Letters saved) = 11
    saved
⎕ Check n ←
    row ← ⎕ Hold n
    ⎕ std.io.console.Print (⍙ row) ≡ "αβγδ"‿"αβγδαβγδ"
⎕ std.io.console.Print (Letters Both 1) = 3
⎕ std.io.console.Print (Later 19) ≡ ⟨lastVersion: 19, a: 20⟩
⎕ Check 5
`)
	app := source(t, appText.String())
	plan := run(t, "explain", app, "--ir")
	answers := make([]string, checks+4)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), answers)
	}
	requireText(t, plan, "Probe16  SSE2 field reads=1", "Read32  SSE2 field reads=1")
	excludeText(t, run(t, "explain", app, "--ir", "--scalar"), "SSE2 field reads=")
	requireText(t, plan, required...)
	excludeText(t, plan, excluded...)
	requireText(t, plan, "Letters  guarded long field reads=2", "Both  inline record constructions=1", "Later  inline record constructions=1", "Hold  request continuations=1")
	compareFaults(t, `Read row ← row.expectedPosition
⎕ Hold row ←
    _ ← ⎕ std.io.console.Print "entered"
    Read row
Choose id ←
    id ≡ "0" : ⟨expectedPositioX: 3⟩
    id ≡ "1" : ⟨axpectedPosition: 2, expectedPositioA: 5, expectedPositioZ: 1⟩
    ⟨short: true⟩
⎕ Main env ⇐
    ⎕ Hold Choose env.argv[0]
`, 3, "program.hap")
}

func testShortKeys(t *testing.T) {
	// Field order changes at each call. Check prefixes at the last
	// short-key byte, UTF-8 byte lengths and equal long prefixes.
	plan := verifyCells(t, `Pick row ←
    seen ← "a" ⍙ row
    more ← "abcdefg" ⍙ row
    absent ← "abcdef" ⍙ row
    no ← "abcdefgz" ⍙ row
    ⟨first: row.a, seventh: row.abcdefg, ok: seen.exists ∧ more.exists, values: seen.value‿more.value, miss: absent.exists ∨ no.exists⟩
Build n ← ⟨abcdefg: n + 1, a: n, abcdefgh: 91, abcdefgi: 92, μ: n, κόσμος: 8⟩
Long row ← row.abcdefgh + row.abcdefgi
Letter row ← row.μ
Check n ←
    row ← Build n
    pair ← Pick row
    (n = Letter row) ∧ (183 = Long row) ∧ pair.ok ∧ (¬ pair.miss) ∧ pair.values ≡ n‿(n + 1)
Dynamic key ←
    item ← ⟨(key): 12⟩
    row ← item ∪ ⟨a: 5⟩
    Pick row
⎕ Save n ←
    row ← Build n
    _ ← ⎕ std.io.console.Print (Long row) = 183
    total ← n + 10
    ⟨row: row, total: total⟩
⎕ Verify n ←
    result ← ⎕ Save n
    ⎕ std.io.console.Print (result.row ≡ Build n) ∧ result.total = n + 10
⎕ std.io.console.Print Check 9
⎕ std.io.console.Print Check ¯7
⎕ std.io.console.Print (Dynamic "abcdefg") ≡ ⟨first: 5, seventh: 12, ok: true, values: 5‿12, miss: false⟩
⎕ std.io.console.Print (Pick ⟨a: 1, aa: 3, ab: 4, abcdefg: 2⟩).seventh = 2
⎕ std.io.console.Print (Letter ⟨μ: 42⟩) = 42
⎕ Verify 1152921504606846970
`, 7)
	requireText(t, plan, "Pick  guarded value reads=", "Save  request continuations=1")
	compareFaults(t, `Read row ← row.abcdefg
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Read ⟨abcdef: 4, abcdefgh: 3⟩
`, 1, "abcdefg")
}

func testFieldNames(t *testing.T) {
	// Enumerated names can be selected, reordered, put in new vectors,
	// carried through an effect, or applied to another record version.
	plan := verifyCells(t, `Choose spec ←
    before ← spec.row
    names ← ⍙ before
    key ← names[spec.i]
    after ← before ∪ ⟨(key): spec.value⟩
    ⟨key: key, old: before.(key), current: after.(key)⟩
Read row ←
    keys ← ⍙ row
    Get key ← row.(key)
    Get¨ keys
Copy row ←
    names ← ⍙ row
    keys ← names[2‿1‿0]
    row.(keys[0])
Names row ← ⍙ row
Key row ← (Names row)[0]
From row ←
    key ← Key row
    row.(key)
Other spec ←
    key ← (⍙ spec.left)[0]
    spec.right.(key)
Lookup spec ← spec.row.(spec.key)
∷target Form i ←
    name ← (⍙ target)[i]
    target.(name)
schema ← ⟨body: text, count: ℤ⟩
⎕ Save row ←
    names ← ⍙ row
    key ← names[0]
    _ ← ⎕ std.io.console.Print key ≡ "a"
    value ← row.(key)
    _ ← ⎕ std.io.console.Print value = 5
    ⟨names: names, key: key, n: value + 1152921504606846975⟩
⎕ Check row ←
    saved ← ⎕ Save row
    ⎕ std.io.console.Print (saved.names ≡ "a"‿"b") ∧ (row.(saved.key) = 5) ∧ saved.n = 1152921504606846980
⎕ std.io.console.Print (Choose ⟨row: ⟨a: 1, b: 2⟩, value: 3, i: 1⟩) ≡ ⟨key: "b", old: 2, current: 3⟩
⎕ std.io.console.Print (Choose ⟨row: ⟨μ: 4⟩, value: 0, i: 0⟩) ≡ ⟨key: "μ", old: 4, current: 0⟩
⎕ std.io.console.Print (Read ⟨z: 3, a: 1, c: 2⟩) ≡ 1‿2‿3
⎕ std.io.console.Print (Copy ⟨a: 1, b: 2, c: 3⟩) = 3
⎕ std.io.console.Print (From ⟨a: 41, b: ¯9⟩) = 41
⎕ std.io.console.Print (Other ⟨left: ⟨tag: 1⟩, right: ⟨tag: 2⟩⟩) = 2
⎕ std.io.console.Print (Lookup ⟨row: ⟨n: 9⟩, key: "n"⟩) ≡ 9
⎕ std.io.console.Print (Lookup ⟨row: ⟨("full-name"): "μ"⟩, key: "full-name"⟩) ≡ "μ"
⎕ std.io.console.Print (schema Form 0) ≡ text
⎕ std.io.console.Print (schema Form 1) ≡ ℤ
⎕ std.io.console.Print (Names ⟨a: 1, ("a-b"): 4⟩) ≡ "a"‿"a-b"
⎕ Check ⟨a: 5, b: 6⟩
`, 14)
	requireText(t, plan, "Choose  native temporary values", "Choose  guarded projected reads=2",
		"Lookup  guarded projected reads=1", "Save  request continuations=2")
	compareFaults(t, `Replace spec ←
    key ← (⍙ spec.left)[0]
    spec.right.(key)
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Replace ⟨left: ⟨a: 1⟩, right: ⟨b: 1⟩⟩
`, 1, "program.hap")
}

func testRecordPrefixes(t *testing.T) {
	plan := verifyCells(t, `Extend spec ←
    keys ← ⍙ spec
    seed ← ⟨⟩ ∪ ⟨(keys[0]): 1⟩
    next ← seed ∪ ⟨(keys[1]): 2⟩
    full ← next ∪ ⟨(keys[2]): 3⟩
    alt ← seed ∪ ⟨(keys[2]): 4⟩
    other ← next ∪ ⟨(keys[2]): 5⟩
    old ← next ∪ ⟨(keys[0]): ¯1⟩
    ⟨seed: seed, next: next, full: full, alt: alt, other: other, old: old⟩
Check schema ←
    rows ← Extend schema
    ok ← (rows.seed ≡ ⟨a: 1⟩) ∧ rows.next ≡ ⟨a: 1, b: 2⟩
    also ← (rows.full ≡ ⟨a: 1, b: 2, c: 3⟩) ∧ rows.alt ≡ ⟨a: 1, c: 4⟩
    ok ∧ also ∧ (rows.other ≡ ⟨a: 1, b: 2, c: 5⟩) ∧ rows.old ≡ ⟨a: ¯1, b: 2⟩
Copy row ←
    names ← ⍙ row
    Next fields ←
        i ← ≢ ⍙ fields
        i = ≢ names : fields
        key ← names[i]
        Next fields ∪ ⟨(key): row.(key)⟩
    Next ⟨⟩
Mixed spec ←
    names ← ⍙ spec.left
    other ← ⍙ spec.right
    base ← ⟨⟩ ∪ ⟨(names[0]): 1⟩
    skip ← base ∪ ⟨(other[1]): 2⟩
    next ← skip ∪ ⟨(names[2]): 3⟩
    ⟨base: base, next: next⟩
Reverse row ←
    names ← ⍙ row
    base ← ⟨⟩ ∪ ⟨(names[2]): 3⟩
    next ← base ∪ ⟨(names[1]): 2⟩
    next ∪ ⟨(names[0]): 1⟩
Discard row ←
    extra ← row ∪ ⟨("b"): 7⟩
    extra.b
Branch source ←
    keys ← ⍙ source
    seed ← ⟨⟩ ∪ ⟨(keys[0]): 8⟩
    value ← Discard seed
    other ← seed ∪ ⟨(keys[1]): 9⟩
    ⟨seed: seed, value: value, other: other⟩
⎕ Save row ←
    keys ← ⍙ row
    seed ← ⟨⟩ ∪ ⟨(keys[0]): 42⟩
    _ ← ⎕ std.io.console.Print seed.a = 42
    next ← seed ∪ ⟨(keys[1]): 43⟩
    full ← next ∪ ⟨(keys[2]): 44⟩
    _ ← ⎕ std.io.console.Print full.c = 44
    n ← seed.a + 1152921504606846975
    ⟨seed: seed, next: next, full: full, n: n⟩
⎕ Verify row ←
    value ← ⎕ Save row
    ⎕ std.io.console.Print (value.seed ≡ ⟨a: 42⟩) ∧ (value.next ≡ ⟨a: 42, b: 43⟩) ∧ value.full ≡ ⟨a: 42, b: 43, c: 44⟩
⎕ std.io.console.Print Check ⟨c: 5, a: 2, b: 7⟩
⎕ std.io.console.Print (Copy ⟨μ: 2, a: 3, z: 8, k: 1⟩) ≡ ⟨a: 3, k: 1, z: 8, μ: 2⟩
⎕ std.io.console.Print (Copy ⟨α: 4⟩) ≡ ⟨α: 4⟩
⎕ std.io.console.Print (Branch ⟨a: 0, c: 1⟩) ≡ ⟨seed: ⟨a: 8⟩, value: 7, other: ⟨a: 8, c: 9⟩⟩
⎕ std.io.console.Print (Mixed ⟨left: ⟨a: 0, b: 0, c: 0⟩, right: ⟨w: 0, z: 0⟩⟩) ≡ ⟨base: ⟨a: 1⟩, next: ⟨a: 1, c: 3, z: 2⟩⟩
⎕ std.io.console.Print (Mixed ⟨left: ⟨b: 0, c: 0, d: 0⟩, right: ⟨a: 0, b: 0⟩⟩) ≡ ⟨base: ⟨b: 1⟩, next: ⟨b: 2, d: 3⟩⟩
⎕ std.io.console.Print (Reverse ⟨a: 3, b: 2, c: 1⟩) ≡ ⟨a: 1, b: 2, c: 3⟩
⎕ Verify ⟨a: 1, b: 2, c: 3⟩
`, 10)
	requireText(t, plan, "Extend  single field overlays=", "Next  single field overlays=", "Save  request continuations=2")
}

func testTagIdentity(t *testing.T) {
	plan := verifyCells(t, `end ← ⟨end: ⟨⟩⟩
chunk ← ⟨item: b"data"⟩
flagged ← ⟨item: false⟩
Done data ← ⟨item: data⟩ ≡ end
IsItem data ← chunk ≡ ⟨item: data⟩
Keep data ← ⟨item: data⟩ ≡ flagged
Other data ← ⟨item: data⟩ ≢ ⟨other: data⟩
Boxed data ← ⟨nested: ⟨item: data⟩⟩ ≡ ⟨nested: chunk⟩
⎕ std.io.console.Print ¬ Done b""
⎕ std.io.console.Print IsItem b"data"
⎕ std.io.console.Print ¬ IsItem b"dAta"
⎕ std.io.console.Print ¬ IsItem "data"
⎕ std.io.console.Print ¬ IsItem b"data"@[word]
⎕ std.io.console.Print Keep false
⎕ std.io.console.Print ¬ Keep true
⎕ std.io.console.Print ¬ Keep [false]
⎕ std.io.console.Print Other ⟨a: 1⟩
⎕ std.io.console.Print Boxed b"data"
⎕ std.io.console.Print ¬ Boxed b"missing"
`, 11)
	requireText(t, plan, "Done  native temporary values", "IsItem  native temporary values")
	compareFaults(t, `Identity x ← x
expected ← ⟨action: Identity⟩
Bad x ← ⟨action: x.action⟩ ≡ expected
⎕ Main env ⇐
    ⎕ std.io.console.Print Bad ⟨action: Identity⟩
`, 1, "structural equality")
}

func testRecordIdentity(t *testing.T) {
	// All field expressions are evaluated in source order. Equality
	// sees their values in key order and can stop at the first mismatch.
	plan := verifyCells(t, `One x ← ⟨value: x⟩ ≡ ⟨value: 7⟩
Wrong x ← ⟨a: x⟩ ≢ ⟨b: x⟩
Two x ← ⟨right: x, α: 1⟩ ≡ ⟨α: 1, right: 7⟩
n Apart m ← ⟨a: n, b: m⟩ ≢ ⟨b: n, a: m⟩
width Wide value ← ⟨longAttribute: value, width: width⟩ ≡ ⟨width: 3, longAttribute: b"xyz"⟩
data Accept n ← data ≡ ⟨name: "Málaga", number: n⟩
n Other data ← ⟨longAttribute: n, γ: "λ"⟩ ≢ data
segment ← ⟨left: 4, right: b"end"⟩
Nested x ← ⟨v: ⊂ ⟨right: b"end", left: x⟩, label: "λ"⟩ ≡ ⟨label: "λ", v: ⊂ segment⟩
Read x ←
    piece ← ⟨left: x, right: b"end"⟩
    view ← ⟨a: piece, b: segment, c: 1⟩
    (view ≡ ⟨c: 1, b: segment, a: segment⟩) ∧ piece.left = 4
Schema ∷x ← ⟨tag: text, rows: x⟩ ≡ ⟨rows: ℤ[·], tag: text⟩
Escape x ←
    item ← ⟨data: x, active: true⟩
    ⟨same: item ≡ ⟨data: 7, active: true⟩, keep: item⟩
Identity x ← x
Early data ← ⟨a: data.n, z: data.f⟩ ≢ ⟨a: 1, z: data.f⟩
⎕ std.io.console.Print One 7
⎕ std.io.console.Print ¬ One 7u8
⎕ std.io.console.Print Wrong 1
⎕ std.io.console.Print Two 7
⎕ std.io.console.Print ¬ Two 7u32
⎕ std.io.console.Print 3 Apart 4
⎕ std.io.console.Print ¬ 4 Apart 4
⎕ std.io.console.Print 3 Wide b"xyz"
⎕ std.io.console.Print ¬ 3 Wide b"xyz"@[part]
⎕ std.io.console.Print ⟨number: 7, name: "Málaga"⟩ Accept 7
⎕ std.io.console.Print ¬ ⟨name: "Málaga", number: 7⟩ Accept 8
⎕ std.io.console.Print ¬ 3 Other ⟨γ: "λ", longAttribute: 3⟩
⎕ std.io.console.Print 3 Other ⟨γ: "λ", longAttribute: 4⟩
⎕ std.io.console.Print Nested 4
⎕ std.io.console.Print ¬ Nested 5
⎕ std.io.console.Print Read 4
⎕ std.io.console.Print ¬ Read 5
⎕ std.io.console.Print Schema ℤ[·]
⎕ std.io.console.Print ¬ Schema ℤ
⎕ std.io.console.Print (Escape 8) ≡ ⟨same: false, keep: ⟨data: 8, active: true⟩⟩
⎕ std.io.console.Print Early ⟨n: 2, f: Identity⟩
`, 21)
	for _, name := range []string{"One", "Two", "Wrong", "Apart", "Wide", "Accept", "Other", "Nested"} {
		requireText(t, plan, name+"  direct record comparisons=1")
	}
	excludeText(t, plan, "Two  inline record constructions=", "Accept  inline record constructions=")
	// The full implementation must diagnose even a shared verb if
	// the comparison reaches its field before a mismatched key.
	compareFaults(t, `Identity x ← x
Bad data ←
    f ← data.action
    data.i ≡ "0" : ⟨a: f, b: 9⟩ ≡ ⟨a: f, b: 3⟩
    data.i ≡ "1" : ⟨nested: ⊂ ⟨step: f⟩⟩ ≡ ⟨nested: ⊂ ⟨step: f⟩⟩
    data.i ≡ "2" : ⟨outer: ⟨b: f, z: 1⟩⟩ ≡ ⟨outer: ⟨a: 0, b: f⟩⟩
    ⟨b: f, z: 1⟩ ≡ ⟨a: 0, b: f⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad ⟨action: Identity, i: env.argv[0]⟩
`, 4, "structural equality")
	compareFaults(t, `Mismatch x ← ⟨first: x[2]⟩ ≢ ⟨second: 0⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Mismatch [1]
`, 1, "index")
}

func testValueInspections(t *testing.T) {
	plan := verifyCells(t, `Read digits∷u8[·] ← 10 ⊥ digits - 48u8
Check digits ← Read digits
Remainder n ← 7 ∣ n
Labels data ← @ data
Hits data ← ⍸ data = 97u8
c Greater data ← data > c
a Update b ← a ∪ ⟨index: b, x: true, μ: "ok"⟩
Local data ← ⟨y: ⟨n: 2⟩, x: false⟩ Update data
AsForm x ← (⍰ ⟨a: ⊂ x, b: ⟨nested: ℤ⟩⟩).form
Options x ← (⍰ ⟨z: x⟩ ∪ ⟨b: text⟩).kind
⎕ std.io.console.Print (Check b"01234") ≡ 1234
⎕ std.io.console.Print (Check b"9223372036854775808123456789") ≡ 9223372036854775808123456789
⎕ std.io.console.Print (Remainder ¯12) ≡ 2
⎕ std.io.console.Print (Remainder 14) ≡ 0
⎕ std.io.console.Print (Labels [1‿2 ⋄ 3‿4]@[row,col]) ≡ "row"‿"col"
⎕ std.io.console.Print 0 = ≢ Labels b"test"
⎕ std.io.console.Print (Hits b"a:bca") ≡ 0‿4
⎕ std.io.console.Print (Hits b"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa") ≡ ⍳ 65
⎕ std.io.console.Print (127u8 Greater ⊤ "aé") ≡ false‿true‿true
⎕ std.io.console.Print (Local 8) ≡ ⟨y: ⟨n: 2⟩, x: true, index: 8, μ: "ok"⟩
⎕ std.io.console.Print (⟨x: 4, index: 9, old: 8⟩ Update 7) ≡ ⟨x: true, index: 7, old: 8, μ: "ok"⟩
⎕ std.io.console.Print (AsForm 4) ≡ false
⎕ std.io.console.Print (AsForm ℤ) ≡ true
⎕ std.io.console.Print (Options ℤ) ≡ "alternative"
⎕ std.io.console.Print (Options 1) ≡ "record"
`, 15)
	requireText(t, plan, "Read  native temporary values", "Labels  native temporary values", "Remainder  native temporary values", "hp_decode_digits")
}

func testPooledForms(t *testing.T) {
	plan := verifyCells(t, `Shape ∷kind ←
    ⟨texts: kind ≡ text[·], octets: kind ≡ u8[·]⟩
Binary bytes ←
    values ← bytes ∷ u8[·]
    ⟨first: values[0], count: ≢ values⟩
Info _ ←
    spec ← u8[·]
    ⟨rank: (⍰ spec).rank, kind: (⍰ spec).kind, base: (⍰ spec).element⟩
Choose flagValue ←
    flagValue : u32[·]
    ℤ[·]
⎕ Restore n ←
    saved ← text[·]
    _ ← ⎕ std.io.console.Print (Choose true) ≡ u32[·]
    ⟨form: saved, sum: n + 1⟩
⎕ Check n ←
    reply ← ⎕ Restore n
    ⎕ std.io.console.Print (reply.form ≡ text[·]) ∧ reply.sum = 1152921504606846976
⎕ std.io.console.Print (Shape text[·]) ≡ ⟨texts: true, octets: false⟩
⎕ std.io.console.Print (Shape u8[·]) ≡ ⟨texts: false, octets: true⟩
⎕ std.io.console.Print (Shape u8[2]) ≡ ⟨texts: false, octets: false⟩
⎕ std.io.console.Print (Shape text[row:·]) ≡ ⟨texts: false, octets: false⟩
⎕ std.io.console.Print (Shape ℤ[·]) ≡ ⟨texts: false, octets: false⟩
⎕ std.io.console.Print (Binary b"abcd") ≡ ⟨first: 97u8, count: 4⟩
⎕ std.io.console.Print (Info 0) ≡ ⟨rank: 1, kind: "u8", base: u8⟩
⎕ std.io.console.Print (Choose false) ≡ ℤ[·]
⎕ Check 1152921504606846975
`, 10)
	requireText(t, plan, "pooled vector forms=", "Restore  request continuations=1")
	compareFaults(t, `Probe data ← ≢ data ∷ u8[·]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print Probe b"xy"@[item]
    0
`, 1, "expected")
}

func testTextChoices(t *testing.T) {
	plan := verifyCells(t, `Has x ← x ∊ ""‿"λ"‿"λ"‿"abcdefg"‿"abcdefg!"‿"abcdefg?"‿"λ🙂:"‿"needs space"
Known x ← (⍰ x).kind ∊ "record"‿"text"‿"i32"‿"bogus"
Nothing x ← (⍰ x).kind ∊ "thing"‿"field"
Shared x ←
    names ← "λ"‿"λ"‿""
    ⟨hit: x ∊ names, names: names⟩
⎕ Later data ←
    result ← Has data.names
    _ ← ⎕ std.io.console.Print result ≡ true‿false‿true
    ⟨result: result, next: data.n + 1⟩
⎕ Save data ←
    item ← ⎕ Later data
    ⎕ std.io.console.Print item ≡ ⟨result: true‿false‿true, next: 1152921504606846976⟩
⎕ std.io.console.Print Has ""
⎕ std.io.console.Print Has "λ"
⎕ std.io.console.Print Has "abcdefg"
⎕ std.io.console.Print Has "abcdefg!"
⎕ std.io.console.Print Has "abcdefg?"
⎕ std.io.console.Print ¬ Has "abcdefg."
⎕ std.io.console.Print ¬ Has "abcdef"
⎕ std.io.console.Print Has "λ🙂:"
⎕ std.io.console.Print Has "needs space"
⎕ std.io.console.Print (Has "λ"‿"a"‿"λ🙂") ≡ true‿false‿false
⎕ std.io.console.Print (Has 0 ↑ [""]) ≡ 0 ↑ [true]
⎕ std.io.console.Print (Has ("λ"‿"a")@[item]) ≡ (true‿false)@[item]
⎕ std.io.console.Print Known ⟨a: 1⟩
⎕ std.io.console.Print Known "✓"
⎕ std.io.console.Print Known 1i32
⎕ std.io.console.Print ¬ Known 1
⎕ std.io.console.Print ¬ Nothing "λ"
⎕ std.io.console.Print (Shared "λ") ≡ ⟨hit: true, names: "λ"‿"λ"‿""⟩
⎕ Save ⟨names: "λ"‿"a"‿"abcdefg!", n: 1152921504606846975⟩
`, 20)
	requireText(t, plan, "Has  packed text choices=1", "Known  direct kind tests=1", "Nothing  direct kind tests=1")
	if strings.Contains(plan, "Shared  packed text choices=") {
		t.Fatal("merged a choice list that escapes")
	}
}

func testValueKinds(t *testing.T) {
	plan := verifyCells(t, `Integer x ← (⍰ x).kind ≡ "ℤ"
NotText x ← "text" ≢ (⍰ x).kind
Row x ← "record" ≡ (⍰ x).kind
Check x ←
    k ← (⍰ x).kind
    ⟨kind: k, bytes: k ≡ "u8"⟩
Unfamiliar x ← (⍰ x).kind ≡ "int"
Binary x ← (⍰ x).kind ≡ b"u8"
Number x ← (⍰ x).kind ≡ "i64"
Box x ← (⍰ x).kind ≡ "box"
Inspect x ←
    textResult ← NotText ("," std.text.Split x)
    numberResult ← Integer ⍸ 44u8 = std.text.Utf8 x
    vector ← (⍰ u8[·]).kind ≡ "u8"
    (¬ textResult) ∧ numberResult ∧ vector
⎕ std.io.console.Print Integer 42
⎕ std.io.console.Print Integer 1‿2
⎕ std.io.console.Print ¬ Integer 42i64
⎕ std.io.console.Print Number 42i64
⎕ std.io.console.Print ¬ NotText "ℤ"
⎕ std.io.console.Print NotText 42
⎕ std.io.console.Print Row ⟨a: 1⟩
⎕ std.io.console.Print Row ⟨z: 7⟩‿⟨z: 4⟩
⎕ std.io.console.Print Box ⊂ "ok"
⎕ std.io.console.Print (Check b"abc") ≡ ⟨kind: "u8", bytes: true⟩
⎕ std.io.console.Print ¬ Unfamiliar 3
⎕ std.io.console.Print ¬ Binary 2u8
⎕ std.io.console.Print Inspect "first,second"
`, 13)
	requireText(t, plan, "Integer  direct kind tests=1", "NotText  direct kind tests=1", "Row  direct kind tests=1")
}

func testValueClassification(t *testing.T) {
	plan := verifyCells(t, `Textual x ← text ≡ ∷ x
IsTextForm spec ← text ≡ ∷ spec.data
Other x ← (∷ x) ≢ flag
Width x ←
    text ≡ ∷ x : ≢ ⊤ x
    ≢ x
a Alike b ← (∷ a) ≡ ∷ b
Uniform rows ← rows[ℤ] ≡ ∷ rows[0]
Ids rows ← (∷ rows).id
Inspect x ←
    description ← ∷ x
    ⟨numeric: description ≡ ℤ, shape: description⟩
rows ← (⟨id: 5, label: "α"⟩‿⟨id: 6, label: "b"⟩)@[row]
⎕ std.io.console.Print Textual "α"
⎕ std.io.console.Print IsTextForm ⟨data: text, tag: 0⟩
⎕ std.io.console.Print ¬ Textual "α"‿"β"
⎕ std.io.console.Print ¬ IsTextForm ⟨data: text[·], tag: 0⟩
⎕ std.io.console.Print ¬ Textual ⟨label: "text"⟩
⎕ std.io.console.Print Other true‿false
⎕ std.io.console.Print ¬ Other false
⎕ std.io.console.Print 3 = Width "αb"
⎕ std.io.console.Print 2 = Width b"ab"
⎕ std.io.console.Print ⟨a: ⟨id: 2⟩, b: (1‿2)@[key]⟩ Alike ⟨b: (3‿0)@[key], a: ⟨id: 9⟩⟩
⎕ std.io.console.Print ¬ ⟨a: (1‿2)@[key]⟩ Alike ⟨a: (1‿2)@[id]⟩
⎕ std.io.console.Print ¬ ⟨a: 1⟩ Alike ⟨a: 1u8⟩
⎕ std.io.console.Print Uniform rows
⎕ std.io.console.Print (Ids rows) ≡ ∷ rows.id
⎕ std.io.console.Print (Inspect 9) ≡ ⟨numeric: true, shape: ℤ⟩
⎕ std.io.console.Print (Inspect rows) ≡ ⟨numeric: false, shape: ∷ rows⟩
`, 16)
	requireText(t, plan, "Textual  scalar form tests=1", "Other  scalar form tests=1", "Width  scalar form tests=1")
}

func testValueUpdates(t *testing.T) {
	plan := verifyCells(t, `Increment record ← {⍵ + 1}⌾_.n record
Rename record ← {⍵ , record.suffix}⌾_.name record
Change record ← {"done"}⌾_.n record
Inner record ← {⍵ + 1}⌾_.part.value record
Replace row ←
    pair ← ⟨key: row.key, value: row.value⟩
    {⍵ std.collections.map.Put pair}⌾_.table row
left ← ⟨id: 3, owner: "λ", codes: (1‿3)@[axis]⟩
right ← ⟨id: 3, owner: "λ", codes: (1‿4)@[axis]⟩
initial ← (std.collections.map.Build [⟨key: left, value: "kept"⟩ ⋄ ⟨key: right, value: "old"⟩]).built
after ← Replace ⟨table: initial, key: right, value: "updated"⟩
⎕ std.io.console.Print (initial std.collections.map.Lookup left) ≡ ⟨found: "kept"⟩
⎕ std.io.console.Print (initial std.collections.map.Lookup right) ≡ ⟨found: "old"⟩
⎕ std.io.console.Print (after.table std.collections.map.Lookup right) ≡ ⟨found: "updated"⟩
⎕ std.io.console.Print (after.table std.collections.map.Lookup left) ≡ ⟨found: "kept"⟩
⎕ std.io.console.Print (after.table std.collections.map.Lookup ⟨id: 3, owner: "β", codes: (1‿4)@[axis]⟩) ≡ ⟨absent: ⟨⟩⟩
⎕ std.io.console.Print (Increment ⟨n: 7, name: "test"⟩) ≡ ⟨n: 8, name: "test"⟩
⎕ std.io.console.Print (Increment ⟨n: 1152921504606846975⟩) ≡ ⟨n: 1152921504606846976⟩
⎕ std.io.console.Print (Rename ⟨name: "a", suffix: "λ"⟩) ≡ ⟨name: "aλ", suffix: "λ"⟩
⎕ std.io.console.Print (Change ⟨n: 5⟩) ≡ ⟨n: "done"⟩
⎕ std.io.console.Print (Inner ⟨part: ⟨value: 7⟩⟩) ≡ ⟨part: ⟨value: 8⟩⟩
`, 10)
	requireText(t, plan, "Increment  direct field updates=1", "Rename  direct field updates=1", "Replace  direct field updates=1", "hp_index_value")
}

func testValueRecordKeys(t *testing.T) {
	plan := verifyCells(t, `Key i ← ⟨index: i, owner: "δ猫", active: i ≥ 2, sequence: 35u64⟩
Entry i ← ⟨key: Key i, value: 2 × i⟩
table Lookup i ← table std.collections.map.Lookup Key i
table Missing i ← table std.collections.map.Lookup ⟨active: i ≥ 2, owner: "δ犬", index: i, sequence: 35u64⟩
⎕ Check n ←
    table ← (std.collections.map.Build Entry¨ ⍳ n).built
    _ ← ⎕ std.io.console.Print ∧/ {(table Lookup ⍵) ≡ ⟨found: 2 × ⍵⟩}¨ ⍳ n
    _ ← ⎕ std.io.console.Print (table Lookup n) ≡ ⟨absent: ⟨⟩⟩
    _ ← ⎕ std.io.console.Print (table Missing 0) ≡ ⟨absent: ⟨⟩⟩
    changed ← table std.collections.map.Put ⟨key: Key 0, value: 1152921504606846976⟩
    _ ← ⎕ std.io.console.Print (changed Lookup 0) ≡ ⟨found: 1152921504606846976⟩
    ⎕ std.io.console.Print (table Lookup 0) ≡ ⟨found: 0⟩
⎕ Check 1
⎕ Check 5
⎕ Check 16
⎕ Check 17
`, 20)
	requireText(t, plan, "hp_index_value")
}

func testMapVersions(t *testing.T) {
	plan := verifyCells(t, `Key i ← ⟨index: i, owner: "δ猫"⟩
i Item v ← ⟨key: Key i, value: ⟨amount: v, active: i ≥ 2⟩⟩
Entry i ← i Item 2 × i
table Lookup i ← table std.collections.map.Lookup Key i
table Append i ← table std.collections.map.Put Entry i
table Replace i ← table std.collections.map.Put i Item ¯1
table Delete i ← table std.collections.map.Remove Key i
Snapshot n ←
    initial ← (std.collections.map.Build Entry¨ ⍳ n).built
    inserted ← initial Append n
    changed ← inserted Replace 0
    gone ← changed Delete 0
    final ← gone Append 0
    ⟨initial: initial, inserted: inserted, changed: changed, gone: gone, final: final⟩
⎕ Check n ←
    history ← Snapshot n
    _ ← ⎕ std.io.console.Print (history.initial Lookup n) ≡ ⟨absent: ⟨⟩⟩
    _ ← ⎕ std.io.console.Print (history.inserted Lookup n) ≡ ⟨found: (Entry n).value⟩
    _ ← ⎕ std.io.console.Print (history.inserted Lookup 0) ≡ ⟨found: (Entry 0).value⟩
    _ ← ⎕ std.io.console.Print (history.changed Lookup 0) ≡ ⟨found: (0 Item ¯1).value⟩
    _ ← ⎕ std.io.console.Print (history.gone Lookup 0) ≡ ⟨absent: ⟨⟩⟩
    _ ← ⎕ std.io.console.Print (history.final Lookup 0) ≡ ⟨found: (Entry 0).value⟩
    _ ← ⎕ std.io.console.Print (std.collections.map.Entries history.final).key.index ≡ (1 + ⍳ n) , [0]
    ⎕ std.io.console.Print (std.collections.map.Entries history.initial) ≡ Entry¨ ⍳ n
⎕ Check 1
⎕ Check 15
⎕ Check 16
⎕ Check 63
⎕ Check 64
⎕ Check 65
empty ← (std.collections.map.Build []).built
one ← empty Append 7
none ← one Delete 7
⎕ std.io.console.Print 0 = ≢ std.collections.map.Entries none
⎕ std.io.console.Print (one Lookup 7) ≡ ⟨found: (Entry 7).value⟩
⎕ std.io.console.Print ((none Append 7) Lookup 7) ≡ ⟨found: (Entry 7).value⟩
`, 51)
	requireText(t, plan, "Index  native temporary values", "Put  native temporary values", "Remove  native temporary values", "hp_index_rule")
}

func testValueReads(t *testing.T) {
	plan := verifyCells(t, `Maybe data ←
    ("left" ⍙ data).exists : data.left + data.left
    data.right + data.right
Check x ←
    key ← x.name
    row ← x.row
    before ← row.(key)
    after ← row ∪ ⟨(key): (row.(key) + 1)⟩
    ⟨before: before, still: row.(key), after: after.(key)⟩
Parts xs ←
    a ← xs[1]
    b ← xs[2]
    ⟨actual: a‿b, again: xs[1]‿xs[2], n: (≢ xs) + ≢ xs⟩
First xs ←
    0 = ≢ xs : 42
    xs[0] = 0 : 7
    xs[0] < 0 : 5
    xs[0] + 1
⎕ Later sample ←
    first ← sample.base[1]
    second ← sample.base[1]
    _ ← ⎕ std.io.console.Print first = sample.base[1]
    third ← sample.base[1]
    next ← sample.n + 1
    (first + second + third) + next
⎕ Test n ←
    value ← ⎕ Later ⟨base: 0‿10, n: n⟩
    ⎕ std.io.console.Print value = n + 31
⎕ std.io.console.Print 14 = Maybe ⟨left: 7⟩
⎕ std.io.console.Print 22 = Maybe ⟨right: 11⟩
⎕ std.io.console.Print (Check ⟨name: "δ", row: ⟨a: 1, δ: 7⟩⟩) ≡ ⟨before: 7, still: 7, after: 8⟩
⎕ std.io.console.Print (Parts 10‿11‿12) ≡ ⟨actual: 11‿12, again: 11‿12, n: 6⟩
⎕ std.io.console.Print 42 = First []
⎕ std.io.console.Print 7 = First 0‿2
⎕ std.io.console.Print 5 = First ¯12‿3
⎕ std.io.console.Print 20 = First 19‿3
⎕ Test 18
⎕ Test 1152921504606846975
`, 12)
	requireText(t, plan, "Later  reused value reads=", "Check  reused value reads=", "Parts  reused value reads=", "Check  single field overlays=1", "First  reused value reads=")
}

func testJoinedProjections(t *testing.T) {
	// An inlined result can stay in the return register when every
	// arm can supply the same observation. No other use may see it.
	plan := verifyCells(t, `Make n ←
    n < 0 : ⟨error: n, value: 0 - n⟩
    n = 0 : ⟨value: false⟩
    ⟨a: n, b: n, c: n, value: n + 4⟩
Pick n ← (Make n).value
Count n ← ≢ ⍙ Make n
Test n ← ("error" ⍙ Make n).exists
Maybe n ← ("error" ⍙ Make n).value
Some row ←
    row.ok : ⟨hit: row.payload⟩
    ⟨⟩
Payload row ← ("hit" ⍙ Some row).value
Has row ← ("hit" ⍙ Some row).exists
Double n ← (Make n).value ≡ (Make n).value
Mixed n ←
    row ← Make n
    ⟨a: row.value, count: ≢ ⍙ row⟩
Keep n ←
    row ← Make n
    ⟨a: row.value, row: row⟩
⎕ Saved n ←
    row ← Make n
    _ ← ⎕ std.io.console.Print row.value ≡ 5
    row
⎕ Check n ←
    row ← ⎕ Saved n
    ⎕ std.io.console.Print row ≡ Make n
⎕ std.io.console.Print (Pick ¯5) ≡ 5
⎕ std.io.console.Print (Pick 0) ≡ false
⎕ std.io.console.Print (Pick 4) ≡ 8
⎕ std.io.console.Print (Pick 1152921504606846975) ≡ 1152921504606846979
⎕ std.io.console.Print (Count ¯1) ≡ 2
⎕ std.io.console.Print (Count 0) ≡ 1
⎕ std.io.console.Print (Count 1) ≡ 4
⎕ std.io.console.Print Test ¯1
⎕ std.io.console.Print ¬ Test 1
⎕ std.io.console.Print (Maybe ¯1) ≡ ¯1
⎕ std.io.console.Print (Maybe 2) ≡ ⟨⟩
⎕ std.io.console.Print (Payload ⟨ok: true, payload: false⟩) ≡ false
⎕ std.io.console.Print (Payload ⟨ok: false⟩) ≡ ⟨⟩
⎕ std.io.console.Print Has ⟨ok: true, payload: ⟨⟩⟩
⎕ std.io.console.Print ¬ Has ⟨ok: false⟩
⎕ std.io.console.Print Double 4
⎕ std.io.console.Print (Mixed 2) ≡ ⟨a: 6, count: 4⟩
⎕ std.io.console.Print (Keep ¯5) ≡ ⟨a: 5, row: ⟨error: ¯5, value: 5⟩⟩
⎕ Check 1
`, 20)
	for _, name := range []string{"Pick", "Count", "Test", "Maybe", "Payload", "Has"} {
		requireText(t, plan, name+"  projected branch results=1")
	}
	for _, name := range []string{"Keep", "Mixed", "Saved"} {
		if strings.Contains(plan, name+"  projected branch results=") {
			t.Fatalf("escaping or multiply used branch result in %s", name)
		}
	}
	compareFaults(t, `Make x ←
    x.fail : ⟨bad: x.data[3], ok: 1⟩
    ⟨ok: 2⟩
Pick x ← (Make x).ok
May x ←
    x : ⟨ok: 3⟩
    ⟨missing: false⟩
Check x ← (May x).ok
Fault x ←
    x ≡ "0" : Pick ⟨fail: true, data: 1‿2⟩
    Check false
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Fault env.argv[0]
`, 2, "program.hap")
}

func testStaticProjections(t *testing.T) {
	t.Run("branches", testJoinedProjections)
	plan := verifyCells(t, `Make x ← ⟨z: false, a: x, q: x + 1, m: x + 2⟩
Use x ←
    r ← Make x
    ⟨v: r.q, last: r.z, count: ≢ ⍙ r, first: r.a, next: r.m⟩
Wide x ←
    r ← ⟨z: 0, δ: 1, a: 2, b: x, y: 3, n: true, μ: x - 1⟩
    ⟨one: r.δ, two: r.b, three: r.μ, n: ≢ ⍙ r⟩
Choice data ←
    data.flag : (⟨a: data.a, b: 2⟩).a
    (⟨a: 4, b: data.b⟩).b
Escape x ←
    row ← Make x
    ⟨before: row, after: row.q⟩
⎕ Saved n ←
    row ← Make 4
    value ← row.m
    _ ← ⎕ std.io.console.Print row.q = 5
    next ← n + 1
    ⟨row: row, value: value + next⟩
⎕ Check n ←
    answer ← ⎕ Saved n
    ⎕ std.io.console.Print (answer.row ≡ Make 4) ∧ answer.value = n + 7
⎕ std.io.console.Print (Use 7) ≡ ⟨v: 8, last: false, count: 4, first: 7, next: 9⟩
⎕ std.io.console.Print (Wide 9) ≡ ⟨one: 1, two: 9, three: 8, n: 7⟩
⎕ std.io.console.Print (Choice ⟨flag: false, b: 11⟩) ≡ 11
⎕ std.io.console.Print (Choice ⟨flag: true, a: 13⟩) ≡ 13
⎕ std.io.console.Print (Escape 2) ≡ ⟨before: (Make 2), after: 3⟩
⎕ Check 1152921504606846975
`, 7)
	requireText(t, plan, "Use  static record projections=", "Wide  static record projections=", "Saved  static record projections=")
	compareFaults(t, `First x ← (⟨good: 1, bad: x[3]⟩).good
Missing x ← (⟨other: x⟩).missing
Bad mode ←
    mode ≡ "0" : First 0‿1
    Missing mode
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 2, "program.hap")
}

func testValueColumns(t *testing.T) {
	plan := verifyCells(t, `Rows name ← [⟨code: name, city: "Łódź"⟩ ⋄ ⟨city: "東京", code: name⟩]
Names name ← (Rows name).city
Empty name ← 0 ↑ Rows name
Updated name ← (Empty name) , [⟨code: "Ω", city: name⟩]
Last name ← (Updated name)[¯1]
Columns name ←
    prefix ← [⟨prefix01: name, id: "A", prefix02: "左"⟩ ⋄ ⟨id: "B", prefix02: "右", prefix01: "b"⟩]
    tail ← [⟨prefix02: name, prefix01: "c", id: "C"⟩]
    all ← prefix , tail
    ⟨ids: all.id, left: all.prefix01, right: (1 ↓ all).prefix02⟩
⎕ std.io.console.Print (Names "x") ≡ "Łódź"‿"東京"
⎕ std.io.console.Print (Rows "Ω") ≡ [⟨code: "Ω", city: "Łódź"⟩ ⋄ ⟨city: "東京", code: "Ω"⟩]
⎕ std.io.console.Print (Empty "u") ≡ 0 ↑ [⟨code: "", city: ""⟩]
⎕ std.io.console.Print (Last "Łódź") ≡ ⟨code: "Ω", city: "Łódź"⟩
⎕ std.io.console.Print (Columns "x") ≡ ⟨ids: "A"‿"B"‿"C", left: "x"‿"b"‿"c", right: "右"‿"x"⟩
`, 5)
	requireText(t, plan, "Rows  native temporary values", "Updated  native temporary values")
	compareFaults(t, `Mismatch name ←
    empty ← 0 ↑ [⟨a: name, b: ""⟩]
    empty , [⟨a: name, c: ""⟩]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    _ ← Mismatch env.argv[0]
    0
`, 1, "concatenation requires compatible arrays")
}

// A method's required fields give an order, but callers choose the
// actual layout. Use a distinct value in every extra slot. Include
// displacement boundaries on both the code and value loads.
func testFieldOffsets(t *testing.T) {
	var names, terms, fields []string
	var expected int
	for i := 0; i < 12; i++ {
		name := fmt.Sprintf("k%02d", i)
		names = append(names, name)
		terms = append(terms, fmt.Sprintf("(%d × x.%s)", i+1, name))
		fields = append(fields, fmt.Sprintf("%s: %d", name, i+10))
		expected += (i + 1) * (i + 10)
	}
	const helpers = `enabled Fork data ←
    enabled : data.a + data.b + data.c
    data.c
First data ←
    data.h = 8 : 9
    data.a + data.b + data.c
ReadPair x ← ⟨z: x.z, ok: x.ok, tag: x.labelOfResult⟩
ReadBoth x ←
    res ← x.μ
    res + x.x + x.μ
⎕ Saved item ←
    a ← item.a
    _ ← ⎕ std.io.console.Print "one"
    wide ← item.n + 1
    item.z + a + wide
`
	var tests strings.Builder
	fmt.Fprintf(&tests, "Weighted x ← %s\n", strings.Join(terms, " + "))
	for extra := 0; extra <= len(names); extra++ {
		data := append([]string(nil), fields...)
		for j := 0; j < extra; j++ {
			data = append(data, fmt.Sprintf("%sx: %d", names[j], 900+j))
		}
		fmt.Fprintf(&tests, "⎕ std.io.console.Print %d ≡ Weighted ⟨%s⟩\n", expected, strings.Join(data, ", "))
	}
	tests.WriteString(`⎕ std.io.console.Print 9 ≡ First ⟨h: 8, i: 9, j: 10, k: 11⟩
⎕ std.io.console.Print 6 ≡ First ⟨h: 7, a: 1, b: 2, c: 3⟩
⎕ std.io.console.Print 3 ≡ false Fork ⟨c: 3⟩
⎕ std.io.console.Print 6 ≡ true Fork ⟨a: 1, b: 2, c: 3⟩
⎕ std.io.console.Print 9 ≡ false Fork ⟨a: 1, c: 9, d: 0⟩
⎕ std.io.console.Print (ReadPair ⟨ok: false, labelOfResult: "é", z: 8⟩) ≡ ⟨ok: false, tag: "é", z: 8⟩
⎕ std.io.console.Print (ReadPair ⟨a: 0, ok: false, labelOfResult: "x", z: 7⟩) ≡ ⟨ok: false, tag: "x", z: 7⟩
⎕ std.io.console.Print 7 ≡ ReadBoth ⟨x: 1, μ: 3⟩
⎕ std.io.console.Print 5 ≡ ReadBoth ⟨x: 1, z: 9, μ: 2⟩
reply ← ⎕ Saved ⟨z: 4, n: 1152921504606846975, a: 2, more: 8⟩
⎕ std.io.console.Print reply ≡ 1152921504606846982
`)
	app := source(t, helpers+tests.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Weighted  guarded field offsets=11", "First  guarded field offsets=2", "Fork  guarded field offsets=2", "ReadPair  guarded field offsets=2", "ReadBoth  guarded field offsets=1", "Saved  guarded field offsets=2")
	want := strings.Fields(strings.Repeat("true ", len(names)+10) + "one true")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	compareFaults(t, helpers+`Bad n ←
    n ≡ "0" : true Fork ⟨a: 1, b: 3⟩
    n ≡ "1" : false Fork ⟨a: 0, b: 1, d: 2⟩
    n ≡ "2" : ReadBoth ⟨y: 3, z: 4⟩
    ReadPair ⟨labelOfResult: "x", ok: 4, zz: 9⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "started"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}
