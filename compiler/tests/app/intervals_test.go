package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func testRangePieces(t *testing.T) {
	var body strings.Builder
	body.WriteString(`Length p ← ≢ ⊃ p
Sum p ← +/ ⊃ p
Word p ← (std.text.FromUtf8 ⊃ p).decoded
n∷u32 Add c∷u8 ← n + (u32 std.math.number.Convert c).converted
Value p ← 17u32 Add/ ⊃ p
spec Values bytes ← Value¨ spec ⊆ bytes
spec Sizes bytes ← Length¨ spec ⊆ bytes
spec Totals numbers ← Sum¨ spec ⊆ numbers
spec Words bytes ← Word¨ spec ⊆ bytes
"Independent slices may overlap and repeat, with empty intervals at both ends" ⊨
    spans ← ⟨start: 6‿0‿2‿¯3‿0‿¯6, stop: 6u8‿0u8‿5u8‿6u8‿3u8‿3u8⟩
    data ← b"abcdef"
    (spans Words data) ≡ ""‿""‿"cde"‿"def"‿"abc"‿"abc"
    (spans Sizes data) ≡ 0‿0‿3‿3‿3‿3
    (spans Totals 0‿1‿2‿3‿4‿5) ≡ 0‿0‿9‿12‿3‿3
    items ← spans ⊆ data@[byte]
    6 ≡ ≢ items
    (⊃ items[2]) ≡ b"cde"@[byte]
    (⊃ items[4]) ≡ b"abc"@[byte]
    (⊃ items[0]) ≡ b""@[byte]
    (⟨start: [0], stop: [0]⟩ Values b"") ≡ [17u32]
    pair ← ⟨start: 1u32‿3u32, stop: 3u32‿7u32⟩
    (pair Words 1 ↓ b".Aλ🌍") ≡ "λ"‿"🌍"
    (pair Words std.text.Utf8 "Aλ🌍") ≡ "λ"‿"🌍"
    frozen ← pair ⊆ b"abcdefg"
    changed ← {b"XY"}⌾_[1…3] b"abcdefg"
    changed ≡ b"aXYdefg"
    (⊃ frozen[0]) ≡ b"bc"
"Empty columns and form inference" ⊨
    spans ← ⟨start: 0 ↑ [0u32], stop: 0 ↑ [0]⟩
    0 ≡ ≢ spans ⊆ b"abc"
    (spans Sizes b"abc") ≡ 0 ↑ [1]
    (spans Totals 7‿8) ≡ 0 ↑ [1]
    (spans Values b"abc") ≡ 0 ↑ [17u32]
    (∷ ⟨start: u32[7], stop: u64[7]⟩ Sizes u8[20]) ≡ ℤ[7]
    (∷ ⟨start: ℤ[·], stop: u8[5]⟩ Values u8[20]) ≡ u32[5]
`)
	rng := rand.New(rand.NewSource(492871))
	data := make([]byte, 97)
	numbers := make([]int, len(data))
	for i := range data {
		data[i] = byte('A' + rng.Intn(26))
		numbers[i] = int(data[i])
	}
	fmt.Fprintf(&body, "letters ← %s\nnumbers ← %s\n", byteStrand(data), ordinalStrand(numbers))
	kinds := append(integerForms(), machineInt{"", 64, true})
	for i, left := range kinds {
		for j, right := range kinds {
			var starts, stops, values []uint64
			var sizes, totals []int
			var words []string
			for n := 0; n < 37; n++ {
				lo := rng.Intn(len(data) + 1)
				hi := lo + rng.Intn(len(data)-lo+1)
				sizes = append(sizes, hi-lo)
				words = append(words, fmt.Sprintf("%q", data[lo:hi]))
				sum := 0
				for _, b := range data[lo:hi] {
					sum += int(b)
				}
				totals = append(totals, sum)
				values = append(values, 17+uint64(sum))
				if left.signed && lo < len(data) && n%2 == 0 {
					lo -= len(data)
				}
				if right.signed && hi < len(data) && n%3 == 0 {
					hi -= len(data)
				}
				starts = append(starts, uint64(lo))
				stops = append(stops, uint64(hi))
			}
			fmt.Fprintf(&body, "\"Endpoint types %d and %d\" ⊨\n    p ← ⟨start: %s, stop: %s⟩\n", i, j, left.strand(starts), right.strand(stops))
			fmt.Fprintf(&body, "    (p Sizes letters) ≡ %s\n    (p Totals numbers) ≡ %s\n", ordinalStrand(sizes), ordinalStrand(totals))
			fmt.Fprintf(&body, "    (p Words letters) ≡ %s\n    (p Values letters) ≡ %s\n", strings.Join(words, "‿"), (machineInt{"u32", 32, false}).strand(values))
		}
	}
	env := installed(t)
	app := env.write(t, body.String())
	plan := env.compiler(t, "explain", app, "--ir", "--tests")
	requireText(t, plan, "hp_segment_text ", "hp_segment_length ", "hp_segment_read ", "hp_segment_fold ")
	for _, opts := range cpuModes {
		env.test(t, app, 83, opts...)
	}
}

func testRangeFaults(t *testing.T) {
	compareFaults(t, `Size p ← ≢ ⊃ p
Word p ← (std.text.FromUtf8 ⊃ p).decoded
Sum p ← +/ ⊃ p
a∷u8 Add b∷u8 ← a + b
Total p ← 0u8 Add/ ⊃ p
Try id ←
    id ≡ "0" : Size¨ ⟨start: [0]⟩ ⊆ b"a"
    id ≡ "1" : Size¨ ⟨stop: [0]⟩ ⊆ b"a"
    id ≡ "2" : Size¨ ⟨start: [0], stop: [1], cut: [true]⟩ ⊆ b"a"
    id ≡ "3" : Size¨ ⟨start: 0, stop: [0]⟩ ⊆ b"a"
    id ≡ "4" : Size¨ ⟨start: [0], stop: [true]⟩ ⊆ b"a"
    id ≡ "5" : Size¨ ⟨start: [0], stop: 1‿2⟩ ⊆ b"ab"
    id ≡ "6" : Size¨ ⟨start: [0]@[row], stop: [1]⟩ ⊆ b"ab"
    id ≡ "7" : Size¨ ⟨start: [¯3], stop: [1]⟩ ⊆ b"ab"
    id ≡ "8" : Size¨ ⟨start: [1], stop: [0]⟩ ⊆ b"ab"
    id ≡ "9" : Size¨ ⟨start: [0], stop: [18446744073709551615u64]⟩ ⊆ b"ab"
    id ≡ "10" : Word¨ ⟨start: 0‿1, stop: 2‿2⟩ ⊆ std.text.Utf8 "λ"
    id ≡ "11" : Word¨ ⟨start: 1‿0, stop: 2‿3⟩ ⊆ b"λ"
    id ≡ "12" : Sum¨ ⟨start: 0‿1, stop: 1‿3⟩ ⊆ 0u8‿255u8‿3u8
    id ≡ "13" : Total¨ ⟨start: 0‿1, stop: 1‿3⟩ ⊆ 0u8‿255u8‿3u8
    id ≡ "14" : Total¨ ⟨start: 0‿1, stop: 3‿4⟩ ⊆ 0u8‿255u8‿3u8
    id ≡ "15" : ⟨start: ℤ[2], stop: u64[3]⟩ ⊆ u8[4]
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 16, "")
}
