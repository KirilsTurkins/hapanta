package app

import (
	"fmt"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func TestBufferSlices(t *testing.T) {
	t.Run("values", testSliceValues)
	t.Run("diagnostics", testSliceDiagnostics)
	t.Run("tree", testTreeFaults)
	t.Run("utf8", testUTF8Views)
}

func testSliceValues(t *testing.T) {
	text := `s∷i32 Count b∷u8 ←
    b = 49u8 : s + 1i32
    s

digits ← b"__12145___"
data ← 5 ↑ 2 ↓ digits
⎕ std.io.console.Print 0i32 Count/ data
⎕ std.io.console.Print 10 ⊥ ⊥ data - 48u8
⎕ std.io.console.Print 0i32 Count\ data
⎕ std.io.console.Print std.text.FromUtf8 data
⎕ std.io.console.Print (u16 std.math.number.Convert data).converted
⎕ std.io.console.Print ⊥ data
⎕ std.io.console.Print 0i32 Count/ 0 ↑ data
⎕ std.io.console.Print 0i32 Count/ ¯3 ↓ ¯8 ↑ digits
⎕ std.io.console.Print 12 ⊥ ⊥ ¯1 ↓ 1 ↓ 10u8‿1u8‿2u8‿3u8‿11u8
cells ← 7‿2 ⍴ 1‿2‿3‿4‿5‿6‿7‿8‿9‿10‿11‿12‿13‿14
⎕ std.io.console.Print +/ 3 ↑ 2 ↓ cells
⎕ std.io.console.Print +/@1 ¯3 ↑ cells
⎕ std.io.console.Print +/ , 2 ↓ cells
⎕ std.io.console.Print +/ , 2‿5 ⍴ 2 ↓ cells
⎕ std.io.console.Print +/₂ 1 ↓ 3f64‿4f64‿5f64‿6f64
⎕ std.io.console.Print ∧/ 1 ↓ false‿true‿true
⎕ std.io.console.Print ∨/ ¯1 ↓ false‿false‿true
⎕ std.io.console.Print std.text.FromUtf8 digits
`
	expected := []string{"2", "12145", "[1 1 2 2 2]", "⟨decoded: 12145⟩", "[49 50 49 52 53]",
		"[49 50 49 52 53]", "0", "2", "171", "[21 24]", "[19 23 27]", "95", "95", "15", "true", "false", "⟨decoded: __12145___⟩"}
	for _, f := range integerForms() {
		n := f.strand([]uint64{29, 1, 2, 3, 4, 5, 39})
		text += fmt.Sprintf("⎕ std.io.console.Print +/ 5 ↑ 1 ↓ %s\n", n)
		text += fmt.Sprintf("⎕ std.io.console.Print +\\ ¯1 ↓ 1 ↓ %s\n", n)
		expected = append(expected, "15", "[1 3 6 10 15]")
	}
	app := source(t, text)
	ir := run(t, "explain", app, "--ir")
	for _, term := range []string{"hp_borrow_drop", "hp_borrow_take", "hp_borrow_reshape", "hp_borrow_ravel", "hp_step_reduce", "hp_decode_digits"} {
		if !strings.Contains(ir, term) {
			t.Fatalf("no %s\n%s", term, ir)
		}
	}
	for _, flags := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}

	// One consumer returns the actual array. No internal range may escape.
	escape := source(t, `Tail data ←
    y ← 1 ↓ data
    ⟨values: y, total: +/ y⟩
⎕ std.io.console.Print Tail 5u8‿6u8‿7u8
`)
	if strings.Contains(run(t, "explain", escape, "--ir"), "hp_borrow_drop") {
		t.Fatal("slice escaped into record")
	}
	checkLines(t, run(t, "run", escape), []string{"⟨total: 13, values: [6 7]⟩"})
}

func testSliceDiagnostics(t *testing.T) {
	program := `s∷u8 Accumulate b∷u8 ← s + b
Identity data ← data
Try i ←
    i ≡ "0" : +/ 3 ↑ 1 ↓ 5u8‿201u8‿2u8‿60u8
    i ≡ "1" : +/ 5 ↑ 2 ↓ 0u8‿1u8‿2u8
    i ≡ "2" : 10 ⊥ ⊥ (1 ↓ b"_9b0/") - 48u8
    i ≡ "3" : 0u8 Accumulate/ 1 ↓ 12u8‿11u8‿12u8‿255u8
    i ≡ "4" : 0u8 Accumulate\ 1 ↓ 12u8‿11u8‿12u8‿255u8
    i ≡ "5" : +/ 1 ↓ Identity 2u8
    i ≡ "6" : (u8 std.math.number.Convert (1 ↓ 1i32‿12i32‿¯7i32)).converted
    i ≡ "7" : +/ 2‿2 ⍴ 2 ↓ Identity 1‿2‿3
    i ≡ "8" : +/ (std.text.Utf8 "λ")[0…3]
    i ≡ "9" : +/ (std.text.Utf8 "λ")[¯1…0]
    i ≡ "10" : +/ (std.text.Utf8 21)[0…1]
    i ≡ "11" : +/ (std.text.Utf8 "_λ")[1…3]
    i ≡ "12" : +/ (std.text.Utf8 "λ")[0f32…1]
    i ≡ "13" : +/ (std.text.Utf8 "abcd")[0…3][0…4]
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`
	compareFaults(t, program, 14, "")
}

