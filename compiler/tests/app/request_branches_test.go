package app

import "testing"

func testRequestBranches(t *testing.T) {
	// Both destinations retain mutable state. A decline after the
	// selected operation would be visible as a duplicate increment.
	const dispatch = `Valid true ← ⟨⟩
⎕ client Route x ←
    A ← client.first
    B ← client.second
    x.take : ⎕ A x.by
    ⎕ B x.by
⎕ client Checked x ←
    A ← client.first
    B ← client.second
    x.take : ⎕ B x.by
    _ ← Valid x.ok
    ⎕ A x.by
⎕ Choose x ←
    x.take : 1 + x.by
    x.by - 1
⎕ client Mixed x ←
    A ← client.first
    x.take : x.by
    ⎕ A x.by
⎕ client Later x ←
    A ← client.first
    x.take : x.by
    reply ← ⎕ A x.by
    1 + reply
`
	plan := verifyCells(t, dispatch+`⎕ state Count n ← ⟨reply: state, next: state + n⟩
⎕ client Both n ←
    a ← ⎕ client Route ⟨take: true, by: 1⟩
    b ← ⎕ client Route ⟨take: false, by: 2⟩
    c ← ⎕ client Checked ⟨take: true, by: 3⟩
    d ← ⎕ client Checked ⟨take: false, ok: true, by: 4⟩
    e ← n + d
    ⟨a: a, b: b, c: c, d: d, e: e⟩
⎕ Check n ←
    First ← 0 ⍠ Count
    Second ← 10 ⍠ Count
    client ← ⟨first: First, second: Second⟩
    answers ← ⎕ client Both n
    _ ← ⎕ std.io.console.Print answers ≡ ⟨a: 0, b: 10, c: 12, d: 1, e: n + 1⟩
    a ← ⎕ First 0
    b ← ⎕ Second 0
    _ ← ⎕ std.io.console.Print (a ≡ 5) ∧ b ≡ 15
    c ← ⎕ Choose ⟨take: true, by: n⟩
    d ← ⎕ Choose ⟨take: false, by: n⟩
    _ ← ⎕ std.io.console.Print (c ≡ n + 1) ∧ d ≡ n - 1
    e ← ⎕ client Mixed ⟨take: true, by: 7⟩
    f ← ⎕ client Later ⟨take: false, by: 2⟩
    g ← ⎕ First 0
    ⎕ std.io.console.Print (e ≡ 7) ∧ (f ≡ 6) ∧ g ≡ 7
⎕ Check 4
⎕ Check 1152921504606846975
`, 8)
	requireText(t, plan, "Route  terminal request transfers=1", "Checked  terminal request transfers=1", "Choose  request calculations=1", "Later  request continuations=1")
	for _, name := range []string{"Mixed", "Later", "Both"} {
		excludeText(t, plan, name+"  terminal request transfers=", name+"  request calculations=")
	}
	excludeText(t, plan, "Route  unchanged request arguments=", "Checked  unchanged request arguments=")
	compareFaults(t, dispatch+`⎕ Raise n ←
    _ ← ⎕ std.io.console.Print n
    ↯ "selected"
⎕ Add n ← n + 1
⎕ Start key ←
    client ← ⟨first: Raise, second: Add⟩
    _ ← ⎕ std.io.console.Print "entered"
    key ≡ "0" : ⎕ client Route ⟨take: true, by: 4⟩
    key ≡ "1" : ⎕ client Route ⟨take: false, by: "x"⟩
    key ≡ "2" : ⎕ client Checked ⟨take: false, ok: false, by: 3⟩
    key ≡ "3" : ⎕ client Checked ⟨take: false, ok: true, by: 2⟩
    key ≡ "4" : ⎕ client Route ⟨take: 1, by: 0⟩
    key ≡ "5" : ⎕ Choose ⟨take: true, by: "x"⟩
    ⎕ client Route ⟨take: false⟩
⎕ Main env ⇐
    reply ← ⎕ Start env.argv[0]
    ⎕ std.io.console.Print reply
`, 7, "program.hap")
}
