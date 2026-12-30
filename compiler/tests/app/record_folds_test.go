package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestRecordFolds(t *testing.T) {
	t.Run("ordered", testRecordFoldOrder)
	t.Run("fields", testRecordFoldWidths)
	t.Run("fallback", testRecordFoldFallback)
	t.Run("faults", testRecordFoldFaults)
	t.Run("states", testRecordStates)
	t.Run("stateFaults", testRecordStateFaults)
}

func testRecordFoldOrder(t *testing.T) {
	app := source(t, `stats ← ⟨last: u8, sum: i32, wide: u64, seen: flag⟩
seed ← ⟨last: 7u8, sum: ¯9i32, wide: 18446744073709551615u64, seen: false⟩
s∷stats Read c∷u8 ←
    c = 99u8 : s
    c = 0u8 : ⟨last: 0u8, sum: 0i32, wide: s.wide, seen: true⟩
    delta ← (i32 std.math.number.Convert s.last).converted
    ⟨seen: s.seen, sum: s.sum + delta, wide: s.wide - 1u64, last: c⟩
Run bytes ← seed Read\ bytes
End bytes ← seed Read/ bytes
swap ← ⟨x: i64, y: i64⟩
s∷swap Move v∷i64 ←
    v = 0i64 : ⟨x: s.y, y: s.x⟩
    ⟨y: s.x, x: v⟩
"Columns, simultaneous assignments and lazy guards" ⊨
    input ← 3u8‿99u8‿0u8‿7u8‿8u8
    pasted ← Run input
    pasted.last ≡ 3u8‿3u8‿0u8‿7u8‿8u8
    pasted.sum ≡ ¯2i32‿¯2i32‿0i32‿0i32‿7i32
    pasted.seen ≡ false‿false‿true‿true‿true
    (End input) ≡ pasted[¯1]
    pasted[1].wide ≡ 18446744073709551614u64
    pasted[¯1].wide ≡ 18446744073709551612u64
    (Run 1 ↓ 4u8‿3u8‿99u8‿0u8‿7u8‿8u8) ≡ pasted
    edited ← {⍵ + 1i32}⌾_.sum pasted[1]
    edited.sum ≡ ¯1i32
    pasted[1].sum ≡ ¯2i32
"Names and forms" ⊨
    (End b"") ≡ seed
    (∷ Run b"") ≡ stats[0]
    (∷ Run b"abc"@[charPos]) ≡ stats[charPos:3]
    (∷ Run u8[3]) ≡ stats[3]
    (∷ End u8[3]) ≡ stats
    ((Run b"abc"@[charPos]).last) ≡ (97u8‿98u8‿98u8)@[charPos]
"Old values must survive swaps at both extremes" ⊨
    start ← ⟨x: ¯9223372036854775808i64, y: 9223372036854775807i64⟩
    states ← start Move\ 0i64‿0i64‿¯7i64‿0i64
    states.x ≡ 9223372036854775807i64‿¯9223372036854775808i64‿¯7i64‿¯9223372036854775808i64
    states.y ≡ ¯9223372036854775808i64‿9223372036854775807i64‿¯9223372036854775808i64‿¯7i64
    (start Move/ 0i64‿0i64) ≡ start
`)
	plan := run(t, "explain", app, "--ir", "--tests")
	if n := strings.Count(plan, "hp_record_reduce "); n != 4 {
		t.Fatalf("expected four compiled record folds/scans, got %d\n%s", n, plan)
	}
	requireText(t, plan, "record scan", "record fold")
	for _, opts := range cpuModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "3 passed")
	}
}

