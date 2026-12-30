package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Vary the runtime offset independently of the literal. Check every
// returned word through a separate Go oracle, including odd widths,
// non-ASCII text, empty words and the largest unsigned index.
func testVectorLiterals(t *testing.T) {
	var nums, keys, words, lines, want []string
	for i := 0; i < 64; i++ {
		n := 1152921504606846975 - i*5161
		key := uint32(0xffffffff) - uint32(i*7654321)
		word := fmt.Sprintf("%02d-δ-%s", i, strings.Repeat("λ", i%19))
		if i%7 == 0 {
			word = ""
		} else if i%5 == 0 {
			word = "λ\tλ"
		}
		nums = append(nums, fmt.Sprint(n))
		keys = append(keys, fmt.Sprintf("%du32", key))
		words = append(words, fmt.Sprintf("%q", word))
		lines = append(lines, strings.Repeat("x", i))
		want = append(want, fmt.Sprintf("%d:%d:%s", n, key, hex.EncodeToString([]byte(word))))
	}
	const lookup = `Lookup offset ←
    nums ← %s
    keys ← %s
    words ← %s
    ⟨n: nums[offset], id: keys[offset], name: words[offset]⟩
Evaluate line ←
    part ← Lookup ≢ ⊤ line
    (std.text.Show part.n) , ":" , (std.text.Show part.id) , ":" , std.bytes.Hex ⊤ part.name
`
	body := fmt.Sprintf(lookup, strings.Join(nums, "‿"), strings.Join(keys, "‿"), strings.Join(words, "‿"))
	plan := checkLineModes(t, tool(t), body, lines, want, cpuModes)
	requireText(t, plan, "Lookup  pooled vector literals=3", "Lookup  indexed literal reads=3")

	// Empty text and integer zero have identical one-element
	// payloads. Pool keys have to include the element layout.
	plan = verifyCells(t, `Zero _ ← ⟨word: [""], n: [0], id: [0u32]⟩
Odd _ ← 1u32‿7u32‿4294967295u32
Values _ ← ¯1152921504606846976‿0‿1152921504606846975
Wide _ ← 0‿1152921504606846976
Table _ ← [1u32‿2u32 ⋄ 3u32‿4u32]
Packed _ ← "α"‿""‿"β"
⎕ Restore n ←
    words ← "α"‿""‿"β"
    ids ← 1u32‿7u32‿4294967295u32
    nums ← 1‿2‿3
    _ ← ⎕ std.io.console.Print ids[1] ≡ 7u32
    next ← 1 + n
    ⟨words: words, ids: ids, nums: nums, next: next⟩
⎕ Check n ←
    r ← ⎕ Restore n
    ⎕ std.io.console.Print r ≡ ⟨words: Packed 0, ids: Odd 0, nums: 1‿2‿3, next: 1152921504606846976⟩
⎕ std.io.console.Print (Zero 0) ≡ ⟨word: [""], n: [0], id: [0u32]⟩
⎕ std.io.console.Print (Odd 0) ≡ 1u32‿7u32‿4294967295u32
⎕ std.io.console.Print (Values 0) ≡ ¯1152921504606846976‿0‿1152921504606846975
⎕ std.io.console.Print (Wide 0) ≡ 0‿1152921504606846976
⎕ std.io.console.Print (Table 0) ≡ [1u32‿2u32 ⋄ 3u32‿4u32]
⎕ std.io.console.Print (Packed 0) ≡ "α"‿""‿"β"
⎕ Check 1152921504606846975
`, 8)
	requireText(t, plan, "Zero  pooled vector literals=3", "Odd  pooled vector literals=1", "Values  pooled vector literals=1", "Packed  pooled vector literals=1", "Restore  pooled vector literals=3", "Restore  request continuations=1")
	excludeText(t, plan, "Wide  pooled vector literals=", "Table  pooled vector literals=")
	compareFaults(t, `⎕ Select i ←
    keys ← 1u32‿2u32‿3u32
    _ ← ⎕ std.io.console.Print keys[0]
    ⎕ std.io.console.Print keys[i]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ Select 3
`, 1, "program.hap")
}

func testLiteralSelectors(t *testing.T) {
	// Each result is the index for the following table. Exercise
	// the encoded scales for bytes, tagged words, u32 and text.
	nums := make([]string, 34)
	for i := range nums {
		nums[i] = fmt.Sprint(i % 5)
	}
	chain := `Chain data ←
    k ← ≢ data
    bytes ← b" !"
    numbers ← ` + strings.Join(nums, "‿") + `
    keys ← 0u32‿1u32‿3u32‿2u32
    names ← "no"‿"bad"‿"a"‿"😀"
    a ← bytes[k]
    b ← numbers[a]
    c ← keys[b]
    names[c]
`
	plan := verifyCells(t, chain+`Static _ ←
    keys ← 0u32‿7u32‿4294967295u32
    words ← "α"‿""‿"β"
    nums ← ¯1152921504606846976‿0‿11
    bytes ← b"xyz"
    ⟨id: keys[¯1], text: words[2u64], n: nums[¯3i64], b: bytes[1u8], count: ≢ nums⟩
Select key ←
    nums ← 7‿8‿9
    nums[key]
Get key ←
    words ← "x"‿""‿"世界"
    words[key]
⎕ Saved n ←
    words ← "a"‿"λ"‿""
    name ← words[1]
    _ ← ⎕ std.io.console.Print name ≡ "λ"
    next ← 1 + n
    ⟨word: name, n: next⟩
⎕ Check n ←
    restored ← ⎕ Saved n
    ⎕ std.io.console.Print restored ≡ ⟨word: "λ", n: 1152921504606846976⟩
⎕ std.io.console.Print (Chain b"") ≡ "😀"
⎕ std.io.console.Print (Chain b"x") ≡ "a"
⎕ std.io.console.Print (Static 0) ≡ ⟨id: 4294967295u32, text: "β", n: ¯1152921504606846976, b: 121u8, count: 3⟩
⎕ std.io.console.Print (Select ¯1) ≡ 9
⎕ std.io.console.Print (Select 0u8) ≡ 7
⎕ std.io.console.Print (Select 1u32) ≡ 8
⎕ std.io.console.Print (Select 2u64) ≡ 9
⎕ std.io.console.Print (Select ¯2i64) ≡ 8
⎕ std.io.console.Print (Select 1‿0‿1) ≡ 8‿7‿8
⎕ std.io.console.Print (Select true‿false‿true) ≡ 7‿9
⎕ std.io.console.Print (Get ¯1) ≡ "世界"
⎕ std.io.console.Print (Get 1u32) ≡ ""
⎕ std.io.console.Print (Get 0‿2) ≡ "x"‿"世界"
⎕ Check 1152921504606846975
`, 15)
	requireText(t, plan, "Chain  indexed literal reads=4", "Select  indexed literal reads=1", "Static  folded vector observations=", "Saved  folded vector observations=1", "Saved  request continuations=1")
	compareFaults(t, `Bad key ←
    table ← "a"‿"b"‿"c"
    key ≡ "0" : table[3]
    key ≡ "1" : table[¯4]
    key ≡ "2" : table[18446744073709551615u64]
    table["bad"]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad env.argv[0]
`, 4, "program.hap")
}
