package app

import (
	"fmt"
	"strings"
	"testing"
)

// The leading guard needs indexing, which has no floating map instruction.
// The ordinary path can legitimately return the exact replay marker.
func TestGuardReplay(t *testing.T) {
	var script strings.Builder
	script.WriteString(`Cold x ← (x‿(- x))[1]
x Other y ← (x‿y)[0]
`)
	for _, w := range []uint{32, 64} {
		marker := uint64(0x7fc00000)
		if w == 64 {
			marker = 0x7ff8000000000000
		}
		fmt.Fprintf(&script, `Rare%[1]d f%[1]d ⊨ f%[1]d
Rare%[1]d x∷f%[1]d ←
    (∣ x) > 4f%[1]d : Cold x
    x = 3f%[1]d : 42f%[1]d
    x
f%[1]d Choose%[1]d f%[1]d ⊨ f%[1]d
x∷f%[1]d Choose%[1]d y∷f%[1]d ←
    x > y : x Other y
    y
"leading guard %[1]d" ⊨
    marker ← f%[1]d ⊥ ⊤ %[2]du%[1]d
    data ← 5f%[1]d‿3f%[1]d‿marker‿¯7f%[1]d‿4f%[1]d‿¯0f%[1]d
    expected ← ¯5f%[1]d‿42f%[1]d‿marker‿7f%[1]d‿4f%[1]d‿¯0f%[1]d
    (Rare%[1]d 7f%[1]d) ≡ ¯7f%[1]d
    (Rare%[1]d f%[1]d[items:9]) ≡ f%[1]d[items:9]
    (Rare%[1]d 0 ↑ data) ≡ 0 ↑ data
    (u%[1]d ⊥ ⊤ Rare%[1]d data) ≡ u%[1]d ⊥ ⊤ expected
    a ← 33‿67 ⍴ 737‿737‿737 ▽ 3f%[1]d‿9f%[1]d‿2f%[1]d
    b ← 33‿67 ⍴ 737‿737‿737 ▽ 2f%[1]d‿10f%[1]d‿1f%[1]d
    (a Choose%[1]d b) ≡ 33‿67 ⍴ 737‿737‿737 ▽ 3f%[1]d‿10f%[1]d‿2f%[1]d
    (Rare%[1]d a) ≡ 33‿67 ⍴ 737‿737‿737 ▽ 42f%[1]d‿¯9f%[1]d‿2f%[1]d
`, w, marker)
	}
	// Identical vector instructions can have different call contracts.
	// An encoded result, a replay marker and an ordinary value must retain
	// their individual interpretation through kernel deduplication.
	script.WriteString(`Plain x∷f32 ← x
Recode x∷f32 ← f32 ⊥ ⊤ u32 ⊥ ⊤ x
ReturnNaN x∷f32 ←
    x > 0f32 : f32 ⊥ ⊤ 2143289344u32
    f32 ⊥ ⊤ u32 ⊥ ⊤ x
ReturnCold f32 ⊨ f32
ReturnCold x∷f32 ←
    x > 0f32 : Cold x
    f32 ⊥ ⊤ u32 ⊥ ⊤ x
"Distinct map entry contracts" ⊨
    x ← ¯1f32‿1f32
    (Recode x) ≡ Plain x
    (u32 ⊥ ⊤ ReturnNaN x) ≡ 3212836864u32‿2143289344u32
    (ReturnCold x) ≡ ¯1f32‿¯1f32
`)
	env := installed(t)
	path := env.write(t, script.String())
	plan := run(t, "explain", path, "--tests", "--ir")
	requireText(t, plan, "hp_guarded_map", "ordered guard replay")
	for _, mode := range cpuModes {
		env.test(t, path, 3, mode...)
	}
	compareFaults(t, `
Exceptional f64 ⊨ f64
Exceptional x∷f64 ←
    x < 0f64 : (x‿x)[4]
    x
Cold x ← "wrong"
Mismatch f32 ⊨ f32
Mismatch x∷f32 ←
    x < 0f32 : Cold x
    x
Try index ←
    index ≡ "0" : Exceptional 0f64‿1f64‿¯1f64‿¯2f64
    index ≡ "1" : Exceptional ¯1f64
    Mismatch 2f32‿1f32‿0f32‿¯1f32‿¯2f32
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 3, "")
}