func testRecordFoldWidths(t *testing.T) {
	var body strings.Builder
	var expected []string
	for _, f := range append(integerForms(), machineInt{"flag", 1, false}) {
		low, high := f.bounds()
		name := f.name
		fmt.Fprintf(&body, `type%s ← ⟨prior: %s, older: %s, used: u16⟩
seed%s ← ⟨used: 0u16, prior: %s, older: %s⟩
s∷type%s Update%s x∷%s ← ⟨prior: x, used: s.used + 1u16, older: s.prior⟩
Scan%s values ←
    rows ← seed%s Update%s\ values
    last ← seed%s Update%s/ values
    ⟨ok: last ≡ rows[¯1], older: rows.older, prior: rows.prior, used: last.used⟩
`, name, name, name, name, f.literal(low), f.literal(high), name, name, name, name, name, name, name, name)
		var data []uint64
		for i := 0; i < 257; i++ {
			x := uint64(i)*0xd6e8feb86659fd93 + 0xf139e92c83a7a5b9
			if i%17 == 0 {
				x = low
			} else if i%23 == 1 {
				x = high
			}
			data = append(data, x&f.mask())
		}
		fmt.Fprintf(&body, "data%s ← %s\n", name, f.strand(data))
		for _, n := range []int{1, 2, 3, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 123, 128, 129, 255, 257} {
			fmt.Fprintf(&body, "⎕ std.io.console.Print Scan%s %d ↑ data%s\n", name, n, name)
			previous := []string{f.show(low)}
			for _, x := range data[:n] {
				previous = append(previous, f.show(x))
			}
			expected = append(expected, fmt.Sprintf("⟨ok: true, older: %v, prior: %v, used: %d⟩", previous[:n], previous[1:], n))
		}
	}
	app := source(t, body.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_record_reduce "); n != 18 {
		t.Fatalf("expected 18 compiled record folds, got %d", n)
	}
	for _, opts := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testRecordFoldFallback(t *testing.T) {
	app := source(t, `pair ← ⟨first: u8, last: u8⟩
seed ← ⟨first: 7u8, last: 2u8⟩
s∷pair Follow c∷u8 ← ⟨first: s.last, last: c⟩
s∷pair Dynamic c∷u8 ← ⟨first: c, last: 7i32⟩
Captured top ←
    s∷pair Clamp c∷u8 ← ⟨last: c ⌊ top, first: s.last⟩
    seed Clamp/ b"xyz"
big ← ⟨a: flag, b: flag, c: flag, d: flag, e: flag⟩
s∷big More v∷flag ← s
s∷pair Over c∷u8 ← ⟨first: c, last: s.first⟩
s∷pair Over c∷i32 ← s
"Dynamic shape, captured values and other fallbacks" ⊨
    start ← ⟨a: true, b: true, c: false, d: true, e: true⟩
    (start More/ true‿false) ≡ start
    (seed Over/ b"abc") ≡ ⟨first: 99u8, last: 98u8⟩
    (seed Over/ 4i32‿3i32) ≡ seed
    (seed Dynamic/ b"x") ≡ ⟨first: 120u8, last: 7i32⟩
    (Captured 7u8) ≡ ⟨first: 7u8, last: 7u8⟩
    (seed Follow/ b"") ≡ seed
    (seed Follow/ 2‿2 ⍴ b"abcd") ≡ ⟨first: 97u8, last: 99u8⟩‿⟨first: 98u8, last: 100u8⟩
`)
	ir := run(t, "explain", app, "--ir", "--tests")
	if n := strings.Count(ir, "hp_record_reduce "); n != 2 {
		t.Fatalf("expected two dynamic dispatch checks, got %d\n%s", n, ir)
	}
	for _, opts := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "1 passed")
	}
}

