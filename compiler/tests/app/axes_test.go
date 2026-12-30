package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

func TestAxes(t *testing.T) {
	t.Run("permutations", testAxisPermutations)
	t.Run("metadata", testAxisMetadata)
	t.Run("faults", testAxisFaults)
}

func ordinalStrand(values []int) string {
	if len(values) == 0 {
		return "[]"
	}
	if len(values) == 1 {
		return "[" + strconv.Itoa(values[0]) + "]"
	}
	parts := make([]string, len(values))
	for i, v := range values {
		parts[i] = strconv.Itoa(v)
	}
	return strings.Join(parts, "‿")
}

// Walk source coordinates independently of the compiler's output-order
// strides, and place the original index into its new row-major position.
func axisOracle(shape, order []int) ([]int, []int) {
	dims := make([]int, len(shape))
	n := 1
	for i, d := range order {
		dims[i] = shape[d]
		n *= shape[d]
	}
	expected := make([]int, n)
	coords := make([]int, len(shape))
	for i := 0; i < n; i++ {
		x := i
		for j := len(shape) - 1; j >= 0; j-- {
			coords[j] = x % shape[j]
			x /= shape[j]
		}
		dest := 0
		for _, k := range order {
			dest = dest*shape[k] + coords[k]
		}
		expected[dest] = i
	}
	return dims, expected
}

func testAxisPermutations(t *testing.T) {
	var code strings.Builder
	code.WriteString(`Check p ←
    values ← p.dims ⍴ ⍳ ×/ p.dims
    moved ← p.order ⍉ values
    truth ← p.shape ⍴ p.positions
    (moved ≡ truth) ∧ (values ≡ p.undo ⍉ moved) ∧ truth ≡ p.order std.array.Permute values
`)
	n := 0
	add := func(shape, order []int) {
		dims, expected := axisOracle(shape, order)
		inverse := make([]int, len(order))
		for i, k := range order {
			inverse[k] = i
		}
		fmt.Fprintf(&code, `"permutation %d" ⊨
    Check ⟨dims: %s, order: %s, shape: %s, positions: %s, undo: %s⟩
`, n, ordinalStrand(shape), ordinalStrand(order), ordinalStrand(dims), ordinalStrand(expected), ordinalStrand(inverse))
		n++
	}
	for _, shape := range [][]int{{5}, {3, 7}, {2, 3, 5}, {2, 1, 3, 5}, {2, 3, 2, 2, 3}} {
		order := make([]int, len(shape))
		for i := range order {
			order[i] = i
		}
		var generate func(int)
		generate = func(i int) {
			if i == len(order) {
				add(shape, order)
				return
			}
			for j := i; j < len(order); j++ {
				order[i], order[j] = order[j], order[i]
				generate(i + 1)
				order[i], order[j] = order[j], order[i]
			}
		}
		generate(0)
	}
	add([]int{3, 33, 35}, []int{0, 2, 1})
	add([]int{3, 5, 7, 9}, []int{2, 3, 0, 1})
	app := source(t, code.String())
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), fmt.Sprintf("%d passed", n))
	}
}

