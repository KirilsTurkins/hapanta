package app

import (
	"strings"
	"testing"
)

const entries = `item ← ⟨index: i32, price: u8⟩
index∷i32 Entry amount∷u8 ← ⟨index: index, price: amount⟩
Price x∷item ← x.price
Rewrite x∷item ← ⟨value: x.price, key: x.index, also: x.index⟩
rows ← 1i32‿2i32‿3i32 Entry 9u8‿10u8‿11u8
⎕ std.io.console.Print rows
⎕ std.io.console.Print rows.price
⎕ std.io.console.Print Price rows
⎕ std.io.console.Print Rewrite rows
⎕ std.io.console.Print std.data.table.ToColumns rows
⎕ std.io.console.Print (std.data.table.FromColumns std.data.table.ToColumns rows) ≡ rows
⎕ std.io.console.Print rows[2‿1‿0]
⎕ std.io.console.Print ⌽ rows
⎕ std.io.console.Print 2 ↑ rows
⎕ std.io.console.Print rows , rows
⎕ std.io.console.Print 4i32 Entry 9u8‿10u8‿11u8
`

func TestRecordColumns(t *testing.T) {
	t.Run("operations", testColumnOperations)
	t.Run("faults", testColumnFaults)
	t.Run("construction", func(t *testing.T) {
		app := source(t, entries)
		ir := run(t, "explain", app, "--ir")
		for _, name := range []string{"Entry", "Price", "Rewrite"} {
			if !strings.Contains(ir, name+"  shared record columns") {
				t.Fatalf("no column layout for %s\n%s", name, ir)
			}
		}
		original := run(t, "run", app, "--no-opt")
		actual := run(t, "run", app)
		if original != actual {
			t.Fatalf("records differ\n%s\n%s", original, actual)
		}
		t.Log(actual)
	})
}

func testColumnOperations(t *testing.T) {
	app := source(t, `item ← ⟨index: i32, price: u8⟩
index∷i32 Entry amount∷u8 ← ⟨index: index, price: amount⟩
Price x∷item ← x.price
Price x∷u8 ← x
data ← 1i32‿2i32‿3i32‿4i32‿5i32‿6i32
prices ← 12u8‿32u8‿22u8‿1u8‿2u8‿7u8
rows ← data Entry prices
matrix ← 2‿3 ⍴ rows
copy ← {77u8}⌾_[1].price rows
other ← (1i32 Entry 12u8)‿(2i32 Entry 32u8)
renamed ← rows@[order]
first ← 2 ↑ rows
empty ← (0 ↑ data) Entry (0 ↑ prices)
merged ← other , 2 ↓ rows
⎕ std.io.console.Print (Price rows) ≡ prices
⎕ std.io.console.Print (Price prices) ≡ prices
⎕ std.io.console.Print copy.price ≡ 12u8‿77u8‿22u8‿1u8‿2u8‿7u8
⎕ std.io.console.Print rows.price ≡ prices
⎕ std.io.console.Print first ≡ other
⎕ std.io.console.Print other ≡ first
⎕ std.io.console.Print rows ≡ merged
⎕ std.io.console.Print (first , other) ≡ other , first
⎕ std.io.console.Print renamed.price ≡ prices@[order]
⎕ std.io.console.Print (⍉ matrix).price ≡ ⍉ 2‿3 ⍴ prices
⎕ std.io.console.Print matrix[1].index ≡ 4i32‿5i32‿6i32
⎕ std.io.console.Print (2 ⌽ rows).price ≡ 2 ⌽ prices
⎕ std.io.console.Print rows[5‿0‿4].price ≡ 7u8‿12u8‿2u8
⎕ std.io.console.Print empty ≡ 0 ↑ rows
⎕ std.io.console.Print empty.price ≡ 0 ↑ prices
⎕ std.io.console.Print (std.data.table.ToColumns empty) ≡ ⟨index: 0 ↑ data, price: 0 ↑ prices⟩
⎕ std.io.console.Print (std.data.table.FromColumns std.data.table.ToColumns renamed) ≡ renamed
⎕ std.io.console.Print (rows[1]).price = 32u8
⎕ std.io.console.Print (data Entry 1u8).price ≡ 1u8‿1u8‿1u8‿1u8‿1u8‿1u8
⎕ std.io.console.Print (1i32 Entry prices).price ≡ prices
`)
	expected := strings.Repeat("true\n", 20)
	for _, args := range [][]string{{"run", app, "--no-opt"}, {"run", app}} {
		if actual := run(t, args...); actual != expected {
			t.Fatalf("%v\n%s", args, actual)
		}
	}
}

func testColumnFaults(t *testing.T) {
	for _, body := range []string{
		`item ← ⟨index: i32, price: u8⟩
Bad x∷item ←
    check ← x.absent
    ⟨price: x.price⟩
rows ← std.data.table.FromColumns ⟨index: 1i32‿2i32, price: 1u8‿2u8⟩
⎕ std.io.console.Print Bad rows`,
		`n∷u8 Bad c∷u8 ←
    check ← n + 250u8
    ⟨index: n, price: c⟩
⎕ std.io.console.Print 1u8‿9u8 Bad 2u8‿1u8`,
		`n∷u8 Bad c∷u8 ← ⟨index: n, price: c⟩
⎕ std.io.console.Print 1u8‿2u8‿3u8 Bad 2u8‿1u8`,
	} {
		app := source(t, body+"\n")
		if strings.Contains(body, "check ←") && strings.Contains(run(t, "explain", app, "--ir"), "Bad  shared record columns") {
			t.Fatal("unused fallible operation discarded")
		}
		got := reject(t, "run", app)
		ref := reject(t, "run", app, "--no-opt")
		if got != ref {
			t.Fatalf("fault changed\n%s\n%s", got, ref)
		}
	}
}
