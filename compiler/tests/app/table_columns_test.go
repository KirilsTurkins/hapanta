package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestTableColumns(t *testing.T) {
	t.Run("join", testColumnJoin)
	t.Run("positions", testSearchPositions)
	t.Run("indexed-fields", testIndexedFields)
	t.Run("masked-text", testMaskedTextColumns)
	t.Run("faults", testPositionFaults)
}

func testColumnJoin(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Join data ←
    left ← ↑ ⟨index: ((⍳ ≢ data.orders)@[order]), product: (data.orders@[order])⟩
    right ← ↑ ⟨id: (data.ids@[product]), price: ((⍳ ≢ data.ids)@[product])⟩
    ⟨joined: list⟩ ↞ std.data.table.Join ⟨rows: left, lookup: right, key: _.product, by: _.("id"), duplicates: "reject"⟩
    label ← (@ list) ≡ ["order"]
    same ← list.left ≡ left
    product ← list.right.id ≡ left.product
    result ← list.right.price ≡ data.answer@[order]
    label ∧ same ∧ product ∧ result
"Columns, row fallback and nested access" ⊨
    l ← ↑ ⟨id: 5‿2‿2‿8, event: b"abcd"⟩
    r ← ↑ ⟨id: 2‿8‿5, price: 180‿40‿90⟩
    spec ← ⟨rows: l, key: _.id, lookup: r, by: _.id, duplicates: "reject"⟩
    list ← (std.data.table.Join spec).joined
    list.left ≡ l
    list.right.price ≡ 90‿180‿180‿40
    (⌽ list).right.price ≡ 40‿180‿180‿90
    list[2].left.event ≡ 99u8
    unique ← [list[0]] , list[1…4]
    unique ≡ list
    (↑ list).right ≡ list.right
    ∧/ (list ∊ unique)
    (0 ↑ list).right.price ≡ ⍳ 0
    extended ← spec ∪ ⟨rows: (l , [⟨id: 6, event: 101u8⟩])⟩
    (std.data.table.Join extended).missing ≡ ⟨key: 6, position: 4⟩
    (std.data.table.Join extended ∪ ⟨missing: "skip"⟩).joined ≡ list
    dup ← std.data.table.Join spec ∪ ⟨lookup: (r , r), key: _.noSuchField⟩
    dup ≡ ⟨duplicate: ⟨key: 2, first: 0, again: 3⟩⟩
    (⍙ _.order.("id")) ≡ "order"‿"id"
    (⍙ _.order[0]) ≡ 0 ↑ [""]
    change ← {⍵ + 1}⌾_[2].right.price list
    change.right.price ≡ 90‿180‿181‿40
    list.right.price ≡ 90‿180‿180‿40
"Views with indices, compound keys and non-column selectors keep row order" ⊨
    a ← ⟨id: 5‿1⟩
    b ← ⟨id: 9‿2⟩
    c ← ⟨id: [9]⟩
    d ← ⟨id: 9‿3⟩
    query ← ⟨rows: b‿a, key: _.id[1], lookup: a‿b, by: _.id[1], duplicates: "reject"⟩
    (std.data.table.Join query).joined.right ≡ b‿a
    (std.data.table.Join query ∪ ⟨key: _.id, by: _.id⟩).joined.right ≡ b‿a
    dup ← std.data.table.Join query ∪ ⟨lookup: (a‿b‿a‿c)⟩
    dup ≡ ⟨duplicate: ⟨key: 1, first: 0, again: 2⟩⟩
    miss ← std.data.table.Join query ∪ ⟨rows: (d‿c)⟩
    (std.data.table.Join query ∪ ⟨rows: (d‿b), missing: "skip"⟩).joined.right ≡ [b]
    miss ≡ ⟨missing: ⟨key: 3, position: 0⟩⟩
    fallback ← std.data.table.Join query ∪ ⟨lookup: [⟨id: 1⟩], by: _.id⟩
    fallback ≡ ⟨missing: ⟨key: 2, position: 0⟩⟩
`)
	rng := rand.New(rand.NewSource(78))
	cases := 0
	for _, n := range []int{1, 2, 63, 256, 1025} {
		ids := rng.Perm(n)
		positions := make([]int, n*3+1)
		orders := make([]int, len(positions))
		for i := range positions {
			positions[i] = rng.Intn(n)
			orders[i] = ids[positions[i]]
		}
		for _, kind := range []string{"ℤ", "i32", "u16", "text", "f64"} {
			vector := func(xs []int) string {
				words := make([]string, len(xs))
				for i, x := range xs {
					switch kind {
					case "ℤ":
						words[i] = strconv.Itoa(x)
					case "text":
						words[i] = strconv.Quote(fmt.Sprintf("SKU-β%d", x))
					default:
						words[i] = strconv.Itoa(x) + kind
					}
				}
				if len(xs) == 1 {
					return "[" + words[0] + "]"
				}
				return strings.Join(words, "‿")
			}
			fmt.Fprintf(&code, "\"%s %d rows\" ⊨ Join ⟨ids: %s, orders: %s, answer: %s⟩\n", kind, n, vector(ids), vector(orders), ordinalStrand(positions))
			cases++
		}
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_positions ", "hp_select_field ")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), fmt.Sprintf("%d passed", cases+2))
	}
}

func testSearchPositions(t *testing.T) {
	app := source(t, `a Locate b ← (a ⍳ b).found
"Projection after search" ⊨
    keys ← 4‿2‿4‿3
    (keys Locate 4) ≡ 0
    (keys Locate 2) ≡ 1
    queries ← (2‿2 ⍴ 3‿4‿2‿2)@[x,y]
    (keys Locate queries) ≡ (2‿2 ⍴ 3‿0‿1‿1)@[x,y]
    (b"abcda" Locate b"dbbca") ≡ 3‿1‿1‿2‿0
    (true‿false Locate false‿true‿false) ≡ 1‿0‿1
    (0f64‿¯0f64 Locate ¯0f64‿0f64) ≡ 1‿0
    (0r1‿1r2 Locate 1r2‿0r1) ≡ 1‿0
    ((⊂ [1])‿(⊂ [2]) Locate [(⊂ [2])]) ≡ [1]
    (⟨id: 1⟩‿⟨id: 2⟩ Locate [⟨id: 2⟩]) ≡ [1]
    (0u64‿18446744073709551615u64 Locate [18446744073709551615u64]) ≡ [1]
"Read one field across named and positional frames" ⊨
    rows ← ↑ ⟨id: (⍳ 5), event: b"abcde"⟩
    rows[2].id ≡ 2
    rows[2‿4].event ≡ b"ce"
    rows[1…3].event ≡ b"bc"
    rows[¯1].id ≡ 4
    rows[ℤ].id ≡ ℤ
    rows[0 ↑ [2]].id ≡ ⍳ 0
    rows[false‿true‿false‿true‿false].event ≡ b"bd"
    list ← ↑ ⟨a: rows, b: (⌽ rows)⟩
    list[1].a.id ≡ 1
    list[0].b.id ≡ 4
`)
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
}

func testIndexedFields(t *testing.T) {
	const helpers = `i Code rows ← rows[i].code
i Key rows ← rows[i].key
i Title rows ← rows[i].("long title")
i Count rows ← rows[i].count
i Flag rows ← rows[i].active
i Nest rows ← rows[i].nested.value
AsRow row ← ⟨code: row.code, key: row.key⟩
mask Issue rows ←
    bad ← ⍸ mask
    selected ← (128 ⌊ ≢ bad) ↑ bad
    (AsRow¨ rows[selected])[0].code
⎕ i Saved rows ←
    key ← rows[i].key
    _ ← ⎕ std.io.console.Print key ≡ "λ"
    ⟨key: key, code: rows[i].code⟩
rows ← [⟨code: "ok", key: ""⟩ ⋄ ⟨code: "ß", key: "λ"⟩ ⋄ ⟨code: "fail", key: "id"⟩]
info ← ↑ ⟨code: b"xyz", count: 15‿25‿35, key: ""‿"λ"‿"id", active: true‿false‿true, ("long title"): "foo"‿"bar"‿"baz"⟩
out ← ⎕ 1 Saved rows
`
	checks := []string{
		`out ≡ ⟨key: "λ", code: "ß"⟩`,
		`(¯1 Code rows) ≡ "fail"`,
		`(0 Key rows) ≡ ""`,
		`(¯2 Key rows) ≡ "λ"`,
		`(1u8 Code info) ≡ 121u8`,
		`(2u32 Code info) ≡ 122u8`,
		`(1u64 Key info) ≡ "λ"`,
		`(¯1i64 Count info) ≡ 35`,
		`(2 Title info) ≡ "baz"`,
		`(1 Flag info) ≡ false`,
		`(1 Key rows@[item]) ≡ "λ"`,
		`(2 Count info@[item]) ≡ 35`,
		`(1 Nest [⟨nested: ⟨value: 7⟩⟩ ⋄ ⟨nested: ⟨value: 8⟩⟩]) ≡ 8`,
		`(2‿0‿2 Code rows) ≡ "fail"‿"ok"‿"fail"`,
		`(false‿true‿false Code info) ≡ b"y"`,
		`(false‿true‿true Issue rows) ≡ "ß"`,
		`(true‿true‿true Issue rows) ≡ "ok"`,
		`(false‿false‿true Issue rows) ≡ "fail"`,
	}
	var body strings.Builder
	body.WriteString(helpers)
	for _, q := range checks {
		fmt.Fprintln(&body, "⎕ std.io.console.Print", q)
	}
	app := source(t, body.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Code  indexed field reads=1", "Key  indexed field reads=1", "Issue  maps over positions=1", "Issue  indexed field reads=1", "Count  indexed field reads=1", "hp_select_field")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), strings.Fields(strings.Repeat("true ", 1+len(checks))))
	}
	compareFaults(t, `i Bad rows ← rows[i].absent
i Take rows ← rows[i].name
⎕ i Saved rows ←
    _ ← ⎕ std.io.console.Print "entered"
    i Bad rows
⎕ Main env ⇐
    records ← [⟨name: "first"⟩ ⋄ ⟨name: "second"⟩]
    choose ← env.argv[0]
    choose ≡ "0" : ⎕ 2 Saved records
    choose ≡ "1" : ⎕ 1 Saved records
    choose ≡ "2" : ⎕ std.io.console.Print ¯3 Take records
    choose ≡ "3" : ⎕ std.io.console.Print 3u32 Take records
    choose ≡ "4" : ⎕ std.io.console.Print 0 Bad 0 ↑ records
    ⎕ std.io.console.Print "name" Take records
`, 6, "program.hap")
}

func testPositionFaults(t *testing.T) {
	var body strings.Builder
	body.WriteString(`rows ← ↑ ⟨code: b"abc", id: (⍳ 3)⟩
Try i ←
`)
	cases := []string{`(b"ab" ⍳ b"c").found`, `(b"ab" ⍳ b"aac").found`, `(1‿2 ⍳ 3).found`,
		`(1‿2 ⍳ 1‿2‿3).found`, `(1‿2 ⍳ [true]).found`, `(1 ⍳ [1]).found`, `(b"" ⍳ b"x").found`,
		`rows[3].id`, `rows[¯4].id`, `rows[¯4].missing`, `rows[0].missing`, `rows[3‿0].code`,
		`rows[0…4].code`, `rows["id"].code`, `rows[true‿false].id`}
	for i, expr := range cases {
		fmt.Fprintf(&body, "    i ≡ %q : %s\n", strconv.Itoa(i), expr)
	}
	body.WriteString(`    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	compareFaults(t, body.String(), len(cases), "")
}

