package app

import (
	"math/rand"
	"strings"
	"testing"
)

func testValueBytes(t *testing.T) {
	const program = `Decorate x ←
    source ← ⊤ x
    a ← source ⍳ 58u8
    ¬ ("found" ⍙ a).exists : "absent"
    left ← text ⊥ a.found ↑ source
    tail ← (a.found + 1) ↓ source
    right ← text ⊥ tail[0 … ≢ tail]
    ("[" , right) , "]" , left
Evaluate word ← Decorate word
`
	inputs := []string{"abc", ":", "0123456789:", ":λ", "π:té:🫛"}
	expected := []string{"absent", "[]", "[]0123456789", "[λ]", "[té:🫛]π"}
	rng := rand.New(rand.NewSource(32027))
	for i := 0; i < 96; i++ {
		a, b := strings.Repeat("x", rng.Intn(91)), strings.Repeat("🪴", rng.Intn(33))
		inputs = append(inputs, a+":"+b)
		expected = append(expected, "["+b+"]"+a)
	}
	for _, n := range []int{8192, 16384, 32768, 35000} {
		b := strings.Repeat("z", n)
		inputs = append(inputs, "1:"+b)
		expected = append(expected, "["+b+"]1")
	}
	plan := checkLineApplication(t, program, inputs, expected)
	requireText(t, plan, "Decorate  native temporary values")
}

func testValueKernels(t *testing.T) {
	plan := verifyCells(t, variableBits+`
n∷i64 Total c∷u8 ← n + (i64 std.math.number.Convert c).converted
state∷u8 Last c∷u8 ←
    c < state : state
    c
Scan data ←
    total ← 0i64 Total/ data
    seen ← 0u8 Last\ data
    ⟨answers: seen, total: total, shown: std.text.Show - ⊥ total⟩
Compare data ←
    below ← ∧/ data < 9u8
    found ← ∨/ data = 7u8
    ⟨lower: below, includes: found⟩
Enclose data ← ⊂ (Tree data) , Sequence data
Reduce data ← ⊃ Enclose data
⎕ std.io.console.Print (Scan 2u8‿10u8‿4u8) ≡ ⟨answers: 2u8‿10u8‿10u8, total: 16i64, shown: "-16"⟩
⎕ std.io.console.Print (Scan b"") ≡ ⟨answers: b"", total: 0i64, shown: "0"⟩
⎕ std.io.console.Print (Compare b"") ≡ ⟨lower: true, includes: false⟩
⎕ std.io.console.Print (Compare 7u8‿9u8) ≡ ⟨lower: false, includes: true⟩
⎕ std.io.console.Print (Compare 2u8‿1u8) ≡ ⟨lower: true, includes: false⟩
⎕ std.io.console.Print (Reduce 0u8‿1u8‿90u8) ≡ b"ABCDEFGHZABCDEFGHZ"
⎕ std.io.console.Print (Reduce 0u8‿0u8) ≡ b""
⎕ std.io.console.Print (Enclose b"x") ≡ ⊂ b"xx"
`, 8)
	requireText(t, plan, "Scan  native temporary values", "Tree  native temporary values", "hp_expand_tree", "hp_step_reduce")
}

func testValueText(t *testing.T) {
	plan := verifyCells(t, `Clean data ← std.text.FoldCase std.text.Trim data
Fields input ← "::" std.text.Split input
⎕ std.io.console.Print (Clean "  MiXeD Case  ") ≡ "mixed case"
⎕ std.io.console.Print (Clean " Straße ") ≡ "strasse"
⎕ std.io.console.Print (Clean "") ≡ ""
⎕ std.io.console.Print (Clean "   ") ≡ ""
⎕ std.io.console.Print (Clean "   x") ≡ "x"
⎕ std.io.console.Print (Clean "y ") ≡ "y"
⎕ std.io.console.Print (Fields "::a::::é::") ≡ ""‿"a"‿""‿"é"‿""
⎕ std.io.console.Print (Fields "abc") ≡ ["abc"]
⎕ std.io.console.Print ("aba" std.text.Split "ababa") ≡ ""‿"ba"
⎕ std.io.console.Print ("λ" std.text.Split "αλβ") ≡ "α"‿"β"
`, 10)
	requireText(t, plan, "Split  native temporary values", "Trim  native temporary values", "FoldCase  native temporary values")
}

