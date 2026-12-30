package app

import (
	"flag"
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

var numbersBaseline = flag.String("numbers-baseline", "", "optional original compiler for numeric conversion results")

type packInput struct {
	// A nil rational denotes a nonfinite value. big.Rat has no signed zero.
	q         *big.Rat
	minusZero bool
}
type packRow struct {
	kind, literal string
	values        []packInput
}

func packInputs(t *testing.T) []packRow {
	t.Helper()
	rng := rand.New(rand.NewSource(23897))
	var rows []packRow
	var exacts []string
	for _, f := range integerForms() {
		low, high := f.bounds()
		bits := []uint64{0, 1, 7, low, high, low + 1, high - 1, 127, 128, 255, 256, 1 << 24, 1<<24 + 1, 1 << 53, 1<<53 + 1}
		for range 31 {
			bits = append(bits, rng.Uint64()&f.mask())
		}
		row := packRow{f.name, f.strand(bits), nil}
		for _, raw := range bits {
			q, ok := new(big.Rat).SetString(f.show(raw))
			if !ok {
				t.Fatal(f.name, raw)
			}
			row.values = append(row.values, packInput{q, false})
		}
		rows = append(rows, row)
		for _, v := range []uint64{low, high} {
			n, _ := new(big.Int).SetString(f.show(v), 10)
			for _, delta := range []int64{-1, 0, 1} {
				exacts = append(exacts, new(big.Int).Add(n, big.NewInt(delta)).String())
			}
		}
	}
	for _, kind := range []string{"ℤ", "ℚ"} {
		values := append([]string{"0", "1", "-1", "16777217", "9007199254740993"}, exacts...)
		for _, f := range []float64{math.MaxFloat32, math.MaxFloat64} {
			n := new(big.Rat).SetFloat64(f).Num()
			for _, d := range []int64{-1, 0, 1} {
				x := new(big.Int).Add(n, big.NewInt(d))
				values = append(values, x.String(), "-"+x.String())
			}
		}
		if kind == "ℚ" {
			values = append(values, "-1/2", "-257/2", "511/2", "1/3", "-3/7", "1/8", "3/2")
			for _, e := range []uint{23, 24, 52, 53, 126, 149, 150, 1022, 1074, 1075, 1076, 2103} {
				d := new(big.Int).Lsh(big.NewInt(1), e)
				values = append(values, "1/"+d.String(), "-1/"+d.String(), "7/"+d.String(), "1/"+new(big.Int).Add(d, big.NewInt(1)).String())
			}
		}
		row := packRow{kind, "", nil}
		var literals []string
		for _, s := range values {
			q, ok := new(big.Rat).SetString(s)
			if !ok {
				t.Fatal(s)
			}
			row.values = append(row.values, packInput{q, false})
			literal := strings.Replace(s, "-", "¯", 1)
			if kind == "ℚ" {
				if !strings.Contains(literal, "/") {
					literal += "/1"
				}
				literal = strings.Replace(literal, "/", "r", 1)
			}
			literals = append(literals, literal)
		}
		row.literal = strings.Join(literals, "‿")
		rows = append(rows, row)
	}
	for _, width := range []uint{32, 64} {
		f := machineInt{fmt.Sprintf("u%d", width), width, false}
		bits := []uint64{0, 1, 2, f.mask(), 1 << (width - 1), 1<<(width-1) | 1}
		if width == 32 {
			bits = append(bits, 0x7f800000, 0xff800000, 0x7f800001, 0x7fc00000, 0x7f7fffff, 0x800000, 0x7fffff)
		} else {
			bits = append(bits, 0x7ff0000000000000, 0xfff0000000000000, 0x7ff0000000000001, 0x7ff8000000000032,
				0x7fefffffffffffff, 0x10000000000000, 0xfffffffffffff)
		}
		for _, v := range []float64{0.1, -0.5, -1, 1, 2, 127, 127.5, 255, 255.125, 256, -128, -128.5, -129,
			1 << 31, -1 << 31, 1 << 32, 1 << 53, 1 << 63, -1 << 63, 1 << 64, math.Nextafter(1<<64, 0),
			math.SmallestNonzeroFloat32, math.SmallestNonzeroFloat32 / 2, math.MaxFloat32, math.Nextafter(math.MaxFloat32, math.Inf(1))} {
			if width == 32 {
				bits = append(bits, uint64(math.Float32bits(float32(v))))
			} else {
				bits = append(bits, math.Float64bits(v))
			}
		}
		for range 53 {
			bits = append(bits, rng.Uint64()&f.mask())
		}
		row := packRow{fmt.Sprintf("f%d", width), "", nil}
		row.literal = row.kind + " ⊥ ⊤ " + f.strand(bits)
		for _, word := range bits {
			x := math.Float64frombits(word)
			if width == 32 {
				x = float64(math.Float32frombits(uint32(word)))
			}
			row.values = append(row.values, packInput{new(big.Rat).SetFloat64(x), x == 0 && math.Signbit(x)})
		}
		rows = append(rows, row)
	}
	return rows
}

func expectedPacking(target string, x packInput) (string, bool) {
	q := x.q
	if q == nil {
		return "nonfinite", false
	}
	if target == "f32" || target == "f64" {
		max := float64(math.MaxFloat64)
		if target == "f32" {
			max = math.MaxFloat32
		}
		if new(big.Rat).Abs(q).Cmp(new(big.Rat).SetFloat64(max)) > 0 {
			return "range", false
		}
		var bits uint64
		if target == "f32" {
			// Check the round trip, including nonzero rationals below
			// the smallest subnormal that round to a signed zero.
			v, _ := q.Float32()
			if q.Cmp(new(big.Rat).SetFloat64(float64(v))) != 0 {
				return "inexact", false
			}
			bits = uint64(math.Float32bits(v))
			if x.minusZero {
				bits = 1 << 31
			}
		} else {
			v, _ := q.Float64()
			if q.Cmp(new(big.Rat).SetFloat64(v)) != 0 {
				return "inexact", false
			}
			bits = math.Float64bits(v)
			if x.minusZero {
				bits = 1 << 63
			}
		}
		return strconv.FormatUint(bits, 10), true
	}
	if x.minusZero {
		return "inexact", false
	}
	if target == "ℚ" {
		return strings.Replace(q.RatString(), "/", "r", 1), true
	}
	for _, f := range integerForms() {
		if f.name != target {
			continue
		}
		lo, hi := f.bounds()
		lower, _ := new(big.Rat).SetString(f.show(lo))
		upper, _ := new(big.Rat).SetString(f.show(hi))
		if q.Cmp(lower) < 0 || q.Cmp(upper) > 0 {
			return "range", false
		}
		break
	}
	if !q.IsInt() {
		return "inexact", false
	}
	return q.Num().String(), true
}

const readPacked = `Bits x ←
    (∷ x) ≡ f32 : std.text.Show u32 ⊥ ⊤ x
    (∷ x) ≡ f64 : std.text.Show u64 ⊥ ⊤ x
    std.text.Show x
Reply row ←
    result ← "converted" ⍙ row
    result.exists : Bits result.value
    (⍙ row)[0]
`

func TestNumericPacking(t *testing.T) {
	t.Run("conversions", func(t *testing.T) { checkPacks(t, false) })
	t.Run("pack", func(t *testing.T) { checkPacks(t, true) })
	t.Run("laws", testChoiceLaws)
	t.Run("projection", testPackingProjection)
	t.Run("errors", testPackingErrors)
}

func checkPacks(t *testing.T, primitive bool) {
	rows := packInputs(t)
	count := 0
	var script strings.Builder
	script.WriteString(readPacked)
	var expected, labels []string
	for i, src := range rows {
		name := fmt.Sprintf("row%d", i)
		fmt.Fprintf(&script, "%s ← %s\n", name, src.literal)
		for j, dst := range rows {
			var results, good []string
			var positions []int
			first := -1
			for index, x := range src.values {
				s, success := expectedPacking(dst.kind, x)
				results = append(results, s)
				count++
				if success {
					good = append(good, s)
					positions = append(positions, index)
				} else if first < 0 {
					first = index
				}
			}
			print := func(expr, want string) {
				fmt.Fprintf(&script, "⎕ std.io.console.Print %s\n", expr)
				expected = append(expected, want)
				labels = append(labels, src.kind+" to "+dst.kind+" "+expr)
			}
			if !primitive {
				print(`"," std.text.Join Reply¨ `+dst.kind+" std.math.number.Convert "+name, strings.Join(results, ","))
				continue
			}
			if first >= 0 {
				print(fmt.Sprintf("(%s ⍕ %s).mismatch", dst.kind, name), strconv.Itoa(first))
			}
			part := fmt.Sprintf("part%dq%d", i, j)
			fmt.Fprintf(&script, "%s ← %s[%s]\n", part, name, ordinalStrand(positions))
			for _, form := range []string{"%s ⍕ %s).packed", "%s std.math.number.Convert %s).converted"} {
				print(fmt.Sprintf(`"," std.text.Join Bits¨ (`+form, dst.kind, part), strings.Join(good, ","))
			}
		}
	}
	app := source(t, script.String())
	test := func(exe string, mode []string) {
		t.Helper()
		out := execute(t, false, exe, append([]string{"run", app}, mode...)...)
		got := strings.Split(strings.TrimSuffix(strings.ReplaceAll(out, "\r\n", "\n"), "\n"), "\n")
		if len(got) != len(expected) {
			t.Fatalf("got %d replies, want %d", len(got), len(expected))
		}
		for j, want := range expected {
			if got[j] != want {
				a, b := strings.Split(got[j], ","), strings.Split(want, ",")
				for k := range min(len(a), len(b)) {
					if a[k] != b[k] {
						t.Fatalf("%.115s element %d got %.270q, want %.270q", labels[j], k, a[k], b[k])
					}
				}
				t.Fatalf("%.115s lengths %d and %d", labels[j], len(a), len(b))
			}
		}
	}
	for _, mode := range bothModes {
		test(tool(t), mode)
	}
	if *numbersBaseline != "" && !primitive {
		test(*numbersBaseline, nil)
	}
	t.Logf("%d source/target pairs, %d decisions, %d output rows", len(rows)*len(rows), count, len(expected))
}

func testChoiceLaws(t *testing.T) {
	app := source(t, `
outcome ← ⟨byte: u8⟩ ∪ ⟨bad: ℤ⟩
Read ℤ ⊨ outcome
Read x∷ℤ ←
    (x < 0) ∨ x > 255 : ⟨bad: x⟩
    ⟨byte: (u8 ⍕ x).packed⟩
· Choose · ⊨ ⟨result: ·⟩ ∪ ⟨problem: text⟩
∷target Choose x∷· ←
    valid ← "packed" ⍙ target ⍕ x
    valid.exists : ⟨result: valid.value⟩
    ⟨problem: "unavailable"⟩
Check x ←
    0 = x : ↯ "empty input cannot run a cell"
    ⟨value: x⟩
Only ℤ ⊨ ⟨value: ℤ⟩ ∪ ⟨negative: ℤ⟩
Only x∷ℤ ← Check x
input ← (2‿3 ⍴ 0‿¯1‿3‿254‿255‿256)@[row,item]
results ← Read input
⎕ std.io.console.Print (⍴ results) ≡ 2‿3
⎕ std.io.console.Print (@ results) ≡ "row"‿"item"
⎕ std.io.console.Print (∷ results) ≡ outcome[row:2,item:3]
flat ← , results
⎕ std.io.console.Print flat[0] ≡ ⟨byte: 0u8⟩
⎕ std.io.console.Print flat[1] ≡ ⟨bad: ¯1⟩
⎕ std.io.console.Print flat[4] ≡ ⟨byte: 255u8⟩
⎕ std.io.console.Print flat[5] ≡ ⟨bad: 256⟩
⎕ std.io.console.Print (Read ℤ) ≡ outcome
⎕ std.io.console.Print (Read ℤ[·,3]) ≡ outcome[·,3]
⎕ std.io.console.Print (⍴ Only ([] ∷ ℤ[0])) ≡ [0]
picked ← u8 Choose 2‿¯3‿400‿7
⎕ std.io.console.Print picked[1] ≡ ⟨problem: "unavailable"⟩
⎕ std.io.console.Print picked[3] ≡ ⟨result: 7u8⟩
⎕ std.io.console.Print ((⍰ picked).kind) ≡ "alternative"
⎕ std.io.console.Print (u16 ⍕ []).packed ≡ ([] ∷ u16[0])
⎕ std.io.console.Print (u8 ⍕ input).mismatch ≡ 1
⎕ std.io.console.Print (u16 ⍕ (2‿2 ⍴ 1‿2‿3‿4)@[a,b]).packed ≡ (2‿2 ⍴ 1u16‿2u16‿3u16‿4u16)@[a,b]
⎕ std.io.console.Print (u8 std.math.number.Convert 1‿2‿3).converted ≡ 1u8‿2u8‿3u8
⎕ std.io.console.Print (f64 ⍕ ¯0f32).packed ≡ ¯0f64
⎕ std.io.console.Print (ℤ ⍕ ¯0f32).mismatch ≡ 0
⎕ std.io.console.Print (f32 ⍕ ¯0f64).packed ≡ ¯0f32
⎕ std.io.console.Print (u64 ⍕ 0 ↓ 1‿2‿3).packed ≡ 1u64‿2u64‿3u64
`)
	for _, mode := range bothModes {
		if out := run(t, append([]string{"run", app}, mode...)...); out != strings.Repeat("true\n", 21) {
			t.Fatal(out)
		}
	}
}

func testPackingProjection(t *testing.T) {
	app := source(t, `
· Keep · ⊨ ⟨accepted: ·⟩ ∪ ⟨bad: text⟩
∷target Keep x∷· ←
    attempt ← "packed" ⍙ target ⍕ x
    attempt.exists : ⟨accepted: attempt.value⟩
    ⟨accepted: 42u8⟩
· Alter · ⊨ ⟨accepted: ·⟩ ∪ ⟨bad: text⟩
∷target Alter x∷· ←
    attempt ← "packed" ⍙ target ⍕ x
    attempt.exists : ⟨accepted: attempt.value + 1u8⟩
    ⟨bad: "bad"⟩
· Accept · ⊨ ⟨accepted: ·⟩ ∪ ⟨bad: text⟩
∷target Accept x∷· ←
    saved ← 0 ÷ x
    attempt ← "packed" ⍙ target ⍕ x
    attempt.exists : ⟨accepted: attempt.value⟩
    ⟨bad: "bad"⟩
Alias ← Keep
⎕ std.io.console.Print (u8 Keep 1‿2‿3).accepted
⎕ std.io.console.Print (u8 Alias 1 ↓ 0‿1‿256‿2).accepted
⎕ std.io.console.Print (u8 Alter 2‿3‿4).accepted
⎕ std.io.console.Print (u8 Accept 4‿5).accepted
all ← u8 Keep 5‿6
⎕ std.io.console.Print all.accepted
⎕ std.io.console.Print all[0] ≡ ⟨accepted: 5u8⟩
`)
	ir := run(t, "explain", app, "--ir")
	checkPlan(t, ir, exactly(2, "hp_convert_column "))
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), []string{"[1 2 3]", "[1 42 2]", "[3 4 5]", "[4 5]", "[5 6]", "true"})
	}
}

func testPackingErrors(t *testing.T) {
	for _, expr := range []string{`u8 ⍕ true`, `flag ⍕ 2`, `(u8 ⍕ 0‿1‿256).packed`, `(f64 ⍕ 1r3).packed`, `(u8 std.math.number.Convert 2‿256).converted`} {
		app := source(t, "⎕ std.io.console.Print "+expr+"\n")
		a := reject(t, "run", app)
		b := reject(t, "run", app, "--no-opt")
		if a != b {
			t.Fatalf("%s\n%s\n%s", expr, a, b)
		}
	}
	app := source(t, `
· Bad · ⊨ ⟨ok: i32⟩ ∪ ⟨failure: text⟩
∷target Bad x∷· ←
    try ← "packed" ⍙ target ⍕ x
    try.exists : ⟨ok: try.value⟩
    ⟨failure: "mismatch"⟩
⎕ std.io.console.Print (u8 Bad ¯1‿4‿6).ok
`)
	excludeText(t, run(t, "explain", app, "--ir"), "hp_convert_column ")
	for _, mode := range bothModes {
		requireText(t, reject(t, append([]string{"run", app}, mode...)...), "result violates law")
	}
}
