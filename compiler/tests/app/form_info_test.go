package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestFormInfo(t *testing.T) {
	t.Run("inspection", testFormInspection)
	t.Run("agreement", testFormAgreement)
	t.Run("faults", testFormFaults)
}

func testFormInspection(t *testing.T) {
	env := installed(t)
	path := env.write(t, `survey ← f64[person:n, sample:·, field:3]
line ← ⟨index: ℤ, group: text⟩
first ← ⟨ok: line[·]⟩
second ← ⟨error: text⟩
union ← first ∪ second
key ← ⍠ ⟨name: text⟩
other ← ⍠ ⟨name: text⟩
id ← key ⊂ ⟨name: "private"⟩
Inspect ∷shape ← ⍰ shape
Kind x ← (⍰ x).kind
"Unknown lengths keep their names and never allocate" ⊨
    info ← Inspect survey
    info.form
    info.kind ≡ "f64"
    info.rank ≡ 3
    info.shape ≡ ¯1‿¯1‿3
    info.variables ≡ "n"‿""‿""
    info.cell ≡ f64[sample:·, field:3]
    info.element ≡ f64
    (@ info.cell) ≡ "sample"‿"field"
    (⍰ u8[1000000000000]).shape ≡ [1000000000000]
    (⍰ survey).variables ≡ info.variables
    (⍰ survey).cell ≡ info.cell
    (⍰ survey).element ≡ info.element
    (⍰ survey).rank ≡ info.rank
    (⍰ survey).form
"First-axis cell, element, and scalar" ⊨
    xs ← (2‿3 ⍴ ⍳ 6)@[row,col]
    info ← ⍰ xs
    ¬ info.form
    info.shape ≡ 2‿3
    info.variables ≡ ""‿""
    info.cell ≡ ∷ xs[0]
    info.element ≡ ℤ
    (⍰ ⟨index: 4, group: "a"⟩).cell ≡ line
    (⍰ line[0]).element ≡ line
    (Kind ⟨⟩) ≡ "unit"
    (Kind b"abc") ≡ "u8"
    (Kind ⊂ ⍳ 5) ≡ "box"
    (Kind 1 ÷ 3) ≡ "ℚ"
    (Kind _.index) ≡ "view"
    (Kind []) ≡ "·"
    (⍰ false).shape ≡ [] ∷ ℤ[0]
    (⍰ 5).variables ≡ [] ∷ text[0]
    (⍰ 0 ↑ [1i8]).element ≡ i8
"Branches keep declaration order" ⊨
    choices ← (⍰ union).choices
    (⍰ union).kind ≡ "alternative"
    (≢ choices) ≡ 2
    choices[0].index ≡ 0
    choices[0].pattern ≡ first
    choices[1].index ≡ 1
    choices[1].pattern ≡ second
    (≢ (⍰ line).choices) ≡ 0
    (≢ (⍰ 1‿2 ⍳ 2‿3).choices) ≡ 0
"Inspection does not open a seal" ⊨
    info ← ⍰ id
    info.kind ≡ "resource"
    info.element ≡ ∷ id
    info.cell ≡ info.element
    id ⍰ info.element
    ¬ id ⍰ other ⊂ ⟨name: text⟩
    ¬ ⟨name: "private"⟩ ⍰ info.cell
    (⍙ info) ≡ "cell"‿"choices"‿"element"‿"form"‿"kind"‿"rank"‿"shape"‿"shareable"‿"variables"
`)
	for _, mode := range bothModes {
		env.test(t, path, 4, mode...)
	}
	plan := run(t, "explain", path, "--tests", "--ir")
	checkPlan(t, plan, contains("hp_form_info"), atLeast(8, "hp_form_part"), contains("hp_accepts"))
	excludeText(t, run(t, "explain", path, "--tests", "--ir", "--no-opt"), "hp_form_part")
}

func testFormAgreement(t *testing.T) {
	var body strings.Builder
	body.WriteString(`schema ← ⟨a: ℤ[one:n], b: ⟨c: u8[two:n]⟩⟩
either ← ⟨ok: ℤ[1]⟩ ∪ ⟨ok: ℤ[2]⟩
Fits x ← x ⍰ schema
x Agrees ∷target ← x ⍰ target
"Values, empty vectors and typed alternatives" ⊨
    [] ⍰ text[0]
    [] ⍰ ℤ[·]
    ¬ [] ⍰ u8[1]
    ¬ [] ⍰ u8[name:·]
    ¬ b"" ⍰ text[·]
    ¬ [1] ⍰ ℤ
    ¬ 42 ⍰ text
    ¬ 1‿2 ⍰ ℤ[3]
    1‿2 Agrees ℤ[2]
    ¬ (1‿2)@[key] ⍰ ℤ[2]
    (1‿2)@[key] ⍰ ℤ[key:·]
    ⟨ok: [3]⟩ ⍰ either
    ⟨ok: 3‿4⟩ ⍰ either
    ¬ ⟨ok: [3], spare: 0⟩ ⍰ either
    ¬ ⟨ok: ⍳ 3⟩ ⍰ either
    ¬ ⟨other: [1]⟩ ⍰ either
    ¬ Fits ⟨a: 1, b: 2⟩
    (⊂ 1‿2) ⍰ ⊂ ℤ[2]
    ¬ (⊂ b"abc") ⍰ ⊂ u8[1]
"Every call starts with fresh length bindings" ⊨
`)
	for n := 0; n < 12; n++ {
		for m := 0; m < 12; m++ {
			fmt.Fprintf(&body, "    (Fits ⟨a: (⍳ %d)@[one], b: ⟨c: (%d ↑ b\"xxxxxxxxxxx\")@[two]⟩⟩) ≡ %t\n", n, m, n == m)
		}
	}
	env := installed(t)
	path := env.write(t, body.String())
	for _, mode := range bothModes {
		env.test(t, path, 2, mode...)
	}
}

func testFormFaults(t *testing.T) {
	for _, c := range []struct{ expr, reason string }{
		{"42 ⍰ 7", "expected a form after ⍰"},
		{"(⍰ 1).absent", "absent"},
		{"(⍰ text).choices[0]", "index"},
		{"⍙ (⍰ token).element", "record"},
	} {
		path := source(t, "key ← ⍠ ℤ\ntoken ← key ⊂ 7\n⎕ std.io.console.Print "+c.expr+"\n")
		var saved string
		for _, mode := range bothModes {
			reply := command{exit: 1}.execute(t, tool(t), append([]string{"run", path}, mode...)...)
			if len(reply.stdout) > 0 {
				t.Fatalf("output on error %s", reply.stdout)
			}
			err := string(reply.stderr)
			requireText(t, err, c.reason)
			if saved != "" && saved != err {
				t.Fatalf("diagnostic mismatch\n%s\n%s", saved, err)
			}
			saved = err
		}
	}
}
