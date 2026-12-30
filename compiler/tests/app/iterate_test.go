package app

import (
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"testing"
)

func TestIteration(t *testing.T) {
	t.Run("trajectory", testTrajectory)
	t.Run("failures", testIterationFailures)
	t.Run("counts", testLargeCounts)
	t.Run("cycles", testIterationCycles)
	t.Run("workers", testIterationWorkers)
}

// Explicitly round both operands before the product, including on hosts
// with fused multiply-add. An orbit magnifies even a one-bit difference.
func appendTrajectory(out *strings.Builder, width int) int {
	g := expressionSource{rng: rand.New(rand.NewSource(671)), width: width}
	kind := "f" + strconv.Itoa(width)
	fmt.Fprintf(out, `Step%[1]s x∷%[1]s ← (3.75%[1]s × x) × 1%[1]s - x
Alias%[1]s ← Step%[1]s
n∷ℤ Evolve%[1]s x∷%[1]s[·] ← Alias%[1]s⍣(n) x
Wide%[1]s x∷%[1]s ←
`, kind)
	for i, letter := range "abcdef" {
		fmt.Fprintf(out, "    %c ← %d%s + x\n", letter, i+1, kind)
	}
	fmt.Fprintf(out, "    (((((a + b) + c) + d) + e) + f) ÷ 8%s\n", kind)
	fp := g.rounded
	wide := func(x float64) float64 {
		v := fp(1 + x)
		for k := 2; k <= 6; k++ {
			v = fp(v + fp(float64(k)+x))
		}
		return fp(v / 8)
	}
	vector := func(xs []float64) string {
		if len(xs) == 1 {
			return "[" + g.literal(xs[0]) + "]"
		}
		return g.strand(xs)
	}
	lengths := []int{1, 2, 3, 4, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 127, 128, 129, 513}
	for _, n := range lengths {
		initial, orbit, full := make([]float64, n), make([]float64, n), make([]float64, n)
		for k := range initial {
			x := fp(float64(1+g.rng.Intn(1023)) / 1031)
			initial[k], orbit[k] = x, x
			full[k] = wide(wide(wide(x)))
		}
		fmt.Fprintf(out, "\"%s independent orbits, length %d\" ⊨\n    x ← %s\n", kind, n, vector(initial))
		steps := 0
		for _, count := range []int{0, 1, 7, 33, 65} {
			for ; steps < count; steps++ {
				for k, x := range orbit {
					orbit[k] = fp(fp(3.75*x) * fp(1-x))
				}
			}
			fmt.Fprintf(out, "    (%d Evolve%s x) ≡ %s\n", count, kind, vector(orbit))
		}
		fmt.Fprintf(out, "    (Wide%s⍣3 x) ≡ %s\n    x ≡ %s\n", kind, vector(full), vector(initial))
	}
	return len(lengths)
}

func appendExactOrbits(out *strings.Builder) int {
	rng := rand.New(rand.NewSource(14775))
	const cases = 32
	for j := 0; j < cases; j++ {
		scale, offset := rng.Intn(17)-8, rng.Intn(203)-101
		data := productInputs(rng, 5, powTwo(119), false)
		fmt.Fprintf(out, "Update%d x∷ℤ ← (%s × x) + %s\n\"Signed coefficients %d\" ⊨\n    x ← %s\n", j, signedNumber(scale), signedNumber(offset), j, productStrand(data, ""))
		steps := 0
		for _, count := range []int{0, 1, 7, 32, 63} {
			for ; steps < count; steps++ {
				for k := range data {
					data[k].Mul(&data[k], big.NewInt(int64(scale)))
					data[k].Add(&data[k], big.NewInt(int64(offset)))
				}
			}
			fmt.Fprintf(out, "    (Update%d⍣%d x) ≡ %s\n", j, count, productStrand(data, ""))
		}
	}
	return cases
}

