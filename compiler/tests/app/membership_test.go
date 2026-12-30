package app

import (
	"fmt"
	"strconv"
	"strings"
	"testing"
)

func testMembershipQueries(t *testing.T) {
	const program = `x Every keys ← ∧/ x ∊ keys
x Some keys ← ∨/ x ∊ keys
x Parity keys ←
    0 = ≢ x : false
    ⊻/ x ∊ keys
x Count keys ← ≢ ⍸ x ∊ keys
x Locate keys ← ⍸ x ∊ keys
x Narrow keys ← u32 ⍸ x ∊ keys
x CountNarrow keys ← ≢ u32 ⍸ x ∊ keys
x Shared keys ←
    hits ← x ∊ keys
    ⟨indices: ⍸ hits, flags: hits⟩
x Examine keys ←
    ⟨every: x Every keys, some: x Some keys, parity: x Parity keys, count: x Count keys,
      output: x Locate keys, narrow: x Narrow keys, total: x CountNarrow keys, kept: x Shared keys⟩
Literal x ← ≢ ⍸ x ∊ "a"‿"ab"‿"a"‿"long-spelling"‿"β"
Small x ← u8 ⍸ x ∊ 0‿2
`
	vector := func(items []string, prototype string) string {
		if len(items) == 0 {
			return "(0 ↑ [" + prototype + "])"
		}
		if len(items) == 1 {
			return "[" + items[0] + "]"
		}
		return strings.Join(items, "‿")
	}
	var body strings.Builder
	body.WriteString(program)
	checks := 0
	add := func(values, keys []string, prototype string) {
		set := make(map[string]bool, len(keys))
		for _, k := range keys {
			set[k] = true
		}
		var indices, typed, flags []string
		for i, v := range values {
			flags = append(flags, strconv.FormatBool(set[v]))
			if set[v] {
				indices = append(indices, strconv.Itoa(i))
				typed = append(typed, strconv.Itoa(i)+"u32")
			}
		}
		n := len(indices)
		fmt.Fprintf(&body, "⎕ std.io.console.Print ((%s) Examine (%s)) ≡ ⟨every: %t, some: %t, parity: %t, count: %d, output: %s, narrow: %s, total: %d, kept: ⟨indices: %s, flags: %s⟩⟩\n",
			vector(values, prototype), vector(keys, prototype), n == len(values), n > 0, n%2 == 1, n, vector(indices, "0"), vector(typed, "0u32"), n, vector(indices, "0"), vector(flags, "false"))
		checks++
	}
	for _, atoms := range [][]string{
		{`""`, `"a"`, `"μ"`, `"東京"`, `"zz"`, `"long-spelling"`, `"long-spellinG"`},
		{"0", "1", "¯1", "3", "17", "289"},
		{"0u8", "1u8", "15u8", "127u8", "128u8", "255u8"},
		{"true", "false"},
	} {
		add(nil, nil, atoms[0])
		add(nil, atoms, atoms[0])
		add(atoms, nil, atoms[0])
		add(atoms[:1], atoms[:1], atoms[0])
		add(atoms, atoms[1:], atoms[0])
		add(append(append([]string{}, atoms...), atoms...), []string{atoms[0], atoms[0], atoms[len(atoms)-1]}, atoms[0])
	}
	// Long common prefixes, repeated entries and both sides of the
	// short linear scan. The result order always belongs to the input.
	for _, n := range []int{11, 12, 15, 16, 17, 31, 32, 63, 64, 65, 129, 257} {
		key := func(i int) string { return fmt.Sprintf(`"region.μ.%04d.work"`, i) }
		var words, values []string
		for i := 0; i < n; i++ {
			words = append(words, key(i%(n-2)))
			values = append(values, key((i*37)%(n+3)))
		}
		add(values, words, `""`)
	}
	var packed []string
	for i := 0; i < 32; i++ {
		set := fmt.Sprintf("%02d", i)
		if i%2 != 0 {
			set += ".𐌰.very.long.suffix.shared.by.entries"
		}
		packed = append(packed, strconv.Quote(set))
	}
	fmt.Fprintf(&body, "Indexed x ← ≢ ⍸ x ∊ %s\n", vector(packed, `""`))
	fmt.Fprintf(&body, "⎕ std.io.console.Print 32 = Indexed %s\n", vector(append(packed, `"31"`, `"missing"`), `""`))
	checks++
	body.WriteString(`⎕ std.io.console.Print 4 = Literal ""‿"ab"‿"β"‿"beta"‿"a"‿"long-spelling"
⎕ std.io.console.Print (Small 1‿0‿2‿3) ≡ 1u8‿2u8
⎕ std.io.console.Print (("red"‿"blue"‿"red")@[word] Count ["red"]) = 2
⎕ std.io.console.Print (1‿3‿0 Some [0]) ∧ (¬ 1‿3‿0 Every [0])
⎕ Between data ←
    hits ← data.words ∊ data.valid
    _ ← ⎕ std.io.console.Print 2 = ≢ hits
    ∨/ hits
⎕ Check data ←
    result ← ⎕ Between data
    ⎕ std.io.console.Print result
⎕ Check ⟨words: "x"‿"y", valid: ["y"]⟩
⎕ std.io.console.Print 65536 = (([65536] ▽ [99u8]) Count b"abc")
⎕ std.io.console.Print 65537 = (([65537] ▽ [99u8]) Count b"abc")
⎕ std.io.console.Print 39999u32 ≡ (([40000] ▽ [42u8]) Narrow [42u8])[¯1]
`)
	code := source(t, body.String())
	plan := run(t, "explain", code, "--ir")
	for _, name := range []string{"Every", "Some", "Parity", "Locate", "Count", "Narrow", "CountNarrow", "Literal", "Indexed"} {
		requireText(t, plan, name+"  fused membership queries=1")
	}
	requireText(t, plan, "Indexed  packed text choices=1", "Between  request continuations=1")
	excludeText(t, plan, "Shared  fused membership queries=", "Small  fused membership queries=", "Between  fused membership queries=")
	answers := make([]string, checks+9)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", code}, mode...)...), answers)
	}
	compareFaults(t, `x Verify keys ← ∨/ x ∊ keys
⎕ x Check keys ←
    _ ← ⎕ std.io.console.Print "entered"
    x Verify keys
⎕ Main env ⇐
    env.argv[0] ≡ "0" : ⎕ 1‿2 Check 1
    env.argv[0] ≡ "1" : ⎕ 1‿2 Check ["a"]
    ⎕ 1‿2 Check (2‿2 ⍴ 1‿2)
`, 3, "program.hap")
	compareFaults(t, `x Count keys ← ≢ u8 ⍸ x ∊ keys
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print (([257] ▽ [1u8]) Count [1u8])
`, 1, "position 256")
}
