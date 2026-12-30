package app

import (
	"strings"
	"testing"
)

// Exercise declarations through the installed modules. Both clients use the
// same private selector. Permission decisions remain the server's job.
func TestFieldRules(t *testing.T) {
	t.Run("paths", testRulePaths)
	t.Run("bounds", testRuleBounds)
	t.Run("layers", testRuleLayers)
	t.Run("options", testRuleEntries)
	t.Run("failures", testRuleFailures)
}

func ruleChecks(t *testing.T, body string) {
	t.Helper()
	plan := verifyCells(t, body, strings.Count(body, "⎕ std.io.console.Print "))
	excludeText(t, plan, "native.fields.", "hp_std_fields_")
}

func testRulePaths(t *testing.T) {
	ruleChecks(t, `link ← std.web.form.Required _.order.("名前")
name ← std.web.form.Required "order.名前"
visible ← std.web.form.Rule ⟨field: _.order.id, code: "odd", test: {1 = 2 ∣ ⍵.order.id}⟩
data ← ⟨order: ⟨名前: "Lin", id: 21⟩⟩
rules ← link‿visible
byName ← std.auth.For ⟨right: "read", resource: "order.id"⟩
byView ← std.auth.For ⟨right: "read", resource: _.order.id⟩
fixed ← std.auth.For ⟨right: "read", resource: ⟨fixed: "id"⟩⟩
⎕ std.io.console.Print link.field ≡ "order.名前"
⎕ std.io.console.Print name.field ≡ link.field
⎕ std.io.console.Print (rules std.web.form.Check data) ≡ ⟨valid: data⟩
⎕ std.io.console.Print byView ≡ byName
⎕ std.io.console.Print fixed ≢ byName
⎕ std.io.console.Print (⊃ fixed).fixed ≡ "id"
⎕ std.io.console.Print (⊃ byView).resource ≡ "order.id"
⎕ std.io.console.Print (std.web.form.Required _.id).field ≡ "id"
`)
}

func testRuleBounds(t *testing.T) {
	ruleChecks(t, `bounds Accepts x ←
    path ← _.box.a
    rule ← path std.web.form.Range bounds
    data ← ⟨box: ⟨a: x⟩⟩
    ([rule] std.web.form.Check data) ≡ ⟨valid: data⟩
pair ← ⟨low: 0i32, high: 12i32⟩
real ← ⟨low: ¯1f64, high: 3f64⟩
⎕ std.io.console.Print pair Accepts 0i32
⎕ std.io.console.Print pair Accepts 12i32
⎕ std.io.console.Print ¬ pair Accepts ¯1i32
⎕ std.io.console.Print ¬ pair Accepts 1
⎕ std.io.console.Print ¬ pair Accepts [1i32]
⎕ std.io.console.Print ¬ pair Accepts ⟨a: 1i32⟩
⎕ std.io.console.Print ¬ pair Accepts ⊂ 1i32
⎕ std.io.console.Print real Accepts ¯0f64
⎕ std.io.console.Print real Accepts 3f64
⎕ std.io.console.Print ¬ real Accepts 0f64 ÷ 0f64
⎕ std.io.console.Print ¬ real Accepts 1f64 ÷ 0f64
⎕ std.io.console.Print ¬ real Accepts ¯1f64 ÷ 0f64
⎕ std.io.console.Print ⟨low: 1r3, high: 3r4⟩ Accepts 1r2
⎕ std.io.console.Print ⟨low: 1, high: 9999999999999999999999999⟩ Accepts 10000000000000000000000
⎕ std.io.console.Print ⟨low: 0u64, high: 18446744073709551615u64⟩ Accepts 18446744073709551615u64
⎕ std.io.console.Print ⟨low: false, high: true⟩ Accepts true
⎕ std.io.console.Print ⟨low: 'α', high: 'γ'⟩ Accepts 'β'
⎕ std.io.console.Print ⟨low: "ac", high: "az"⟩ Accepts "ac"
⎕ std.io.console.Print ¬ ⟨low: "ac", high: "az"⟩ Accepts "aa"
⎕ std.io.console.Print ⟨low: 0f32, high: 1f32⟩ Accepts ¯0f32
⎕ std.io.console.Print ¬ ⟨low: 0f32, high: 1f32⟩ Accepts 0f32 ÷ 0f32
`)
}