func testTrajectory(t *testing.T) {
	env := installed(t)
	var out strings.Builder
	groups := appendTrajectory(&out, 32)
	groups += appendTrajectory(&out, 64)
	const edges = `
Live x∷f32 ←
    a ← 1f32 + x
    b ← 2f32 + x
    c ← 3f32 + x
    d ← 4f32 + x
    e ← 5f32 + x
    first ← (((a + b) + c) + d) + e
    (((((first + a) + b) + c) + d) + e) ÷ 16f32
Step x∷f32 ← 0.25f32 + x
Twice x∷f32 ← x + x
Pass x∷f64 ← - - x
Fix x∷f32 ← 7f32
Clip x∷f64 ← 0f64 ⌈ x ⌊ 1f64
Divide x∷f32 ← 1f32 ÷ x
Bill x∷i32 ← x + 1i32
Typed f32 ⊨ f32
Typed x∷f32 ← x × x
Over x∷f32 ← x + 3f32
Over x∷f64 ← x + 2f64
Mirror x∷f64 ← 2f64 - x

"Zero, scalar and named frames" ⊨
    x ← [] ∷ f32[0]
    (Step⍣2 x) ≡ x
    (Fix⍣1 x) ≡ x
    (Step⍣6 1f32) ≡ 2.5f32
    (Step⍣0 1f64) ≡ 1f64
    (Step⍣3 [1f32‿2f32 ⋄ 3f32‿4f32]@[r,c]) ≡ [1.75f32‿2.75f32 ⋄ 3.75f32‿4.75f32]@[r,c]
    (0 Evolvef32 f32[7]) ≡ f32[7]
"Identity, constant and special values" ⊨
    nan ← 0f64 ÷ 0f64
    inf ← 1f64 ÷ 0f64
    x ← nan‿inf‿(- inf)‿¯0f64‿0f64‿0.25f64
    (Pass⍣7 x) ≡ x
    (Clip⍣4 x) ≡ nan‿1f64‿0f64‿0f64‿0f64‿0.25f64
    (Fix⍣9 1f32‿2f32‿3f32) ≡ 7f32‿7f32‿7f32
    (Divide⍣2 ¯0f32‿0f32) ≡ ¯0f32‿0f32
    (Mirror⍣3 7f64‿2f64‿0f64) ≡ ¯5f64‿0f64‿2f64
"Owned and retained frames" ⊨
    live ← ([257] ▽ [1f32]) ∷ f32[257]
    (Live⍣3 live) ≡ ([257] ▽ [4.0234375f32])
    original ← (([257] ▽ [1f32]) ∷ f32[257])
    r ← ⟨prior: original⟩
    delta ← Twice⍣3 original
    delta[0] ≡ 8f32
    r.prior[0] ≡ 1f32
    (+/ Step⍣3 (([256] ▽ [1f32]) ∷ f32[256])) ≡ 448f32
"Checked, contracted, captured and overloaded" ⊨
    c ← 1f32
    Shift x∷f32 ← c + x
    (Shift⍣2 1f32‿2f32) ≡ 3f32‿4f32
    (Bill⍣2 1i32‿2i32) ≡ 3i32‿4i32
    (Typed⍣2 2f32‿3f32) ≡ 16f32‿81f32
    (Over⍣4 [1f32]) ≡ [13f32]
    (Over⍣4 [1f64]) ≡ [9f64]


Move x∷ℤ ← x + 3
Double x∷ℤ ← 2 × x
Scale x∷ℤ ← 3 + ¯2 × x
Reflect x∷ℤ ← 12 - x
Flat x∷ℤ ← 9
Keep x∷ℤ ← x
Square x∷ℤ ← x × x
n∷ℤ Forward x∷ℤ[·] ← Move⍣(n) x
Advance x∷i32 ← x + 1i32
Retreat x∷i32 ← x - 1i32
Final x∷i32 ← x - ¯2147483648i32
CheckMore x∷i32 ← (x + 1i32) - 1i32

"Exact integer updates" ⊨
    (3 Forward 1‿3) ≡ 10‿12
    (Double⍣5 3) ≡ 96
    (Scale⍣3 0‿2) ≡ 9‿¯7
    (Reflect⍣5 7) ≡ 5
    (Flat⍣6 9‿10) ≡ 9‿9
    (Flat⍣0 9‿10) ≡ 9‿10
    (Keep⍣8 3) ≡ 3
    (Square⍣3 2) ≡ 256
    (+/ Move⍣2 ⍳ 1000) ≡ 505500
    (Scale⍣5 [0‿1 ⋄ 1‿2]@[r,c]) ≡ [33‿1 ⋄ 1‿¯31]@[r,c]
"Checked single changes" ⊨
    (Advance⍣2 1i32‿2i32) ≡ 3i32‿4i32
    (Retreat⍣2 1i32‿2i32) ≡ ¯1i32‿0i32
    (Final⍣1 ¯1i32) ≡ 2147483647i32
    (CheckMore⍣3 1i32) ≡ 1i32
    x ← [] ∷ i32[0]
    (Advance⍣7 x) ≡ x

AnonymousMove ← {⍵ + 3}
Later ← {1f32 + ⍵}
Shift ← {⍵ - 3i32}
"anonymous" ⊨
    (AnonymousMove⍣2 1‿3) ≡ 7‿9
    ({1 + 2 × ⍵}⍣3 1‿3) ≡ 15‿31
    ({⍵ - ⍵}⍣4 1‿2) ≡ 0‿0
    ({9}⍣3 1‿2) ≡ 9
    ({9f32}⍣3 1f32‿2f32) ≡ 9f32
    (Later⍣4 1f32‿2f32) ≡ 5f32‿6f32
    ({×⍨ ⍵}⍣3 1f64‿2f64) ≡ 1f64‿256f64
    (Shift⍣3 1i32‿2i32) ≡ ¯8i32‿¯7i32
    bias ← 2
    ({bias + ⍵}⍣3 1‿3) ≡ 7‿9
    ({⍵ × ⍵}⍣3 1‿2) ≡ 1‿256

`
	out.WriteString(edges)
	groups += strings.Count(edges, "\" ⊨")
	groups += appendExactOrbits(&out)
	app := env.write(t, out.String())
	for _, opts := range cpuModes {
		if !strings.Contains(strings.Join(opts, " "), "--no-opt") {
			plan := env.compiler(t, append([]string{"explain", app, "--tests", "--ir"}, opts...)...)
			requireText(t, plan, "hp_dense_iterate_f32", "hp_dense_iterate_f64", "hp_reuse_iterate_f32", "hp_advance_i32", "hp_advance_delta", "hp_advance_integer")
			checkPlan(t, plan, exactly(11, " = hp_iterate "))
			for _, marker := range []string{"saved-spills", " spills"} {
				if marker == " spills" && len(opts) == 0 {
					continue
				}
				if !regexp.MustCompile(`register iteration[^\n]*` + marker + `=[1-9]`).MatchString(plan) {
					t.Fatalf("%v missing %q in iteration register schedule", opts, marker)
				}
			}
		}
		env.test(t, app, groups, opts...)
	}
	t.Logf("%d groups, %d execution modes", groups, len(cpuModes))
}