// Compare selection from array-of-record and columnar sources at the
// transfer boundaries of transient storage. Include non-ASCII and empty
// strings so a descriptor cannot borrow the wrong row.
func testMaskedTextColumns(t *testing.T) {
	const program = `Key n ←
    0 = 5 ∣ n : ""
    "α" , std.text.Show n
Row i ← ⟨index: i, word: Key i⟩
Filtered rows ←
    mask ← (2 = 3 ∣ rows.index) ∨ 1 = 7 ∣ rows.index
    data ← rows.word[mask]
    selected ← rows.word[⍸ mask]
    data ≢ selected : "mismatch"
    (std.text.Show ≢ data) , ":" , "," std.text.Join data
Evaluate line ←
    n ← (ℤ std.math.number.Parse line).number
    ids ← ⍳ n
    ordinary ← Filtered Row¨ ids
    columns ← Filtered ↑ ⟨index: ids, word: Key¨ ids⟩
    ordinary ≢ columns : "layout"
    ordinary
`
	var inputs, expected []string
	for _, n := range []int{1, 2, 3, 7, 31, 32, 63, 64, 65, 66, 100, 127, 128, 129, 130, 255, 256, 257, 511, 512, 1023, 1024, 1025, 2048, 4095, 4096, 4097, 8200} {
		var words []string
		for i := 0; i < n; i++ {
			if i%3 != 2 && i%7 != 1 {
				continue
			}
			w := ""
			if i%5 != 0 {
				w = "α" + strconv.Itoa(i)
			}
			words = append(words, w)
		}
		inputs = append(inputs, strconv.Itoa(n))
		expected = append(expected, strconv.Itoa(len(words))+":"+strings.Join(words, ","))
	}
	checkLineApplication(t, program, inputs, expected)
}