func testRuleLayers(t *testing.T) {
	ruleChecks(t, `a ← ⟨source: "a", values: ⟨port: 80⟩⟩
b ← ⟨source: "b", values: ⟨port: 8080⟩⟩
c ← ⟨source: "c", values: ⟨name: "host"⟩, deleted: ["port"]⟩
layers ← (⊂ a)‿(⊂ b)‿(⊂ c)
result ← "last" std.app.config.Merge layers
⎕ std.io.console.Print result.values ≡ ⟨name: "host"⟩
⎕ std.io.console.Print result.sources ≡ ⟨name: "c", port: "c"⟩
⎕ std.io.console.Print ("first" std.app.config.Merge layers).values.port ≡ 80
⎕ std.io.console.Print ("last" std.app.config.Merge a‿b).values.port ≡ 8080
⎕ std.io.console.Print ("last" std.app.config.Merge []).values ≡ ⟨⟩
⎕ std.io.console.Print ("reject" std.app.config.Merge layers).issues.source ≡ "b"‿"c"
`)
}

func testRuleEntries(t *testing.T) {
	ruleChecks(t, `quiet ← ⟨name: "quiet", takesValue: false, repeatable: true, help: ""⟩
file ← ⟨name: "file", takesValue: true, repeatable: true, help: ""⟩
spec ← quiet‿file
Options args ← (spec std.app.cli.Parse args).parsed.options
flags ← Options "--quiet"‿"--quiet"
settings ← Options "--file=one"‿"--file=two"
sequence ← Options "--quiet"‿"--file=one"‿"--quiet"‿"--file="
⎕ std.io.console.Print flags.flag ≡ "quiet"‿"quiet"
⎕ std.io.console.Print settings.setting.value ≡ "one"‿"two"
⎕ std.io.console.Print 4 = ≢ sequence
⎕ std.io.console.Print sequence[0] ≡ flags[0]
⎕ std.io.console.Print sequence[1] ≡ settings[0]
⎕ std.io.console.Print sequence[2] ≡ flags[1]
⎕ std.io.console.Print sequence[3] ≡ ⟨setting: ⟨name: "file", value: ""⟩⟩
⎕ std.io.console.Print 0 = ≢ Options []
⎕ std.io.console.Print 0 = ≢ Options "--"‿"--file=one"
⎕ std.io.console.Print (spec std.app.cli.Parse "--file=one"‿"--quiet=1") ≡ ⟨wrongUsage: 1⟩
`)
}

func testRuleFailures(t *testing.T) {
	for _, sample := range []struct{ body, part string }{
		{`std.web.form.Required "a..b"`, "invalid field path"},
		{`std.auth.For ⟨right: "read", resource: ".id"⟩`, "invalid field path"},
		{`std.web.form.Required _.items[0]`, "indexed selections cannot bind a field"},
		{`std.auth.For ⟨right: "read", resource: _.items[1]⟩`, "indexed selections cannot bind a field"},
		{`std.web.form.Required 42`, "expected a direct field view"},
		{`"last" std.app.config.Merge ⟨⟩`, "expected vector"},
		{`"first" std.app.config.Merge (1‿1 ⍴ [2])`, "expected vector"},
		{`"last" std.app.config.Merge text[2]`, "expected vector"},
		{`"a" std.web.form.Range ⟨low: 2, high: 1⟩`, ""},
		{`"a" std.web.form.Range ⟨low: 1, high: 2i32⟩`, ""},
		{`"a" std.web.form.Range ⟨low: 1f32, high: 1f32 ÷ 0f32⟩`, ""},
		{`"a" std.web.form.Range ⟨low: 0f64 ÷ 0f64, high: 1f64⟩`, ""},
	} {
		app := source(t, "value ← "+sample.body+"\n⎕ std.io.console.Print (⍰ value).kind\n")
		msg := reject(t, "run", app)
		if sample.part != "" {
			requireText(t, msg, sample.part)
		}
	}
}