func testAxisMetadata(t *testing.T) {
	app := source(t, `x ← (2‿3‿4 ⍴ ⍳ 24)@[a,b,c]
Shape order ← ⍴ order ⍉ x
Length order ← ≢ order ⍉ x
Names order ← @ order ⍉ x
f First s ← f ⍉ s ⍉ x
Once order ← ⍉ order ⍉ x
Back order ← order ⍉ ⍉ x
layout ← 2‿0‿1
"Shape only consumers and inverse orders" ⊨
    (Shape layout) ≡ 4‿2‿3
    (Length layout) = 4
    (Names layout) ≡ "c"‿"a"‿"b"
    (1‿2‿0 First layout) ≡ x
    (Once 2‿1‿0) ≡ x
    (Back 2‿1‿0) ≡ x
    (@ ⍉ x) ≡ "c"‿"b"‿"a"
    (⍉ ⍉ x) ≡ x
    (⍉ x) ≡ 2‿1‿0 ⍉ x
    (⍴ 1‿0 ⍉ i32[1000000,1000000000]) ≡ 1000000000‿1000000
    (1‿0 ⍉ i32[r:·,c:4]) ≡ i32[c:4,r:·]
    (⍴ layout ⍉ 2‿0‿3 ⍴ 0 ↑ [1]) ≡ 3‿2‿0

"Static names, runtime names and named reductions" ⊨
    names ← "day"‿"lane"
    m ← names @ [1‿2‿3 ⋄ 4‿5‿6]
    m ≡ [1‿2‿3 ⋄ 4‿5‿6]@[day,lane]
    (names @ [] @ m) ≡ m
    (@ m) ≡ names
    (@ [] @ m) ≡ 0 ↑ [""]
    (+/@day m) ≡ (5‿7‿9)@[lane]
    (("m"‿"n") @ m) ≡ [1‿2‿3 ⋄ 4‿5‿6]@[m,n]
    (("日"‿"β3") @ m) ≡ [1‿2‿3 ⋄ 4‿5‿6]@[日,β3]
    ("lane"‿"day" std.array.Permute m) ≡ ⍉ m
    ("x"‿"y" std.array.Rename m) ≡ [1‿2‿3 ⋄ 4‿5‿6]@[x,y]
    (std.array.Unlabel m) ≡ [] @ m
    ([] ⍉ 7) = 7
    (@ 7) ≡ 0 ↑ [""]
    ([] @ 7) = 7
    (@ f32[test:·]) ≡ ["test"]
    (["time"] @ f32[test:·]) ≡ f32[time:·]

"Packed values, boxed objects and columns" ⊨
    bytes ← 2‿3 ⍴ b"abcdef"
    (1‿0 ⍉ bytes) ≡ 3‿2 ⍴ b"adbecf"
    words ← 2‿3 ⍴ "a"‿"b"‿"c"‿"α"‿"β"‿"γ"
    (1‿0 ⍉ words) ≡ 3‿2 ⍴ "a"‿"α"‿"b"‿"β"‿"c"‿"γ"
    boxed ← {⊂ ⍵}¨ words
    (1‿0 ⍉ boxed) ≡ {⊂ ⍵}¨ ⍉ words
    cols ← std.data.table.FromColumns ⟨word: (, words), id: (, bytes)⟩
    table ← "r"‿"c" @ 2‿3 ⍴ cols
    changed ← 1‿0 ⍉ table
    changed.word ≡ "c"‿"r" @ ⍉ words
    changed.id ≡ "c"‿"r" @ ⍉ bytes
    (1‿0 ⍉ changed) ≡ table
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_permuted_shape ", "hp_permuted_length ", "hp_permuted_axes ", "hp_permute_twice ", "hp_axes ", "hp_rename_axes ")
	excludeText(t, ir, "hp_std_array_")
	for _, mode := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, mode...)...), "3 passed")
	}
}

func testAxisFaults(t *testing.T) {
	compareFaults(t, `Try i ←
    x ← (2‿3 ⍴ ⍳ 6)@[row,col]
    bad ← 1‿1
    rev ← 1‿0
    i ≡ "0" : bad ⍉ x
    i ≡ "1" : 0‿2 ⍉ x
    i ≡ "2" : ¯1‿0 ⍉ x
    i ≡ "3" : [1] ⍉ x
    i ≡ "4" : rev@[axis] ⍉ x
    i ≡ "5" : 1i32‿0i32 ⍉ x
    i ≡ "6" : "a"‿"a" @ x
    i ≡ "7" : ["col"] @ x
    i ≡ "8" : "r"‿"2c" @ x
    i ≡ "9" : (""‿"b") @ x
    i ≡ "10" : ("x"‿"y")@[dim] @ x
    i ≡ "11" : "col"‿"missing" std.array.Permute x
    i ≡ "12" : ⍴ bad ⍉ x
    i ≡ "13" : ≢ bad ⍉ x
    i ≡ "14" : @ bad ⍉ x
    i ≡ "15" : rev ⍉ bad ⍉ x
    i ≡ "16" : bad ⍉ rev ⍉ x
    i ≡ "17" : [] std.array.Rename x
    i ≡ "18" : 0‿1 @ x
    i ≡ "19" : bad ⍉ 0‿2 ⍴ []
    i ≡ "20" : @ (1‿1 ⍉ text[·,·])
    i ≡ "21" : "row"‿"col" std.array.Permute [] @ x
    0
⎕ Main env ⇐
    show ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 22, "")
}
