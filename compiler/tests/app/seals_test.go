package app

import (
	"path/filepath"
	"strings"
	"testing"
)

func TestSeals(t *testing.T) {
	t.Run("values", testSealedValues)
	t.Run("packages", testSealedPackages)
	t.Run("faults", testSealedFaults)
}

func testSealedValues(t *testing.T) {
	src := source(t, `key ← ⍠ ℤ
other ← ⍠ ℤ
token ← key ⊂ ℤ
second ← other ⊂ ℤ
Wrap x∷ℤ ← key ⊂ x
Value x∷token ← key ⊃ x
Name x∷token ← "first"
Name x∷second ← "second"
prefix ← ⍠ ⟨header: text, body: u8[·]⟩
record ← prefix ⊂ ⟨header: "one", body: b"xyz"⟩
ids ← Wrap 7‿8‿9
⎕ std.io.console.Print token ≢ second
⎕ std.io.console.Print token ≡ ∷ ids[1]
⎕ std.io.console.Print token[3] ≡ ∷ ids
⎕ std.io.console.Print Value ⌽ ids
⎕ std.io.console.Print Value (2 ↑ ids) , ids
⎕ std.io.console.Print Name ids
⎕ std.io.console.Print Name other ⊂ 7
⎕ std.io.console.Print ℤ ≡ key ⊃ token
⎕ std.io.console.Print (prefix ⊃ record).header
⎕ std.io.console.Print (prefix ⊃ record).body
⎕ std.io.console.Print Value (1 ⍴ Wrap 7)
⎕ std.io.console.Print Value {Wrap 21}⌾_[1] ids
⎕ std.io.console.Print Value 0 ↑ ids
⎕ std.io.console.Print record
`)
	expected := []string{"true", "true", "true", "[9 8 7]", "[7 8 7 8 9]", "[first first first]", "second", "true", "one", "[120 121 122]", "[7]", "[7 21 9]", "[]", "resource"}
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", src}, opts...)...), expected)
	}
}

func testSealedPackages(t *testing.T) {
	root := t.TempDir()
	save(t, filepath.Join(root, "workspace.hap"), `⟨members: "accounts"‿"orders"‿"shop"⟩`)
	for _, pkg := range []string{"accounts", "orders"} {
		dir := directory(t, root, pkg)
		save(t, filepath.Join(dir, "package.hap"), `⟨name: "test/`+pkg+`", needs: ⟨⟩, exposes: ["id"]⟩`)
		save(t, filepath.Join(dir, "id.hap"), `key ← ⍠ ℤ
id ⇐ key ⊂ ℤ
Make x∷ℤ ⇐ key ⊂ x
Read x∷id ⇐ key ⊃ x
`)
	}
	shop := directory(t, root, "shop")
	save(t, filepath.Join(shop, "package.hap"), `⟨name: "test/shop",
    needs: ⟨accounts: "test/accounts",
        orders: "test/orders"⟩,
    exposes: ["main"]⟩`)
	prefix := `acct ← accounts.id.Make 3
order ← orders.id.Make 3
`
	src := save(t, filepath.Join(shop, "main.hap"), prefix+`⎕ std.io.console.Print (∷ acct) ≢ ∷ order
⎕ std.io.console.Print accounts.id.Read acct
⎕ std.io.console.Print orders.id.Read order
⎕ std.io.console.Print accounts.id.id ≡ ∷ acct
`)
	checkLines(t, run(t, "run", src), []string{"true", "3", "3", "true"})
	for _, tc := range []faultCase{
		{"x ← accounts.id.key", "unbound"},
		{"x ← accounts.id.Read order", "no matching equation"},
		{"x ← accounts.id.id ⊃ acct", "seal key"},
		{"x ← (∷ order) ⊂ 7", "seal key"},
	} {
		save(t, src, prefix+tc.body)
		requireText(t, reject(t, "run", src), tc.reason)
	}
}

func testSealedFaults(t *testing.T) {
	for _, tc := range []faultCase{
		{"s ← ⍠ 3", "representation form"},
		{"F x ←\n    s ← ⍠ ℤ\n    s ⊂ x", "module scope"},
		{"F x ← ⍠ x", "module scope"},
		{"x ← 1 ⍠ ℤ", "step verb"},
	} {
		requireText(t, reject(t, "check", source(t, tc.body)), tc.reason)
	}
	app := source(t, `a ← ⍠ ℤ
b ← ⍠ ℤ
x ← a ⊂ 3
y ← b ⊂ 3
token ← a ⊂ ℤ
Get i ←
    i ≡ "0" : a ⊂ "x"
    i ≡ "1" : b ⊃ x
    i ≡ "2" : ⊃ x
    i ≡ "3" : a ⊃ ⊂ 3
    i ≡ "4" : token ⊃ x
    i ≡ "5" : y ∷ token
    i ≡ "6" : x‿y
    i ≡ "7" : [x] , [y]
    i ≡ "8" : {y}⌾_[0] (, x)
    i ≡ "9" : (∷ x) ⊂ 3
    i ≡ "10" : a ⊃ [x]
    std.formats.json.Encode ⟨hidden: x⟩
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Get env.argv[0]
    0
`)
	for _, opts := range bothModes {
		exe := filepath.Join(t.TempDir(), "reject.exe")
		run(t, append([]string{"build", app, "-o", exe, "--grant", "argv"}, opts...)...)
		for _, id := range strings.Fields("0 1 2 3 4 5 6 7 8 9 10 11") {
			result := command{exit: 1}.execute(t, exe, id)
			if len(result.stdout) > 0 {
				t.Fatalf("sealed data escaped in case %s: %s", id, result.stdout)
			}
		}
	}
}
