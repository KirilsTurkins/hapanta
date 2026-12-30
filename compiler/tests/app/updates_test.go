package app

import (
	"bytes"
	"fmt"
	"slices"
	"strings"
	"testing"
)

func TestUnderUpdates(t *testing.T) {
	t.Run("paths", testUpdatePaths)
	t.Run("data", testUpdateLoop)
	t.Run("faults", testUpdateFaults)
	t.Run("bulk", testBulkUpdates)
	t.Run("named", testNamedUpdates)
}

const editLoop = `data Fill n ←
    n = 0 : data
    next ← {⍵ + 1u8}⌾_[n - 1] data
    next Fill n - 1
state Replace n ←
    n = 0 : state
    ({n}⌾_.buffer[n - 1] state) Replace n - 1
`

func testNamedUpdates(t *testing.T) {
	const rules = `Cap x∷u8 ← x ⌊ 110u8
Twice x∷i32 ← x + x
Half x∷f32 ← x × 0.5f32
Bias x∷f64 ← x + 1.5f64
Over x∷i32 ← x - 1i32
Over x∷u8 ← x + 2u8
data Clamp n ←
    n = 0 : data
    i ← n - 1
    next ← Cap⌾_[i] data
    next Clamp i
data Expand n ←
    n = 0 : data
    next ← Twice⌾_[n - 1] data
    next Expand n - 1
data Shrink n ←
    0 = n : data
    (Half⌾_[n - 1] data) Shrink n - 1
data Adjust n ←
    n ≤ 0 : data
    (Bias⌾_[n - 1] data) Adjust n - 1
data Ambiguous n ←
    n = 0 : data
    (Over⌾_[n - 1] data) Ambiguous n - 1
`
	src := source(t, rules+`⎕ std.io.console.Print b"comet" Clamp 4
⎕ std.io.console.Print 1i32‿2i32‿3i32 Expand 2
⎕ std.io.console.Print 1f32‿2f32‿3f32 Shrink 2
⎕ std.io.console.Print 1f64‿2f64‿3f64 Adjust 2
⎕ std.io.console.Print 2i32‿3i32 Ambiguous 2
⎕ std.io.console.Print b"abc" Ambiguous 2
⎕ std.io.console.Print (b"comet"@[axis]) Clamp 3
x ← {⍵ , ⍵}⍣8 3f32‿4f32
⎕ std.io.console.Print (x Shrink ≢ x) ≡ Half x
⎕ std.io.console.Print x[0]
`)
	expected := []string{"[99 110 109 101 116]", "[2 4 3]", "[0.5 1 3]", "[2.5 3.5 3]", "[1 2]", "[99 100 99]", "[axis:5] [99 110 109 101 116]", "true", "3"}
	checkPlan(t, run(t, "explain", src, "--ir"), exactly(5, "hp_edit_member "))
	for _, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", src}, flags...)...), expected)
	}
	compareFaults(t, rules+`Try i ←
    i ≡ "0" : 2147483647i32‿1i32 Expand 2
    i ≡ "1" : 1i32‿2147483647i32 Expand 2
    i ≡ "2" : 1i32‿2i32 Expand 3
    i ≡ "3" : b"xy" Expand 2
    1u8‿255u8 Ambiguous 2
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 5, "")
}

func testUpdatePaths(t *testing.T) {
	app := source(t, editLoop+`Snapshot data ←
    result ← data Fill ≢ data
    ⟨after: result, before: data⟩
Remember pair ←
    result ← pair Replace 5
    ⟨buffer: result.buffer, original: pair.buffer, same: result.backup⟩
range ← ⍳ 5
⎕ std.io.console.Print Snapshot b"ABC"
⎕ std.io.console.Print Remember ⟨buffer: range, backup: range⟩
⎕ std.io.console.Print {⌽ ⍵}⌾_[¯3…5] ⍳ 5
⎕ std.io.console.Print {⍵ + 7}⌾_[3‿0‿2] ⍳ 5
⎕ std.io.console.Print {⍵ × 2}⌾_[true‿false‿true‿true] ⍳ 4
⎕ std.io.console.Print {20‿21‿22}⌾_[1] 3‿3 ⍴ ⍳ 9
⎕ std.io.console.Print {⍵ + 20}⌾_[0…2] 3‿3 ⍴ ⍳ 9
⎕ std.io.console.Print {⍵}⌾_[0…0] b"ab"
⎕ std.io.console.Print {⍵ , "!"}⌾_[1] "a"‿"b"‿"c"
⎕ std.io.console.Print {false}⌾_[0] true‿false
⎕ std.io.console.Print {⍵ + 1}⌾_[0].number ⟨number: 4⟩‿⟨number: 9⟩
rows ← std.data.table.FromColumns ⟨key: 1‿2‿3, count: 4‿5‿6⟩
⎕ std.io.console.Print {9}⌾_[1].count rows
⎕ std.io.console.Print {2.5f64}⌾_[1] 1f64‿2f64
⎕ std.io.console.Print {"m"‿"n"}⌾_[0‿2] "a"‿"b"‿"c"
`)
	ir := run(t, "explain", app, "--ir")
	for _, op := range []string{"hp_tail_update ", "hp_tail_update_at ", "hp_consume_update_at ", "Replace iteration", "Fill iteration"} {
		if !strings.Contains(ir, op) {
			t.Fatalf("missing %s", op)
		}
	}
	expected := []string{
		"⟨after: [66 67 68], before: [65 66 67]⟩",
		"⟨buffer: [1 2 3 4 5], original: [0 1 2 3 4], same: [0 1 2 3 4]⟩",
		"[0 1 4 3 2]", "[7 1 9 10 4]", "[0 1 4 6]", "[3,3] [0 1 2 20 21 22 6 7 8]",
		"[3,3] [20 21 22 23 24 25 6 7 8]", "[97 98]", "[a b! c]", "[false false]",
		"[⟨number: 5⟩ ⟨number: 9⟩]", "[⟨count: 4, key: 1⟩ ⟨count: 9, key: 2⟩ ⟨count: 6, key: 3⟩]",
		"[1 2.5]", "[m b n]",
	}
	for _, flags := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testUpdateLoop(t *testing.T) {
	app := source(t, editLoop+`original ← {⍵ , ⍵}⍣17 b"x"
edited ← original Fill ≢ original
⎕ std.io.console.Print ∧/ edited = 121u8
⎕ std.io.console.Print ∧/ original = 120u8
built ← ⟨buffer: ⍳ 50000⟩ Replace 50000
⎕ std.io.console.Print built.buffer ≡ 1 + ⍳ 50000
`)
	checkLines(t, run(t, "run", app), []string{"true", "true", "true"})
}

func testUpdateFaults(t *testing.T) {
	compareFaults(t, `data Catch n ←
    0 = n : data
    next ← {⍵ + 1u8}⌾_[n - 1] data
    next Catch n - 1
Try i ←
    i ≡ "0" : {⍵ + 1}⌾_[2‿0‿2] ⍳ 5
    i ≡ "1" : {1}⌾_[2‿2] ⍳ 5
    i ≡ "2" : {1u8}⌾_[¯1] ⍳ 5
    i ≡ "3" : {1‿2}⌾_[¯3…5] ⍳ 5
    i ≡ "4" : {1}⌾_[99] ⍳ 5
    i ≡ "5" : {1}⌾_[2…1] ⍳ 5
    i ≡ "6" : 10u8‿255u8‿254u8 Catch 3
    i ≡ "7" : {⍵ + 1}⌾_[2‿0‿2] ⍳ 4000
    i ≡ "8" : {5}⌾_[1] 4‿3 ⍴ ⍳ 12
    {"wrong"}⌾_[0].name ⟨name: 0⟩‿⟨name: 1⟩
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 10, "")
}

