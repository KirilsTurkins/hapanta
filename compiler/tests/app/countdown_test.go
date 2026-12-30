package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func TestCountdown(t *testing.T) {
	t.Run("integers", testCountValues)
	t.Run("faults", testCountFaults)
	t.Run("large", testCountLarge)
	t.Run("series", testCountSeries)
}

func testCountValues(t *testing.T) {
	var script strings.Builder
	var expected []string
	for i, f := range integerForms() {
		name := "Bits" + string(rune('A'+i))
		fmt.Fprintf(&script, `s∷%[1]s %[2]s n∷%[1]s ←
    n = 0%[1]s : s
    n < 4%[1]s : (s ⌊ n) %[2]s n - 1%[1]s
    (s ⊻∵ n) %[2]s n - 1%[1]s

`, f.name, name)
		low, high := f.bounds()
		for _, seed := range []uint64{low, high, 7} {
			for _, n := range []uint64{0, 1, 3, 7, 90} {
				v := seed
				for j := n; j > 0; j-- {
					if j >= 4 {
						v ^= j
					} else if f.less(j, v) {
						v = j
					}
				}
				fmt.Fprintf(&script, "⎕ std.io.console.Print %s %s %s\n", f.literal(seed), name, f.literal(n))
				expected = append(expected, f.show(v))
			}
		}
	}
	script.WriteString(`s∷i64 Total n∷u32 ←
    0u32 = n : s
    value ← (i64 std.math.number.Convert n).converted
    (s + value) Total n - 1u32

s∷flag Flip n∷i32 ←
    n ≤ 0i32 : s
    (¬ s) Flip n - 1i32

s∷u64 Product n∷u64 ←
    n ≡ 0u64 : s
    (s × n) Product n - 1u64

s∷u32 Shared n∷u32 ←
    0u32 ≥ n : s
    k ← n - 1u32
    (s + k) Shared k

s∷i32 Stride n∷i32 ←
    n ≤ 0i32 : s
    (s + 1i32) Stride n - 2i32

s∷i32 Early n∷i32 ←
    n = 0i32 : s
    n < 3i32 : s + 6i32
    (s + 1i32) Early n - 1i32

⎕ std.io.console.Print 5i64 Total 0u32‿1u32‿2u32‿100u32
⎕ std.io.console.Print true Flip ¯7i32‿0i32‿99i32‿100i32
⎕ std.io.console.Print 1u64 Product 20u64
⎕ std.io.console.Print 2u32 Shared 10u32
⎕ std.io.console.Print 0i32 Stride 10i32
⎕ std.io.console.Print 0i32 Early 10i32
`)
	expected = append(expected, "[5 6 8 5055]", "[true true false true]", "2432902008176640000", "47", "5", "14")
	app := source(t, script.String())
	ir := run(t, "explain", app, "--ir")
	if strings.Count(ir, "hp_countdown_kernel") != 12 || strings.Contains(ir, "Stride  checked countdown") || strings.Contains(ir, "Early  checked countdown") {
		for _, s := range strings.Split(ir, "\n") {
			if strings.Contains(s, "countdown") {
				t.Log(s)
			}
		}
		t.Fatal("wrong tail loop selection")
	}
	for _, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testCountFaults(t *testing.T) {
	app := source(t, `s∷i8 Narrow n∷i32 ←
    n = 0i32 : s
    (s + 1i8) Narrow n - 1i32
s∷u64 Product n∷u64 ←
    n = 0u64 : s
    (s × n) Product n - 1u64
s∷i32 Guard n∷i32 ←
    n = 0i32 : s
    n < 3i32 : (s + 2147483647i32) Guard n - 1i32
    (s + 1i32) Guard n - 1i32
s∷i32 Negative n∷i32 ←
    n = 0i32 : s
    (s + 1i32) Negative n - 1i32
s∷u32 Cross n∷u32 ←
    n = 0u32 : s
    (s - 1u32) Cross n - 1u32
⎕ Main env ⇐
    name ← env.argv[0]
    name ≡ "narrow" : ⊥ 1i8 Narrow 900i32
    name ≡ "unsigned" : ⊥ 1u64 Product 25u64
    name ≡ "guard" : ⊥ 1i32 Guard 6i32
    name ≡ "negative" : ⊥ 2147483646i32 Negative ¯1i32
    name ≡ "late" : ⊥ 35000u32 Cross 36001u32
    values ← 1i8‿120i8 Narrow 3i32‿12i32
    ⊥ values[0]
`)
	expected := map[string]string{"narrow": ":3:", "unsigned": ":6:", "guard": ":9:", "negative": ":13:", "late": ":16:", "lift": ":3:"}
	if ir := run(t, "explain", app, "--grant", "argv", "--ir"); strings.Count(ir, "hp_countdown_kernel") != 5 {
		t.Fatalf("fault cases missing countdowns\n%s", ir)
	}
	reference := map[string]string{}
	for i, flags := range [][]string{{"--no-opt"}, nil} {
		exe := filepath.Join(filepath.Dir(app), fmt.Sprintf("errors%d.exe", i))
		run(t, append([]string{"build", app, "-o", exe, "--grant", "argv"}, flags...)...)
		for mode, location := range expected {
			message := execute(t, true, exe, mode)
			reason := "overflow"
			if mode == "unsigned" || mode == "late" {
				reason = "expected a nonnegative machine integer"
			}
			if !strings.Contains(message, location) || !strings.Contains(message, reason) || i > 0 && message != reference[mode] {
				t.Errorf("wrong fault for %s\n%s\n%s", mode, message, reference[mode])
			}
			reference[mode] = message
		}
	}
}

func testCountLarge(t *testing.T) {
	app := source(t, `s∷u64 Sum n∷u64 ←
    n = 0u64 : s
    (s + n) Sum n - 1u64
s∷u64 Rotate n∷u64 ←
    n = 0u64 : s
    (s ⊻∵ (n ⌊ s)) Rotate n - 1u64
⎕ Long x ← x Rotate 99999999999999999u64
⎕ Main env ⇐
    value ← 7u64 Sum 100000000u64
    reply ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 3000000⟩, work: Long 123456789u64⟩
    a ← ⎕ std.io.console.Print value
    b ← ⎕ std.io.console.Print reply
    0
`)
	if ir := run(t, "explain", app, "--grant", "timer", "--ir"); strings.Count(ir, "hp_countdown_kernel") != 2 {
		t.Fatalf("missing countdowns\n%s", ir)
	}
	checkLines(t, run(t, "run", app, "--grant", "timer"), []string{"5000000050000007", "⟨expired: ⟨⟩⟩"})
}

func testCountSeries(t *testing.T) {
	var script strings.Builder
	var expected []string
	for i, f := range integerForms() {
		low, high := f.bounds()
		for j, term := range []string{"s + n", "n + s", "s - n", "s + 3" + f.name, "s - 3" + f.name} {
			name := "Range" + string(rune('A'+i)) + string(rune('A'+j))
			fmt.Fprintf(&script, `s∷%[1]s %[2]s n∷%[1]s ←
    n = 0%[1]s : s
    (%[3]s) %[2]s n - 1%[1]s
`, f.name, name, term)
			for _, n := range []uint64{0, 1, 2, 7, 15} {
				delta := n * (n + 1) / 2
				if j >= 3 {
					delta = n * 3
				}
				seed, end := high-delta, high
				if j == 2 || j == 4 {
					seed, end = low+delta, low
				}
				fmt.Fprintf(&script, "⎕ std.io.console.Print %s %s %s\n", f.literal(seed), name, f.literal(n))
				expected = append(expected, f.show(end))
			}
		}
	}
	script.WriteString(`s∷i64 Decrease n∷u32 ←
    n = 0u32 : s
    (¯2147483648i64 + s) Decrease n - 1u32
s∷i64 Plus n∷u32 ←
    n = 0u32 : s
    (s + (i64 std.math.number.Convert n).converted) Plus n - 1u32
s∷i64 Dead n∷i64 ←
    n = 0i64 : s
    value ← (n × n)
    (s + n) Dead n - 1i64
⎕ std.io.console.Print 0i64 Decrease 100u32
⎕ std.io.console.Print 3i64 Plus 110u32
⎕ std.io.console.Print 0i64 Dead 5i64
`)
	expected = append(expected, "-214748364800", "6108", "15")
	app := source(t, script.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "monotone series"); n != 42 {
		t.Errorf("expected 42 monotone series, got %d", n)
	}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}

	large := source(t, `s∷i64 Plus n∷u32 ←
    n = 0u32 : s
    (s + (i64 std.math.number.Convert n).converted) Plus n - 1u32
s∷i64 Decrease n∷u32 ←
    n = 0u32 : s
    (¯2147483648i64 + s) Decrease n - 1u32
⎕ std.io.console.Print 2147483647i64 Plus 4294967295u32
⎕ std.io.console.Print ¯2147483648i64 Decrease 4294967295u32
`)
	if ir := run(t, "explain", large, "--ir"); strings.Count(ir, "monotone series") != 2 {
		t.Fatalf("missing wide series\n%s", ir)
	}
	checkLines(t, run(t, "run", large), []string{"9223372036854775807", "-9223372036854775808"})
}
