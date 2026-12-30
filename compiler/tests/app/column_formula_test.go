package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestColumnFormulas(t *testing.T) {
	for _, kind := range []string{"i32", "f32", "f64"} {
		t.Run(kind, func(t *testing.T) { checkColumnFormula(t, kind) })
	}
	t.Run("faults", testColumnArithmeticFaults)
}

func checkColumnFormula(t *testing.T, kind string) {
	body := fmt.Sprintf(`invoice ← ⟨price: %[1]s, units: %[1]s⟩
a∷%[1]s Entry b∷%[1]s ← ⟨price: a, units: b⟩
Net x∷invoice ← (x.price × x.units) - 1%[1]s
Square x∷invoice ← x.price × x.price
Diff x∷invoice ← x.units - x.price
x∷invoice Discount y∷invoice ← x.price - y.price
n∷%[1]s Lower x∷invoice ← n - x.price
Mix x∷invoice ←
    cost ← x.price × x.units
    cost + x.price
Method x∷invoice ← x.price + x.units
Method x∷text ← x
data ← 1%[1]s‿2%[1]s‿3%[1]s‿4%[1]s‿5%[1]s‿6%[1]s
rows ← data Entry ⌽ data
matrix ← (2‿3 ⍴ rows)@[group,item]
expected ← (data × ⌽ data) - 1%[1]s
⎕ std.io.console.Print (Net rows) ≡ expected
⎕ std.io.console.Print (Square rows) ≡ data × data
⎕ std.io.console.Print (Diff rows) ≡ (⌽ data) - data
⎕ std.io.console.Print (rows Discount ⌽ rows) ≡ data - ⌽ data
⎕ std.io.console.Print (rows Discount rows[0]) ≡ data - data[0]
⎕ std.io.console.Print (8%[1]s Lower rows) ≡ 8%[1]s - data
⎕ std.io.console.Print (Mix rows) ≡ (data × ⌽ data) + data
⎕ std.io.console.Print (Method rows) ≡ data + ⌽ data
⎕ std.io.console.Print (Method "total") ≡ "total"
⎕ std.io.console.Print (Net matrix) ≡ (2‿3 ⍴ expected)@[group,item]
⎕ std.io.console.Print (Net 0 ↑ rows) ≡ 0 ↑ data
⎕ std.io.console.Print (Net rows[0]) ≡ expected[0]
⎕ std.io.console.Print (Net rows[3‿0‿4]) ≡ expected[3‿0‿4]
⎕ std.io.console.Print (Net (rows[1])‿(rows[2])) ≡ expected[1‿2]
`, kind)
	checks := 14
	if kind != "i32" {
		body += fmt.Sprintf(`Root x∷invoice ← √ (x.units + x.price) ÷ 7%[1]s
⎕ std.io.console.Print (Root rows) ≡ 1%[1]s‿1%[1]s‿1%[1]s‿1%[1]s‿1%[1]s‿1%[1]s
`, kind)
		checks++
	}
	app := source(t, body)
	plan := run(t, "explain", app, "--ir")
	for _, fn := range []string{"Net", "Square", "Diff", "Discount", "Lower", "Mix", "Method"} {
		if !strings.Contains(plan, fn+"  arithmetic on record columns") {
			t.Fatalf("no native record arithmetic for %s\n%s", fn, plan)
		}
	}
	if strings.Contains(run(t, "explain", app, "--ir", "--no-opt"), "hp_column_map") {
		t.Fatal("reference execution used a column kernel")
	}
	for _, opts := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		if result := run(t, append([]string{"run", app}, opts...)...); result != strings.Repeat("true\n", checks) {
			t.Fatalf("%v: %s", opts, result)
		}
	}
}

func testColumnArithmeticFaults(t *testing.T) {
	body := `point ← ⟨x: i32, y: i32⟩
a∷i32 Point b∷i32 ← ⟨x: a, y: b⟩
Transform p∷point ← (p.x × p.y) + (p.x - p.y)
Unused p∷point ←
    lost ← p.x × p.y
    p.x - p.y
Wrong p∷point ← p.x + p.unknown
Try i ←
    x ← 1i32‿2i32‿3i32‿4i32‿1000000000i32‿6i32‿7i32‿8i32
    y ← 11i32‿12i32‿13i32‿14i32‿3i32‿16i32‿17i32‿18i32
    i ≡ "0" : Transform x Point y
    i ≡ "1" : Transform (⌽ x) Point ⌽ y
    i ≡ "2" : Transform 2‿4 ⍴ x Point y
    i ≡ "3" : Unused x Point y
    i ≡ "4" : Wrong x Point y
    i ≡ "5" : Transform (1i32‿2147483647i32‿1000000000i32) Point 1i32‿¯1i32‿3i32
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`
	ir := run(t, "explain", source(t, body), "--ir", "--grant", "argv")
	if !strings.Contains(ir, "Transform  arithmetic on record columns") || strings.Contains(ir, "Unused  arithmetic on record columns") || strings.Contains(ir, "Wrong  arithmetic on record columns") {
		t.Fatal("incorrect column arithmetic selection")
	}
	compareFaults(t, body, 6, "")
}
