package app

import (
	"bytes"
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func TestSegments(t *testing.T) {
	t.Run("patterns", testPatterns)
	t.Run("ranges", testRangePieces)
	t.Run("comparisons", testRangeComparisons)
	t.Run("rangeFaults", testRangeFaults)
	t.Run("pieces", testSegments)
	t.Run("text", testTextCuts)
	t.Run("masks", testCutMasks)
	t.Run("widths", testWidths)
	t.Run("blocks", testBlockShapes)
	t.Run("guards", testLengthGuards)
	t.Run("filtered", testFilteredCuts)
	t.Run("faults", testCutFaults)
}

func testRangeComparisons(t *testing.T) {
	const helpers = `Word x ← text ⊥ ⊃ x
names Same data ←
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    keys ← Word¨ ⟨start: lo + 1u32, stop: hi⟩ ⊆ data
    keys ≡ names
names Other data ←
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    keys ← Word¨ ⟨stop: hi, start: lo + 1u32⟩ ⊆ data
    names ≢ keys
Both data ←
    names ← ⍙ ⟨alpha: text, beta: ℤ⟩
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    keys ← Word¨ ⟨start: lo + 2u32, stop: hi - 1u32⟩ ⊆ data
    keys ≡ names
names Shared data ←
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    keys ← Word¨ ⟨start: lo + 1u32, stop: hi⟩ ⊆ data
    ⟨match: names ≡ keys, value: keys⟩
`
	var source strings.Builder
	source.WriteString(helpers)
	count := 0
	check := func(expr string) {
		source.WriteString("⎕ std.io.console.Print " + expr + "\n")
		count++
	}
	for _, n := range []int{2, 3, 4, 7, 8, 15, 16, 31, 32, 63} {
		words := make([]string, n)
		var body strings.Builder
		for i := range words {
			word := []string{"", "x", "λ", "A𝄞", "é", "é", "a-b:c", "title", "12345678901234567"}[i%9]
			body.WriteString("<" + word + ">")
			words[i] = strconv.Quote(word)
		}
		input := "(⊤ " + strconv.Quote(body.String()) + ")"
		verify := func(values []string, expected bool) {
			lhs := "(" + strings.Join(values, "‿") + ")"
			check(fmt.Sprintf("(%s Same %s) ≡ %t", lhs, input, expected))
			check(fmt.Sprintf("(%s Other %s) ≡ %t", lhs, input, !expected))
		}
		verify(words, true)
		for _, i := range []int{0, n / 2, n - 1} {
			old := words[i]
			words[i] = `"different"`
			verify(words, false)
			words[i] = old
		}
		verify(append(words, `"x"`), false)
	}
	check(`Both b"<.alpha.><.beta.>"`)
	check(`¬ Both b"<.alpha.><.Beta.>"`)
	check(`¬ (("alpha"‿"beta") Same b"<alpha><beta><extra>")`)
	check(`(("x"‿"y") Shared b"<x><y>") ≡ ⟨match: true, value: "x"‿"y"⟩`)
	check(`¬ (("x"‿"y")@[axis] Same b"<x><y>")`)
	plan := verifyCellModes(t, source.String(), count, cpuModes)
	for _, fn := range []string{"Same", "Other", "Both"} {
		requireText(t, plan, fn+"  direct text range comparisons=1")
	}
	requireText(t, plan, "Both  folded index shifts=2")
	excludeText(t, plan, "Shared  direct text range comparisons=")
	// An earlier mismatch cannot hide invalid UTF-8 or an invalid range.
	compareFaults(t, helpers+`Bad i ←
    names ← "wrong"‿"name"
    i ≡ "0" : names Same 60u8‿65u8‿62u8‿60u8‿255u8‿62u8
    i ≡ "1" : names Other 60u8‿65u8‿62u8‿60u8‿206u8‿62u8
    i ≡ "2" : names Same 60u8‿128u8‿62u8
    i ≡ "3" : names Same b"<A>><"
    i ≡ "4" : names Other b"<A><B"
    Both b"<.alpha.><>"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 6, "program.hap")
}

func testPatterns(t *testing.T) {
	var sourceCode strings.Builder
	sourceCode.WriteString(`Length part ← ≢ ⊃ part
pat Check data ←
    first ← (pat ⍷ data) ⍳ true
    hits ← ⍸ pat ⍷ data
    count ← ≢ ⍸ pat ⍷ data
    sizes ← Length¨ pat ⊆ data
    ⟨count: count, first: first, hits: hits, sizes: sizes⟩
`)
	rng := rand.New(rand.NewSource(94851))
	var expected []string
	check := func(pattern, data []byte) {
		word := func(b []byte) string {
			if len(b) == 0 {
				return `b""`
			}
			return byteStrand(b)
		}
		var hits, sizes []string
		for i := 0; i+len(pattern) <= len(data); i++ {
			if bytes.Equal(pattern, data[i:i+len(pattern)]) {
				hits = append(hits, strconv.Itoa(i))
			}
		}
		for _, p := range bytes.Split(data, pattern) {
			sizes = append(sizes, strconv.Itoa(len(p)))
		}
		fmt.Fprintf(&sourceCode, "⎕ std.io.console.Print (%s) Check (%s)\n", word(pattern), word(data))
		first := "⟨absent: ⟨⟩⟩"
		if pos := bytes.Index(data, pattern); pos >= 0 {
			first = fmt.Sprintf("⟨found: %d⟩", pos)
		}
		expected = append(expected, fmt.Sprintf("⟨count: %d, first: %s, hits: [%s], sizes: [%s]⟩", len(hits), first, strings.Join(hits, " "), strings.Join(sizes, " ")))
	}
	for _, m := range []int{1, 2, 3, 7, 8, 9, 16, 31, 32, 63} {
		pat := make([]byte, m)
		for i := range pat {
			pat[i] = byte(rng.Intn(3))
		}
		if m > 1 {
			pat[0], pat[m-1] = 255, 0
		}
		for _, n := range []int{0, m - 1, m, m + 1, 3 * m, 95} {
			data := make([]byte, n)
			rng.Read(data)
			if n >= m {
				copy(data[n-m:], pat)
			}
			if n >= 3*m {
				copy(data, pat)
				copy(data[m:], pat)
			}
			check(pat, data)
		}
		check(bytes.Repeat([]byte{0}, m), make([]byte, 3*m+1))
		check(bytes.Repeat([]byte{1}, m), append(bytes.Repeat([]byte{1}, 2*m), 0))
	}
	app := source(t, sourceCode.String())
	ir := run(t, "explain", app, "--ir")
	for _, op := range []string{"hp_pattern_first", "hp_pattern_indices", "hp_pattern_count", "hp_segment_length"} {
		if !strings.Contains(ir, op) {
			t.Fatalf("missing %s", op)
		}
	}
	for _, flags := range [][]string{{"--no-opt"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testSegments(t *testing.T) {
	app := source(t, `Sum part ← +/ ⊃ part
Size part ← ≢ ⊃ part
Take part ← ⊃ part
x ← 1‿3‿0‿2‿0‿0‿8‿0
⎕ std.io.console.Print Sum¨ [0] ⊆ x
⎕ std.io.console.Print Sum¨ [0i32] ⊆ 1i32‿3i32‿0i32‿2i32‿0i32‿0i32‿8i32
⎕ std.io.console.Print Size¨ 0‿0 ⊆ x
⎕ std.io.console.Print ⍸ 1‿1 ⍷ 1‿1‿1‿0‿1‿1
⎕ std.io.console.Print ⍸ (1 ↓ b"_aa") ⍷ (1 ↓ b"_aaab")
⎕ std.io.console.Print Sum¨ (1 ↓ 9‿0) ⊆ 1 ↓ 9‿4‿1‿0‿5
⎕ std.io.console.Print Take¨ b"," ⊆ b"ab,xy"
⎕ std.io.console.Print Size¨ ["go"] ⊆ "go"‿"stop"‿"here"‿"go"
marker ← ⟨name: "end"⟩
other ← ⟨name: "row"⟩
rows ← other‿marker‿marker‿other
⎕ std.io.console.Print Size¨ [marker] ⊆ rows
held ← [0] ⊆ x
sums ← Sum¨ held
⎕ std.io.console.Print ⊃ held[0]
⎕ std.io.console.Print sums
⎕ std.io.console.Print b"ab" ≡ ⊃ (b"longer" ⊆ b"ab")[0]
`)
	ir := run(t, "explain", app, "--ir")
	if !strings.Contains(ir, "hp_segment_read") || !strings.Contains(ir, "hp_cut ") {
		t.Fatalf("lost segment read or shared cut")
	}
	expected := []string{"[4 2 0 8 0]", "[4 2 0 8]", "[4 2]", "[0 1 4]", "[0 1]", "[5 5]", "[2,2] [97 98 120 121]", "[0 2 0]", "[1 0 1]", "[1 3]", "[4 2 0 8 0]", "true"}
	for _, flags := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testTextCuts(t *testing.T) {
	var code strings.Builder
	var expected []string
	for _, sep := range []string{",", "::", "ababa", "λ", "🌲", "λ🍍→🍍", "abcdefabcdef", "é"} {
		for _, raw := range []string{"", sep, strings.Repeat(sep, 3), "abc", sep + "π" + sep + "a" + sep, "ababaaba", "🌳" + sep + sep + "b" + sep + "β", "ééé", strings.Repeat(sep, 63), strings.Repeat(sep, 64)} {
			var fields []string
			for _, x := range strings.Split(raw, sep) {
				fields = append(fields, strconv.Quote(x))
			}
			fmt.Fprintf(&code, "⎕ std.io.console.Print (%q std.text.Split %q) ≡ [%s]\n", sep, raw, strings.Join(fields, " ⋄ "))
			expected = append(expected, "true")
		}
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--ir")
	requireText(t, ir, "Split  direct text splits=1")
	if !strings.Contains(ir, "hp_segment_text") || strings.Count(ir, "hp_borrow_utf8") < 2 {
		for _, name := range []string{"Split", "Piece"} {
			if i := strings.Index(ir, `"`+name+`"  %1 env`); i >= 0 {
				section, _, _ := strings.Cut(ir[i:], "\n\n")
				t.Log(section)
			}
		}
		t.Fatal("missing borrowed UTF-8 cut and decode")
	}
	for _, flags := range [][]string{{"--no-opt"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testCutMasks(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Piece part ← (std.text.FromUtf8 ⊃ part).decoded
Length part ← ≢ ⊃ part
Sum part ← +/ ⊃ part
Parts data ←
    marks ← ⟨cut: data = 44u8, keep: data ≠ 45u8⟩
    sizes ← Length¨ marks ⊆ data
    values ← Piece¨ marks ⊆ data
    ⟨sizes: sizes, values: values⟩
⎕ std.io.console.Print Sum¨ ⟨cut: false‿true‿false‿true⟩ ⊆ 1‿2‿3‿4
⎕ std.io.console.Print Sum¨ ⟨cut: true‿false‿false‿true, keep: true‿false‿true‿true⟩ ⊆ 1‿2‿3‿4
m ← (false‿true‿false)@[byte]
x ← (4‿5‿6)@[byte]
⎕ std.io.console.Print ⊃ (⟨cut: m⟩ ⊆ x)[0]
rows ← std.data.table.FromColumns ⟨v: ⍳ 6, k: b"abcdef"⟩
pick ← ⟨cut: false‿false‿false‿false‿false‿false, keep: true‿false‿true‿false‿true‿false⟩
⎕ std.io.console.Print (⊃ (pick ⊆ rows)[0]).v
⎕ std.io.console.Print ⊃ (⟨cut: false‿false‿false, keep: true‿false‿true⟩ ⊆ b"abc")[0]
⎕ std.io.console.Print Piece¨ ⟨cut: false‿false‿false, keep: true‿false‿true⟩ ⊆ 206u8‿32u8‿187u8
`)
	expected := []string{"[1 3 0]", "[0 3 0]", "[byte:1] [4]", "[0 2 4]", "[97 99]", "[λ]"}
	rng := rand.New(rand.NewSource(4168))
	check := func(s string) {
		fmt.Fprintf(&code, "⎕ std.io.console.Print Parts b%q\n", s)
		fields := strings.Split(strings.ReplaceAll(s, "-", ""), ",")
		sizes := make([]string, len(fields))
		for i, v := range fields {
			sizes[i] = strconv.Itoa(len(v))
		}
		expected = append(expected, fmt.Sprintf("⟨sizes: [%s], values: [%s]⟩", strings.Join(sizes, " "), strings.Join(fields, " ")))
	}
	for _, s := range []string{"", ",", ",,", "-", "---,---,ab-", "😀-a,ä-β-", "---,a,b,c,", "-", strings.Repeat("x", 28000) + "--λ-"} {
		check(s)
	}
	for n := 0; n < 128; n++ {
		var b strings.Builder
		alphabet := []rune("a-,bλ,-")
		for j := 0; j < n; j++ {
			b.WriteRune(alphabet[rng.Intn(len(alphabet))])
		}
		check(b.String())
	}
	src := source(t, code.String())
	plan := run(t, "explain", src, "--ir")
	requireText(t, plan, "hp_segment_text", "hp_segment_length", "hp_segment_read")
	for _, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", src}, flags...)...), expected)
	}

	compareFaults(t, `Piece part ← (std.text.FromUtf8 ⊃ part).decoded
Size part ← ≢ ⊃ part
Try i ←
    i ≡ "0" : Size¨ ⟨keep: true‿true⟩ ⊆ b"xx"
    i ≡ "1" : Size¨ ⟨cut: true⟩ ⊆ b"x"
    i ≡ "2" : Size¨ ⟨cut: 1‿0⟩ ⊆ b"xx"
    i ≡ "3" : Size¨ ⟨cut: true‿false⟩ ⊆ b"x"
    i ≡ "4" : Size¨ ⟨cut: true‿false, keep: [false]⟩ ⊆ b"xx"
    i ≡ "5" : Size¨ ⟨cut: (true‿false)@[x]⟩ ⊆ b"xx"
    i ≡ "6" : Size¨ ⟨cut: [true], other: [false]⟩ ⊆ b"x"
    i ≡ "7" : Piece¨ ⟨cut: false‿true⟩ ⊆ b"λ"
    Piece¨ ⟨cut: false‿false, keep: false‿true⟩ ⊆ b"λ"
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 9, "")
}

func testLengthGuards(t *testing.T) {
	const equations = `Empty data ←
    0 = ≢ data : "yes"
    "no"
Nonzero data ←
    (≢ data) ≠ 0 : "yes"
    "no"
Observe data ←
    n ← ≢ data
    0 = n : ¯1
    n
`
	src := source(t, equations+`⎕ std.io.console.Print Empty b""
⎕ std.io.console.Print Empty 3‿0 ⍴ b""
⎕ std.io.console.Print Nonzero 0‿3 ⍴ b""
⎕ std.io.console.Print Nonzero (b"x"@[byte])
⎕ std.io.console.Print Nonzero 0
⎕ std.io.console.Print Observe b"abc"
`)
	plan := run(t, "explain", src, "--ir")
	checkPlan(t, plan, exactly(2, "hp_empty_guard "))
	requireText(t, plan, "Empty  direct extent branches=1", "Nonzero  direct extent branches=1")
	excludeText(t, plan, "Observe  direct extent branches=")
	for _, flags := range cpuModes {
		checkLines(t, run(t, append([]string{"run", src}, flags...)...), []string{"yes", "no", "no", "yes", "yes", "3"})
	}
	// The scalar length is one even for an empty text. The number of
	// cells in a matrix does not determine its leading extent.
	var checks strings.Builder
	checks.WriteString(equations + `Start x ←
    0 = ≢ ⊤ x : 41
    17
Keep x ←
    a ← (≢ x) ≠ 0
    a : a
    ¬ a
⎕ Saved x ←
    _ ← ⎕ std.io.console.Print ((≢ x) ≠ 0) ≡ true
    (≢ x) ≠ 0 : "nonempty"
    "empty"
`)
	var want []string
	for _, tc := range []struct {
		expr  string
		empty bool
	}{
		{`b""`, true}, {`b"x"`, false}, {`""`, false}, {`"λ"`, false}, {`0`, false}, {`false`, false},
		{`0 ↑ [1]`, true}, {`0 ↑ [true]`, true}, {`(0 ↑ [5])@[row]`, true}, {`(b"a"@[byte])`, false},
		{`0‿4 ⍴ b""`, true}, {`2‿0 ⍴ b""`, false}, {`0‿0 ⍴ b""`, true},
		{`[""]`, false}, {`⟨field: 2⟩`, false}, {`1‿2‿3`, false},
	} {
		for j, op := range []string{"Empty", "Nonzero", "Keep"} {
			fmt.Fprintf(&checks, "⎕ std.io.console.Print %s (%s)\n", op, tc.expr)
			response := "no"
			if (j == 0) == tc.empty {
				response = "yes"
			}
			if j == 2 {
				response = "true"
			}
			want = append(want, response)
		}
	}
	checks.WriteString(`⎕ std.io.console.Print Start ""
⎕ std.io.console.Print Start "λ"
result ← ⎕ Saved 3‿0 ⍴ b""
⎕ std.io.console.Print result
`)
	app := source(t, checks.String())
	want = append(want, "41", "17", "true", "nonempty")
	for _, flags := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), want)
	}
}

func testBlockShapes(t *testing.T) {
	const equations = `width Rows v ←
    count ← ⌊ (≢ v) ÷ width
    count‿width ⍴ v
width Columns v ←
    count ← ⌊ (≢ v) ÷ width
    width‿count ⍴ v
width Measured v ←
    count ← ⌊ (≢ v) ÷ width
    ⟨count: count, items: count‿width ⍴ v⟩
`
	src := source(t, equations+`Check v ← ((2 Rows v) ≡ 3‿2 ⍴ v) ∧ (2 Columns v) ≡ 2‿3 ⍴ v
⎕ std.io.console.Print Check b"abcdef"
⎕ std.io.console.Print Check (1‿2‿3‿4‿5‿6)@[name]
⎕ std.io.console.Print Check std.data.table.FromColumns ⟨code: b"abcdef", id: ⍳ 6⟩
⎕ std.io.console.Print Check "a"‿"bc"‿"d"‿""‿"€"‿"x"
⎕ std.io.console.Print (2 Rows u8[6]) ≡ u8[3,2]
⎕ std.io.console.Print ⍴ 3 Rows b""
⎕ std.io.console.Print ⍴ 4 Columns 0 ↑ [1]
⎕ std.io.console.Print 2 Measured ⍳ 6
⎕ std.io.console.Print 1 Rows 42
⎕ std.io.console.Print 2 Rows 2‿1 ⍴ b"ab"
`)
	expected := []string{"true", "true", "true", "true", "true", "[0 3]", "[4 0]", "⟨count: 3, items: [3,2] [0 1 2 3 4 5]⟩", "[1,1] [42]", "[1,2] [97 98]"}
	checkPlan(t, run(t, "explain", src, "--ir"), exactly(2, "hp_block_shape "))
	for _, flags := range bothModes {
		checkLines(t, run(t, append([]string{"run", src}, flags...)...), expected)
	}
	compareFaults(t, equations+`Try i ←
    i ≡ "0" : 0 Rows b""
    i ≡ "1" : 0 Columns b"a"
    i ≡ "2" : 4 Rows b"abc"
    i ≡ "3" : ¯2 Columns b"ab"
    i ≡ "4" : 2u8 Rows b"ab"
    i ≡ "5" : 2‿2 Rows b"ab"
    i ≡ "6" : 3000000000000000000000000 Rows b""
    i ≡ "7" : ℤ Columns b"a"
    2 Rows 2‿2 ⍴ b"abcd"
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 9, "")
}