func testIterationFailures(t *testing.T) {
	env := installed(t)
	app := save(t, filepath.Join(env.work, "fault.hap"), `Step x∷f32 ← x + 1f32
Bill x∷i32 ← x + 1i32
Back x∷i32 ← x - 4i32
Far x∷i32 ← 2147483647i32 + x
Unchanged x∷i32 ← (x + 1i32) - 1i32
Add x∷ℤ ← x + 1
Triple x∷ℤ ← 3 × x
Run "negative" ← Step⍣(¯1) [1f32]
Run "float" ← Step⍣(2f64) [1f32]
Run "large" ← Step⍣(9223372036854775808) [1f32]
Run "typed" ← Step⍣2 [1f64]
Run "checked" ← Bill⍣3 2147483645i32‿2147483646i32
Run "tie" ← Back⍣4 ¯2147483633i32‿¯2147483643i32‿¯2147483641i32
Run "far" ← Far⍣3 ¯2147483648i32‿¯3i32‿2i32
Run "early" ← Unchanged⍣5 1i32‿2147483647i32
Run "anon" ← {⍵ + 1i32}⍣3 2147483645i32‿2147483646i32
Run "badcount" ← Bill⍣(¯1) [2147483647i32]
Run "badshift" ← Add⍣(¯4) ⍳ 32
Run "badscale" ← Triple⍣(0f32) ⍳ 32
args ← ⎕ std.app.process.Arguments ⟨⟩
⎕ std.io.console.Print Run args[0]

`)
	plain := env.build(t, app, "checked", "--no-opt")
	fast := env.build(t, app, "fused")
	for _, key := range strings.Fields("negative float large typed checked tie far early anon badcount badshift badscale") {
		out, err := env.invoke(t, plain, "", 1, key)
		actual, why := env.invoke(t, fast, "", 1, key)
		requireText(t, err, "fault.hap:")
		if out != "" || actual != "" || err != why {
			t.Fatalf("%s produced %q %q, want %q %q", key, actual, why, out, err)
		}
	}
}

