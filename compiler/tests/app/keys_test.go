package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestKeyIndex(t *testing.T) {
	t.Run("closures", testIndexClosures)
	t.Run("generated", testRepeatedSearch)
	t.Run("maps", testCompoundMaps)
	t.Run("faults", testIndexFaults)
	t.Run("duplicates", testFirstDuplicate)
	t.Run("projection", testIndexProjection)
}

func testIndexClosures(t *testing.T) {
	app := source(t, `Make keys ←
    Find q ← keys ⍳ q
    Inside q ← q ∊ keys
    ⟨find: Find, inside: Inside⟩
items ← 5‿¯7‿5‿3
first ← Make items
Find ← first.find
Inside ← first.inside
other ← Make {9}⌾_[0] items
Later ← other.find
never ← Make 7
"Captured arguments are immutable, local and lazy" ⊨
    (Find 5) ≡ ⟨found: 0⟩
    (Later 5) ≡ ⟨found: 2⟩
    (Find 9) ≡ ⟨absent: ⟨⟩⟩
    (Find ¯7) ≡ ⟨found: 1⟩
    Inside 5
    ¬ Inside 9
    q ← (2‿3 ⍴ 3‿0‿5‿¯7‿¯6‿7)@[x,y]
    (Inside q) ≡ q ∊ items
    (Find q) ≡ items ⍳ q
    (Inside ℤ[x:2,y:·]) ≡ flag[x:2,y:·]
    (Find 0 ↑ items) ≡ items ⍳ 0 ↑ items

Check options ←
    p ← Make options.keys
    Search ← p.find
    Have ← p.inside
    ((Search options.q) ≡ options.keys ⍳ options.q) ∧ (Have options.q) ≡ options.q ∊ options.keys

"Search preserves signed zeros, equal NaNs, labels, bytes and big integers" ⊨
    a ← f64 ⊥ ⊤ 9218868437227405313u64
    b ← f64 ⊥ ⊤ 18446744073709551615u64
    Check ⟨keys: ¯0f64‿a‿0f64‿b, q: b‿0f64‿¯0f64‿1f64⟩
    Check ⟨keys: b"aaabxyz", q: b"abAxyxy"⟩
    Check ⟨keys: (1i32‿2i32‿1i32)@[i], q: ¯2i32‿2i32‿1i32⟩
    Check ⟨keys: true‿false, q: true‿true‿false⟩
    Check ⟨keys: 0 ↑ [5], q: 1‿3‿5⟩
    Check ⟨keys: "red"‿"blue"‿"red", q: "red"‿"blue"‿"earth"⟩
    Check ⟨keys: 922337203685477580812345‿1‿2, q: 922337203685477580812345‿1⟩

"Guarded and reversed roles stay ordinary equations" ⊨
    keys ← 1‿2‿3
    Guard x ←
        x ≡ 2 : ⟨found: 9⟩
        keys ⍳ x
    Opposite q ← q ⍳ keys
    (Guard 2) ≡ ⟨found: 9⟩
    (Guard 1) ≡ ⟨found: 0⟩
    (Opposite 3‿1‿2) ≡ (3‿1‿2) ⍳ keys
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	if n := strings.Count(ir, "hp_index_rule "); n != 2 {
		t.Fatalf("expected two prepared equations, got %d", n)
	}
	excludeText(t, run(t, "explain", app, "--tests", "--ir", "--no-opt"), "hp_index_rule ")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "3 passed")
	}
}

// A Go map gives an independent first-occurrence oracle. Sparse keys
// have identical low bits to stress collision resolution.
func testRepeatedSearch(t *testing.T) {
	r := rand.New(rand.NewSource(318))
	var code strings.Builder
	code.WriteString(`Read location ←
    location ≡ ⟨absent: ⟨⟩⟩ : ¯1
    location.found
Check data ←
    keys ← data.keys
    Find q ← keys ⍳ q
    Inside q ← q ∊ keys
    actual ← Read¨ Find data.queries
    (actual ≡ data.positions) ∧ ((Inside data.queries) ≡ data.positions ≥ 0) ∧ (Read Find data.queries[0]) = data.positions[0]
`)
	numeral := func(n int) string { return strings.ReplaceAll(strconv.Itoa(n), "-", "¯") }
	for i, step := range []int{1, 1 << 28, 1 << 42} {
		keys := make([]string, 1311)
		first := map[int]int{}
		for j := range keys {
			k := (r.Intn(1024) - 512) * step
			if _, ok := first[k]; !ok {
				first[k] = j
			}
			keys[j] = numeral(k)
		}
		queries := make([]string, 731)
		positions := make([]string, len(queries))
		for j := range queries {
			k := (r.Intn(1024) - 512) * step
			queries[j] = numeral(k)
			v, ok := first[k]
			if !ok {
				v = -1
			}
			positions[j] = numeral(v)
		}
		fmt.Fprintf(&code, `"queries %d" ⊨
    Check ⟨keys: %s, queries: %s, positions: %s⟩
`, i, strings.Join(keys, "‿"), strings.Join(queries, "‿"), strings.Join(positions, "‿"))
	}
	app := source(t, code.String())
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "3 passed")
	}
}

func testCompoundMaps(t *testing.T) {
	app := source(t, `Pair x ← ⟨key: ⟨group: 31 ∣ x, codes: x‿(1 + x)⟩, value: 3 × x⟩
"Structural keys retain their first index" ⊨
    rows ← Pair¨ ⍳ 1025
    ⟨built: map⟩ ↞ std.collections.map.Build rows
    (map std.collections.map.Lookup (Pair 1024).key) ≡ ⟨found: 3072⟩
    (map std.collections.map.Lookup (Pair 1055).key) ≡ ⟨absent: ⟨⟩⟩
    (std.collections.map.Build rows , rows[5‿7]) ≡ ⟨duplicate: ⟨key: (Pair 5).key, first: 5, again: 1025⟩⟩
    later ← map std.collections.map.Put ⟨key: (Pair 1024).key, value: 0⟩
    (later std.collections.map.Lookup (Pair 1024).key) ≡ ⟨found: 0⟩
    (map std.collections.map.Lookup (Pair 1024).key) ≡ ⟨found: 3072⟩

"Column and row layouts yield identical keys" ⊨
    left ← ⟨a: 1, b: "a"⟩‿⟨a: 2, b: "b"⟩
    right ← std.data.table.FromColumns std.data.table.ToColumns left
    ⟨built: original⟩ ↞ std.collections.map.Build [⟨key: left, value: b"ok"⟩]
    (original std.collections.map.Lookup right) ≡ ⟨found: b"ok"⟩
    (⊒ (⊂ left)‿(⊂ right)) ≡ 0‿1

"Maps use structural float identity" ⊨
    a ← f32 ⊥ ⊤ 2139095041u32
    b ← f32 ⊥ ⊤ 4294967295u32
    entries ← ⟨key: ¯0f32, value: 1⟩‿⟨key: 0f32, value: 2⟩‿⟨key: a, value: 3⟩
    ⟨built: map⟩ ↞ std.collections.map.Build entries
    (map std.collections.map.Lookup ¯0f32) ≡ ⟨found: 1⟩
    (map std.collections.map.Lookup 0f32) ≡ ⟨found: 2⟩
    (map std.collections.map.Lookup b) ≡ ⟨found: 3⟩
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_index_rule ", "hp_box_field ", "hp_first_duplicate ", "shared search index")
	excludeText(t, ir, "hp_std_map_")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "3 passed")
	}
}

