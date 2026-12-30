package app

import (
	"strings"
	"testing"
)

func TestBindExtents(t *testing.T) {
	body := `xs ← (4‿5)@[row]
ys ← (7‿8‿9)@[row]
grid ← (2‿3 ⍴ ⍳ 6)@[row,col]
seed ← ⟨other: 37⟩
step ← seed ⊩ ⟨value: xs, pattern: ℤ[row:n]⟩
dims ← step.bound
Bind ← ⊩
pair ← ⟨a: xs, b: ys⟩
strict ← ⟨a: ℤ[row:n], b: ℤ[row:n]⟩
choice ← strict ∪ ⟨a: ℤ[row], b: ℤ[row:n]⟩
bad ← ⟨mismatch: ⟨⟩⟩
empty ← ([] ∷ ℤ[0])@[row]
⎕ std.io.console.Print dims ≡ ⟨n: 2, other: 37⟩
⎕ std.io.console.Print seed ≡ ⟨other: 37⟩
⎕ std.io.console.Print (dims ⊩ ⟨value: ys, pattern: ℤ[row:n]⟩) ≡ bad
⎕ std.io.console.Print (dims Bind ⟨value: grid, pattern: ℤ[row:n,col:w]⟩) ≡ ⟨bound: ⟨n: 2, w: 3, other: 37⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: grid, pattern: ℤ[row:n,col:n]⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: pair, pattern: strict⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: pair, pattern: choice⟩) ≡ ⟨bound: ⟨n: 3⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: empty, pattern: ℤ[row:n]⟩) ≡ ⟨bound: ⟨n: 0⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: 7, pattern: 7⟩) ≡ ⟨bound: ⟨⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: 7, pattern: 8⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: 7i32, pattern: ℤ⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: ys, pattern: ℤ[col:n]⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: ⊂ xs, pattern: ⊂ ℤ[row:n]⟩) ≡ ⟨bound: ⟨n: 2⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: ℤ[row], pattern: ℤ[row:n]⟩) ≡ ⟨bound: ⟨⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: ℤ[row:5], pattern: ℤ[row:n]⟩) ≡ ⟨bound: ⟨n: 5⟩⟩
⎕ std.io.console.Print (⊩ ⟨value: [], pattern: ℤ[0]⟩) ≡ bad
⎕ std.io.console.Print (⊩ ⟨value: [] ∷ ℤ[0], pattern: ℤ[0]⟩) ≡ ⟨bound: ⟨⟩⟩
⎕ std.io.console.Print (seed ⊩ ⟨value: 2, pattern: ·⟩) ≡ ⟨bound: seed⟩
⎕ std.io.console.Print dims ≡ ⟨n: 2, other: 37⟩
`
	ir := verifyCells(t, body, strings.Count(body, "⎕ std.io.console.Print "))
	requireText(t, ir, "hp_bind_extents")
	pair := ` ⊩ ⟨value: 1, pattern: ℤ⟩`
	for _, sample := range []struct{ expr, fragment string }{
		{"0" + pair, "expected a dimension record"},
		{"⟨n: ¯1⟩" + pair, "nonnegative dimension in n"},
		{"⟨n: 18446744073709551615⟩" + pair, "nonnegative dimension in n"},
		{"⟨n: [1]⟩" + pair, "nonnegative dimension in n"},
		{"⟨n: 1i32⟩" + pair, "nonnegative dimension in n"},
		{"⟨n: ℤ⟩" + pair, "expected a dimension record"},
		{"⊩ ⟨⟩", "expected ⟨value, pattern⟩"},
		{"⊩ ⟨value: 2⟩", "expected ⟨value, pattern⟩"},
		{"⊩ ⟨value: 2, pattern: ℤ, extra: true⟩", "expected ⟨value, pattern⟩"},
	} {
		path := source(t, "⎕ std.io.console.Print "+sample.expr+"\n")
		requireText(t, reject(t, "run", path), sample.fragment)
	}
}