func testValueRanges(t *testing.T) {
	plan := verifyCells(t, `Word item ← text ⊥ ⊃ item
Parts bytes ←
    opens ← u32 ⍸ (bytes = 58u8) ∨ bytes = 91u8
    stops ← u32 ⍸ bytes = 59u8
    Word¨ ⟨start: opens + 1u32, stop: stops⟩ ⊆ bytes
First bytes ←
    opens ← u32 ⍸ bytes = 58u8
    ends ← u32 ⍸ bytes = 59u8
    pieces ← ⟨start: opens + 1u32, stop: ends⟩ ⊆ bytes
    ⊃ pieces[0]
Wrap s ← ⊂ (b"[" , (⊤ s) , b"]")
a Combine b ← ⊂ (b"(" , (⊃ a) , (⊃ b) , b")")
CombineAll words ← text ⊥ ⊃ Combine/₂ Wrap¨ words
⎕ std.io.console.Print (Parts b":abc;[d;:;") ≡ "abc"‿"d"‿""
⎕ std.io.console.Print (Parts ⊤ "[é;:β;") ≡ "é"‿"β"
⎕ std.io.console.Print (First b":xy;:z;") ≡ b"xy"
⎕ std.io.console.Print (CombineAll "a"‿"b"‿"c"‿"d"‿"e") ≡ "((([a][b])([c][d]))[e])"
⎕ std.io.console.Print (CombineAll ["x"]) ≡ "[x]"
`, 5)
	requireText(t, plan, "Parts  native temporary values", "First  native temporary values", "CombineAll  native temporary values")
}

