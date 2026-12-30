package app

import (
	"fmt"
	"strings"
	"testing"
)

const lineExample = `
segments ← ⟨buffer: u8[·], begin: ℤ[·], stops: ℤ[·]⟩
group ← ⟨keep: ℤ[·], skip: ℤ, extra: ℤ⟩
edits ← ⟨data: u8[·], at: ℤ[·]⟩
part ← ⟨prefix: u8, pair: u8[2], rest: u8[·]⟩
Read bytes ←
    stops ← ⍸ bytes = 59u8
    begin ← [0] , 1 + ¯1 ↓ stops
    ⟨begin: begin, buffer: bytes, stops: stops⟩
s∷segments First rows ←
    start ← s.begin[rows]
    input ← s.buffer
    Digit n ← ⊥ input[start + n] - 48u8
    key ← (100 × ⊥ input[start]) + (10 × Digit 1) + Digit 2
    Index hit ← hit.found
    found ← Index¨ key ⍳ ∪ key
    rows[found]
Accept s∷segments ←
    selection ← ⍸ s.buffer[s.begin] ∊ b"AZ"
    skip ← (≢ s.begin) - ≢ selection
    0 = ≢ selection : ⟨keep: selection, skip: skip, extra: 0⟩
    kept ← s First selection
    ⟨keep: kept, skip: skip, extra: (≢ selection) - ≢ kept⟩
Transform bytes ←
    numbers ← ⍸ (bytes ≥ 48u8) ∧ bytes ≤ 57u8
    named ← {88u8 + 0u8 × ⍵}⌾_[numbers] bytes
    marks ← ⍸ bytes ∊ 35u8‿126u8
    lengths ← {⍵ + 1}⌾_[marks] ([≢ bytes] ▽ [1])
    positions ← [0] , +\ lengths
    copied ← lengths ▽ named
    final ← {42u8 + 0u8 × ⍵}⌾_[positions[marks]] copied
    ⟨data: final, at: positions⟩
Record p∷part ← ⊂ b"[" , [p.prefix] , p.pair , b"]:" , p.rest , b"|"
Summary g∷group ← ⊤ (⍕ g.skip) , "/" , (⍕ ≢ g.keep) , "/" , ⍕ g.extra
s∷segments Emit g∷group ←
    last ← Summary g
    0 = ≢ g.keep : last
    mapped ← (Transform s.buffer) ∷ edits
    Row i ←
        p ← s.begin[i]
        start ← mapped.at[p + 3]
        end ← mapped.at[s.stops[i]]
        item ← ⟨pair: s.buffer[(p + 1)…p + 3], prefix: s.buffer[p], rest: mapped.data[start…end]⟩
        Record item
    x Combine y ← ⊂ (⊃ x) , ⊃ y
    (⊃ Combine/₂ Row¨ g.keep) , last
Log data ←
    lines ← Read data
    lines Emit Accept lines
`

func TestLineTransform(t *testing.T) {
	env := installed(t)
	src := env.write(t, lineExample+`
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⟨decoded: answer⟩ ↞ std.text.FromUtf8 Log raw
⎕ std.io.console.Print answer
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Log  stable distinct rows with byte expansion", "fully written byte prefixes=1")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "original", "--no-opt")}
	samples := []string{"A01;", "D;E;I;", "A09a12b~c#;A09a;F27;Z09z;", "Z99~~;Z99;A99#;Z42;A42;A99;"}
	for _, n := range []int{15, 16, 30, 31, 32, 33, 65, 123} {
		var rows strings.Builder
		for i := 0; i < n; i++ {
			fmt.Fprintf(&rows, "%c%02d%s;", "AZD"[i%3], (i % 31), strings.Repeat("~a4#b", i%16))
		}
		samples = append(samples, rows.String())
	}
	// Exercise outputs above the separate scratch allocation threshold.
	// The last case publishes only the counters after dropping every row.
	samples = append(samples, "A01"+strings.Repeat("~a4#b", 4201)+";", strings.Repeat("F03abcdefghijklmnop;", 1300))
	for _, sample := range samples {
		var numbers, out strings.Builder
		for _, c := range []byte(sample) {
			fmt.Fprintf(&numbers, "%d ", c)
		}
		skip, extra := 0, 0
		seen := map[string]bool{}
		for _, part := range strings.Split(strings.TrimSuffix(sample, ";"), ";") {
			if part[0] != 'A' && part[0] != 'Z' {
				skip++
				continue
			}
			if seen[part[:3]] {
				extra++
				continue
			}
			seen[part[:3]] = true
			fmt.Fprintf(&out, "[%s]:", part[:3])
			for _, c := range []byte(part[3:]) {
				if c >= '0' && c <= '9' {
					c = 'X'
				}
				if c == '#' || c == '~' {
					out.WriteByte('*')
				}
				out.WriteByte(c)
			}
			out.WriteByte('|')
		}
		fmt.Fprintf(&out, "%d/%d/%d", skip, len(seen), extra)
		for _, exe := range exes {
			env.success(t, exe, numbers.String()+"\n", out.String())
		}
	}
	compareFaults(t, lineExample+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Log b"A34ok;A/1;"
`, 1, "expected a nonnegative machine integer")
	changed := strings.Replace(lineExample, "key ⍳ ∪ key", "key ⍳ ⌽ ∪ key", 1)
	excludeText(t, env.compiler(t, "explain", env.write(t, changed+"\n⎕ std.io.console.Print Log b\"A10x;\"\n"), "--ir"), "Log  stable distinct rows")
}