func TestConfigurationSchema(t *testing.T) {
	t.Run("issues", testConfigIssues)
	t.Run("dimensions", testConfigDimensions)
	t.Run("depth", testConfigDepth)
}

func testConfigIssues(t *testing.T) {
	ruleChecks(t, `
base ← ⊂ ⟨source: "base", values: ⟨a: ⟨id: 7i32, other: false⟩, b: 4, c: 1, z: true⟩⟩
file ← ⊂ ⟨source: "file", deleted: ["b"], values: ⟨c: "bad"⟩⟩
schema ← ⟨a: ⟨id: ℤ, required: flag⟩, b: ℤ, c: ℤ, d: text⟩
merged ← "last" std.app.config.Merge base‿file
problems ← (schema std.app.config.Validate merged).errors
⎕ std.io.console.Print 7 = ≢ problems
⎕ std.io.console.Print problems.path ≡ "c"‿"a.id"‿"a.required"‿"a.other"‿"b"‿"d"‿"z"
⎕ std.io.console.Print problems.source ≡ "file"‿"base"‿"base"‿"base"‿"file"‿""‿"base"
⎕ std.io.console.Print problems.reason ≡ "type"‿"form"‿"missing"‿"unknown"‿"deleted"‿"missing"‿"unknown"
Never _ ← ↯ "checked a structurally invalid input"
guarded ← ⟨form: schema, rules: [⟨path: "a.id", check: Never⟩]⟩
⎕ std.io.console.Print (guarded std.app.config.Validate merged).errors ≡ problems
ready ← "last" std.app.config.Merge [⟨source: "app", values: ⟨rules: "one", form: false⟩⟩]
⎕ std.io.console.Print (⟨rules: text, form: flag⟩ std.app.config.Validate ready) ≡ ⟨checked: ready⟩
empty ← "last" std.app.config.Merge []
⎕ std.io.console.Print ((∷ ⟨⟩) std.app.config.Validate empty) ≡ ⟨checked: empty⟩
`)
}

func testConfigDimensions(t *testing.T) {
	ruleChecks(t, `
two ← (1‿2)@[row]
three ← (1‿2‿3)@[row]
wide ← (2‿3 ⍴ ⍳ 6)@[row,col]
first ← ⟨a: ℤ[row:n], b: ⟨cells: ℤ[row:n,col:m]⟩, c: ℤ[row:m]⟩
valid ← ⟨a: two, b: ⟨cells: wide⟩, c: three⟩
bad ← ⟨a: three, b: ⟨cells: wide⟩, c: two⟩
Snapshot data ← "first" std.app.config.Merge [⟨source: "batch", values: data⟩]
good ← Snapshot valid
⎕ std.io.console.Print (first std.app.config.Validate good) ≡ ⟨checked: good⟩
⎕ std.io.console.Print (first std.app.config.Validate Snapshot bad).errors ≡ [⟨path: "b.cells", source: "batch", reason: "form"⟩]
rollback ← ⟨a: ℤ[row:n,col:n], b: ℤ[row:n]⟩
pair ← Snapshot ⟨a: wide, b: three⟩
⎕ std.io.console.Print (rollback std.app.config.Validate pair).errors.path ≡ ["a"]
Positive data ← 0 < ⌊/ data.c
Negative data ← 0 > ⌈/ data.c
rules ← ⟨path: "c", check: Positive⟩‿⟨path: "b.cells", check: Negative⟩
⎕ std.io.console.Print (⟨form: first, rules: rules⟩ std.app.config.Validate good).errors ≡ [⟨path: "b.cells", source: "batch", reason: "constraint"⟩]
`)
}

func testConfigDepth(t *testing.T) {
	ruleChecks(t, `
Wrap item ← ⟨node: item⟩
schema ← Wrap⍣220 ⟨count: ℤ⟩
values ← Wrap⍣220 ⟨count: 9⟩
data ← "first" std.app.config.Merge [⟨source: "nested", values: values⟩]
⎕ std.io.console.Print (schema std.app.config.Validate data) ≡ ⟨checked: data⟩
`)
}
