package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Check every lane independently. Returning the flag arrays makes
// canonical values, matrix shape and the order of the tail observable.
func testByteFilters(t *testing.T) {
	const program = `DigitMask x ← (x ≥ 48u8) ∧ x < 58u8
CaseMask x ← x ∊ b"Aa"
Punctuation x ← x ∊ b"-/x:"
HighMask x ← (x = 128u8) ∨ (x = 139u8) ∨ x = 255u8
Mixture x ← (x ∊ b"Xx:") ∨ (x = 255u8) ∨ ((x ≥ 117u8) ∧ x ≤ 161u8)
Complement x ← ¬ ((x = 11u8) ∨ (x ∊ b"-/x:") ∨ x > 191u8)
Zeroes x ← (x = 7u8) ∧ 7u8 ≠ x
Ones x ← (x < 7u8) ∨ 7u8 ≤ x
Wrapped x ← (x < 11u8) ∨ 244u8 ≤ x
left Distinct right ← (left < 7u8) ∨ right > 229u8
Evaluate line ←
    x ← 1 ↓ (std.bytes.Unhex line).bytes
    [DigitMask x ⋄ CaseMask x ⋄ Punctuation x ⋄ HighMask x ⋄ Mixture x ⋄ Complement x ⋄ Zeroes x ⋄ Ones x ⋄ Wrapped x ⋄ x Distinct (⌽ x)]
`
	var cases, want []string
	add := func(data []byte) {
		cases = append(cases, "54"+hex.EncodeToString(data))
		var flags []bool
		for _, keep := range []func(byte) bool{
			func(x byte) bool { return '0' <= x && x <= '9' },
			func(x byte) bool { return x == 'A' || x == 'a' },
			func(x byte) bool { return strings.IndexByte("-/x:", x) >= 0 },
			func(x byte) bool { return x == 128 || x == 139 || x == 255 },
			func(x byte) bool { return strings.IndexByte("Xx:", x) >= 0 || x == 255 || x >= 117 && x <= 161 },
			func(x byte) bool { return x != 11 && strings.IndexByte("-/x:", x) < 0 && x <= 191 },
			func(x byte) bool { return false },
			func(x byte) bool { return true },
			func(x byte) bool { return x < 11 || x >= 244 },
		} {
			for _, x := range data {
				flags = append(flags, keep(x))
			}
		}
		for i, x := range data {
			flags = append(flags, x < 7 || data[len(data)-1-i] > 229)
		}
		want = append(want, fmt.Sprintf("[10,%d] %v", len(data), flags))
	}
	for n := 0; n <= 99; n++ {
		block := make([]byte, n)
		for i := range block {
			block[i] = byte(17*n + 131*i)
		}
		add(block)
	}
	for c := range 256 {
		add([]byte{byte(c)})
		block := make([]byte, 67)
		for i := range block {
			block[i] = byte(43*i + c)
		}
		add(block)
	}
	plan := checkLineModes(t, tool(t), program, cases, want, cpuModes)
	for _, name := range []string{"DigitMask", "CaseMask", "Punctuation", "HighMask", "Mixture", "Complement", "Zeroes", "Ones", "Wrapped"} {
		requireText(t, plan, name+"  fused byte classes=1")
	}
	excludeText(t, plan, "Distinct  fused byte classes=")
	requireText(t, plan, "byte bitmap  dense byte flags")
	t.Logf("verified %d blocks of flags in %d modes", len(cases), len(cpuModes))

	src := source(t, `Typed x∷u8 ← (x ∊ b"-/x:") ∨ (x = 255u8) ∨ x > 192u8
Mask x ← (x = 8u8) ∨ x = 11u8
Threshold x ←
    x < 42u8 : 10
    11
Project x ←
    p ← x < 13u8
    q ← p ∨ x = 96u8
    [p ⋄ q]
⎕ std.io.console.Print Threshold 13u8
⎕ std.io.console.Print Threshold 48u8
⎕ std.io.console.Print Typed 0u8
⎕ std.io.console.Print Typed 120u8
⎕ std.io.console.Print Typed 255u8
⎕ std.io.console.Print Mask 2‿2 ⍴ 8u8‿10u8‿11u8‿9u8
⎕ std.io.console.Print Mask (8u8‿11u8‿15u8)@[byte]
⎕ std.io.console.Print flag[3] ≡ ∷ Mask u8[3]
⎕ std.io.console.Print Project 12u8‿96u8‿16u8
`)
	check := run(t, "explain", src, "--ir")
	requireText(t, check, "Threshold  direct comparison branches=1")
	excludeText(t, check, "Project  fused byte classes=")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", src}, mode...)...), []string{
			"10", "11", "false", "true", "true", "[2,2] [true false true false]", "[byte:3] [true true false]", "true", "[2,3] [true false false true true false]",
		})
	}
}