func testLargeCounts(t *testing.T) {
	env := installed(t)
	const limit, n int64 = math.MaxInt64, 1_000_000_000
	sum := offsetBig(factorBig(big.NewInt(limit), 3*n), n*(n-1)/2)
	app := env.write(t, fmt.Sprintf(`Move x∷ℤ ← x + 3
Fixed x∷ℤ ← 3 + ¯2 × x
Flip x∷ℤ ← 100 - x
Advance x∷i32 ← 1i32 + x
Minus x∷i32 ← x - 1i32
Keep x∷f32 ← - - x
Reset x∷f64 ← 1.25f64
"Large iteration counts" ⊨
    (+/ Move⍣%[1]d ⍳ %[2]d) ≡ %[3]s
    (Fixed⍣%[1]d 1‿1) ≡ 1‿1
    (Flip⍣%[1]d 91‿90) ≡ 9‿10
    (Advance⍣4294967295 ¯2147483648i32) ≡ 2147483647i32
    (Minus⍣4294967295 2147483647i32) ≡ ¯2147483648i32
    (Keep⍣%[1]d ¯0f32‿0f32) ≡ ¯0f32‿0f32
    (Reset⍣%[1]d 7f64‿3f64) ≡ 1.25f64‿1.25f64
    ({⍵ + 1}⍣%[1]d 0‿1) ≡ %[1]d‿%[4]s

`, limit, n, sum, offsetBig(big.NewInt(limit), 1)))
	// Prove the loop was removed before giving it a 63-bit step count.
	plan := env.compiler(t, "explain", app, "--tests", "--ir")
	requireText(t, plan, "hp_sample_sum")
	excludeText(t, plan, " = hp_iterate ", " = hp_iota ")
	env.test(t, app, 1)
}

