package app

import (
	"bytes"
	"fmt"
	"strings"
	"testing"
)

func TestSegmentFolds(t *testing.T) {
	t.Run("ordered", testSegmentOrders)
	t.Run("matrix", testSegmentMatrix)
	t.Run("fallback", testSegmentFallback)
	t.Run("records", testSegmentsOfRecords)
	t.Run("recordFallback", testRecordSegmentFallback)
}

func testSegmentOrders(t *testing.T) {
	app := source(t, `n∷i32 Add digit∷u8 ←
    digit = 45u8 : n
    d ← (i32 std.math.number.Convert digit).converted
    (n × 10i32) + d - 48i32
Read part ← 0i32 Add/ ⊃ part
n∷u8 Class c∷u8 ←
    n = 3u8 : 3u8
    c = 48u8 : 2u8
    c = 49u8 : 1u8
    3u8
State part ← 0u8 Class/ ⊃ part
n∷flag Flip c∷u8 ← n ⊻ c = 49u8
Parity part ← true Flip/ ⊃ part
Parse input ← Read¨ b"," ⊆ input
TestStates input ← State¨ b"->" ⊆ input
stream ← b"-43,8,001,,-6,"
monotone ← b",1,111,01101,1001,,"
⎕ std.io.console.Print Parse stream
⎕ std.io.console.Print Parse b""
⎕ std.io.console.Print Read¨ (1 ↓ b"_,") ⊆ 1 ↓ b"_,11,1"
⎕ std.io.console.Print TestStates b"->01->00->11abc->000->"
⎕ std.io.console.Print Parity¨ b"," ⊆ monotone
⎕ std.io.console.Print Read¨ ⟨cut: stream = 44u8⟩ ⊆ stream
⎕ std.io.console.Print Read¨ ⟨cut: stream = 44u8, keep: stream ≠ 51u8⟩ ⊆ stream
⎕ std.io.console.Print Read¨ ⟨cut: stream = 44u8, keep: stream = 0u8⟩ ⊆ stream
⎕ std.io.console.Print Read¨ ⟨cut: monotone = 44u8, keep: monotone ≠ 48u8⟩ ⊆ monotone
⎕ std.io.console.Print Read¨ ⟨cut: (stream = 44u8)@[byte]⟩ ⊆ stream@[byte]
`)
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_segment_fold "); n != 9 {
		t.Fatalf("expected nine segment kernels, got %d\n%s", n, ir)
	}
	expected := []string{"[43 8 1 0 6 0]", "[0]", "[0 11 1]", "[0 1 2 3 2 0]", "[true false false false true true true]", "[43 8 1 0 6 0]", "[4 8 1 0 6 0]", "[0 0 0 0 0 0]", "[0 1 111 111 11 0 0]", "[43 8 1 0 6 0]"}
	for _, opts := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testSegmentMatrix(t *testing.T) {
	var body strings.Builder
	var expected []string
	for _, state := range integerForms() {
		for _, input := range integerForms() {
			name := state.name + input.name
			seed := uint64(7)
			if state.signed {
				seed = state.mask() - 2
			}
			fmt.Fprintf(&body, "n∷%s Step%s c∷%s ←\n    c = 1%s : n + 1%s\n    n\n", state.name, name, input.name, input.name, state.name)
			fmt.Fprintf(&body, "Count%s x ← %s Step%s/ ⊃ x\n", name, state.literal(seed), name)
			var data []uint64
			var want []string
			for i, n := range []int{0, 1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 112, 0} {
				if i > 0 {
					data = append(data, 9)
				}
				value := seed
				for j := 0; j < n; j++ {
					x := uint64((i + j) % 3)
					data = append(data, x)
					if x == 1 {
						value++
					}
				}
				want = append(want, state.show(value))
			}
			fmt.Fprintf(&body, "⎕ std.io.console.Print Count%s¨ [9%s] ⊆ %s\n", name, input.name, input.strand(data))
			expected = append(expected, "["+strings.Join(want, " ")+"]")
		}
	}
	app := source(t, body.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_segment_fold "); n != 64 {
		t.Fatalf("expected 64 typed segment kernels, got %d", n)
	}
	for _, opts := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testSegmentFallback(t *testing.T) {
	compareFaults(t, `n∷u8 Add x∷u8 ← n + x
Sum p ← 4u8 Add/ ⊃ p
Try id ←
    id ≡ "0" : Sum¨ [0u8] ⊆ 1u8‿0u8‿0u8‿251u8‿1u8‿0u8‿255u8
    id ≡ "1" : Sum¨ [0u8] ⊆ 252u8‿0u8‿255u8
    id ≡ "2" : Sum¨ ⟨cut: [true]⟩ ⊆ b"xx"
    id ≡ "3" : Sum¨ [9] ⊆ 8‿9‿10
    id ≡ "4" : Sum¨ b"" ⊆ b"abc"
    id ≡ "5" : Sum¨ ⟨cut: false‿true‿false‿false‿false, keep: true‿false‿true‿false‿true⟩ ⊆ 2u8‿3u8‿250u8‿90u8‿4u8
    id ≡ "6" : Sum¨ [0u8] ⊆ 2‿2 ⍴ b"abcd"
    id ≡ "7" : Sum¨ [0u8] ⊆ 1 ↓ 0u8‿0u8‿252u8‿1u8
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 8, "")
	app := source(t, `n∷u8 Add c∷u8 ← n + c
WithSeed seed ←
    Count part ← seed Add/ ⊃ part
    Count¨ [0u8] ⊆ 1u8‿0u8‿2u8
Alter part ← 1u8 + 0u8 Add/ ⊃ part
Scan part ← 0u8 Add\ ⊃ part
⎕ std.io.console.Print WithSeed 4u8
⎕ std.io.console.Print Alter¨ [0u8] ⊆ 1u8‿2u8‿0u8‿3u8
⎕ std.io.console.Print Scan¨ [0u8] ⊆ 1u8‿2u8‿0u8‿3u8‿4u8
`)
	excludeText(t, run(t, "explain", app, "--ir"), "hp_segment_fold ")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), []string{"[5 6]", "[4 4]", "[2,2] [1 3 3 7]"})
	}
}

func testSegmentsOfRecords(t *testing.T) {
	var body strings.Builder
	body.WriteString(`stats ← ⟨last: u8, sum: i32, wide: u64, odd: flag⟩
s∷stats Read c∷u8 ←
    c = 7u8 : s
    delta ← (i32 std.math.number.Convert s.last).converted
    ⟨odd: ¬ s.odd, sum: s.sum + delta, wide: s.wide - 1u64, last: c⟩
End part ← ⟨wide: 18446744073709551615u64, sum: ¯9i32, last: 17u8, odd: true⟩ Read/ ⊃ part
`)
	data := make([]byte, 283)
	for i := range data {
		data[i] = byte((i*i + i*37 + 3) % 23)
	}
	data[0], data[1], data[len(data)-1] = 0, 0, 0
	fmt.Fprintf(&body, "data ← %s\n", byteStrand(data))
	var expected []string
	check := func(id int, expression string, pieces [][]byte) {
		fmt.Fprintf(&body, "rows%d ← End¨ %s\n", id, expression)
		for _, name := range []string{"last", "wide", "sum", "odd"} {
			fmt.Fprintf(&body, "⎕ std.io.console.Print rows%d.%s\n", id, name)
		}
		var totals, lasts []int
		var big []uint64
		var odds []bool
		for _, piece := range pieces {
			total, last, wide, odd := -9, 17, ^uint64(0), true
			for _, c := range piece {
				if c != 7 {
					total += last
					last = int(c)
					wide--
					odd = !odd
				}
			}
			totals = append(totals, total)
			lasts = append(lasts, last)
			big = append(big, wide)
			odds = append(odds, odd)
		}
		expected = append(expected, fmt.Sprint(lasts), fmt.Sprint(big), fmt.Sprint(totals), fmt.Sprint(odds))
	}
	parts := bytes.Split(data, []byte{0})
	check(0, "[0u8] ⊆ data", parts)
	var filtered [][]byte
	for _, p := range parts {
		kept := []byte{}
		for _, c := range p {
			if c > 10 {
				kept = append(kept, c)
			}
		}
		filtered = append(filtered, kept)
	}
	check(1, "⟨cut: data = 0u8, keep: data > 10u8⟩ ⊆ data", filtered)
	starts, stops := []int{}, []int{}
	var spans [][]byte
	for i := 0; i < 111; i++ {
		lo := i * 331 % 214
		hi := lo + i%69
		spans = append(spans, data[lo:hi])
		starts, stops = append(starts, lo), append(stops, hi)
	}
	check(2, fmt.Sprintf("⟨start: %s, stop: %s⟩ ⊆ data", ordinalStrand(starts), ordinalStrand(stops)), spans)
	check(3, "[0u8] ⊆ 1 ↓ [54u8] , data", parts)
	check(4, "[0u8] ⊆ b\"\"", [][]byte{nil})
	app := source(t, body.String())
	ir := run(t, "explain", app, "--ir")
	checkPlan(t, ir, exactly(5, "hp_segment_record "))
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), expected)
	}
}

func testRecordSegmentFallback(t *testing.T) {
	const prefix = `pair ← ⟨a: u8, b: u8⟩
s∷pair Step c∷u8 ← ⟨a: s.b, b: s.a + c⟩
Fold part ← ⟨a: 1u8, b: 2u8⟩ Step/ ⊃ part
`
	compareFaults(t, prefix+`Bad id ←
    id ≡ "0" : Fold¨ [0u8] ⊆ 3u8‿0u8‿255u8‿2u8
    id ≡ "1" : Fold¨ ⟨cut: false‿false‿false, keep: true‿false‿true⟩ ⊆ 1u8‿2u8‿254u8
    id ≡ "2" : Fold¨ ⟨start: 0‿2, stop: 3‿99⟩ ⊆ 255u8‿0u8‿2u8
    id ≡ "3" : Fold¨ [9] ⊆ 8‿9‿10
    id ≡ "4" : Fold¨ b"" ⊆ b"abc"
    id ≡ "5" : Fold¨ [0u8] ⊆ 1 ↓ 0u8‿0u8‿255u8‿1u8
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Bad env.argv[0]
    0
`, 6, "")
	app := source(t, prefix+`From n ←
    Capture part ← ⟨a: n, b: 0u8⟩ Step/ ⊃ part
    Capture¨ b"," ⊆ b"1,2"
More part ←
    extra ← 1 ÷ 0
    ⟨a: 1u8, b: 2u8⟩ Step/ ⊃ part
Scan part ← ⟨a: 1u8, b: 2u8⟩ Step\ ⊃ part
⎕ std.io.console.Print From 0u8
⎕ std.io.console.Print Scan¨ b"," ⊆ b"10,20"
⎕ std.io.console.Print More¨ b"," ⊆ b"1,2"
`)
	excludeText(t, run(t, "explain", app, "--ir"), "hp_segment_record ")
	for _, mode := range bothModes {
		requireText(t, reject(t, append([]string{"run", app}, mode...)...), "division by zero")
	}
}
