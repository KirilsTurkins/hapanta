package app

import (
	"bytes"
	"encoding/hex"
	"fmt"
	"strconv"
	"strings"
	"testing"
)

// Include every possible final overlap. A repeated last vector must
// not change parity, duplicate a count or invent an earlier match.
func testByteReductions(t *testing.T) {
	const rules = `Render ⟨absent: marker⟩ ← "x"
Render ⟨found: k⟩ ← ⍕ k
Equal x ← ≢ ⍸ x = 127u8
Different x ← ≢ u32 ⍸ 127u8 ≠ x
Above x ← ≢ ⍸ 127u8 < x
Lower x ← ≢ ⍸ x ≤ 127u8
Mixed x ← ≢ ⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8
Low x ← ≢ ⍸ (x ∧∵ 15u8) = 15u8
High x ← ≢ ⍸ 128u8 ≤ x
Hits x ← ∨/ x = 127u8
Full x ← ∧/ x ≠ 127u8
Every x ← ∧/ x = 127u8
Odd x ← ⊻/ x < 128u8
First x ← (x = 127u8) ⍳ true
Other x ← (x = 127u8) ⍳ false
Smaller x ← (127u8 > x) ⍳ true
Flags x ← (x ≥ 127u8) ⍳ false
BitOdd x ←
    0 = ≢ x : false
    Odd x
`
	const program = rules + `Evaluate line ←
    x ← 1 ↓ (std.bytes.Unhex line).bytes
    a ← (⍕ Equal x) , "/" , (⍕ Different x) , "/" , (⍕ Above x) , "/" , ⍕ Lower x
    b ← (⍕ Mixed x) , "/" , (⍕ Low x) , "/" , ⍕ High x
    c ← (⍕ Hits x) , "/" , (⍕ Full x) , "/" , (⍕ Every x) , "/" , ⍕ BitOdd x
    d ← (Render First x) , "/" , (Render Other x) , "/" , (Render Smaller x) , "/" , Render Flags x
    a , "/" , b , "/" , c , "/" , d
`
	var inputs, want []string
	add := func(data []byte) {
		inputs = append(inputs, "ac"+hex.EncodeToString(data))
		equal, above, mixed, low := 0, 0, 0, 0
		first, other, smaller := "x", "x", "x"
		for i, b := range data {
			if b == 127 {
				equal++
				if first == "x" {
					first = strconv.Itoa(i)
				}
			} else if other == "x" {
				other = strconv.Itoa(i)
			}
			if b < 127 && smaller == "x" {
				smaller = strconv.Itoa(i)
			}
			if b > 127 {
				above++
			}
			if strings.IndexByte("-/x:!", b) >= 0 || b > 192 {
				mixed++
			}
			if b&15 == 15 {
				low++
			}
		}
		n := len(data)
		want = append(want, fmt.Sprintf("%d/%d/%d/%d/%d/%d/%d/%t/%t/%t/%t/%s/%s/%s/%s",
			equal, n-equal, above, n-above, mixed, low, above, equal != 0, equal == 0, n == equal, (n-above)%2 != 0,
			first, other, smaller, smaller))
	}
	for n := 0; n < 131; n++ {
		data := bytes.Repeat([]byte{127}, n)
		add(data)
		if n > 0 {
			data[n-1] = 126
			add(data)
			data = bytes.Repeat([]byte{255}, n)
			data[n-1] = 127
			add(data)
		}
	}
	for _, n := range []int{255, 256, 257, 511, 512, 513, 4095, 4096, 4097, 32768, 65535, 65536, 65537} {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(131*i + 17*n)
		}
		add(data)
		data = bytes.Repeat([]byte{192}, n)
		data[n-1] = 127
		add(data)
	}
	for i := range 129 {
		data := bytes.Repeat([]byte{250}, 129)
		data[i] = 127
		add(data)
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Hits", "Full", "Every", "First", "Other", "Flags", "Smaller"} {
		requireText(t, plan, name+"  whole-span byte reductions=")
	}
	if strings.Contains(plan, "  byte count  ") {
		for _, name := range []string{"Equal", "Different", "Above", "Lower", "Low", "High", "Odd"} {
			requireText(t, plan, name+"  whole-span byte reductions=")
		}
	}
	t.Logf("verified %d reductions and searches in %d modes", len(inputs)*15, len(cpuModes))
	// An unrelated operation between the comparison and its consumer
	// retains the original point at which the input has to be checked.
	const adjacent = `Close x ← ∨/ (x = 44u8) ∨ x = 58u8
Where x ← u32 ⍸ (x = 44u8) ∨ x = 58u8
Consume x ←
    hits ← (x = 44u8) ∨ x = 58u8
    n ← ≢ x
    ⟨hit: ∨/ hits, size: n⟩
Pass x ←
    keep ← (x ≥ 48u8) ∧ x ≤ 57u8
    x[keep]
`
	stages := verifyCellModes(t, adjacent+`⎕ std.io.console.Print Close b"a:b"
⎕ std.io.console.Print ¬ Close b""
⎕ std.io.console.Print (Where b"a:b,c") ≡ 1u32‿3u32
⎕ std.io.console.Print (Consume b"a:b,c") ≡ ⟨hit: true, size: 5⟩
⎕ std.io.console.Print (Consume b"") ≡ ⟨hit: false, size: 0⟩
⎕ std.io.console.Print (Pass b"2a34z5") ≡ b"2345"
⎕ std.io.console.Print Close (b"a:b"@[byte])
⎕ std.io.console.Print (Where b"0123456789012345678901234567890,:") ≡ 31u32‿32u32
⎕ std.io.console.Print Close 44u8‿58u8
`, 9, cpuModes)
	for _, name := range []string{"Close", "Where", "Pass"} {
		requireText(t, stages, name+"  fused byte classes=1")
		excludeText(t, stages, name+"  separate byte stream checks=")
	}
	requireText(t, stages, "Consume  separate byte stream checks=1")
	compareFaults(t, rules+adjacent+`Check key ←
    key ≡ "0" : Odd b""
    key ≡ "1" : Above "x"
    key ≡ "2" : Other 42
    key ≡ "3" : Close 58u8
    Mixed 37
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Check env.argv[0]
`, 5, "program.hap")
}