func testIterationCycles(t *testing.T) {
	env := installed(t)
	cycle := func(limit int64) string {
		return fmt.Sprintf(`Turn x∷f64 ← - x
Magnitude x∷f32 ← - ∣ x
Clamp x∷f32 ← 0f32 ⌈ x ⌊ 0.25f32
ClampD x∷f64 ← ¯0f64 ⌊ x ⌈ ¯4f64
Again x∷f32 ← ∣ x ⌊ 2f32
Reverse x∷f64 ← 1f64 - x
Third x∷f32 ← (1f32 + x) - 3f32 × 0f32 ⌈ x - 1f32
Fifth x∷f64 ← (1f64 + x) - 5f64 × 0f64 ⌈ x - 3f64
Settle x∷f32 ← (0.5f32 × x) + 1f32
Deplete x∷f64 ← 0.5f64 × x
Tick x∷f32 ← 0.25f32 + x
Damped x∷f64 ← 1f64 ⌊ x + 0.0009765625f64

"One-step projections and parity" ⊨
    inf ← 1f64 ÷ 0f64
    nan ← 0f64 ÷ 0f64
    x ← 1f64‿2f64‿0f64‿¯0f64‿inf‿nan
    (Turn⍣%[1]d x) ≡ ¯1f64‿¯2f64‿¯0f64‿0f64‿(- inf)‿nan
    (Turn⍣%[2]d x) ≡ x
    (ClampD⍣%[1]d x) ≡ ¯0f64‿¯0f64‿¯0f64‿¯0f64‿¯0f64‿nan
    (Clamp⍣%[1]d 1f32‿0f32‿¯0f32‿¯2f32) ≡ 0.25f32‿0f32‿0f32‿0f32
    (Magnitude⍣%[1]d 1f32‿0f32‿¯0f32‿¯2f32) ≡ ¯1f32‿¯0f32‿¯0f32‿¯2f32
    (Again⍣1 ¯5f32) ≡ 5f32
    (Again⍣2 ¯5f32) ≡ 2f32

"Only exact recurrence permits skipping" ⊨
    (Reverse⍣%[1]d 0f64‿1f64‿2f64) ≡ 1f64‿0f64‿¯1f64
    (Third⍣%[1]d 0f32‿1f32‿2f32) ≡ 1f32‿2f32‿0f32
    (Fifth⍣%[1]d 0f64‿1f64‿2f64) ≡ 2f64‿3f64‿4f64
    (Fifth⍣%[3]d 0f64‿1f64‿2f64) ≡ 0f64‿1f64‿2f64
    (Settle⍣%[1]d 0f32‿1f32‿¯2f32) ≡ 2f32‿2f32‿2f32
    (Deplete⍣%[1]d 1f64‿¯1f64) ≡ 0f64‿¯0f64
    (Damped⍣%[1]d 0f64‿0.5f64) ≡ 1f64‿1f64

"Tile boundaries, full work and reuse" ⊨
    pile ← ([1025] ▽ [1f32]) ∷ f32[1025]
    (Tick⍣511 pile) ≡ ([1025] ▽ [128.75f32])
    (Tick⍣512 pile) ≡ ([1025] ▽ [129f32])
    (Tick⍣513 pile) ≡ ([1025] ▽ [129.25f32])
    (Tick⍣4097 pile) ≡ ([1025] ▽ [1025.25f32])
    (Third⍣%[1]d pile) ≡ ([1025] ▽ [2f32])
    pile[512] ≡ 1f32
    hidden ← 1f64‿1f64‿1f64‿0f64
    (Damped⍣512 hidden) ≡ 1f64‿1f64‿1f64‿0.5f64
    (Damped⍣%[1]d hidden) ≡ 1f64‿1f64‿1f64‿1f64
    (Fifth⍣%[1]d (([1025] ▽ [3f64]) ∷ f64[1025])) ≡ ([1025] ▽ [0f64])

`, limit, limit-1, limit-2)
	}
	app := env.write(t, cycle(math.MaxInt64))
	for _, opts := range cpuModes {
		if strings.Contains(strings.Join(opts, " "), "--no-opt") {
			continue
		}
		plan := env.compiler(t, append([]string{"explain", app, "--tests", "--ir"}, opts...)...)
		checkPlan(t, plan, exactly(0, " = hp_iterate "), contains("step parity"), exactly(3, "at most one step"))
		env.test(t, app, 3, opts...)
	}
	// 2047 has the same remainder modulo 2, 3 and 5 as MaxInt64.
	small, _, ok := strings.Cut(cycle(2047), `"Tile boundaries`)
	if !ok {
		t.Fatal("missing tile boundary checks")
	}
	env.test(t, env.write(t, small), 2, "--no-opt")
}

func testIterationWorkers(t *testing.T) {
	env := installed(t)
	app := env.write(t, `Step x∷f32 ← 0.25f32 + x
Fit x∷f32 ← (0.5f32 × x) + 1f32
x ← (524288‿524291 ▽ 1f32‿3f32) ∷ f32[1048579]
a ← Step⍣31 x
b ← Fit⍣65539 x
⎕ std.io.console.Print +/₂ a
⎕ std.io.console.Print +/₂ b
⎕ std.io.console.Print ≢ ⍸ a ≠ (524288‿524291 ▽ 8.75f32‿10.75f32)
⎕ std.io.console.Print ≢ ⍸ b ≠ ([1048579] ▽ [2f32])

`)
	requireText(t, env.compiler(t, "explain", app, "--ir"), "hp_reuse_iterate_f32", "hp_dense_iterate_f32")
	exe := env.build(t, app, "parallel")
	want := []float64{10223648, 2097158, 0, 0}
	for _, count := range []int{1, 2, 3, 8} {
		r := command{env: []string{"HAPANTA_WORKERS=" + strconv.Itoa(count)}}.execute(t, exe)
		numbers := strings.Fields(string(r.stdout))
		if len(numbers) != len(want) || len(r.stderr) > 0 {
			t.Fatalf("%d workers produced %q, %q", count, numbers, r.stderr)
		}
		for j, n := range numbers {
			value, err := strconv.ParseFloat(n, 64)
			if err != nil || value != want[j] {
				t.Fatalf("%d workers got %q, want %v", count, numbers, want)
			}
		}
	}
}