func testFirstDuplicate(t *testing.T) {
	app := source(t, `First keys ← (⊒ keys) ⍳ 1
Second keys ← (⊒ keys) ⍳ 2
Box row ← ⊂ row.id
Check keys ←
    Inside x ← x ∊ keys
    repeated ← (⊒ keys) ⍳ 1
    repeated ≡ ⟨absent: ⟨⟩⟩ : false
    Inside keys[repeated.found]
"Duplicate locations preserve first repeats" ⊨
    (First 1‿3‿0‿3‿1) ≡ ⟨found: 3⟩
    (First (b"4554")@[row]) ≡ ⟨found: 2⟩
    (First ⍳ 128) ≡ ⟨absent: ⟨⟩⟩
    (First []) ≡ ⟨absent: ⟨⟩⟩
    (First true‿false‿false‿true) ≡ ⟨found: 2⟩
    (Second 1‿2‿1‿1) ≡ ⟨found: 3⟩
    Check 7i32‿8i32‿7i32
    Check "b"‿"a"‿"a"
"Entire fields survive boxing" ⊨
    rows ← ⟨id: 1‿2⟩‿⟨id: 2‿3⟩
    (Box¨ rows) ≡ (⊂ 1‿2)‿(⊂ 2‿3)
    (Box¨ rows[0]) ≡ ⊂ 1‿2
    (Box¨ 0 ↑ rows) ≡ 0 ↑ [⊂ 1‿2]
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "without ordinal array", "shared search index", "hp_occurrences ", "hp_box_field ")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}
}

func testIndexFaults(t *testing.T) {
	compareFaults(t, `Invalid x ←
    Find q ← x ⍳ q
    Find 1
Identity x ← x
Try i ←
    keys ← 1‿3‿5
    Find q ← keys ⍳ q
    Have q ← q ∊ keys
    row ← ⟨key: 1, value: 1⟩
    empty ← 0 ↑ [row]
    ⟨built: m⟩ ↞ std.collections.map.Build empty
    i ≡ "0" : Invalid 2
    i ≡ "1" : Invalid 1‿3 ⍴ keys
    i ≡ "2" : Find "bad"
    i ≡ "3" : Have 1i32
    i ≡ "4" : m std.collections.map.Lookup "bad"
    i ≡ "5" : m std.collections.map.Put ⟨key: 2, value: "bad"⟩
    i ≡ "6" : std.collections.map.Build [row]@[label]
    i ≡ "7" : std.collections.map.Build [⟨key: 7⟩]
    i ≡ "8" : std.collections.map.Build [⟨key: Identity, value: 7⟩]
    i ≡ "9" : std.collections.map.Entries ⟨rows: [row], find: Find⟩
    i ≡ "10" : std.collections.map.Build 0 ↑ [⟨value: 1⟩]
    i ≡ "11" : (⊒ 9) ⍳ 1
    i ≡ "12" : {⊂ ⍵.bad}¨ [row]
    0
⎕ Main env ⇐
    show ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 13, "")
}

