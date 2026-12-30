package app

import (
	"fmt"
	"math/big"
	"strconv"
	"strings"
	"testing"
)

func TestFaults(t *testing.T) {
	t.Run("virtual ranges", testVirtualRanges)
	t.Run("layout and expressions", testExpressionFaults)
	t.Run("fusion and frame priority", testFrameFaults)
	t.Run("ordered checked arithmetic", testCheckedArithmetic)
	t.Run("groups and series", testGroupOrder)
}

var bothModes = [][]string{nil, {"--no-opt"}}

func testVirtualRanges(t *testing.T) {
	i := installed(t)
	// Run the two billion-term programs only after checking that neither
	// will try to materialize the input.
	const n = 1_000_000_000
	app := i.write(t, fmt.Sprintf("⎕ std.io.console.Print +/ ×⍨ ⍳ %d", n))
	requireText(t, i.compiler(t, "explain", app), "exact range sum of degree 2")
	want := big.NewInt(n)
	want.Mul(want, big.NewInt(n-1)).Mul(want, big.NewInt(2*n-1)).Quo(want, big.NewInt(6))
	checkLines(t, i.compiler(t, "run", app), []string{want.String()})
	app = i.write(t, `x ← ⍳ 1000000000
⎕ std.io.console.Print ≢ x
⎕ std.io.console.Print x[¯1]
⎕ std.io.console.Print x[0‿4‿¯2]
⎕ std.io.console.Print ¯3 ↑ x
⎕ std.io.console.Print 3 ↑ ⌽ x
⎕ std.io.console.Print +/ 999999997 ↓ x`)
	plan := i.compiler(t, "explain", app, "--ir")
	requireText(t, plan, "6 uses without index storage")
	excludeText(t, plan, "hp_iota")
	checkLines(t, i.compiler(t, "run", app), []string{
		"1000000000", "999999999", "[0 4 999999998]",
		"[999999997 999999998 999999999]", "[999999999 999999998 999999997]", "2999999994",
	})
	for _, tc := range []faultCase{
		{"¯1", "nonnegative length"},
		{"5i32", "one ℤ index"},
		{"2‿3", "one ℤ index"},
	} {
		i.fault(t, "total ← +/ ×⍨ ⍳ "+tc.body, tc.reason, "case.hap:1:")
	}
}

// Compare the entire original location, expression and diagnostic as
// well as checking the expected reason independently.
func (i installation) fault(t *testing.T, body string, parts ...string) {
	t.Helper()
	src := i.write(t, body)
	out, a := i.invoke(t, tool(t), "", 1, "run", src)
	ref, b := i.invoke(t, tool(t), "", 1, "run", src, "--no-opt")
	if a != b || out != "" || ref != "" {
		t.Fatalf("fault for %s\noptimized %s %s\nreference %s %s", body, out, a, ref, b)
	}
	requireText(t, a, parts...)
}