// An indexed loop must never turn checked arithmetic into wrapping
// arithmetic. Exercise partial blocks, a hostile unvisited suffix and
// opposite errors at the two ends of the same descending traversal.
func testBulkUpdates(t *testing.T) {
	var code strings.Builder
	var expected []string
	var defs strings.Builder
	loops := []struct {
		name, expression string
		evaluate         func(byte) byte
	}{
		{"AddOne", "⍵ + 1u8", func(x byte) byte { return x + 1 }},
		{"Smaller", "⍵ - 3u8", func(x byte) byte { return x - 3 }},
		{"Bounded", "(⍵ - 5u8) + 10u8", func(x byte) byte { return x + 5 }},
		{"Flip", "⍵ ⊻∵ 128u8", func(x byte) byte { return x ^ 128 }},
		{"Double", "⍵ × 2u8", func(x byte) byte { return x * 2 }},
	}
	for _, loop := range loops {
		fmt.Fprintf(&defs, `data %[1]s n ←
    n = 0 : data
    changed ← {%[2]s}⌾_[n - 1] data
    changed %[1]s n - 1
`, loop.name, loop.expression)
	}
	code.WriteString(defs.String())
	for _, n := range []int{0, 1, 7, 8, 15, 16, 30, 31, 32, 33, 47, 63, 64, 65, 95, 96, 127, 128, 129, 257} {
		input := make([]byte, n)
		for i := range input {
			input[i] = byte(40 + i%60)
		}
		input = append(input, 255, 0, 254)
		fmt.Fprintf(&code, "x%d ← %s\n", n, byteStrand(input))
		for _, loop := range loops {
			fmt.Fprintf(&code, "⎕ std.io.console.Print x%d %s %d\n", n, loop.name, n)
			result := slices.Clone(input)
			for i := 0; i < n; i++ {
				result[i] = loop.evaluate(result[i])
			}
			expected = append(expected, fmt.Sprint(result))
		}
		fmt.Fprintf(&code, "⎕ std.io.console.Print x%d\n", n)
		expected = append(expected, fmt.Sprint(input))
	}
	code.WriteString(`data Keep n ←
    n = 0 : ⌽ data
    ({⍵ + 1u8}⌾_[n - 1] data) Keep n - 1
data WithIndex n ←
    n = 0 : data
    changed ← {⍵ + (u8 std.math.number.Convert n).converted}⌾_[n - 1] data
    changed WithIndex n - 1
⎕ std.io.console.Print b"ab" Keep 2
⎕ std.io.console.Print b"ab" WithIndex 2
⎕ std.io.console.Print (b"ab"@[letter]) AddOne 1
⎕ std.io.console.Print (2‿2 ⍴ b"abcd") AddOne 1
⎕ std.io.console.Print 0 AddOne 0
`)
	expected = append(expected, "[99 98]", "[98 100]", "[letter:2] [98 98]", "[2,2] [98 99 99 100]", "0")
	src := source(t, code.String())
	checkPlan(t, run(t, "explain", src, "--ir"), exactly(len(loops), "hp_edit_cycle "))
	for _, flags := range [][]string{nil, {"--max256"}, {"--sse2"}, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", src}, flags...)...), expected)
	}

	var failures strings.Builder
	failures.WriteString(defs.String() + "Try i ←\n")
	n := 0
	add := func(data []byte, loop string) {
		fmt.Fprintf(&failures, "    i ≡ \"%d\" : (%s) %s %d\n", n, byteStrand(data), loop, len(data))
		n++
	}
	for _, index := range []int{0, 1, 15, 31, 32, 63, 64, 95, 96, 97} {
		for _, issue := range []struct {
			name string
			bad  byte
		}{{"Bounded", 0}, {"Bounded", 255}, {"Smaller", 2}, {"AddOne", 255}, {"Double", 128}} {
			input := bytes.Repeat([]byte{80}, 98)
			input[index] = issue.bad
			add(input, issue.name)
		}
	}
	input := bytes.Repeat([]byte{80}, 131)
	input[0], input[130] = 0, 255
	add(input, "Bounded")
	input[0], input[130] = 255, 0
	add(input, "Bounded")
	failures.WriteString(`    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	checkErrors(t, source(t, failures.String()), n)
}
