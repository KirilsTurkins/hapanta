package app

import (
	"fmt"
	"strings"
	"testing"
)

func testGuardedProbes(t *testing.T) {
	code := source(t, `Guarded row ←
    ¬ ("v" ⍙ row).exists : "absent"
    ("v" ⍙ row).value
key Path row ←
    ¬ (key ⍙ row).exists : "absent"
    result ← (key ⍙ row).value
    ⟨first: result, second: (key ⍙ row).value⟩
Both row ←
    ¬ ("a" ⍙ row).exists : 10
    ¬ ("longName" ⍙ row).exists : 20
    a ← ("a" ⍙ row).value
    b ← ("longName" ⍙ row).value
    ⟨a: a, b: b, sum: a + b⟩
Mixed row ←
    ¬ ("a" ⍙ row).exists : 0
    ("b" ⍙ row).value
Split row ←
    row.left : ("payload" ⍙ row).exists
    ("payload" ⍙ row).value
⎕ Separate row ←
    _ ← ⎕ std.io.console.Print ("v" ⍙ row).exists
    ("v" ⍙ row).value
⎕ After row ←
    ¬ ("v" ⍙ row).exists : 0
    held ← ("v" ⍙ row).value
    _ ← ⎕ std.io.console.Print held ≡ row.v
    held + 1
⎕ Check row ←
    one ← ⎕ Separate row
    two ← ⎕ After row
    ⎕ std.io.console.Print two ≡ one + 1
⎕ std.io.console.Print (Guarded ⟨x: 1⟩) ≡ "absent"
⎕ std.io.console.Print (Guarded ⟨v: ⟨⟩⟩) ≡ ⟨⟩
⎕ std.io.console.Print (Guarded ⟨v: false⟩) ≡ false
⎕ std.io.console.Print ("key.v" Path ⟨key: ⟨v: "λ"⟩⟩) ≡ ⟨first: "λ", second: "λ"⟩
⎕ std.io.console.Print ("key.v" Path ⟨key: ⟨x: true⟩⟩) ≡ "absent"
⎕ std.io.console.Print (Both ⟨a: 3, longName: 7⟩) ≡ ⟨a: 3, b: 7, sum: 10⟩
⎕ std.io.console.Print (Both ⟨a: 3, longSame: 7⟩) ≡ 20
⎕ std.io.console.Print (Mixed ⟨a: "a", b: "b"⟩) ≡ "b"
⎕ std.io.console.Print (Split ⟨left: true, payload: 17⟩) ≡ true
⎕ std.io.console.Print (Split ⟨left: false, payload: 17⟩) ≡ 17
⎕ Check ⟨v: 1152921504606846975⟩
`)
	plan := run(t, "explain", code, "--ir")
	requireText(t, plan, "Guarded  paired record lookups=1", "Path  paired record lookups=1",
		"Both  paired record lookups=2", "After  paired record lookups=1", "After  request continuations=1")
	excludeText(t, plan, "Mixed  paired record lookups=", "Split  paired record lookups=", "Separate  paired record lookups=")
	answers := make([]string, 13)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", code}, mode...)...), answers)
	}
	compareFaults(t, `key Path row ←
    ¬ (key ⍙ row).exists : 0
    (key ⍙ row).value
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print "absent..x" Path ⟨key: 1⟩
`, 1, "program.hap")
}

