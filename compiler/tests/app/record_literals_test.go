package app

import (
	"fmt"
	"strings"
	"testing"
)

// Exercise compact and wide records with the same keys in reverse
// source order. The expected keys and numbers come from the Go driver.
func testRecordLiterals(t *testing.T) {
	var code, checks strings.Builder
	var required []string
	code.WriteString(`Lookup query ← query.row.(query.key)
Size row ← ≢ ⍙ row
`)
	count := 0
	check := func(expression string) {
		fmt.Fprintf(&checks, "⎕ std.io.console.Print %s\n", expression)
		count++
	}
	for width := 1; width <= 32; width++ {
		name := fmt.Sprintf("Row%d", width)
		fields := make([]string, width)
		for i := 0; i < width; i++ {
			key := fmt.Sprintf("k%02d", i)
			if i%2 == 1 {
				key += "LongName"
			}
			answer := width*100 + i
			fields[width-1-i] = fmt.Sprintf("%s: %d", key, answer)
			if i == 0 || i == width/2 || i == width-1 {
				check(fmt.Sprintf("%d ≡ Lookup ⟨row: %s 0, key: %q⟩", answer, name, key))
			}
		}
		check(fmt.Sprintf("%d ≡ Size %s 1", width, name))
		fmt.Fprintf(&code, "%s input ← ⟨%s⟩\n", name, strings.Join(fields, ", "))
		required = append(required, name+"  pooled record literals=1")
	}
	code.WriteString(`Defaults input ← ⟨name: "δ🌟", seven77: false, eight888: b"xyz", μ: 7u8⟩
Numbers input ← ⟨neg: ¯9i64, small: 5u32, more: 7u64, blank: ⟨⟩⟩
Vectors input ← ⟨xs: 1‿3‿5, names: "α"‿""‿"β", bits: true‿false, ids: 5u32‿12u32⟩
Schema input ← ⟨name: text, entries: u8[·]⟩
Parts input ←
    names ← "left"‿"right"
    ⟨first: names[0], last: names[1]⟩
Nested input ←
    child ← ⟨x: 1, y: 2⟩
    ⟨first: child, second: child⟩
Mixed x ← ⟨constant: ⟨n: 2, label: "β"⟩, input: x⟩
Update x ←
    original ← Defaults x
    next ← original ∪ ⟨name: x⟩
    (original.name ≡ "δ🌟") ∧ next.name ≡ x
Derived x ← ⟨v: x + 1⟩
⎕ Held n ←
    row ← Nested n
    _ ← ⎕ std.io.console.Print row.first.y ≡ 2
    wide ← n + 1
    ⟨before: row, after: wide⟩
⎕ Finish n ←
    result ← ⎕ Held n
    ⎕ std.io.console.Print (result.before.second.x ≡ 1) ∧ result.after ≡ 1152921504606846976
`)
	for _, test := range []string{
		"(Defaults 1) ≡ ⟨μ: 7u8, eight888: b\"xyz\", seven77: false, name: \"δ🌟\"⟩",
		"(Numbers 2) ≡ ⟨small: 5u32, neg: ¯9i64, more: 7u64, blank: ⟨⟩⟩",
		"(Vectors 3).xs ≡ 1‿3‿5", "(Vectors 3).names ≡ \"α\"‿\"\"‿\"β\"",
		"(Vectors 3).bits ≡ true‿false", "(Vectors 3).ids ≡ 5u32‿12u32",
		"(Schema 4) ≡ ⟨entries: u8[·], name: text⟩",
		"(Parts 0) ≡ ⟨first: \"left\", last: \"right\"⟩",
		"(Nested 0).first ≡ ⟨x: 1, y: 2⟩", "(Mixed 9) ≡ ⟨input: 9, constant: ⟨label: \"β\", n: 2⟩⟩",
		"(Mixed 13).input ≡ 13", "Update \"first\"", "Update \"second\"",
		"(Derived 1).v ≡ 2", "(Derived 8).v ≡ 9",
	} {
		check(test)
	}
	checks.WriteString("⎕ Finish 1152921504606846975\n")
	plan := verifyCells(t, code.String()+checks.String(), count+2)
	requireText(t, plan, required...)
	requireText(t, plan, "Defaults  direct literal returns=1", "Numbers  pooled record literals=1",
		"Vectors  pooled record literals=1", "Schema  pooled record literals=1", "Parts  pooled record literals=1",
		"Nested  pooled record literals=2", "Mixed  pooled record literals=1", "Mixed  inline record constructions=1")
	excludeText(t, plan, "Derived  pooled record literals=")
	compareFaults(t, `Values x ← ⟨a: 1, longFieldName: "bad"⟩
FetchName key ← (Values 0).(key)
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print FetchName env.argv[0]
`, 2, "program.hap")
}
