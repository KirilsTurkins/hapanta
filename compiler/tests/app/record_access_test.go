package app

import (
	"fmt"
	"math/rand"
	"sort"
	"strconv"
	"strings"
	"testing"
)

func TestRecordAccess(t *testing.T) {
	t.Run("projection", testNamedAccess)
	t.Run("literal-names", testLiteralNames)
	t.Run("inspection", testBoundInspections)
	t.Run("shapes", testNamedColumns)
	t.Run("operations", testRecordSets)
	t.Run("faults", testNamedFaults)
}

func testBoundInspections(t *testing.T) {
	app := source(t, `Read row ←
    result ← "entry" ⍙ row
    ¬ result.exists : "absent"
    info ← ⍰ result.value
    0 < info.rank : "vector"
    info.kind
"Inspection and probe fields dominate the guards that consume them" ⊨
    (Read ⟨entry: 1⟩) ≡ "ℤ"
    (Read ⟨entry: 2‿3⟩) ≡ "vector"
    (Read ⟨entry: ⟨⟩⟩) ≡ "unit"
    (Read ⟨other: 3⟩) ≡ "absent"
`)
	plan := run(t, "explain", app, "--tests", "--ir")
	requireText(t, plan, "projected inspection records 2", "hp_probe_exists", "hp_probe_value", "hp_form_part")
	excludeText(t, plan, "hp_form_info")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "1 passed")
	}
	// Validation still occurs at the probe, even if a later arm does
	// not read its result. The subsequent explicit fault must lose.
	app = source(t, `Read name ←
    result ← name ⍙ ⟨item: 3⟩
    name ≡ "item" : result.value
    ↯ "later"
⎕ std.io.console.Print Read "bad..path"
`)
	got, ref := reject(t, "run", app), reject(t, "run", app, "--no-opt")
	if got != ref || !strings.Contains(got, "invalid field path") {
		t.Fatalf("changed fault order\n%s\n%s", got, ref)
	}
}

func testNamedAccess(t *testing.T) {
	app := source(t, `key ← "job"
cost ← "unit price"
row ← ⟨(key): ⟨(cost): 17, ready: true⟩, id: 8, empty: ⟨⟩, blank: []⟩
Fetch name ← row.(name)
Find selector ← selector ⍙ row
Has name ← (name ⍙ row).exists
Read name ← (name ⍙ row).value
"Select a computed member or follow its path" ⊨
    (Fetch key) ≡ row.job
    row.(key).ready
    row.(key).(cost) ≡ 17
    row.("job").("unit price") ≡ 17
    (Find _.(key).(cost)) ≡ ⟨exists: true, value: 17⟩
    ("job.unit price" ⍙ row) ≡ Find _.job.(cost)
    (_.job.(cost) ⍙ row) ≡ "job.unit price" ⍙ row
    (Read "job.ready") ≡ true
    (Read "job.none") ≡ ⟨⟩
    Has "empty"
    Has "blank"
    (Read "blank") ≡ []
    ¬ Has "empty.x"
    ¬ Has "unknown"
    ("unknown" ⍙ ⟨⟩) ≡ ⟨exists: false, value: ⟨⟩⟩
    ("exists" ⍙ 13) ≡ ⟨exists: false, value: ⟨⟩⟩
    (⍙ row) ≡ "blank"‿"empty"‿"id"‿"job"
    (⍙ ⟨⟩) ≡ 0 ↑ [""]
    (⍙ row.job) ≡ "ready"‿"unit price"
    (⍙ ⟨(key): ℤ⟩) ≡ [key]
    (⟨(key): ℤ⟩).(key) ≡ ℤ

Raise name ← {⍵ + 1}⌾_.(key).(name) row
"Read and update through the same captured name" ⊨
    next ← Raise cost
    next.job.(cost) ≡ 18
    row.job.(cost) ≡ 17
    replacement ← ⟨(key): 20‿40‿60⟩
    newer ← {⍵ + 3}⌾_.(key)[1] replacement
    newer.(key) ≡ 20‿43‿60
    replacement.(key) ≡ 20‿40‿60
    select ← _.(key)
    (select ⍙ newer).value ≡ newer.(key)
    ordered ← ⟨count: 1, ("ж"): 2, ("💡"): 3⟩
    (⍙ ordered) ≡ "count"‿"ж"‿"💡"
    ordered.("💡") ≡ 3
    table ← ⟨(key): {⍵ + 100}⟩
    Run ← table.(key)
    (Run 1) ≡ 101
`)
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
	ir := run(t, "explain", app, "--tests", "--ir")
	for _, name := range []string{"hp_dynamic_field", "hp_dynamic_focus", "hp_named_field", "hp_probe_exists", "hp_probe_value", "hp_field_names"} {
		requireText(t, ir, name)
	}
}

