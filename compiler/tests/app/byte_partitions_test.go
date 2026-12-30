package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Use separate high and low bytes of each position to check every
// returned index, including repeated payloads and an overlapping tail.
func testBytePartitions(t *testing.T) {
	const groups = `Two x ←
    a ← u32 ⍸ x = 0u8
    b ← u32 ⍸ 255u8 = x
    ⟨a: a, b: b⟩
Three x ←
    a ← u32 ⍸ x = 0u8
    5000 < ≢ a : ⟨a: a⟩
    b ← u32 ⍸ 255u8 = x
    c ← ⍸ x = 128u8
    ⟨a: a, b: b, c: c⟩
Four x ←
    a ← u32 ⍸ x = 0u8
    b ← u32 ⍸ x = 255u8
    c ← ⍸ 128u8 = x
    d ← ⍸ x = 1u8
    ⟨a: a, b: b, c: c, d: d⟩
`
	const program = groups + `indices Mark pair ←
    (std.bytes.Hex pair.lo[indices]) , ":" , std.bytes.Hex pair.hi[indices]
Evaluate line ←
    pieces ← ":" std.text.Split line
    x ← 1 ↓ (std.bytes.Unhex pieces[0]).bytes
    pair ← ⟨lo: 1 ↓ (std.bytes.Unhex pieces[1]).bytes, hi: 1 ↓ (std.bytes.Unhex pieces[2]).bytes⟩
    two ← Two x
    three ← Three x
    four ← Four x
    two.a ≢ three.a : ↯ "pair"
    two.b ≢ three.b : ↯ "reverse"
    three.a ≢ four.a : ↯ "first"
    three.b ≢ four.b : ↯ "second"
    three.c ≢ four.c : ↯ "third"
    (four.a Mark pair) , "/" , (four.b Mark pair) , "/" , (four.c Mark pair) , "/" , four.d Mark pair
`
	var cases, want []string
	add := func(values []byte) {
		lo, hi := make([]byte, len(values)), make([]byte, len(values))
		for i := range values {
			lo[i], hi[i] = byte(i), byte(i>>8)
		}
		cases = append(cases, fmt.Sprintf("c0%x:c1%x:c2%x", values, lo, hi))
		var groups []string
		for _, marker := range []byte{0, 255, 128, 1} {
			var l, h []byte
			for i, x := range values {
				if x == marker {
					l = append(l, lo[i])
					h = append(h, hi[i])
				}
			}
			groups = append(groups, hex.EncodeToString(l)+":"+hex.EncodeToString(h))
		}
		want = append(want, strings.Join(groups, "/"))
	}
	for n := 0; n <= 99; n++ {
		v := make([]byte, n)
		for i := range v {
			v[i] = []byte{0, 255, 128, 1, 7, 128, 3}[(i+5*n)%7]
		}
		add(v)
	}
	for _, n := range []int{127, 128, 129, 255, 256, 257, 511, 512, 513, 1023, 1024, 1025, 1039, 1040, 1055, 1056, 1057, 2047, 2048, 2049, 4097} {
		for _, mode := range []int{0, 1, 2, 3} {
			v := make([]byte, n)
			for i := range v {
				switch mode {
				case 0:
					v[i] = byte(i*191 + 17*n)
				case 1:
					v[i] = 255
				case 2:
					v[i] = 7
				case 3:
					v[i] = []byte{0, 1, 255, 128, 1}[i%5]
				}
			}
			add(v)
		}
	}
	plan := checkLineModes(t, tool(t), program, cases, want, cpuModes)
	for i, name := range []string{"Two", "Three", "Four"} {
		requireText(t, plan, fmt.Sprintf("%s  shared byte searches=%d", name, i+2))
	}
	t.Logf("verified %d buffers in %d modes", len(cases), len(cpuModes))

	plan = verifyCells(t, groups+`x Different y ←
    a ← u32 ⍸ x = 1u8
    b ← u32 ⍸ y = 2u8
    ⟨a: a, b: b⟩
Branch r ←
    x ← r.data
    r.first : u32 ⍸ x = 1u8
    u32 ⍸ x = 2u8
Narrow x ←
    a ← u32 ⍸ x = 0u8
    b ← u8 ⍸ x = 2u8
    ⟨a: a, b: b⟩
⎕ Separate x ←
    a ← u32 ⍸ x = 0u8
    _ ← ⎕ std.io.console.Print 1u32 ≡ a[0]
    u32 ⍸ x = 2u8
⎕ n After x ←
    a ← u32 ⍸ x = 0u8
    b ← u32 ⍸ x = 2u8
    _ ← ⎕ std.io.console.Print 1u32 ≡ a[0]
    big ← 1 + n
    ⟨b: b, big: big⟩
⎕ Check x ←
    b ← ⎕ Separate x
    c ← ⎕ 1152921504606846975 After x
    ⎕ std.io.console.Print c ≡ ⟨b: b, big: 1152921504606846976⟩
⎕ std.io.console.Print (1u8‿2u8 Different 2u8‿7u8) ≡ ⟨a: [0u32], b: [0u32]⟩
⎕ std.io.console.Print (Branch ⟨first: true, data: 2u8‿1u8⟩) ≡ [1u32]
⎕ std.io.console.Print (Branch ⟨first: false, data: 2u8‿1u8⟩) ≡ [0u32]
⎕ std.io.console.Print (Narrow 0u8‿2u8) ≡ ⟨a: [0u32], b: [1u8]⟩
⎕ std.io.console.Print (Four 0u8‿255u8‿128u8‿1u8) ≡ ⟨a: [0u32], b: [1u32], c: [2], d: [3]⟩
⎕ std.io.console.Print 35000 ≡ ≢ (Three [35000] ▽ [0u8]).a
⎕ std.io.console.Print 65537 ≡ ≢ (Two [65537] ▽ [255u8]).b
⎕ Check 2u8‿0u8‿2u8
`, 10)
	requireText(t, plan, "After  shared byte searches=2", "After  request continuations=1", "Separate  request continuations=1")
	for _, name := range []string{"Different", "Branch", "Narrow", "Separate"} {
		excludeText(t, plan, name+"  shared byte searches=")
	}
	compareFaults(t, `Bad x ←
    a ← u32 ⍸ x = 0u8
    b ← u8 ⍸ x = 2u8
    ⟨a: a, b: b⟩
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print env.argv[0]
    ⎕ std.io.console.Print Bad [257] ▽ [2u8]
`, 1, "program.hap")
}