func testTreeFaults(t *testing.T) {
	// At level one the pair at (4,5) overflows. At level two, (0,1)
	// plus (2,3) would overflow as well. A streaming implementation must
	// preserve the original breadth-first diagnostic at logical index 5.
	var script strings.Builder
	script.WriteString("Try i ←\n")
	for i, f := range integerForms() {
		_, high := f.bounds()
		data := f.strand([]uint64{17, high - 1, 0, 2, 0, high, 1})
		fmt.Fprintf(&script, "    i ≡ \"%d\" : +/₂ 1 ↓ %s\n", i, data)
	}
	script.WriteString(`    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	compareFaults(t, script.String(), 8, "at index 5")
}

func compareFaults(t *testing.T, body string, cases int, fragment string) {
	t.Helper()
	app := source(t, body)
	optimized := filepath.Join(filepath.Dir(app), executableName("optimized"))
	reference := filepath.Join(filepath.Dir(app), executableName("reference"))
	run(t, "build", app, "--grant", "argv", "-o", optimized)
	run(t, "build", app, "--grant", "argv", "--no-opt", "-o", reference)
	for i := 0; i < cases; i++ {
		got := execute(t, true, optimized, strconv.Itoa(i))
		want := execute(t, true, reference, strconv.Itoa(i))
		if got != want || !strings.Contains(got, fragment) {
			t.Fatalf("case %d\ngot  %s\nwant %s", i, got, want)
		}
	}
}

func testUTF8Views(t *testing.T) {
	code := source(t, `Digits word ←
    data ← std.text.Utf8 word
    part ← data[2…¯1]
    n ← ≢ part
    ⟨len: n, value: 10 ⊥ ⊥ part - 48u8⟩
⎕ std.io.console.Print Digits "λ12345!"
⎕ std.io.console.Print std.text.FromUtf8 (std.text.Utf8 "λ1!")[0…1]
⎕ std.io.console.Print std.text.FromUtf8 (std.text.Utf8 "λ1!")[1…2]
⎕ std.io.console.Print std.text.FromUtf8 (std.text.Utf8 "λ1!")[0…2]
⎕ std.io.console.Print std.text.FromUtf8 (std.text.Utf8 "λ1!")[2…2]
⎕ std.io.console.Print +/ 1 ↓ (std.text.Utf8 "abc")[0…¯1]
⎕ std.io.console.Print ⍸ (std.text.Utf8 "aλaλa")[1…¯1] = 97u8
⎕ std.io.console.Print ⊥ (2‿3 ⍴ std.text.Utf8 "abc123")[1…2]
⎕ std.io.console.Print +/ (2‿3 ⍴ std.text.Utf8 "012345")[0…2]
⎕ std.io.console.Print ≢ std.text.Utf8 ""
⎕ std.io.console.Print ⍴ std.text.Utf8 "λ1!"
⎕ std.io.console.Print +/ (std.text.Utf8 "λ")[0u8…1]
`)
	ir := run(t, "explain", code, "--ir")
	for _, op := range []string{"hp_borrow_utf8", "hp_borrow_select"} {
		if !strings.Contains(ir, op) {
			t.Fatalf("missing %s", op)
		}
	}
	for _, flags := range [][]string{nil, {"--no-opt"}, {"--scalar"}} {
		checkLines(t, run(t, append([]string{"run", code}, flags...)...), []string{
			"⟨len: 5, value: 12345⟩", "⟨invalid: 0⟩", "⟨invalid: 0⟩", "⟨decoded: λ⟩", "⟨decoded: ⟩", "98", "[2]", "[1,3] [49 50 51]", "[99 101 103]", "0", "[4]", "206",
		})
	}
	app := source(t, `Return textValue ←
    bytes ← std.text.Utf8 textValue
    ⟨data: bytes[1…3], length: ≢ bytes⟩
⎕ std.io.console.Print Return "!λ!"
`)
	if strings.Contains(run(t, "explain", app, "--ir"), "hp_borrow_") {
		t.Fatal("escaped text input")
	}
	checkLines(t, run(t, "run", app), []string{"⟨data: [206 187], length: 4⟩"})
}