// Static keys in computed syntax have the same ordering, uniqueness
// and fault rules as their dynamic counterparts. A key can also be
// observed as data or captured by a use after a request.
func testLiteralNames(t *testing.T) {
	const helpers = `Build n ← ⟨("content-type"): n, ("unit price"): n + 1, total: n + 2, ("λ,⚡"): n + 3⟩
Read row ← row.("content-type") + row.("λ,⚡")
Price rows ← rows.("unit price")
Repeat row ←
    name ← "unit price"
    ⟨name: name, sum: row.(name) + row.(name)⟩
Change row ← {⍵ + 1}⌾_.("unit price") row
Alias row ←
    column ← "content-type"
    key ← column
    row.(key)
Mixed key ← ⟨("unit price"): 10, (key): 20⟩
Inspect row ←
    key ← "unit price"
    ⟨picked: row.(key), key: key⟩
⎕ Saved row ←
    key ← "unit price"
    _ ← ⎕ std.io.console.Print row.(key)
    ⟨key: key, value: row.(key)⟩
`
	var checks strings.Builder
	checks.WriteString(`a ← Build 10
b ← Build 20
rows ← [a ⋄ b]@[item]
⎕ std.io.console.Print (Read a) ≡ 23
⎕ std.io.console.Print (Alias b) ≡ 20
⎕ std.io.console.Print (Price rows) ≡ (11‿21)@[item]
⎕ std.io.console.Print (Price 0 ↑ rows) ≡ 0 ↑ (11‿21)@[item]
⎕ std.io.console.Print (Price ∷ rows) ≡ ℤ[item:2]
⎕ std.io.console.Print (Price Change a) ≡ 12
⎕ std.io.console.Print (Repeat b) ≡ ⟨name: "unit price", sum: 42⟩
⎕ std.io.console.Print (Inspect a) ≡ ⟨picked: 11, key: "unit price"⟩
⎕ std.io.console.Print (Price Mixed "x") ≡ 10
out ← ⎕ Saved b
⎕ std.io.console.Print out ≡ ⟨key: "unit price", value: 21⟩
`)
	expected := strings.Fields(strings.Repeat("true ", 9) + "21 true")
	for _, n := range []int{1, 7, 8, 15, 16, 17, 31, 32, 33, 255, 256, 257} {
		key := strings.Repeat("k", n-1) + "-"
		fmt.Fprintf(&checks, "⎕ std.io.console.Print (⟨(%q): %d⟩).(%q) ≡ %d\n", key, n, key, n)
		expected = append(expected, "true")
	}
	app := source(t, helpers+checks.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Build  constant field names=4", "Read  constant field names=2", "Price  constant field names=1", "Change  constant field names=1", "Repeat  constant field names=2", "Alias  constant field names=1", "hp_fields_4", "hp_named_field")
	excludeText(t, plan, "Mixed  constant field names=")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
	compareFaults(t, `Fail x ← ↯ x
Bad s ←
    s ≡ "0" : ⟨("abc"): 1, ("abc"): 2⟩
    s ≡ "1" : ⟨("x"): 1, x: Fail "value first"⟩
    s ≡ "2" : ⟨("x"): 1, x: 2, ("z"): Fail "duplicate first"⟩
    s ≡ "3" : ⟨("a.b"): Fail "data first"⟩
    s ≡ "4" : ⟨("a.b"): 1⟩
    s ≡ "5" : ⟨(b"key"): 1⟩
    s ≡ "6" : (⟨abc: 1⟩).(b"abc")
    s ≡ "7" : (⟨abc: 1⟩).("absent")
    ⟨(""): 1⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 9, "program.hap")
}

func testNamedColumns(t *testing.T) {
	app := source(t, `key ← "depth"
columns ← ⟨(key): (2‿3 ⍴ ⍳ 6)@[year,day], label: (2‿3 ⍴ b"abcdef")@[year,day]⟩
"Named projections keep frames and empty schemas" ⊨
    rows ← ↑ columns
    (⍙ rows) ≡ "depth"‿"label"
    rows.(key) ≡ columns.depth
    (⍉ rows).(key) ≡ ⍉ columns.depth
    empty ← 0 ↑ rows
    empty.(key) ≡ 0 ↑ columns.depth
    (⍙ empty) ≡ ⍙ columns
    (∷ rows).(key) ≡ ℤ[year:2,day:3]
    rows[year:1,day:0].(key) ≡ 3
    (⍙¨ [rows[year:1,day:0]]) ≡ 1‿2 ⍴ ⍙ columns
    schema ← ⟨(key): ℤ, label: u8⟩
    (∷ rows) ≡ schema[year:2,day:3]
    (∷ empty) ≡ schema[year:0,day:3]
"Computed selectors also work as standard library arguments" ⊨
    groups ← std.data.table.GroupBy ⟨rows: (, ↑ columns), key: _.(key)⟩
    ([] @ groups.key) ≡ ⍳ 6
    (groups[5].rows[0]).(key) ≡ 5
`)
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
}

func testRecordSets(t *testing.T) {
	rng := rand.New(rand.NewSource(794))
	// Compare record union, intersection and subtraction to Go maps
	// including unknown, repeated and empty name sets.
	var code strings.Builder
	code.WriteString(`"Existing set and alternative meanings are distinct" ⊨
    (1‿2 ∪ 2‿3) ≡ 1‿2‿3
    (1‿2 ∩ 2‿3) ≡ [2]
    (1‿2 ∖ 2‿3) ≡ [1]
    result ← ⟨ready: ℤ⟩ ∪ ⟨done: text⟩
    (⟨ready: 1⟩ ∷ result) ≡ ⟨ready: 1⟩
    (⟨a: 1⟩ ∩ "a") ≡ ⟨a: 1⟩
    (⟨a: 1⟩ ∖ "a") ≡ ⟨⟩
    (⟨a: 1⟩ ∩ []) ≡ ⟨⟩
    (⟨a: 1⟩ ∖ []) ≡ ⟨a: 1⟩
    (⟨⟩ ∪ ⟨a: 1⟩) ≡ ⟨a: 1⟩
    (⟨a: 1⟩ ∪ ⟨a: "Ada"⟩) ≡ ⟨a: "Ada"⟩
    (⟨job: ⟨id: 3⟩⟩ ∪ ⟨job: ⟨ready: true⟩⟩) ≡ ⟨job: ⟨ready: true⟩⟩
`)
	record := func(m map[string]int, computed bool) string {
		var fields []string
		for key, value := range m {
			if computed {
				key = "(" + strconv.Quote(key) + ")"
			}
			fields = append(fields, fmt.Sprintf("%s: %d", key, value))
		}
		sort.Strings(fields)
		return "⟨" + strings.Join(fields, ", ") + "⟩"
	}
	const count = 51
	for i := 0; i < count; i++ {
		a, b, union, keep, drop := map[string]int{}, map[string]int{}, map[string]int{}, map[string]int{}, map[string]int{}
		for j, n := 0, rng.Intn(10); j < n; j++ {
			key := fmt.Sprintf("f%d", rng.Intn(8))
			a[key] = rng.Intn(999)
			union[key] = a[key]
		}
		var names []string
		for j, n := 0, rng.Intn(10); j < n; j++ {
			key := fmt.Sprintf("f%d", rng.Intn(8))
			names = append(names, strconv.Quote(key))
			b[key] = rng.Intn(999)
			union[key] = b[key]
		}
		for key, v := range a {
			if _, ok := b[key]; ok {
				keep[key] = v
			} else {
				drop[key] = v
			}
		}
		fmt.Fprintf(&code, `"Random record case %d" ⊨
    a ← %s
    b ← %s
    names ← [%s]
    (a ∪ b) ≡ %s
    (a ∩ names) ≡ %s
    (a ∖ names) ≡ %s
    a ≡ %s
    b ≡ %s
`, i, record(a, true), record(b, true), strings.Join(names, " ⋄ "), record(union, false), record(keep, false), record(drop, false), record(a, false), record(b, false))
	}
	app := source(t, code.String())
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), fmt.Sprintf("%d passed", count+1))
	}
}

func testNamedFaults(t *testing.T) {
	var code strings.Builder
	code.WriteString(`key ← "x"
a ← ⟨x: 1⟩
Try i ←
`)
	cases := []string{
		`a.("no")`, `a.(2)`, `a.("")`, `a.("a.b")`,
		`⟨(key): 1, x: 2⟩`, `⟨x: 2, (key): 1⟩`, `⟨(key): 3, ("x"): 2⟩`,
		`⟨("a.b"): 1⟩`, `⟨(""): 1⟩`, `⟨(2): 1⟩`,
		`⍙ 3`, `⍙ [1]`, `(3 ⍙ a).exists`, `(".a" ⍙ a).value`, `("x." ⍙ a).exists`,
		`"x..y" ⍙ a`, `(_[0] ⍙ a).exists`, `{⍵}⌾_.("a.b") a`, `a ∩ [1]`, `a ∖ 1`,
		`a ∪ 1`, `a ∪ [a]`, `a ∩ (1‿1 ⍴ ["x"])`,
	}
	for i, expr := range cases {
		fmt.Fprintf(&code, "    i ≡ %q : %s\n", strconv.Itoa(i), expr)
	}
	code.WriteString(`    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	compareFaults(t, code.String(), len(cases), "")
	for _, bad := range []string{`a ← ⟨("x") 3⟩`, `a ← ⟨(1):⟩`, `a ← ⟨(1: 2⟩`,
		`a ← ⟨x: 2, ("y"): 1, x: 3⟩`, `a ← b.()`, `Read ⟨("id"): key⟩ ← key`} {
		reject(t, "check", source(t, bad+"\n"))
	}
}
