package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestRecordShapes(t *testing.T) {
	t.Run("fields", testVaryingFields)
	t.Run("columns", testRecordMix)
	t.Run("grouping", testGroupedFields)
	t.Run("faults", testFieldShapeErrors)
	t.Run("joins", testOrderedJoins)
	t.Run("growing", testGrowingIndex)
	t.Run("concurrent", testConcurrentIndex)
}

func testVaryingFields(t *testing.T) {
	app := source(t, `Make n ← ⟨index: n, data: ((⍳ n)@[point]), meta: ⟨used: n, all: (2‿n ⍴ ⍳ 2 × n)⟩⟩
wide ← Make 4
short ← Make 1
rows ← wide‿short
schema ← ⟨index: ℤ, data: ℤ[point:·], meta: ⟨used: ℤ, all: ℤ[2,·]⟩⟩
"Only the varying extents become unknown" ⊨
    (∷ rows) ≡ schema[2]
    (∷ Make¨ 0‿2‿8‿5) ≡ schema[4]
    (∷ [wide] , [short]) ≡ schema[2]
    (∷ rows[0 ↑ [0]]) ≡ schema[0]
    (∷ rows[1]) ≡ ∷ short
    rows.index ≡ 4‿1
    rows[0].meta.all ≡ 2‿4 ⍴ ⍳ 8
    rows[1].meta.all ≡ 2‿1 ⍴ ⍳ 2
    (∷ {⊂ ⍵.data}¨ rows) ≡ ∷ [⊂ wide.data] , [⊂ short.data]
    ({⊂ ⍵.data}¨ rows) ≡ (⊂ wide.data)‿(⊂ short.data)
    rows ≡ Make¨ 4‿1

a Append n ←
    n = 0 : a
    next ← a , [Make n]
    next Append n - 1
"Retained snapshots keep their own field schema" ⊨
    base ← [Make 2]
    result ← base Append 400
    (∷ base) ≡ ∷ [Make 2]
    (∷ result) ≡ schema[401]
    result[400] ≡ short
    base[0] ≡ Make 2
    result[1] ≡ Make 400
`)
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
}

func testRecordMix(t *testing.T) {
	app := source(t, `"Columns and rows interchange across arbitrary frames" ⊨
    shape ← 2‿3
    c ← ⟨word: ((shape ⍴ "a"‿"b"‿"c"‿"d"‿"e"‿"f")@[a,b]), id: ((shape ⍴ b"abcdef")@[a,b])⟩
    t ← ↑ c
    t.id ≡ c.id
    t.word ≡ c.word
    (↑ t) ≡ c
    (↑ ↑ t) ≡ t
    (⍉ t).id ≡ ⍉ c.id
    (↑ ⍉ t).word ≡ ⍉ c.word
    t[a: 0,b: 1] ≡ ⟨id: 98u8, word: "b"⟩

"Empty columns and form-only queries" ⊨
    item ← ⟨label: text, price: i32⟩
    fields ← ⟨label: text[line:·], price: i32[line:·]⟩
    (↑ fields) ≡ item[line:·]
    (↑ item[line:·]) ≡ fields
    empty ← ⟨label: ((0 ↑ [""])@[line]), price: ((0 ↑ [0i32])@[line])⟩
    rows ← std.data.table.FromColumns empty
    (∷ rows) ≡ item[line:0]
    (↑ rows) ≡ empty
    (std.data.table.ToColumns rows) ≡ empty

"Non-numeric record fields and boxes" ⊨
    keys ← ⟨p: 9⟩‿⟨p: 7⟩
    buffers ← (⊂ b"a")‿(⊂ b"abc")
    c ← ⟨key: keys, data: buffers⟩
    t ← ↑ c
    (↑ t) ≡ c
    t[0].key ≡ keys[0]
    (⊃ t[1].data) ≡ b"abc"
    (↑ (⊂ 1‿3)‿(⊂ 5‿7)) ≡ [1‿3 ⋄ 5‿7]
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_mix ")
	excludeText(t, ir, "hp_std_table_FromColumns", "hp_std_table_ToColumns")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "3 passed")
	}
}

// The selector returns a complete array as a single key. Recreate
// every group independently, preserving the original row numbers.
func testGroupedFields(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Pair row ← row.kind‿(1 + row.kind)
Make p ←
    rows ← ↑ ⟨kind: (p@[event]), id: ((⍳ ≢ p)@[event])⟩
    std.data.table.GroupBy ⟨key: Pair, rows: rows⟩
"Empty groupings keep the group axis" ⊨
    empty ← 0 ↑ [⟨k: 9, v: "empty"⟩]
    a ← std.data.table.GroupBy ⟨key: _.k, rows: empty⟩
    (@ a) ≡ ["group"]
    (≢ a) = 0
    a.key ≡ (0 ↑ [0])@[group]
    b ← std.data.table.GroupBy ⟨key: _.k, rows: []⟩
    (@ b) ≡ ["group"]
    (≢ b) = 0
`)
	r := rand.New(rand.NewSource(71))
	for j, n := range []int{1, 2, 7, 28, 257, 1027} {
		keys := make([]int, n)
		var order []int
		groups := map[int][]int{}
		for i := range keys {
			k := r.Intn(1 + j*j)
			keys[i] = k
			if len(groups[k]) == 0 {
				order = append(order, k)
			}
			groups[k] = append(groups[k], i)
		}
		fmt.Fprintf(&code, `"groups %d" ⊨
    g ← Make %s
    (≢ g) = %d
`, n, ordinalStrand(keys), len(order))
		for i, k := range order {
			fmt.Fprintf(&code, `    g[group: %d].key ≡ %d‿%d
    g[group: %d].rows.id ≡ (%s)@[event]
`, i, k, k+1, i, ordinalStrand(groups[k]))
		}
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_group_values ")
	excludeText(t, ir, "hp_std_table_GroupBy")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "7 passed")
	}
}