func testPairedLookups(t *testing.T) {
	plan := verifyCells(t, `Item row ←
    hit ← "a" ⍙ row
    ⟨seen: hit.exists, result: hit.value⟩
Tail row ←
    hit ← "zz" ⍙ row
    ⟨seen: hit.exists, result: hit.value⟩
Long row ←
    hit ← "longName" ⍙ row
    ⟨seen: hit.exists, result: hit.value⟩
key Read row ←
    hit ← key ⍙ row
    ⟨seen: hit.exists, result: hit.value⟩
Cross row ←
    ⟨seen: ("a" ⍙ row).exists, result: ("b" ⍙ row).value⟩
Wrap n ←
    row ← ⟨a: n, b: false, c: 42, zz: ⟨⟩, longName: n + 4⟩
    first ← Item row
    last ← Tail row
    wide ← Long row
    first.seen ∧ last.seen ∧ wide.seen ∧ (first.result = n) ∧ (last.result ≡ ⟨⟩) ∧ wide.result = n + 4
⎕ Later row ←
    found ← "a" ⍙ row
    _ ← ⎕ std.io.console.Print found.exists
    found.value + 1
⎕ Run n ←
    result ← ⎕ Later ⟨a: n⟩
    ⎕ std.io.console.Print result = n + 1
⎕ std.io.console.Print (Item ⟨a: false⟩) ≡ ⟨seen: true, result: false⟩
⎕ std.io.console.Print (Item ⟨a: ⟨⟩⟩) ≡ ⟨seen: true, result: ⟨⟩⟩
⎕ std.io.console.Print (Item ⟨b: ⟨⟩⟩) ≡ ⟨seen: false, result: ⟨⟩⟩
⎕ std.io.console.Print (Tail ⟨a: 3, zz: ¯7⟩) ≡ ⟨seen: true, result: ¯7⟩
⎕ std.io.console.Print (Tail ⟨a: 3, z: false⟩) ≡ ⟨seen: false, result: ⟨⟩⟩
⎕ std.io.console.Print (Long ⟨longName: 7, longSame: 9⟩) ≡ ⟨seen: true, result: 7⟩
⎕ std.io.console.Print (Long ⟨longSame: 9⟩) ≡ ⟨seen: false, result: ⟨⟩⟩
⎕ std.io.console.Print ("p.δ" Read ⟨p: ⟨δ: "λ"⟩⟩) ≡ ⟨seen: true, result: "λ"⟩
⎕ std.io.console.Print ("p.δ" Read ⟨q: ⟨δ: 2⟩⟩) ≡ ⟨seen: false, result: ⟨⟩⟩
⎕ std.io.console.Print ("p" Read ⟨p: false⟩) ≡ ⟨seen: true, result: false⟩
⎕ std.io.console.Print (Cross ⟨b: 42⟩) ≡ ⟨seen: false, result: 42⟩
⎕ std.io.console.Print Wrap 18
⎕ Run 21
⎕ Run 1152921504606846975
`, 16)
	requireText(t, plan, "Item  paired record lookups=1", "Tail  paired record lookups=1",
		"Long  paired record lookups=1", "Read  paired record lookups=1",
		"Later  paired record lookups=1", "Later  request continuations=1")
	excludeText(t, plan, "Cross  paired record lookups=")
	// A selector must be valid past the first missing component. The
	// write before validation must happen once and the later one never.
	compareFaults(t, `Key i ←
    i ≡ "0" : "missing."
    i ≡ "1" : "missing..next"
    i ≡ "2" : ".first"
    ""
⎕ Check key ←
    _ ← ⎕ std.io.console.Print "entered"
    found ← key ⍙ ⟨other: 3⟩
    _ ← ⎕ std.io.console.Print "after"
    found.exists : found.value
    0
⎕ Main env ⇐
    reply ← ⎕ Check Key env.argv[0]
    ⎕ std.io.console.Print reply
`, 4, "program.hap")
}

// Keep two results per lookup live across distinct groups of guards,
// with more payloads than both the register pool and the disp8 frame.
// The slow return has to restore each original payload after the write.
func testProbeLiveness(t *testing.T) {
	const n = 18
	var checks, reads, program strings.Builder
	var members, locals, expected []string
	for i := range n {
		fmt.Fprintf(&checks, "    h%d ← \"key%d\" ⍙ row\n    ¬ h%d.exists : 0\n", i, i, i)
		fmt.Fprintf(&reads, "    x%d ← h%d.value\n", i, i)
		members = append(members, fmt.Sprintf("key%d: %d", i, i*11+3))
		j := 7 * i % n
		locals = append(locals, fmt.Sprintf("x%d", j))
		expected = append(expected, fmt.Sprint(j*11+3))
	}
	fmt.Fprintf(&program, "Pressure row ←\n%s%s    %s\n", &checks, &reads, strings.Join(locals, "‿"))
	fmt.Fprintf(&program, "⎕ Restore row ←\n%s%s    _ ← ⎕ std.io.console.Print x0 ≡ 3\n    z ← 1 + row.max\n    ⟨z: z, held: %s⟩\n", &checks, &reads, strings.Join(locals, "‿"))
	fmt.Fprintf(&program, `⎕ Run row ←
    held ← ⎕ Restore row
    ⎕ std.io.console.Print held ≡ ⟨z: 1152921504606846976, held: %s⟩
⎕ std.io.console.Print (Pressure ⟨%s⟩) ≡ %s
⎕ std.io.console.Print (Pressure ⟨%s⟩) ≡ 0
⎕ Run ⟨%s, max: 1152921504606846975⟩
`, strings.Join(expected, "‿"), strings.Join(members, ", "), strings.Join(expected, "‿"), strings.Join(members[:n-1], ", "), strings.Join(members, ", "))
	plan := verifyCells(t, program.String(), 4)
	requireText(t, plan, "Pressure  paired record lookups=18", "Restore  paired record lookups=18", "Restore  request continuations=1")
}