func testIndexShifts(t *testing.T) {
	plan := verifyCells(t, `Word x ← text ⊥ ⊃ x
Trimmed data ←
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    Word¨ ⟨stop: hi - 1u32, start: 1u32 + lo⟩ ⊆ data
Pieces data ←
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    ⟨start: lo + 1u32, stop: hi - 1u32⟩ ⊆ data
Shared data ←
    lo ← 1u32 + u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    parts ← ⟨start: lo, stop: hi⟩ ⊆ data
    ⟨first: ⊃ parts[0], indices: lo⟩
⎕ Save data ←
    values ← Pieces data.bytes
    _ ← ⎕ std.io.console.Print (⊃ values[1]) ≡ b""
    ⟨last: ⊃ values[2], n: data.n + 1⟩
⎕ Check data ←
    result ← ⎕ Save data
    ⎕ std.io.console.Print result ≡ ⟨last: b"xyz", n: 1152921504606846976⟩
⎕ std.io.console.Print (Trimmed b"<a.><.><xy.>") ≡ "a"‿""‿"xy"
⎕ std.io.console.Print (Trimmed ⊤ "<λ.><π.>") ≡ "λ"‿"π"
⎕ std.io.console.Print (⊃ (Pieces b"<ab.><.>")[0]) ≡ b"ab"
⎕ std.io.console.Print (⊃ (Pieces b"<ab.><.>")[1]) ≡ b""
⎕ std.io.console.Print (Shared b"<a><b>") ≡ ⟨first: b"a", indices: 1u32‿4u32⟩
⎕ Check ⟨bytes: b"<ab.><.><xyz.>", n: 1152921504606846975⟩
`, 7)
	requireText(t, plan, "Trimmed  folded index shifts=2", "Pieces  folded index shifts=2", "Shared  direct range cuts=1")
	excludeText(t, plan, "Shared  folded index shifts=")
	const offsets = `Word x ← text ⊥ ⊃ x
Observed data ←
    marks ← u32 ⍸ data = 60u8
    2 ≠ ≢ marks : "invalid"
    lo ← marks + 1u32
    hi ← u32 ⍸ data = 62u8
    Word¨ ⟨start: lo, stop: hi⟩ ⊆ data
Separated data ←
    lo ← (u32 ⍸ data = 60u8) + 1u32
    hi ← u32 ⍸ data = 62u8
    Word¨ ⟨start: lo, stop: hi⟩ ⊆ data
Split data ←
    lo ← 1u32 + u32 ⍸ (data = 60u8) ∨ data = 91u8
    hi ← u32 ⍸ (data = 62u8) ∨ data = 93u8
    ⟨start: lo, stop: hi⟩ ⊆ data
Trailing data ←
    end ← (u32 ⍸ data = 62u8) + 1u32
    lo ← u32 ⍸ data = 60u8
    Word¨ ⟨start: lo, stop: end⟩ ⊆ data
Earlier data ←
    lo ← (u32 ⍸ data = 60u8) - 1u32
    hi ← u32 ⍸ data = 62u8
    Word¨ ⟨start: lo, stop: hi⟩ ⊆ data
Later data ←
    lo ← (u32 ⍸ data = 60u8) + 4294967295u32
    hi ← u32 ⍸ data = 62u8
    Word¨ ⟨start: lo, stop: hi⟩ ⊆ data
`
	second := verifyCellModes(t, offsets+`⎕ std.io.console.Print (Separated b"<ab><><xyz>") ≡ "ab"‿""‿"xyz"
⎕ std.io.console.Print (Separated ⊤ "<λ><𝄞>") ≡ "λ"‿"𝄞"
⎕ std.io.console.Print (Trailing b"<ab><><x>") ≡ "<ab>"‿"<>"‿"<x>"
⎕ std.io.console.Print (Earlier b"0<ab>1<c>") ≡ "0<ab"‿"1<c"
⎕ std.io.console.Print (⊃ (Split b"<a>[b]<>")[1]) ≡ b"b"
⎕ std.io.console.Print (⊃ (Split b"[a]<b>[]")[2]) ≡ b""
⎕ std.io.console.Print (Separated b"<aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa><z>") ≡ "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa"‿"z"
⎕ std.io.console.Print (Observed b"<aa><bbb>") ≡ "aa"‿"bbb"
⎕ std.io.console.Print (Observed b"<aa>") ≡ "invalid"
⎕ std.io.console.Print (Observed ⊤ "<λ><𝄞>") ≡ "λ"‿"𝄞"
`, 10, cpuModes)
	requireText(t, second, "Observed  folded index shifts=1", "Separated  folded index shifts=1", "Split  folded index shifts=1", "Trailing  folded index shifts=1")
	excludeText(t, second, "Earlier  folded index shifts=")
	compareFaults(t, offsets+`Bad i ←
    i ≡ "0" : Earlier b"<a>"
    i ≡ "1" : Later b"y<a>"
    i ≡ "2" : Separated b"<a><b"
    i ≡ "3" : Observed b"<a><b"
    Separated b">x<"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 5, "program.hap")
	compareFaults(t, `Bad input ←
    data ← input.bytes
    lo ← u32 ⍸ data = 60u8
    hi ← u32 ⍸ data = 62u8
    input.which ≡ "0" : ⟨start: lo - 1u32, stop: hi⟩ ⊆ data
    input.which ≡ "1" : ⟨start: lo, stop: hi + 4294967295u32⟩ ⊆ data
    input.which ≡ "2" : ⟨start: lo, stop: hi + 2u32⟩ ⊆ data
    ⟨start: lo + 3u32, stop: hi - 1u32⟩ ⊆ data
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad ⟨which: env.argv[0], bytes: b"<x>"⟩
`, 4, "program.hap")
}

func testGuardedOrdinals(t *testing.T) {
	plan := verifyCells(t, `Ends xs ← ⟨first: xs[0], last: xs[¯1], second: xs[1u8], other: xs[¯2i64]⟩
Parts word ← Ends "," std.text.Split word
Bytes textValue ← Ends std.text.Utf8 textValue
Select data ←
    i ← ≢ data.prefix
    data.items[i]
Last data ←
    words ← "," std.text.Split data
    words[(≢ words) - 1]
Ahead data ←
    words ← "," std.text.Split data
    words[1 - ≢ words]
Long data ← ⟨first: data[7], last: data[8], large: data[¯128]⟩
Pool n ←
    data ← b"abc"
    ⟨start: data[0], middle: data[n], end: data[¯1]⟩
⎕ std.io.console.Print (Parts "α,β,,z") ≡ ⟨first: "α", last: "z", second: "β", other: ""⟩
⎕ std.io.console.Print (Bytes "ABCD") ≡ ⟨first: 65u8, last: 68u8, second: 66u8, other: 67u8⟩
⎕ std.io.console.Print (Ends 5‿4‿3) ≡ ⟨first: 5, last: 3, second: 4, other: 4⟩
⎕ std.io.console.Print (Ends "a"‿"b") ≡ ⟨first: "a", last: "b", second: "b", other: "a"⟩
⎕ std.io.console.Print (Last "first,second,🦊") ≡ "🦊"
⎕ std.io.console.Print (Ahead "first,second,third") ≡ "second"
⎕ std.io.console.Print (Select ⟨items: b"abcd", prefix: 2‿3⟩) ≡ 99u8
⎕ std.io.console.Print (Select ⟨items: ("a"‿"b"‿"c"), prefix: 2‿3⟩) ≡ "c"
⎕ std.io.console.Print (Pool 1) ≡ ⟨start: 97u8, middle: 98u8, end: 99u8⟩
⎕ std.io.console.Print (Long std.text.Utf8 "abcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcdabcd") ≡ ⟨first: 100u8, last: 97u8, large: 97u8⟩
`, 10)
	requireText(t, plan, "Ends  guarded ordinal reads=4", "Select  guarded ordinal reads=1", "Last  guarded ordinal reads=1")
	compareFaults(t, `Bad key ←
    empty ← b""
    words ← "," std.text.Split "a,b"
    key ≡ "0" : words[2]
    key ≡ "1" : words[¯3]
    key ≡ "2" : empty[0]
    key ≡ "3" : empty[¯1]
    key ≡ "4" : words[1152921504606846975]
    words[¯1152921504606846976]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 6, "program.hap")
}