func testRecordFoldFaults(t *testing.T) {
	compareFaults(t, `stats ← ⟨index: u8, value: i8⟩
s∷stats Tick delta∷i8 ←
    delta = 0i8 : s
    ⟨index: s.index + 1u8, value: s.value + delta⟩
start ← ⟨index: 0u8, value: 100i8⟩
late ← ⟨index: 252u8, value: ¯110i8⟩
Try id ←
    id ≡ "0" : start Tick/ 10i8‿10i8‿8i8
    id ≡ "1" : start Tick\ 0i8‿0i8‿10i8‿100i8
    id ≡ "2" : late Tick/ 1i8‿1i8‿1i8‿¯127i8
    id ≡ "3" : late Tick\ 1i8‿0i8‿¯22i8‿1i8‿1i8
    id ≡ "4" : ⟨index: 4i32, value: 0i8⟩ Tick\ 1i8‿2i8
    id ≡ "5" : start Tick/ 2i32‿1i32
    id ≡ "6" : ⟨index: 5u8⟩ Tick/ 1i8‿1i8
    id ≡ "7" : start Tick/ 1 ↓ 0i8‿1i8‿2i8‿100i8
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 8, "")
}

// Exercise the dispatch entry for every possible seed and both constant
// and data-dependent successors. Old field values must survive an arm
// that rotates several fields before continuing in another state.
func testRecordStates(t *testing.T) {
	var body strings.Builder
	body.WriteString(`counter ← ⟨mode: u8, a: u16, b: u16, c: u16⟩
s∷counter Advance byte∷u8 ←
    mode ← s.mode
    (mode = 0u8) ∧ byte = 0u8 : s
    mode = 0u8 : ⟨mode: 1u8, a: s.b, b: s.a, c: s.c + 1u16⟩
    mode = 1u8 : ⟨mode: 2u8, a: s.c, b: s.a, c: s.b⟩
    mode < 5u8 : ⟨mode: mode + 1u8, a: s.a + s.c, b: s.b, c: 2u16⟩
    mode = 5u8 : ⟨mode: byte, a: 10u16, b: 42u16, c: s.b⟩
    mode = 249u8 : ⟨mode: 0u8, a: s.a, b: s.b, c: s.c⟩
    (byte = 3u8) ∨ mode = 255u8 : ⟨mode: 3u8, a: s.a, b: s.b, c: s.c⟩
    ⟨mode: 0u8, a: s.a, b: 17u16, c: s.c⟩
seed Collect x ←
    start ← ⟨mode: seed, a: 9u16, b: 12u16, c: 4u16⟩
    states ← start Advance\ x
    ⟨ok: states[¯1] ≡ start Advance/ x, modes: states.mode, a: states.a, b: states.b, c: states.c⟩
`)
	input := []byte{3, 0, 1, 7, 9, 249, 0, 3, 7, 0, 254, 5, 3, 0, 5, 1, 63, 255, 1, 6, 9, 0, 4, 0, 7, 12, 99, 0, 0, 3, 0, 3, 2}
	fmt.Fprintln(&body, "bytes ←", byteStrand(input))
	var expected []string
	for seed := 0; seed < 256; seed++ {
		fmt.Fprintf(&body, "⎕ std.io.console.Print %du8 Collect bytes\n", seed)
		mode, a, b, c := seed, 9, 12, 4
		var modes, as, bs, cs []int
		for _, v := range input {
			switch {
			case mode == 0 && v == 0:
			case mode == 0:
				mode, a, b, c = 1, b, a, c+1
			case mode == 1:
				mode, a, b, c = 2, c, a, b
			case mode < 5:
				mode, a, c = mode+1, a+c, 2
			case mode == 5:
				mode, a, b, c = int(v), 10, 42, b
			case mode == 249:
				mode = 0
			case v == 3 || mode == 255:
				mode = 3
			default:
				mode, b = 0, 17
			}
			modes = append(modes, mode)
			as = append(as, a)
			bs = append(bs, b)
			cs = append(cs, c)
		}
		expected = append(expected, fmt.Sprintf("⟨a: %v, b: %v, c: %v, modes: %v, ok: true⟩", as, bs, cs, modes))
	}
	app := source(t, body.String())
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_record_reduce ", "specialized states=")
	for _, opts := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testRecordStateFaults(t *testing.T) {
	compareFaults(t, `stats ← ⟨mode: u8, used: u8⟩
s∷stats Move c∷u8 ←
    s.mode = 2u8 : ⟨mode: 0u8, used: 255u8⟩
    (s.mode = 1u8) ∧ (s.used + 1u8) = c : s
    s.mode = 0u8 : ⟨mode: 3u8, used: 2u8⟩
    s.mode = 3u8 : ⟨mode: 2u8, used: 255u8⟩
    s.mode = 255u8 : ⟨mode: s.mode + 1u8, used: 4u8⟩
    ⟨mode: 1u8, used: 0u8⟩
Try id ←
    first ← ⟨mode: 0u8, used: 0u8⟩
    last ← ⟨mode: 255u8, used: 0u8⟩
    id ≡ "0" : first Move/ b"abcd"
    id ≡ "1" : first Move\ b"abcdef"
    id ≡ "2" : last Move/ b"a"
    last Move\ b"ab"
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 4, "overflow")
}
