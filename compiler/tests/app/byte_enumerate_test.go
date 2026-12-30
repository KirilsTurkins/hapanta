package app

import (
	"bytes"
	"encoding/hex"
	"strings"
	"testing"
)

// Use independent ordinal bytes to observe the entire result of
// both position formats. Every eight-lane shuffle is exercised at
// each of the four possible offsets, with and without a short tail.
func testByteEnumeration(t *testing.T) {
	const rules = `Plain x ← ⍸ x = 33u8
Typed x ← u32 ⍸ 33u8 = x
Inverse x ← u32 ⍸ x ≠ 33u8
Mixed x ← ⍸ (x ∊ b"-/x:") ∨ (x > 192u8) ∨ x = 33u8
Masked x ← u32 ⍸ (x ∧∵ 15u8) = 1u8
`
	const program = rules + `ids Mark pair ←
    (std.bytes.Hex pair.lo[ids]) , ":" , std.bytes.Hex pair.hi[ids]
Evaluate line ←
    parts ← ":" std.text.Split line
    x ← 1 ↓ (std.bytes.Unhex parts[0]).bytes
    pair ← ⟨lo: 1 ↓ (std.bytes.Unhex parts[1]).bytes, hi: 1 ↓ (std.bytes.Unhex parts[2]).bytes⟩
    a ← (Plain x) Mark pair
    b ← (Typed x) Mark pair
    c ← (Inverse x) Mark pair
    d ← (Mixed x) Mark pair
    e ← (Masked x) Mark pair
    a , "/" , b , "/" , c , "/" , d , "/" , e
`
	var inputs, want []string
	add := func(data []byte) {
		lo := make([]byte, len(data))
		hi := make([]byte, len(data))
		for i := range data {
			lo[i] = byte(i)
			hi[i] = byte(i >> 8)
		}
		inputs = append(inputs, "95"+hex.EncodeToString(data)+":95"+hex.EncodeToString(lo)+":95"+hex.EncodeToString(hi))
		var result []string
		for _, test := range []func(byte) bool{
			func(x byte) bool { return x == 33 },
			func(x byte) bool { return x == 33 },
			func(x byte) bool { return x != 33 },
			func(x byte) bool { return strings.IndexByte("-/x:!", x) >= 0 || x > 192 },
			func(x byte) bool { return x&15 == 1 },
		} {
			var low, high []byte
			for i, b := range data {
				if test(b) {
					low = append(low, lo[i])
					high = append(high, hi[i])
				}
			}
			result = append(result, hex.EncodeToString(low)+":"+hex.EncodeToString(high))
		}
		want = append(want, strings.Join(result, "/"))
	}
	for mask := range 256 {
		data := bytes.Repeat([]byte{33}, 128+mask%32)
		for group := range 4 {
			for j := range 8 {
				if mask&(1<<j) == 0 {
					data[group*32+group*8+j] = 0
				}
			}
		}
		add(data)
	}
	for n := range 133 {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(i*191 + 13*n)
		}
		add(data)
		add(bytes.Repeat([]byte{33}, n))
	}
	for _, n := range []int{255, 256, 257, 511, 512, 513, 4097} {
		data := make([]byte, n)
		for i := range data {
			data[i] = []byte("xx1!y\xff!ab-!")[i%11]
		}
		add(data)
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	if strings.Contains(plan, "  byte positions  AVX2") {
		for _, name := range []string{"Plain", "Typed", "Inverse", "Mixed", "Masked"} {
			requireText(t, plan, name+"  whole-span byte positions=1")
		}
	}
	t.Logf("verified %d buffers in %d modes", len(inputs), len(cpuModes))

	// Exceed the compact arena by one or more output slots. A decline
	// must restore the cursor before retry and preserve the reply.
	verifyCells(t, rules+`Check n ←
    x ← [n] ▽ [33u8]
    a ← Plain x
    b ← Typed x
    (n = ≢ a) ∧ (n = ≢ b) ∧ ((n - 1) = a[¯1]) ∧ (n - 1) = ⊥ b[¯1]
⎕ std.io.console.Print Check 32760
⎕ std.io.console.Print Check 32768
⎕ std.io.console.Print Check 65536
⎕ std.io.console.Print Check 65537
`, 4)
}