func testValueOrdinals(t *testing.T) {
	plan := verifyCells(t, `Increment n ← n + 1u64
Select input ←
    bounds ← input.positions
    first ← bounds[1u8]
    last ← bounds[2u32]
    slice ← input.bytes[first…last]
    ⟨byte: input.bytes[first + 1u64], word: text ⊥ slice, count: last - first⟩
Show input ←
    wide ← input[1u64]
    ⟨word: ⍕ wide, value: ⊥ wide, kind: (⍰ wide).kind, less: wide < 42u64⟩
Index data ←
    bytes ← ⊤ data
    mask ← bytes > 32u8
    positions ← ⍸ mask
    words ← " " std.text.Split data
    list ← [⊂ bytes] , [⊂ data]
    ⟨byte: bytes[¯1], flag: mask[0], pos: positions[¯1], word: words[1], last: ⊃ list[¯1]⟩
Take inputs ← inputs[¯1]
Gather x ←
    starts ← u32 ⍸ x = 97u8
    x[starts[1]]
⎕ std.io.console.Print (Select ⟨bytes: b"abcd!", positions: 0u64‿1u64‿4u64⟩) ≡ ⟨byte: 99u8, word: "bcd", count: 3u64⟩
⎕ std.io.console.Print (Show 9u64‿41u64) ≡ ⟨word: "41", value: 41, kind: "u64", less: true⟩
⎕ std.io.console.Print (Show 9u64‿18446744073709551615u64) ≡ ⟨word: "18446744073709551615", value: 18446744073709551615, kind: "u64", less: false⟩
⎕ std.io.console.Print (Increment 1152921504606846974u64) ≡ 1152921504606846975u64
⎕ std.io.console.Print (Increment 1152921504606846975u64) ≡ 1152921504606846976u64
⎕ std.io.console.Print (Increment 18446744073709551614u64) ≡ 18446744073709551615u64
⎕ std.io.console.Print (Gather b"bacab") ≡ 97u8
⎕ std.io.console.Print (Index "a bb") ≡ ⟨byte: 98u8, flag: true, pos: 3, word: "bb", last: "a bb"⟩
⎕ std.io.console.Print (Take 4‿8‿9) ≡ 9
⎕ std.io.console.Print (Take "red"‿"gold") ≡ "gold"
⎕ std.io.console.Print (Take 8u32‿12u32) ≡ 12u32
⎕ std.io.console.Print (Take true‿false) ≡ false
⎕ std.io.console.Print (Take ⟨a: 1⟩‿⟨a: 2⟩) ≡ ⟨a: 2⟩
`, 13)
	requireText(t, plan, "Select  native temporary values", "Increment  native temporary values")
	compareFaults(t, `a Add b ← a + b
Bad key ←
    key ≡ "0" : 18446744073709551615u64 + 1u64
    key ≡ "1" : 0u64 - 1u64
    key ≡ "2" : 4294967295u32 + 1u32
    key ≡ "3" : (b"x")[1152921504606846975u64]
    key ≡ "4" : 1u64 Add 2u32
    (b"ab")[2u64…3u64]
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 6, "program.hap")
}

func testValueCollections(t *testing.T) {
	plan := verifyCells(t, `Unique words ← (std.collections.set.From words).items
Take parts ←
    n ← 2
    parts[2 + 2 × ⍳ n]
Clean bytes ← Take "|" std.text.Split text ⊥ bytes
Distinct parts ← "/" std.text.Join Unique parts
Columns bytes ←
    words ← ":" std.text.Split text ⊥ bytes
    parts ← words[0‿2‿0]
    Distinct parts
⎕ std.io.console.Print (Clean b"||a|b|c|d") ≡ "a"‿"c"
⎕ std.io.console.Print (Columns ⊤ "Γ:β:µ") ≡ "Γ/µ"
⎕ std.io.console.Print (Unique "a"‿"a"‿"b"‿"a") ≡ "a"‿"b"
⎕ std.io.console.Print (Distinct "c"‿"b"‿"a"‿"b") ≡ "c/b/a"
⎕ std.io.console.Print (Distinct 0 ↑ [""]) ≡ ""
⎕ std.io.console.Print (Unique 3‿2‿2‿8‿3) ≡ 3‿2‿8
⎕ std.io.console.Print (Unique [8]) ≡ [8]
⎕ std.io.console.Print (Unique 0 ↑ [9]) ≡ 0 ↑ [9]
`, 8)
	requireText(t, plan, "Unique  native temporary values", "Clean  native temporary values")
}

func testValueEachSelection(t *testing.T) {
	plan := verifyCells(t, `offset ← 4
left∷ℤ Difference right∷ℤ ← left - (right + offset)
prefix∷text Decorate word∷text ← prefix , "/" , word
Affine n∷ℤ ← 1 + 3 × n
a Changes b ← a Difference¨ b
a Labels b ← a Decorate¨ b
Scale list ← Affine¨ list
Squares values ←
    Apply x ← x × x
    Apply¨ values
base Shift values ←
    Apply x ← base + x
    Apply¨ values
prefix TagAll words ←
    Apply word ← prefix , "-" , word
    Apply¨ words
CountDown n ←
    n = 0 : offset
    CountDown n - 1
Lengths xs ← CountDown¨ xs
⎕ Recovered values ←
    _ ← ⎕ std.io.console.Print true
    Scale values
⎕ Test values ←
    output ← ⎕ Recovered values
    ⎕ std.io.console.Print output ≡ 4‿7‿3458764513820540926
⎕ std.io.console.Print (20 Changes 1‿2‿3) ≡ 15‿14‿13
⎕ std.io.console.Print (8‿10‿11 Changes 2) ≡ 2‿4‿5
⎕ std.io.console.Print (8‿10‿11 Changes 1‿2‿3) ≡ 3‿4‿4
⎕ std.io.console.Print ("λ" Labels "a"‿""‿"bc") ≡ "λ/a"‿"λ/"‿"λ/bc"
⎕ std.io.console.Print ("ab"‿"c" Labels "x") ≡ "ab/x"‿"c/x"
⎕ std.io.console.Print ("a"‿"b" Labels "0"‿"1") ≡ "a/0"‿"b/1"
⎕ std.io.console.Print (Scale ¯2‿0‿4) ≡ ¯5‿1‿13
⎕ std.io.console.Print (Scale 3) ≡ 10
⎕ std.io.console.Print (Squares ¯2‿0‿4) ≡ 4‿0‿16
⎕ std.io.console.Print (7 Shift ¯2‿0‿4) ≡ 5‿7‿11
⎕ std.io.console.Print ("ab" TagAll ""‿"λ") ≡ "ab-"‿"ab-λ"
⎕ std.io.console.Print (Lengths 5‿1‿8‿0) ≡ 4‿4‿4‿4
⎕ std.io.console.Print (Scale (¯2‿0‿4)@[n]) ≡ (¯5‿1‿13)@[n]
⎕ std.io.console.Print (Scale 0 ↑ 1‿2) ≡ 0 ↑ 1‿2
⎕ std.io.console.Print (Scale ⍳ 64) ≡ 1 + 3 × ⍳ 64
⎕ std.io.console.Print (Scale ⍳ 65) ≡ 1 + 3 × ⍳ 65
⎕ Test 1‿2‿1152921504606846975
`, 18)
	requireText(t, plan, "Changes  native temporary values", "Labels  native temporary values",
		"Scale  native temporary values", "TagAll  native temporary values", "Lengths  native temporary values")
	compareFaults(t, `Checked n ←
    n = 3 : ↯ "bad cell"
    n + 4
Fail values ← Checked¨ values
Nested item ← +/ Fail item.values
a Pick b ← (⊤ a)[b]
a Apply b ← a Pick¨ b
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ix ← env.argv[0]
    ix ≡ "0" : ⎕ std.io.console.Print Fail 1‿2‿3‿4
    ix ≡ "1" : ⎕ std.io.console.Print Nested¨ ⟨values: 1‿2⟩‿⟨values: 3‿4⟩
    ix ≡ "2" : ⎕ std.io.console.Print "a" Apply 0‿1
    ⎕ std.io.console.Print (1‿2) Apply 0‿1‿2
`, 4, "program.hap")
}

func testValueZip(t *testing.T) {
	plan := verifyCells(t, `k Pair v ← ⟨name: k, value: v⟩
a Link b ← ⟨name: (text ⊥ ⊃ a), value: text ⊥ ⊃ b⟩
a Combine b ← (2 × a) - b
a Agree b ← a ≡ b
a Zip b ← a Pair¨ b
a Words b ← a Link¨ b
a Amounts b ← a Combine¨ b
a Check b ← a Agree¨ b
names ← "z"‿"λ"
values ← "a"‿""
expected ← ⟨name: "z", value: "a"⟩‿⟨name: "λ", value: ""⟩
span ← ⟨start: 0‿1, stop: 1‿3⟩
parts ← span ⊆ ⊤ "zλ"
keys ← ⟨start: 0‿1, stop: 1‿1⟩ ⊆ b"a"
⎕ std.io.console.Print (names Zip values) ≡ expected
⎕ std.io.console.Print (parts Words keys) ≡ expected
⎕ std.io.console.Print (names Check values) ≡ false‿false
⎕ std.io.console.Print (names Check names) ≡ true‿true
⎕ std.io.console.Print (5‿7 Amounts 3‿2) ≡ 7‿12
⎕ std.io.console.Print (5‿7 Amounts 2) ≡ 8‿12
⎕ std.io.console.Print ((⍳ 64) Amounts ⍳ 64) ≡ ⍳ 64
⎕ std.io.console.Print ((⍳ 65) Amounts ⍳ 65) ≡ ⍳ 65
⎕ std.io.console.Print ((5‿7)@[day] Amounts (3‿2)@[day]) ≡ (7‿12)@[day]
⎕ std.io.console.Print (1152921504606846976‿2 Amounts 0‿0) ≡ 2305843009213693952‿4
`, 10)
	requireText(t, plan, "Zip  native temporary values", "Words  native temporary values", "Amounts  native temporary values")
}

func testValueIntegerOrder(t *testing.T) {
	plan := verifyCells(t, `limit Window values ←
    flags ← {⍵ ≥ limit}¨ values
    matched ← values[flags]
    ⟨inc: matched[⍋ matched], dec: matched[⍒ matched]⟩
Ids rows ←
    ids ← {⍵.id}¨ rows
    active ← ids[{⍵.active}¨ rows]
    active[⍋ active]
Stable data ← data.values[⍋ data.keys]
Check n ←
    values ← ⌽ ⍳ n
    result ← 0 Window values
    (result.inc ≡ ⍳ n) ∧ result.dec ≡ values
All values ←
    item ← 0 Window values
    (item.inc ≡ 0 ↑ values) ∧ item.dec ≡ 0 ↑ values
rows ← [⟨id: 5, active: true⟩ ⋄ ⟨id: 9, active: false⟩ ⋄ ⟨id: 1, active: true⟩]
⎕ std.io.console.Print (Ids rows) ≡ 1‿5
⎕ std.io.console.Print (¯5 Window 9‿¯4‿¯6‿2‿¯4) ≡ ⟨inc: ¯4‿¯4‿2‿9, dec: 9‿2‿¯4‿¯4⟩
⎕ std.io.console.Print (1 Window 0‿2‿¯1) ≡ ⟨inc: [2], dec: [2]⟩
⎕ std.io.console.Print All ¯3‿¯2
⎕ std.io.console.Print Check 1
⎕ std.io.console.Print Check 64
⎕ std.io.console.Print Check 65
⎕ std.io.console.Print (Stable ⟨values: 9‿7‿8‿6, keys: 1‿1‿0‿0⟩) ≡ 8‿6‿9‿7
⎕ std.io.console.Print (0 Window 3‿1152921504606846976‿2).inc ≡ 2‿3‿1152921504606846976
⎕ std.io.console.Print (0 Window 1‿1152921504606846975‿0).dec ≡ 1152921504606846975‿1‿0
`, 10)
	requireText(t, plan, "hp_order_up", "hp_order_down")
}

func testValueSearches(t *testing.T) {
	plan := verifyCells(t, `needle End xs ← (⌽ xs) ⍳ needle
Tail xs ← ((⌽ xs) ⍳ false).found
word Matches names ← ⍸ names = word
word Others names ← ⍸ word ≠ names
Kept xs ←
    reversed ← ⌽ xs
    ⟨index: reversed ⍳ 97u8, data: reversed⟩
Multiple xs ←
    mask ← xs = "α"
    ⟨mask: mask, matches: ⍸ mask⟩
⎕ std.io.console.Print (97u8 End b"abcaZ") ≡ ⟨found: 1⟩
⎕ std.io.console.Print (97u8 End b"a") ≡ ⟨found: 0⟩
⎕ std.io.console.Print (97u8 End b"") ≡ ⟨absent: ⟨⟩⟩
⎕ std.io.console.Print (97u8 End b"AZ") ≡ ⟨absent: ⟨⟩⟩
⎕ std.io.console.Print (true End false‿true‿false) ≡ ⟨found: 1⟩
⎕ std.io.console.Print (Tail false‿true‿true) ≡ 2
⎕ std.io.console.Print ("α" Matches "θ"‿"α"‿"α") ≡ 1‿2
⎕ std.io.console.Print ("α" Others "θ"‿"α"‿"ab") ≡ 0‿2
⎕ std.io.console.Print 0 = ≢ "α" Matches 0 ↑ ["θ"]
⎕ std.io.console.Print (5 Matches 5‿7‿5‿9) ≡ 0‿2
⎕ std.io.console.Print (5 Others 5‿7‿5‿9) ≡ 1‿3
⎕ std.io.console.Print (1152921504606846976 Matches 1152921504606846976‿7) ≡ [0]
⎕ std.io.console.Print (Kept b"abca") ≡ ⟨index: ⟨found: 0⟩, data: b"acba"⟩
⎕ std.io.console.Print (Multiple "θ"‿"α") ≡ ⟨mask: false‿true, matches: [1]⟩
`, 14)
	requireText(t, plan, "End  fused searches=1", "Tail  fused searches=1", "Matches  fused searches=1", "Others  fused searches=1")
}

func testValueBoxes(t *testing.T) {
	plan := verifyCells(t, `Append xs ← xs , [⊂ ⟨index: 4, item: b"abcd"⟩]
Sample bytes ←
    before ← [⊂ ⟨index: 1, item: bytes⟩]
    with ← Append before
    ⟨tail: 1 ↓ with, none: 0 ↑ with, last: ⊃ with[¯1]⟩
Heterogeneous x ← (0 ↑ [⊂ x]) , [⊂ "λ"]
Boxes data ←
    a ← u32 ⍸ data = 91u8
    b ← u32 ⍸ data = 93u8
    ⟨start: a + 1u32, stop: b⟩ ⊆ data
Identity x ← x
⎕ std.io.console.Print (Sample b"x").last ≡ ⟨index: 4, item: b"abcd"⟩
⎕ std.io.console.Print (Sample b"x").none ≡ 0 ↑ [⊂ ⟨index: 1, item: b"x"⟩]
⎕ std.io.console.Print (Sample b"x").tail ≡ [⊂ ⟨index: 4, item: b"abcd"⟩]
⎕ std.io.console.Print (0 ↑ Heterogeneous 3) ≡ 0 ↑ [⊂ 3]
⎕ std.io.console.Print (1 ↓ Heterogeneous b"X") ≡ 0 ↑ [⊂ b"X"]
⎕ std.io.console.Print (Heterogeneous 1) ≡ [⊂ "λ"]
⎕ std.io.console.Print (Boxes b"[ab][][f]") ≡ (⊂ b"ab")‿(⊂ b"")‿(⊂ b"f")
⎕ std.io.console.Print (0 ↑ Boxes b"[ab][][f]") ≡ 0 ↑ b":" ⊆ b"abc:d"
⎕ std.io.console.Print (⊃ (Append Identity [⊂ 7])[0]) ≡ 7
`, 9)
	requireText(t, plan, "Sample  native temporary values", "Heterogeneous  native temporary values")
}
