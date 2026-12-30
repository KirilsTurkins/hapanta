package app

import (
	"fmt"
	"path/filepath"
	"testing"
)

const scalarMethods = `
Index rec ←
    src ← rec.source ∷ i32[·]
    q ← rec.positions ∷ i32[·]
    +/ src[q]
src Gather positions ←
    x ← src ∷ i32[·]
    q ← positions ∷ i32[·]
    +/ x[q]
Growth d ←
    value Add i ← value + i
    d.base Add/ ⍳ d.n
Package d ←
    v ← d.values ∷ i32[·]
    Square x ← x × x
    Square¨ v
Run d ←
    A ← d.first
    B ← d.second
    C ← d.third
    ⟨index: A d, gather: d.source B d.positions, growth: C d⟩
`

func TestScalarMethods(t *testing.T) {
	env := installed(t)
	code := env.write(t, scalarMethods+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
positions ← 1 ↓ 4 ↑ v
source ← 4 ↓ v
f ← ⟨first: Index, second: Gather, third: Growth⟩
one ← Run f ∪ ⟨positions: positions, source: source, base: 11, n: 9⟩
two ← Run f ∪ ⟨positions: [0i32], source: [¯15i32], base: 9223372036854775807, n: 2⟩
three ← Run f ∪ ⟨positions: 1i32‿1i32, source: 4i32‿22i32, base: ¯9, n: 4⟩
⎕ std.io.console.Print one ≡ ⟨index: 39i32, gather: 39i32, growth: 47⟩
⎕ std.io.console.Print two ≡ ⟨index: ¯15i32, gather: ¯15i32, growth: 9223372036854775808⟩
⎕ std.io.console.Print three ≡ ⟨index: 44i32, gather: 44i32, growth: ¯3⟩
⎕ std.io.console.Print (Package ⟨values: source⟩) ≡ 121i32‿289i32‿529i32
`)
	for i, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		plan := env.compiler(t, append([]string{"explain", code, "--ir"}, flags...)...)
		const detail = "  scalar method over borrowed arguments"
		if i < 2 {
			requireText(t, plan, "Index"+detail, "Gather"+detail, "Growth"+detail)
			excludeText(t, plan, "Package"+detail)
		} else {
			excludeText(t, plan, detail)
		}
		exe := env.build(t, code, fmt.Sprintf("methods%d", i), flags...)
		env.success(t, exe, "0 0 1 0 11 17 23\n", "true\ntrue\ntrue\ntrue")
	}
	app := source(t, scalarMethods+`
⎕ Main env ⇐
    data ← ⟨source: [3i32], positions: [5i32]⟩
    ⎕ std.io.console.Print Index data
`)
	var diagnostic string
	for i, flags := range bothModes {
		exe := filepath.Join(filepath.Dir(app), fmt.Sprintf("fail%d.exe", i))
		run(t, append([]string{"build", app, "-o", exe}, flags...)...)
		msg := execute(t, true, exe)
		requireText(t, msg, "outside axis")
		if i > 0 && msg != diagnostic {
			t.Fatalf("changed diagnostic %q vs %q", msg, diagnostic)
		}
		diagnostic = msg
	}
}