func testExpressionFaults(t *testing.T) {
	i := installed(t)
	for _, tc := range []faultCase{
		{"2 ↑ ⌽ 1", "⌽ needs an array"},
		{"⌽ ⌽ 2", "⌽ needs an array"},
		{"9 ↓ ⌽ 1‿2", "count exceeds leading length"},
		{"+/ ⍉ [1i32‿1i32‿1i32 ⋄ 2147483647i32‿1i32‿1i32]", "overflow at index 3"},
		{"+/₂ ⍉ [1i32‿1i32‿1i32 ⋄ 2147483647i32‿1i32‿1i32]", "overflow at index 3"},
		{"⊻/ ([] ∷ f32[0]) > 1f32", "empty fold has no identity"},
		{"≢ ⍳ ¯1", "nonnegative length"},
		{"+/ [1234] ▽ [20000000i32]", "overflow at index 107"},
		{"+/ 37‿400 ▽ 0i32‿¯20000000i32", "overflow at index 144"},
		{"+/ 1i32 + 100‿1 ▽ 0i32‿2147483647i32", "overflow at index 100"},
		{"+/ ([777] ▽ [3]) × [778] ▽ [5]", "frames do not agree"},
		{"+/ ([777] ▽ [3]) ∷ ℤ[776]", "777"},
		{"+/ 1 ÷ 7‿12 ▽ 4‿0", "at index 7"},
		{"+/ 5‿6 ÷ 0", "division by zero at index 0"},
		{"+/@unknown 5‿6 ÷ 0", "missing axis unknown"},
		{"⌊/ [0] ▽ [4]", "empty fold has no identity"},
		{"+/ (⍳ ¯1) ⋆ 5", "nonnegative length"},
		{"((⍳ 50) ⋆ 4)[50]", "outside axis of length 50"},
		{"((⍳ 3) ⋆ 12)[¯4]", "outside axis of length 3"},
		{"2 ↑ ⍳ 1", "count exceeds leading length"},
		{"(⍳ 3)[5]", "outside axis of length 3"},
		{"{7}¨ ⍳ 2i32", "one ℤ index"},
		{"(+/)⌺3 ¯1i32‿2147483647i32‿1i32‿¯1i32", "overflow at index 1, element 1"},
		{"(+/)⌺3 ¯2147483648i32‿¯1i32‿1i32", "overflow at index 0, element 1"},
		{"(+/)⌺0 1f32‿2f32", "positive width"},
		{"(⌈/)⌺2 (1f64‿3f64)@[sample]", "positional vector"},
	} {
		i.fault(t, "x ← "+tc.body, tc.reason, "case.hap:1:")
	}
	for _, tc := range []faultCase{
		{"x ← 4 ↑ ⍋ 3‿1", "count exceeds leading length"},
		{"x ← 0 ↑ (1‿2)[⍒ 3‿1‿2]", "index"},
		{"x ← +/ ⍋ 7", "keys must be a vector"},
		{"x ← ≢ ⍒ [⟨value: 1⟩]", "grade requires ordered keys"},
		{"p ← ⍋ 3‿2‿1\nx ← (1‿2)[p]\ny ← (4‿5‿6)[p]", "index 2 outside axis"},
		{"m ← 3‿0 ⍴ ([] ∷ f32[0])\nx ← m[3‿1]", "index 3 outside axis"},
		{"p ← ⍒ 9i32‿2i32‿3i32‿7i32‿4i32‿6i32\na ← (7‿9)[p]\nb ← (⍳ 6)[p]\nx ← 0 ↑ a\ny ← 1 ↑ b", "index 3 outside axis"},
		{"p ← ⍋ 1i32‿3i32‿2i32\na ← (7‿8‿9)[p]\nb ← (⍳ 3)[p]\nx ← ¯4 ↑ a\ny ← 1 ↑ b", "count exceeds leading length"},
		{"p ← ⍋ 1‿3‿2\na ← (7‿9)[p]\nb ← (4‿5‿6)[p]\nx ← 0 ↑ a", "index 2 outside axis"},
		{"p ← ⍋ 1‿3‿2\na ← (7‿8‿9)[p]\nb ← (4‿5‿6)[p]\nx ← ¯4 ↑ a", "count exceeds leading length"},
		{"x ← 1i32 ↑ ⍋ 2‿3", "expected one ℤ index"},
	} {
		i.fault(t, tc.body, tc.reason)
	}
}

func testFrameFaults(t *testing.T) {
	i := installed(t)
	for _, flags := range [][]string{nil, {"--no-opt"}, {"--sse2"}, {"--scalar"}} {
		for _, tc := range []struct {
			name        string
			line, index int
		}{
			{"step", 3, 0},
			{"vector", 2, 1},
		} {
			exe := i.build(t, "compiler/tests/regression/"+tc.name+".hap", tc.name+strings.Join(flags, ""), flags...)
			i.fails(t, exe, "2147483646 2147483647 0 0 0 0 0 0 0\n", fmt.Sprintf("%s.hap:%d:", tc.name, tc.line), fmt.Sprintf("overflow at index %d", tc.index))
			i.success(t, exe, "0 1 -2 9\n", "[2 3 0 11]")
		}
	}

	const named = "compiler/tests/regression/project_fault.hap"
	requireText(t, i.compiler(t, "explain", named, "--ir"), "hp_frame_guard", "hp_dense_project_three_rows_uniform_f32")
	opt, ref := i.build(t, named, "named"), i.build(t, named, "named-ref", "--no-opt")
	for _, tc := range []struct {
		input string
		line  int
	}{
		{"2 3\n4 5 6\n", 0},
		{"2\n4\n", 4},
		{"2 3\n4\n", 5},
		{"1\n5 6 7\n", 4},
	} {
		exit := 0
		if tc.line != 0 {
			exit = 1
		}
		out, a := i.invoke(t, opt, tc.input, exit)
		base, b := i.invoke(t, ref, tc.input, exit)
		if a != b || out != base {
			t.Fatalf("named input %q\n%s %s\n%s %s", tc.input, out, a, base, b)
		}
		if exit != 0 {
			if out != "" {
				t.Fatal(out)
			}
			requireText(t, a, fmt.Sprintf("project_fault.hap:%d:", tc.line), "frames do not agree")
		} else if strings.TrimSpace(out) != "[row:2] [27 60]" {
			t.Fatal(out)
		}
	}
	for _, flags := range bothModes {
		suffix := strings.Join(flags, "")
		scale := i.build(t, "compiler/tests/regression/scale.hap", "scale"+suffix, flags...)
		for _, k := range []int{1, 2, 4, 8} {
			i.success(t, scale, fmt.Sprintf("8 16 32\n%d %d\n", k, k), fmt.Sprintf("[%g %d %d]", 4.0/float64(k), 8/k, 16/k))
		}
		for _, tc := range []struct {
			name, plan, input, want string
			bad                     []struct{ input, site string }
		}{
			{"three", "map three inputs", "1 2\n3 4\n4 5\n", "[13 22]", []struct{ input, site string }{
				{"1 2\n3\n4 5\n", "three.hap:4:"},
				{"1\n3 4\n4 5\n", "three.hap:5:"},
			}},
			{"priority", "fused ordered sum", "1 2\n3 4\n8 9\n", "10\n[7 7]", []struct{ input, site string }{
				{"2\n1 2\n0 1 2\n", "priority.hap:4:"},
				{"2\n1\n0 1 2\n", "priority.hap:5:"},
			}},
		} {
			src := "compiler/tests/regression/" + tc.name + ".hap"
			plan := i.compiler(t, append([]string{"explain", src, "--ir"}, flags...)...)
			if len(flags) == 0 {
				requireText(t, plan, "hp_frame_guard", tc.plan)
			}
			exe := i.build(t, src, tc.name+suffix, flags...)
			i.success(t, exe, tc.input, tc.want)
			for _, bad := range tc.bad {
				i.fails(t, exe, bad.input, bad.site, "frames do not agree")
			}
		}
		app := i.write(t, `x ← ⎕ std.io.console.ReadF32 ⟨⟩
y ← ⎕ std.io.console.ReadF32 ⟨⟩
d ← x - y
t ← ⌈/ ×⍨ d`)
		peak := i.build(t, app, "peak"+suffix, flags...)
		for _, tc := range []struct {
			input string
			line  int
			why   string
		}{
			{"\n1\n", 3, "frames do not agree"},
			{"\n\n", 4, "empty fold has no identity"},
		} {
			i.fails(t, peak, tc.input, fmt.Sprintf("case.hap:%d:", tc.line), tc.why)
		}
	}
}