func testIndexProjection(t *testing.T) {
	app := source(t, `Make keys ←
    Find key ← keys ⍳ key
    Find
spec Read x ←
    Seek ← spec.search
    ⟨found: i⟩ ↞ Seek x
    ⟨found: spec.data[i]⟩
spec Name x ←
    Seek ← spec.search
    ⟨found: i⟩ ↞ Seek ⊂ x
    ⟨found: spec.names[i].value⟩
Override x ← ⟨found: 2⟩
Absent x ← ⟨other: x⟩
"Ordinary indexed and boxed search continuations" ⊨
    keys ← 1‿7000‿2‿1
    data ← 30‿70‿80‿200
    spec ← ⟨search: (Make keys), data: data⟩
    (spec Read 1) ≡ ⟨found: 30⟩
    (spec Read 7000) ≡ ⟨found: 70⟩
    (spec Read 3) ≡ ⟨absent: ⟨⟩⟩
    names ← ↑ ⟨value: "L"‿"M"‿"R"‿"N"⟩
    boxed ← ⟨search: (Make ⊂¨ keys), names: names⟩
    (boxed Name 1) ≡ ⟨found: "L"⟩
    (boxed Name 7000) ≡ ⟨found: "M"⟩
    (boxed Name 3) ≡ ⟨absent: ⟨⟩⟩
    ordinary ← {⟨value: ⍵⟩}¨ names.value
    (⟨search: boxed.search, names: ordinary⟩ Name 2) ≡ ⟨found: "R"⟩
    (⟨search: boxed.search⟩ Name 3) ≡ ⟨absent: ⟨⟩⟩
    (⟨search: Override, names: names⟩ Name 1) ≡ ⟨found: "R"⟩
    (⟨search: Absent⟩ Read 1) ≡ ⟨other: 1⟩
"Box contents need a uniform primitive form" ⊨
    items ← (⊂ 1)‿(⊂ 2)‿(⊂ 3)
    queries ← (⊂ 2)‿(⊂ [2])‿(⊂ 2u8)‿(⊂ "2")‿(⊂ 2)
    Find ← Make items
    (Find queries) ≡ items ⍳ queries
    Wide ← Make queries
    (Wide items) ≡ queries ⍳ items
    names ← ⟨value: "x"⟩‿⟨value: "y"⟩‿⟨value: "z"⟩
    (⟨search: Find, names: names⟩ Name 2) ≡ ⟨found: "y"⟩
    textKeys ← "a"‿"c"‿"b"
    words ← ⟨search: (Make ⊂¨ textKeys), names: names⟩
    (words Name "c") ≡ ⟨found: "y"⟩
    (words Name "z") ≡ ⟨absent: ⟨⟩⟩
    frames ← (⊂ [1])‿(⊂ [2])
    (⟨search: (Make frames), names: names⟩ Name [2]) ≡ ⟨found: "y"⟩
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	if n := strings.Count(ir, "hp_index_value "); n != 2 {
		t.Fatalf("got %d lookup continuations\n%s", n, ir)
	}
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "2 passed")
	}

	compareFaults(t, `Lookup spec ←
    Find ← spec.search
    ⟨found: n⟩ ↞ Find ⊂ spec.key
    ⟨found: spec.rows[n].name⟩
Try i ←
    keys ← (⊂ 1)‿(⊂ 2)
    Find q ← keys ⍳ q
    spec ← ⟨search: Find, key: 2⟩
    i ≡ "0" : Lookup spec
    i ≡ "1" : Lookup spec ∪ ⟨rows: [⟨name: "only"⟩]⟩
    i ≡ "2" : Lookup spec ∪ ⟨key: "x"⟩
    i ≡ "3" : Lookup spec ∪ ⟨rows: (⟨no: 1⟩‿⟨no: 2⟩)⟩
    i ≡ "4" : Lookup spec ∪ ⟨rows: 2⟩
    i ≡ "5" : Lookup spec ∪ ⟨search: 3⟩
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 6, "")
}
