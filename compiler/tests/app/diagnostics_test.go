package app

import (
	"errors"
	"io/fs"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

type faultCase struct{ body, reason string }

func TestDiagnostics(t *testing.T) {
	i := installed(t)
	failed := filepath.Join(i.work, "failed.exe")
	for _, tc := range []faultCase{
		{"Twice x ← x * x", "unexpected character"},
		{"value ← ⟨name: \"🚀\" , \"done\"⟩", "Parenthesize a concatenation inside a field"},
		{"F x ← x + z", "unbound name"},
		{"x ← 2147483648i32", "does not fit"},
		{"p ← 0r0", "zero denominator"},
		{"X x ← x\nX y ← y", "overlapping equations"},
		{"X x∷· ← x\nX x∷ℤ ← x", "overlapping equations"},
		{"X x∷ℤ ← x\nX x∷ℤ[item] ← +/ x", "inconsistent cell axes"},
		{"a ← ⟨i: ℤ,s: text⟩\nb ← ⟨s: text,i: ℤ⟩\nX x∷a ← x\nX x∷b ← x", "overlapping equations"},
		{"Twice ℤ ⊨ text\nTwice x∷ℤ ← x + x", "result violates law"},
		{"Twice ℤ ⊨ ℤ\nTwice x∷ℤ ←\n    x < 0 : \"bad\"\n    x + x", "result violates law"},
		{"Plus f32 ⊨ f32\nPlus x∷f64 ← x + x", "matching declared cell"},
		{"Id ℤ[day:n] ⊨ ℤ[day:m]\nId x∷ℤ[day:n] ← x", "unbound result extent"},
		{"Positive ℤ[·] ⊨ ℤ[2]\nPositive x∷ℤ[·] ← x[x > 0]", "result violates law"},
		{"f32[row:m,k:n] Project f32[k:n,col:p] ⊨ f32[row:p,col:m]\na∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b\n", "result violates law"},
		{"x ← [1‿2 ⋄ 3]", "unequal cell shapes"},
		{"x ← [1]@[x,x]", "duplicate axis"},
		{"a ← 2\na ← 3", "duplicate binding"},
		{"Bad a ← ⎕ std.io.console.Print a", "outside a request"},
		{"v ← ∷⎕ std.io.console.ReadI32 ⟨⟩", "form query"},
		{"⎕ Echo word∷text ⇐ word\nx ← ⎕ Echo [\"x\"]", "cannot lift"},
		{"x ← 2i32 + 3f32", "incompatible operands"},
		{"f32[row:m,k:n] Project f32[k:n,col:p] ⊨ f32[row:m,col:p]\na∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b\na ← f32[row:2,k:3] Project f32[k:4,col:2]", "axis k for n"},
		{"f32[row:m,k:n] Project f32[k:n,col:p] ⊨ f32[row:m,col:p]\na∷f32[row:m,k:n] Project b∷f32[k:n,col:p] ⇐ a +.× b\na ← f32[batch:0,row:2,k:3] Project f32[k:4,col:2]", "axis k for n"},
	} {
		t.Logf("rejecting %q", tc.body)
		_, err := i.invoke(t, tool(t), "", 1, "build", i.write(t, tc.body), "-o", failed)
		requireText(t, err, tc.reason)
		if _, stat := os.Stat(failed); !errors.Is(stat, fs.ErrNotExist) {
			t.Fatalf("expected no executable for %q, got %v", tc.body, stat)
		}
	}

	// Only ordinary calls consume the native call stack.
	for _, tc := range []faultCase{
		{"Loop x ← 1 + Loop x\ny ← Loop 0", "native call depth"},
		{"Wrong y ← \"bad\"\nF ℤ ⊨ ℤ\nF x∷ℤ ← Wrong x\ny ← F 2", "result violates law"},
		{"x ← 2‿3 ⍴ 1‿2", "exact element count"},
		{"x ← -/ ([] ∷ ℤ[0])", "empty fold"},
		{"x ← [1]\ny ← x[1]", "outside axis"},
		{"x ← 1‿2\ny ← x[2] + x[7]", "index 7"},
		{"x ← 1‿2\ny ← {⍵}⌾_[0‿0] x", "repeated destination"},
		{"x ← 255u8 + 1u8", "overflow"},
		{"x ← ¯1 ⋆ ¯1", "nonnegative"},
	} {
		out, err := i.invoke(t, tool(t), "", 1, "run", i.write(t, tc.body))
		if out != "" {
			t.Fatalf("fault in %q produced output %q", tc.body, out)
		}
		requireText(t, err, tc.reason)
	}
}

func TestPackages(t *testing.T) {
	t.Run("lexical-imports", testPackageReachability)
	i := installed(t)
	dest := directory(t, i.work, "workspace")
	copySourceTree(t, filepath.Join(i.root, "compiler", "tests", "regression", "workspace"), dest)
	lib := filepath.Join(dest, "orders", "price.hap")
	tests := filepath.Join(dest, "shop", "tests.hap")
	original := string(read(t, lib))
	fails := func(action, reason string) {
		t.Helper()
		_, err := i.invoke(t, tool(t), "", 1, action, tests)
		requireText(t, err, reason)
	}
	save(t, lib, strings.ReplaceAll(original, "x.qty × x.cents", "x.qty + x.cents"))
	fails("test", "Base policy")
	plan := i.compiler(t, "explain", filepath.Join(dest, "orders", "tests.hap"), "--tests")
	excludeText(t, plan, "without record arrays")
	save(t, lib, strings.ReplaceAll(original, "Cost x∷line ⇐", "Cost x∷line ←"))
	fails("check", "unbound")
	save(t, lib, original)

	manifest := filepath.Join(dest, "orders", "package.hap")
	data := string(read(t, manifest))
	for _, tc := range []struct{ from, to, reason string }{
		{"name:", "version: 1, name:", "unknown package field version"},
		{`["price"]`, "[]", "private"},
		{"name:", "unknown: ⎕ std.io.console.ReadI32 ⟨⟩, name:", "literal"},
	} {
		save(t, manifest, strings.ReplaceAll(data, tc.from, tc.to))
		fails("check", tc.reason)
	}

	body := strings.ReplaceAll(string(read(t, filepath.Join(dest, "arrays", "array.hap"))), "Windows", "Slices")
	const example = `
Moving xs∷f32[·] ⇐ +/@1 3 Slices xs
"Window" ⊨ (Moving 1f32‿2f32‿3f32‿4f32) ≡ 6f32‿9f32
`
	requireText(t, i.test(t, i.write(t, body+example), 1), "moving sum")
	changed := strings.ReplaceAll(body, "xs[, positions]", "xs[0 ⌈ (, positions)]")
	excludeText(t, i.test(t, i.write(t, changed+example), 1), "moving sum")
}

func testPackageReachability(t *testing.T) {
	env := installed(t)
	root := directory(t, env.work, "modules")
	app := directory(t, root, "app")
	service := directory(t, root, "service")
	save(t, filepath.Join(root, "workspace.hap"), `⟨members: "app"‿"service"⟩`)
	save(t, filepath.Join(service, "package.hap"), `⟨name: "tools/service", needs: ⟨⟩, exposes: ["api"]⟩`)
	save(t, filepath.Join(app, "package.hap"), `⟨name: "tools/app", exposes: [],
    needs: ⟨svc: "tools/service"⟩⟩`)
	save(t, filepath.Join(service, "api.hap"), `offset ← 17
Run x ← x + offset
Apply options ⇐
    Run ← options.handler
    Run options.data
UseBoth options ⇐
    Local x ←
        Run ← options.handler
        Run x
    (Local options.data) + Run options.data
`)
	const body = `Double x ← x × 2
input ← ⟨handler: Double, data: 4⟩
⎕ std.io.console.Print svc.api.`
	main := filepath.Join(app, "main.hap")
	for _, test := range []struct {
		name, answer string
		usesRun      bool
	}{{"Apply", "8", false}, {"UseBoth", "29", true}} {
		save(t, main, body+test.name+" input\n")
		// Source pruning must be correct even without IR dead code elimination.
		plan := env.compiler(t, "explain", main, "--ir", "--no-opt")
		if strings.Contains(plan, `"Run"`) != test.usesRun {
			t.Fatalf("%s included the wrong set of service equations\n%s", test.name, plan)
		}
		for _, mode := range bothModes {
			checkLines(t, env.compiler(t, append([]string{"run", main}, mode...)...), []string{test.answer})
		}
	}
}