func testWidths(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Size p ← ≢ ⊃ p
Even bytes ←
    widths ← Size¨ b"," ⊆ bytes
    first ← widths[0]
    same ← ∧/₂ widths = first
    ⟨first: first, uniform: same⟩
Different bytes ←
    widths ← Size¨ ⟨cut: bytes = 44u8, keep: bytes ≠ 43u8⟩ ⊆ bytes
    first ← widths[0]
    ∨/ first ≠ widths
Escaping bytes ←
    widths ← Size¨ b"," ⊆ bytes
    first ← widths[0]
    same ← ∧/ widths = first
    ⟨sizes: widths, uniform: same⟩
NotFirst bytes ←
    widths ← Size¨ b"," ⊆ bytes
    last ← widths[¯1]
    ∧/ last = widths
`)
	expected := []string{}
	for _, data := range []string{"", ",", ",,+", "+,x", "a,b,c", "a,++b,c", "λ,a,λ", strings.Repeat("123456789,", 200) + "abcdefghj", strings.Repeat("+,", 200) + "+a"} {
		for _, fn := range []string{"Even", "Different", "Escaping", "NotFirst"} {
			fmt.Fprintf(&code, "⎕ std.io.console.Print %s b%q\n", fn, data)
		}
		widths := strings.Split(data, ",")
		first := len(widths[0])
		kept := len(strings.ReplaceAll(widths[0], "+", ""))
		same, different := true, false
		for i, s := range widths {
			same = same && len(s) == first
			different = different || len(strings.ReplaceAll(s, "+", "")) != kept
			widths[i] = strconv.Itoa(len(s))
		}
		expected = append(expected, fmt.Sprintf("⟨first: %d, uniform: %t⟩", first, same), strconv.FormatBool(different),
			fmt.Sprintf("⟨sizes: [%s], uniform: %t⟩", strings.Join(widths, " "), same), strconv.FormatBool(same))
	}
	app := source(t, code.String())
	checkPlan(t, run(t, "explain", app, "--ir"), exactly(1, "hp_segment_widths "), exactly(1, "hp_filtered_widths "), exactly(2, "hp_segment_length "))
	for _, flags := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testFilteredCuts(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Word p ← (std.text.FromUtf8 ⊃ p).decoded
Length p ← ≢ ⊃ p
marks Fields data ←
    pieces ← Word¨ ⟨cut: 44u8 ≥ marks, keep: marks ≠ 45u8⟩ ⊆ data
    sizes ← Length¨ ⟨cut: marks ≤ 44u8, keep: 45u8 ≠ marks⟩ ⊆ data
    ⟨fields: pieces, sizes: sizes⟩
Plain p ← text ⊥ ⊃ p
marks Direct data ← Plain¨ ⟨cut: marks = 44u8, keep: marks ≠ 45u8⟩ ⊆ data
⎕ std.io.console.Print b"a-b,x" Direct 206u8‿32u8‿187u8‿0u8‿116u8
⎕ std.io.console.Print b"a-b,x" Direct 955u32‿32u32‿946u32‿0u32‿116u32
marks Decode data ← Word¨ ⟨cut: marks = 0u8, keep: 255u8 ≤ marks⟩ ⊆ data
⎕ std.io.console.Print (255u8‿1u8‿255u8‿0u8‿255u8) Decode (206u8‿0u8‿187u8‿44u8‿116u8)
`)
	expected := []string{"[λ t]", "[λβ t]", "[λ t]"}
	check := func(marks, data string) {
		fmt.Fprintf(&code, "⎕ std.io.console.Print b%q Fields b%q\n", marks, data)
		var part strings.Builder
		var words, sizes []string
		flush := func() {
			words = append(words, part.String())
			sizes = append(sizes, strconv.Itoa(part.Len()))
			part.Reset()
		}
		for i := 0; i < len(data); i++ {
			if marks[i] <= 44 {
				flush()
			} else if marks[i] != 45 {
				part.WriteByte(data[i])
			}
		}
		flush()
		expected = append(expected, fmt.Sprintf("⟨fields: [%s], sizes: [%s]⟩", strings.Join(words, " "), strings.Join(sizes, " ")))
	}
	rng := rand.New(rand.NewSource(6721))
	for n := 0; n <= 133; n++ {
		var marks, data strings.Builder
		for i := 0; i < n; i++ {
			marks.WriteByte("!!,---.a1y"[rng.Intn(10)])
			data.WriteByte(byte('a' + rng.Intn(26)))
		}
		check(marks.String(), data.String())
	}
	for _, s := range []string{"a", ",", "-", "xyz", "x,-", "ab-c,,", ",a-", "😀"} {
		data := strings.Repeat(s, 259)
		check(data, data)
	}
	for _, n := range []int{15, 31, 63, 64, 127} {
		data := strings.Repeat("x", n) + "λ,β-" + strings.Repeat("a", 2048)
		check(data, data)
	}
	app := source(t, code.String())
	checkPlan(t, run(t, "explain", app, "--ir"), exactly(3, "hp_filtered_text "), exactly(1, "hp_filtered_length "))
	for _, flags := range [][]string{nil, {"--max256"}, {"--sse2"}, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}

	compareFaults(t, `Word p ← (std.text.FromUtf8 ⊃ p).decoded
m Parse data ← Word¨ ⟨cut: 44u8 = m, keep: m > 0u8⟩ ⊆ data
Plain p ← text ⊥ ⊃ p
m Direct data ← Plain¨ ⟨cut: 44u8 = m, keep: m > 0u8⟩ ⊆ data
Try i ←
    i ≡ "0" : (1‿2) Parse b"ab"
    i ≡ "1" : b"x" Parse b""
    i ≡ "2" : (b"x"@[x]) Parse b"y"
    i ≡ "3" : (1‿1 ⍴ b"x") Parse b"y"
    i ≡ "4" : 10u8 Parse b"x"
    i ≡ "5" : b"x,,x" Parse 97u8‿10u8‿0u8‿255u8
    i ≡ "6" : b"x" Parse [7]
    i ≡ "7" : b"a," Parse b"λ"
    i ≡ "8" : b"x,,x" Direct 97u8‿10u8‿0u8‿255u8
    b"a," Direct b"λ"
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 10, "")
}

func testCutFaults(t *testing.T) {
	compareFaults(t, `Piece part ← (std.text.FromUtf8 ⊃ part).decoded
Sum part ← +/ ⊃ part
Size part ← ≢ ⊃ part
Try i ←
    i ≡ "0" : "" std.text.Split "abc"
    i ≡ "1" : Size¨ b"" ⊆ b""
    i ≡ "2" : Size¨ b"," ⊆ 1‿2
    i ≡ "3" : Sum¨ [0u8] ⊆ 1u8‿0u8‿244u8‿17u8
    i ≡ "4" : Piece¨ [10u8] ⊆ 97u8‿10u8‿255u8
    i ≡ "5" : Piece¨ [206u8] ⊆ std.text.Utf8 "λ"
    i ≡ "6" : ⍸ b"" ⍷ b"abc"
    i ≡ "7" : ≢ ⍸ b"z" ⍷ 1‿2 ⍴ b"ab"
    i ≡ "8" : [0] ⊆ 17
    Piece¨ [3] ⊆ 4‿3‿1
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 10, "")
}