// An invalid selector after the first rejection must never be reached.
func testOrderedJoins(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Danger row ←
    row.id = ¯1 : 1 ÷ 0
    row.id
Row n ← ⟨id: n, value: n × 7⟩
two ← Row 2
bad ← Row ¯1
left ← (Row¨ 7‿¯1)@[line]
right ← (two‿two‿bad)@[key]
"Reject the earliest right duplicate or left miss before any later call" ⊨
    dup ← std.data.table.Join ⟨rows: [bad], key: Danger, lookup: right, by: Danger, duplicates: "reject"⟩
    dup ≡ ⟨duplicate: ⟨key: 2, first: 0, again: 1⟩⟩
    miss ← std.data.table.Join ⟨rows: left, key: Danger, lookup: [two], by: Danger, duplicates: "reject"⟩
    miss ≡ ⟨missing: ⟨key: 7, position: 0⟩⟩
    missing ← std.data.table.ExpandJoin ⟨rows: left, key: Danger, lookup: two‿two, by: Danger⟩
    missing ≡ miss
    late ← std.data.table.Join ⟨rows: [bad], key: Danger, lookup: (Row¨ (⍳ 1000) , 777‿¯1), by: Danger, duplicates: "reject"⟩
    late ≡ ⟨duplicate: ⟨key: 777, first: 777, again: 1000⟩⟩

"Empty inputs need no phantom rows" ⊨
    blank ← 0 ↑ left
    ⟨joined: a⟩ ↞ std.data.table.Join ⟨rows: blank, key: Danger, lookup: [two], by: Danger, duplicates: "reject"⟩
    (≢ a) = 0
    (@ a) ≡ ["line"]
    a.left ≡ blank
    a.right ≡ blank
    ⟨joined: b⟩ ↞ std.data.table.ExpandJoin ⟨rows: blank, key: Danger, lookup: 0 ↑ right, by: Danger⟩
    b ≡ a
    ⟨joined: c⟩ ↞ std.data.table.Join ⟨rows: [], key: Danger, lookup: [], by: Danger, duplicates: "reject"⟩
    (≢ c) = 0
    gap ← std.data.table.ExpandJoin ⟨rows: [two], key: Danger, lookup: [], by: Danger⟩
    gap ≡ ⟨missing: ⟨key: 2, position: 0⟩⟩

Join x ←
    l ← ↑ ⟨k: (x.a@[l]), pos: ((⍳ ≢ x.a)@[l])⟩
    r ← ↑ ⟨k: (x.b@[r]), pos: ((⍳ ≢ x.b)@[r])⟩
    many ← std.data.table.ExpandJoin ⟨rows: l, key: _.k, lookup: r, by: _.k⟩
    ⟨joined: pairs⟩ ↞ many
    (pairs.left.pos ≡ (x.i@[l])) ∧ (pairs.right.pos ≡ (x.j@[l])) ∧ pairs.left.k ≡ pairs.right.k
`)
	r := rand.New(rand.NewSource(1845))
	for k := 1; k <= 8; k++ {
		a, b := make([]int, 20+k*7), make([]int, 15+k*4)
		for i := range a {
			a[i] = r.Intn(k)
		}
		for j := range b {
			b[j] = r.Intn(k)
			if j < k {
				b[j] = j
			}
		}
		var x, y []int
		for i, l := range a {
			for j, right := range b {
				if l == right {
					x = append(x, i)
					y = append(y, j)
				}
			}
		}
		fmt.Fprintf(&code, `"join %d" ⊨
    Join ⟨a: %s, b: %s, i: %s, j: %s⟩
`, k, ordinalStrand(a), ordinalStrand(b), ordinalStrand(x), ordinalStrand(y))
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_append_lookup ", "hp_index_rule ", "hp_tail_join ", "hp_join_tree ")
	excludeText(t, ir, "hp_std_table_")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "10 passed")
	}
}

func testGrowingIndex(t *testing.T) {
	app := source(t, `keys Add n ←
    n = 0 : keys
    k ← 4099 ∣ n
    hit ← keys ⍳ k
    hit ≢ ⟨absent: ⟨⟩⟩ : ⟨index: hit.found, keys: keys⟩
    (keys , [k]) Add n - 1
keys Change n ←
    n = 0 : keys
    hit ← keys ⍳ n
    n = 19 : ({1}⌾_[0] keys) Change n - 1
    hit ≢ ⟨absent: ⟨⟩⟩ : ⟨index: hit.found, item: n⟩
    (keys , [n]) Change n - 1
keys Branch n ←
    n = 0 : keys
    hit ← keys ⍳ n
    n = 19 : (⌽ keys) Branch n - 1
    hit ≢ ⟨absent: ⟨⟩⟩ : hit
    (keys , [n]) Branch n - 1
"Snapshots, updates and independent replacements invalidate cached prefixes" ⊨
    start ← 101 + ⍳ 14
    (start Change 20) ≡ ⟨index: 0, item: 1⟩
    (start Branch 102) ≡ ⟨found: 1⟩
    seed ← (1‿10) , 110 + ⍳ 14
    (seed Branch 20) ≡ ⟨found: 15⟩
    start ≡ 101 + ⍳ 14

"Repeated suffix extension crosses multiple index sizes" ⊨
    result ← (⍳ 0) Add 4100
    result.index = 0
    (≢ result.keys) = 4099
    result.keys[0] = 1
    result.keys[¯1] = 2
`)
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_append_lookup ", "hp_tail_join ")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
}

func testConcurrentIndex(t *testing.T) {
	app := source(t, `Build keys ←
    Find q ← keys ⍳ q
    Inside q ← q ∊ keys
    ⎕ Read n ←
        i ← 701 ∣ n
        hit ← Find i
        (Inside i) ∧ hit.found = 700 - i
    Read
Reader ← Build ⌽ ⍳ 701
"Shared lookup preparations are safe across worker tasks" ⊨
    result ← ⎕ std.task.EachBounded ⟨items: (⍳ 2048), run: Reader, limit: 6⟩
    ∧/ result
`)
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "1 passed")
	}
}

func testFieldShapeErrors(t *testing.T) {
	var body strings.Builder
	body.WriteString(`Try i ←
    a ← ⟨x: 2‿3⟩
    b ← ⟨x: [1]⟩
    z ← ⟨key: 1‿3, value: 1⟩
    w ← ⟨key: [1], value: 2⟩
`)
	failures := []string{
		"a‿⟨x: 3⟩",
		"a‿⟨x: [1i32]⟩",
		"a‿⟨x: ([1]@[a])⟩",
		"a‿⟨y: [1]⟩",
		"(a‿b).x",
		"↑ ⟨x: 1‿2, y: [3]⟩",
		"↑ ⟨x: 1‿2, y: (2‿3)@[a]⟩",
		"↑ ⟨x: 1, y: 3⟩",
		"std.data.table.FromColumns ⟨x: 1‿2 ⍴ 3‿4⟩",
		"std.data.table.ToColumns 1‿2",
		"std.data.table.GroupBy ⟨key: _.key, rows: z‿w⟩",
		"std.collections.map.Build z‿w",
		"std.collections.map.Build [z] , [w]",
		"{⟨x: ⍵⟩}¨ (⊂ 1)‿(⊂ 2i32)",
		"(0 ↑ [a]) , [b]",
	}
	for i, expr := range failures {
		fmt.Fprintf(&body, "    i ≡ %s : %s\n", strconv.Quote(strconv.Itoa(i)), expr)
	}
	body.WriteString(`    0
⎕ Main env ⇐
    show ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	compareFaults(t, body.String(), len(failures), "")
}