func testCheckedArithmetic(t *testing.T) {
	i := installed(t)
	for _, flags := range bothModes {
		for j, op := range []string{"+/", "+\\"} {
			src := i.write(t, "x ← ⎕ std.io.console.ReadI32 ⟨⟩\n⎕ std.io.console.Print "+op+" x")
			exe := i.build(t, src, "reduction"+strconv.Itoa(j)+strings.Join(flags, ""), flags...)
			for _, pos := range []int{1, 63, 64, 65, 191} {
				for _, values := range []string{"2147483647 1 -1", "-2147483648 -1 1"} {
					line := strings.Repeat("0 ", pos-1) + values + strings.Repeat(" 0", 128) + "\n"
					i.fails(t, exe, line, fmt.Sprintf("overflow at index %d", pos), "case.hap:2:")
				}
			}
		}
	}
	for _, tc := range []faultCase{
		{"2147483647i32‿1i32 +.× 2i32‿1i32", "in product at index 0"},
		{"2147483647i32‿1i32 +.× 1i32‿1i32", "in sum at index 1"},
		{"[2147483647i32‿1i32‿¯1i32 ⋄ 0i32‿0i32‿0i32 ⋄ 0i32‿0i32‿0i32] +.× [1i32‿1i32‿1i32‿1i32 ⋄ 1i32‿1i32‿1i32‿1i32 ⋄ 1i32‿1i32‿1i32‿1i32]", "in sum at index 1"},
		{"[¯2147483648i32‿0i32 ⋄ 0i32‿0i32 ⋄ 0i32‿0i32] +.× [0i32‿¯1i32‿1i32‿1i32 ⋄ 1i32‿1i32‿1i32‿1i32]", "in product at index 0"},
	} {
		i.fault(t, "⎕ std.io.console.Print "+tc.body, tc.reason)
	}
	double := i.build(t, "compiler/tests/regression/double.hap", "double")
	for _, pos := range []int{0, 2, 7, 8, 15, 16, 17} {
		line := strings.Repeat("0 ", pos) + "1073741824 " + strings.Repeat("0 ", 6) + "-2147483648\n"
		i.fails(t, double, line, "x + x", fmt.Sprintf("overflow at index %d", pos))
	}
	i.success(t, double, "\n", "[]")
}

func testGroupOrder(t *testing.T) {
	i := installed(t)
	i.fault(t, `k ← 1‿2‿2‿1
v ← 2147483647i32‿2147483647i32‿1i32‿1i32
y ← k (+/)⌸ v`, "overflow at index 0")
	for _, flags := range bothModes {
		exe := i.build(t, "compiler/tests/regression/series.hap", "series"+strings.Join(flags, ""), flags...)
		for _, n := range []int{0, 1, 7, 8, 15, 16, 17, 255, 256, 257, 4097} {
			x, y := make([]string, n), make([]string, n)
			want := 0
			for j := range x {
				a, b := j%37-18, j%5
				x[j], y[j] = strconv.Itoa(a), strconv.Itoa(b)
				want += (a - b) * (a - b)
			}
			data := strings.Join(x, " ") + "\n" + strings.Join(y, " ") + "\n"
			out, _ := i.invoke(t, exe, data, 0)
			got, err := strconv.ParseFloat(strings.TrimSpace(out), 64)
			if err != nil || got != float64(want) {
				t.Fatalf("series length %d returned %q, want %d", n, out, want)
			}
		}
		i.fails(t, exe, "1 2 3\n4 5\n", "frames do not agree", "series.hap:3:")
	}
}
