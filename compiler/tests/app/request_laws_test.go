package app

import (
	"fmt"
	"path/filepath"
	"testing"
)

func TestRequestLaws(t *testing.T) {
	t.Run("data", testRequestData)
	t.Run("module", testRequestModule)
	t.Run("rejected", testRequestRejections)
	t.Run("checked", testRequestResults)
}

func testRequestData(t *testing.T) {
	plan := verifyCells(t, `⎕ Samples · ⊨ i32[·]
⎕ Samples values ← values
⎕ Visits f32[day:n] ⊨ f32[day:n]
⎕ Visits values∷f32[day:n] ← values
⎕ i32 Offset i32[·] ⊨ i32[·]
⎕ x∷i32 Offset amounts∷i32[·] ← x + amounts
⎕ Bytes ℤ ⊨ u8[·]
⎕ Bytes n∷ℤ ← n ↑ b"abcd"
⎕ Source text ⊨ i32[·]
⎕ Source ℤ ⊨ i32[·]
⎕ Source k∷text ← 5i32‿6i32
⎕ Source k∷ℤ ← 6i32‿7i32
⎕ Top _ ←
    Read ← Samples
    saved ← Read 8i32‿4i32‿6i32
    printed ← ⎕ std.io.console.Print true
    raw ← ⎕ saved
    fresh ← ⎕ Samples 2i32‿4i32
    a ← ⎕ std.io.console.Print 18i32 = +/ raw
    b ← ⎕ std.io.console.Print 6i32 = +/ fresh
    more ← ⎕ 2i32 Offset fresh
    c ← ⎕ std.io.console.Print 10i32 = +/ more
    xs ← ⎕ Visits (1f32‿2f32‿3f32)@[day]
    d ← ⎕ std.io.console.Print 14f32 = +/ xs × xs
    data ← ⎕ Bytes 4
    e ← ⎕ std.io.console.Print 2 = ≢ ⍸ data < 99u8
    first ← ⎕ Source "x"
    second ← ⎕ Source 2
    f ← ⎕ std.io.console.Print 11i32 = +/ first
    ⎕ std.io.console.Print 13i32 = +/ second
⎕ Top 0
`, 8)
	checkPlan(t, plan, exactly(5, "checked integer reduction"), exactly(1, "i32 checked sum"), contains("f32 sum.left"), contains("hp_byte_query"))
}

func testRequestRejections(t *testing.T) {
	for _, c := range []faultCase{
		{"Fetch i32 ⊨ i32\n⎕ Fetch x∷i32 ← x", "must begin with ⎕"},
		{"⎕ Fetch i32 ⊨ i32\nFetch x∷i32 ← x", "pure equation"},
		{"⎕ Fetch i32 ⊨ text\n⎕ Fetch x∷i32 ← x", "result violates law"},
		{"⎕ Fetch · ⊨ i32[·]\n⎕ Fetch x ← 1i32", "expected rank"},
		{"⎕ Fetch · ⊨ i32\n⎕ Fetch x ← i32", "must be concrete"},
		{"⎕ Fetch text ⊨ text[day:n]\n⎕ Fetch x∷text ← x", "unbound result extent"},
		{"⎕ Fetch ℤ ⊨ i32\n⎕ Fetch x∷text ← 1i32", "matching declared cell"},
		{"⎕ Fetch · ⊨ i32\n⎕ Fetch x ← x\nx ← ⎕ Fetch i32", "form query"},
		{"⎕ Fetch · ⊨ i32\n⎕ Fetch x ← x\nx ← ⎕ Fetch 7i32\ny ← x + 1f32", "incompatible operands"},
		{"⎕ Fetch · ⊨ ⎕ std.io.console.ReadLine ⟨⟩\n⎕ Fetch x ← x", "law cannot perform"},
		{"⎕ ⊨ text\n", "expected a request call"},
	} {
		app := source(t, c.body)
		requireText(t, reject(t, "check", app), c.reason)
	}
}

func testRequestResults(t *testing.T) {
	app := source(t, `Hide x ← x
⎕ Verify i32[day:n] ⊨ i32[day:n]
⎕ Verify x∷i32[day:n] ← Hide (1i32‿2i32)@[day]
⎕ Values · ⊨ i32[·]
⎕ Values x ← Hide x
⎕ Bad · ⊨ i32
Hidden _ ← i32
⎕ Bad x ← Hidden x
⎕ Early · ⊨ i32
⎕ Early x ←
    ⟨ok: answer⟩ ↞ x
    answer
⎕ Main env ⇐
    name ← env.argv[0]
    saved ← Values "delayed"
    name ≡ "stored" : ⎕ saved
    name ≡ "extent" : ⎕ Verify (1i32‿2i32‿3i32)@[day]
    name ≡ "scalar" : ⎕ Values 2i32
    name ≡ "form" : ⎕ Bad 0
    name ≡ "tag" : ⎕ Early ⟨error: 1⟩
    name ≡ "label" : ⎕ Values (1i32‿2i32)@[day]
    0
`)
	i := installed(t)
	first := map[string]string{}
	for k, mode := range bothModes {
		exe := i.build(t, app, fmt.Sprintf("results%d", k), append([]string{"--grant", "argv"}, mode...)...)
		i.invoke(t, exe, "", 0, "unperformed")
		for _, name := range []string{"stored", "extent", "scalar", "form", "tag", "label"} {
			_, msg := i.invoke(t, exe, "", 1, name)
			requireText(t, msg, "result violates law")
			if k > 0 && msg != first[name] {
				t.Fatalf("%s\n%s\n%s", name, first[name], msg)
			}
			first[name] = msg
		}
	}
}

func testRequestModule(t *testing.T) {
	root := t.TempDir()
	save(t, filepath.Join(root, "input.hap"), `response ← i32[·]
⎕ Load text ⊨ response
⎕ Load name∷text ⇐
    name ≡ "empty" : [] ∷ i32[0]
    3i32‿5i32‿7i32
`)
	app := save(t, filepath.Join(root, "main.hap"), `⎕ Check _ ←
    Read ← here.input.Load
    current ← ⎕ Read "today"
    first ← ⎕ std.io.console.Print +/ current
    empty ← ⎕ here.input.Load "empty"
    ⎕ std.io.console.Print +/ empty
⎕ Check 0
`)
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), []string{"15", "0"})
	}
	checkPlan(t, run(t, "explain", app, "--ir"), exactly(2, "checked integer reduction"), exactly(1, "i32 checked sum"))
}
