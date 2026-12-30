package app

import (
	"fmt"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

type loop struct {
	body, name   string
	seed         uint64
	state, input machineInt
	data, states []uint64
}

func loops() []loop {
	i32, u8 := machineInt{"i32", 32, true}, machineInt{"u8", 8, false}
	boolean, u64 := machineInt{"flag", 1, false}, machineInt{"u64", 64, false}
	minusOne := ^uint64(0)
	cases := []loop{
		{`s∷i32 Accept b∷u8 ←
    s < 0i32 : s
    (b < 48u8) ∨ b > 57u8 : ¯1i32
    digit ← (i32 std.math.number.Convert b).converted
    (10i32 × s) + digit - 48i32`,
			"Accept", 0, i32, u8, []uint64{'1', '2', '3', '4', '0', '5', 'q', '3', '2'},
			[]uint64{1, 12, 123, 1234, 12340, 123405, minusOne, minusOne, minusOne}},
		{`s∷flag Quote b∷u8 ←
    b = 34u8 : ¬ s
    s`, "Quote", 0, boolean, u8, []uint64{34, 32, 45, 34, 13, 10}, []uint64{1, 1, 1, 0, 0, 0}},
		{`n∷u64 Count b∷flag ←
    b : n + 1u64
    n`, "Count", 100, u64, boolean, []uint64{1, 0, 1, 1}, []uint64{101, 101, 102, 103}},
	}
	advance := loop{`s∷i32 Advance x∷i32 ←
    offset ← x + 3i32
    scale ← 2i32 × x
    bias ← offset - s
    (s + offset) + (scale - bias) - (offset ⌊ scale)`, "Advance", 1, i32, i32, []uint64{1, 0, 3, 5}, nil}
	acc := advance.seed
	for _, x := range advance.data {
		acc = 2*acc + 2*x - min(x+3, 2*x)
		advance.states = append(advance.states, acc)
	}
	cases = append(cases, advance)
	rng := rand.New(rand.NewSource(962))
	for i, f := range integerForms() {
		low, high := f.bounds()
		name := "Transition" + string(rune('A'+i))
		body := fmt.Sprintf(`s∷%[1]s %[2]s item∷%[1]s ←
    item = 0%[1]s : s
    (item = %[3]s) ∨ s < item : s ⊻∵ item
    (¬∵ item) ⌊ s`, f.name, name, f.literal(high))
		values := []uint64{high, low, 1, 0, 2, high, 0}
		for j := 0; j < 63; j++ {
			values = append(values, rng.Uint64()&f.mask())
		}
		var states []uint64
		acc = low
		for _, item := range values {
			if item != 0 {
				if item == high || f.less(acc, item) {
					acc ^= item
				} else if inverse := f.mask() ^ item; f.less(inverse, acc) {
					acc = inverse
				}
			}
			states = append(states, acc)
		}
		cases = append(cases, loop{body, name, low, f, f, values, states})

		name = "Guarded" + string(rune('A'+i))
		body = fmt.Sprintf(`s∷%[1]s %[2]s item∷%[1]s ←
    item < 10%[1]s : item ⌈ s
    item ≤ 20%[1]s : (item - 8%[1]s) × 2%[1]s
    (s + 1%[1]s) ∧∵ 31%[1]s`, f.name, name)
		values = make([]uint64, 32)
		for j := range values {
			values[j] = uint64(j)
		}
		values = append(values, 0, 1, 24, 25, 30, 0, 15, 17, 18)
		acc, states = 3, nil
		for _, item := range values {
			switch {
			case item < 10:
				acc = max(item, acc)
			case item <= 20:
				acc = (item - 8) * 2
			default:
				acc = (acc + 1) & 31
			}
			states = append(states, acc)
		}
		cases = append(cases, loop{body, name, 3, f, f, values, states})
	}
	return cases
}

func TestRecurrence(t *testing.T) {
	t.Run("values", testLoopValues)
	t.Run("faults", testLoopFaults)
	t.Run("fallback", testLoopFallback)
}

func testLoopValues(t *testing.T) {
	var script strings.Builder
	var expected []string
	for _, v := range loops() {
		fmt.Fprintf(&script, "%s\n\ndata%s ← %s\n", v.body, v.name, v.input.strand(v.data))
		for _, op := range []string{"/", "\\"} {
			for _, n := range []int{0, 1, len(v.data)} {
				fmt.Fprintf(&script, "⎕ std.io.console.Print %s %s%s %d ↑ data%s\n", v.state.literal(v.seed), v.name, op, n, v.name)
				result := v.state.show(v.seed)
				if op == "\\" {
					var prefix []string
					for _, s := range v.states[:n] {
						prefix = append(prefix, v.state.show(s))
					}
					result = "[" + strings.Join(prefix, " ") + "]"
				} else if n != 0 {
					result = v.state.show(v.states[n-1])
				}
				expected = append(expected, result)
			}
		}
	}
	app := source(t, script.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_step_reduce"); n != len(expected) {
		t.Fatalf("got %d reductions, want %d", n, len(expected))
	}
	for _, flags := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
	t.Logf("%d fold and scan results including empty vectors matched", len(expected))
}

func testLoopFaults(t *testing.T) {
	var rules, choices strings.Builder
	num := 0
	for i, f := range integerForms() {
		low, high := f.bounds()
		for j, op := range []string{"+", "-", "×"} {
			name := "Check" + string(rune('A'+i)) + string(rune('A'+j))
			fmt.Fprintf(&rules, "s∷%s %s x∷%s ← s %s x\n", f.name, name, f.name, op)
			start, zero, bad := high, uint64(0), uint64(1)
			if op == "-" {
				start = low
			}
			if op == "×" {
				zero, bad = 1, 2
			}
			items := f.strand([]uint64{zero, zero, zero, zero, zero, bad})
			for _, reducer := range []string{"/", "\\"} {
				fmt.Fprintf(&choices, "    i ≡ \"%d\" : %s %s%s %s\n", num, f.literal(start), name, reducer, items)
				num++
			}
		}
	}
	// Long inputs force the vector loop's worst-case overflow guard to fail.
	for j, f := range integerForms()[4:] {
		low, high := f.bounds()
		name := "Count" + string(rune('A'+j))
		start, op := high-1, "+"
		if j%2 != 0 {
			start, op = (low+1)&f.mask(), "-"
		}
		fmt.Fprintf(&rules, "s∷%s %s b∷u8 ←\n    b = 10u8 : s %s 1%s\n    s\n", f.name, name, op, f.name)
		fmt.Fprintf(&choices, "    i ≡ \"%d\" : %s %s/ b\"%s\\n%s\\n\"\n", num, f.literal(start), name,
			strings.Repeat("x", 130), strings.Repeat("y", 75))
		num++
	}
	app := source(t, rules.String()+"Try i ←\n"+choices.String()+`    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`)
	ir := run(t, "explain", app, "--grant", "argv", "--ir")
	if n := strings.Count(ir, "hp_step_reduce"); n != num {
		t.Fatalf("got %d checked reductions, want %d", n, num)
	}
	checkErrors(t, app, num)
}

func checkErrors(t *testing.T, app string, n int, fragments ...string) {
	t.Helper()
	optimized, reference := filepath.Join(filepath.Dir(app), executableName("optimized")), filepath.Join(filepath.Dir(app), executableName("reference"))
	run(t, "build", app, "--grant", "argv", "-o", optimized)
	run(t, "build", app, "--grant", "argv", "--no-opt", "-o", reference)
	for i := 0; i < n; i++ {
		a := execute(t, true, optimized, strconv.Itoa(i))
		b := execute(t, true, reference, strconv.Itoa(i))
		requireText(t, a, fragments...)
		if a != b || !(strings.Contains(a, "overflow") || strings.Contains(a, "out of range") || strings.Contains(a, "machine integer")) {
			t.Fatalf("case %d diagnostics\ngenerated %s\nreference %s", i, a, b)
		}
	}
	t.Logf("%d overflow reports retained exact source diagnostics", n)
}

func testLoopFallback(t *testing.T) {
	app := source(t, `amount ← 1i32
s∷i32 Capture n∷i32 ← s + n + amount
s∷i32 Pair n∷i32 ← s + n
s∷i32 Small n∷i32 ← (u8 std.math.number.Convert n).converted
⎕ std.io.console.Print 0i32 Capture/ 1i32‿2i32
⎕ std.io.console.Print Pair/₂ 1i32‿2i32
⎕ std.io.console.Print 0i32 Pair/@1 2‿2 ⍴ 1i32‿2i32‿3i32‿4i32
⎕ std.io.console.Print 0i32 Small/ [5i32]
`)
	if strings.Contains(run(t, "explain", app, "--ir"), "hp_step_reduce") {
		t.Fatal("captured data, trees, explicit axes and partial conversions must use ordinary reduction")
	}
	if run(t, "run", app) != run(t, "run", app, "--no-opt") {
		t.Fatal("ordinary reduction mismatch")
	}
}
