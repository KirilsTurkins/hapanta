package app

import (
	"encoding/binary"
	"fmt"
	"strings"
	"testing"
)

const compactFrames = `
directory ← ⟨positions: ℤ[·], origin: ℤ⟩
view ← ⟨stream: u8[·], table: directory⟩
step ← ⟨next: ℤ, words: u8[·]⟩
Compact x∷u8[96] ←
    markers ← [0] , 1 + ⍸ (¯1 ↓ x) ≠ 1 ↓ x
    n ← ≢ markers
    n ≥ 29 : [0u8] , x
    runs ← (1 ↓ markers , [96]) - markers
    pairs ← , ⍉ 2‿n ⍴ (u8 ⍕ runs).packed , x[markers]
    [(u8 ⍕ n).packed] , pairs
x Expand p ←
    n ← ⊥ x[p]
    n = 0 : ⟨next: p + 97, words: x[(p + 1)…p + 97]⟩
    at ← p + 1 + 2 × ⍳ n
    ⟨next: p + 1 + 2 × n, words: (⊥ x[at]) ▽ x[at + 1]⟩
source Record i ←
    out Put p ← out , Compact source[p…p + 96]
    ⊂ b"" Put/ (288 × i) + 96 × ⍳ 3
Header offsets ←
    count ← (≢ offsets) - 1
    n ← (u8 ⍕ (256 ∣ count)‿(⌊ count ÷ 256)).packed
    high ← ⌊ offsets ÷ 256
    upper ← ⌊ high ÷ 256
    column ← , ⍉ 4‿(≢ offsets) ⍴ 256 ∣ offsets , high , upper , ⌊ upper ÷ 256
    b"R" , n , (u8 ⍕ column).packed
Encode entries ←
    lengths ← {≢ ⊃ ⍵}¨ entries
    head ← Header [0] , +\ lengths
    x Append y ← ⊂ (⊃ x) , ⊃ y
    head , ⊃ Append/₂ entries
Read data ←
    (1 ↑ data) ≢ b"R" : ↯ "bad header"
    n ← (⊥ data[1]) + 256 × ⊥ data[2]
    at ← 3 + 4 × ⍳ n + 1
    offsets ← (⊥ data[at]) + 256 × (⊥ data[at + 1]) + 256 × (⊥ data[at + 2]) + 256 × ⊥ data[at + 3]
    table ← ⟨positions: offsets, origin: 3 + 4 × n + 1⟩
    ⟨stream: data, table: table⟩
v∷view Recover i ←
    state∷step Get j ←
        block ← v.stream Expand state.next
        ⟨next: block.next, words: (state.words , block.words)⟩
    table ← v.table
    initial ← ⟨next: table.origin + table.positions[i], words: b""⟩
    done ← initial Get/ ⍳ 3
    done.next ≠ table.origin + table.positions[i + 1] : ↯ "span"
    done.words
source Verify v∷view ←
    Match i ←
        p ← 288 × i
        source[p…p + 288] ≡ v Recover i
    ∧/ Match¨ ⌽ ⍳ (≢ v.table.positions) - 1
Store source∷u8[·] ←
    entries ← {source Record ⍵}¨ ⍳ ⌊ (≢ source) ÷ 288
    file ← Encode entries
    ¬ source Verify Read file : ↯ "changed"
    file
`

func TestRunFrames(t *testing.T) {
	env := installed(t)
	input := compactFrames + `
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
expected ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print expected ≡ Store raw
start ← 3 + 4 × 1 + ⌊ (≢ raw) ÷ 288
first ← Compact 96 ↑ raw
⎕ std.io.console.Print first ≡ (≢ first) ↑ start ↓ expected
decoded ← expected Expand start
⎕ std.io.console.Print decoded.words ≡ 96 ↑ raw
⎕ std.io.console.Print decoded.next = start + ≢ first
`
	src := env.write(t, input)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Store  indexed run blocks with reverse recovery", "Compact  bounded run encoder", "Expand  bounded run decoder")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	counts := []int{1, 2, 3, 7, 28, 29, 30, 32, 48, 96, 23, 11}
	for _, shift := range []int{0, 4, 5, 8, 11} {
		source, packed := []byte{}, []byte{}
		header := []byte{'R', 4, 0, 0, 0, 0, 0}
		for j := range counts {
			n := counts[(j+shift)%len(counts)]
			block := make([]byte, 96)
			for i := range block {
				block[i] = byte(255 - i*n/96)
			}
			source = append(source, block...)
			if n >= 29 {
				packed = append(packed, 0)
				packed = append(packed, block...)
			} else {
				packed = append(packed, byte(n))
				for i := 0; i < len(block); {
					k := i + 1
					for k < len(block) && block[k] == block[i] {
						k++
					}
					packed = append(packed, byte(k-i), block[i])
					i = k
				}
			}
			if (j+1)%3 == 0 {
				header = binary.LittleEndian.AppendUint32(header, uint32(len(packed)))
			}
		}
		var data strings.Builder
		for _, xs := range [][]byte{source, append(header, packed...)} {
			for _, x := range xs {
				fmt.Fprintf(&data, "%d ", x)
			}
			data.WriteByte('\n')
		}
		for _, exe := range exes {
			env.success(t, exe, data.String(), "true\ntrue\ntrue\ntrue")
		}
	}
	changed := strings.Replace(input, "⌽ ⍳ (≢ v.table.positions) - 1", "⍳ (≢ v.table.positions) - 1", 1)
	excludeText(t, env.compiler(t, "explain", env.write(t, changed), "--ir"), "Store  indexed run blocks")
	compareFaults(t, compactFrames+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print 2u8‿3u8‿4u8 Expand 0
`, 1, "outside axis")
}
