package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func TestRoundedMaps(t *testing.T) {
	// All four positions for the unit, shuffled labels, a lexical alias
	// and a width predicate. Include a same-spelling helper with different
	// semantics and a predicate which cannot be decided by the field types.
	plan := verifyCells(t, `
Combine values ←
    f32 ≡ ∷ values.offset : values.offset‿values.input ∑ 1f32‿values.slope
    values.input‿1f64 ∑ values.slope‿values.offset
Tweak data ←
    data.c ≡ 2f64 : 42f64
    1f64‿data.a ∑ data.c‿data.b
Fma data ← data.x‿2f32 ∑ data.y‿data.add
Fused ← Combine
a∷f32 Linear b∷f32 ← Fused ⟨slope:b,offset:¯1f32,input:a⟩
a∷f64 Other b∷f64 ← Combine ⟨input:a,slope:b,offset:4f64⟩
a∷f32 First b∷f32 ← 1f32‿a ∑ ¯1f32‿b
a∷f64 Second b∷f64 ← a‿4f64 ∑ b‿1f64
a∷f32 Named b∷f32 ← Fma ⟨x:a,y:b,add:4f32⟩
a∷f64 Guard b∷f64 ← Tweak ⟨a:a,b:b,c:a⟩
a∷f64 Rounded b∷f64 ← std.math.number.Fma ⟨add:4f64,x:a,y:b⟩
p ← 1f32 ÷ 8388608f32
x ← 1f32 + p
y ← 1f32 - p
⎕ std.io.console.Print (x Linear y) ≡ - p × p
⎕ std.io.console.Print (x First y) ≡ - p × p
⎕ std.io.console.Print (2f64 Other 3f64) ≡ 10f64
⎕ std.io.console.Print (2f64 Second 3f64) ≡ 10f64
⎕ std.io.console.Print (2f32 Named 3f32) ≡ 14f32
⎕ std.io.console.Print (2f64‿3f64 Guard 3f64‿3f64) ≡ 42f64‿12f64
⎕ std.io.console.Print (2f64 Rounded 3f64) ≡ 10f64
⎕ std.io.console.Print (std.math.number.Fma ⟨x:f32,y:1f32,add:f32⟩) ≡ f32
⎕ std.io.console.Print (std.math.number.Fma ⟨x:f64,y:f64,add:f64⟩) ≡ f64
⎕ std.io.console.Print (std.math.number.Fma ⟨x:2f64,y:3f64,add:4f64,spare:0⟩) ≡ 10f64
⎕ std.io.console.Print (std.math.number.Fma ⟨x:¯0f32,y:3f32,add:¯0f32⟩) ≡ ¯0f32
⎕ std.io.console.Print (std.math.number.Fma ⟨x:¯0f32,y:3f32,add:0f32⟩) ≡ 0f32
`, 12)
	excludeText(t, plan, "hp_fma")
	if strings.Contains(run(t, "host"), "FMA=1") {
		requireText(t, plan, "Linear → $map_", "Other → $map_", "First → $map_", "Second → $map_", "Rounded → $map_", "explicit FMA", "single-round multiply-add")
		excludeText(t, plan, "Named → $map_", "Guard → $map_")
	}
	compareFaults(t, `
Try i ←
    i ≡ "0" : std.math.number.Fma ⟨x:1f32,y:2f32,add:3f64⟩
    i ≡ "1" : std.math.number.Fma ⟨x:[1f64],y:[2f64],add:[3f64]⟩
    std.math.number.Fma ⟨x:1,y:2,add:3⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Try env.argv[0]
`, 3, "Fma requires three equal-width floats")
}

// A strand that mixes descriptions and values is invalid. A native map
// can only claim a result for a form when the equation itself can.
func TestRoundedMapForms(t *testing.T) {
	compareFaults(t, `
a∷f32 Pair b∷f32 ← a‿1f32 ∑ b‿a
Contraction d ← d.x‿1f32 ∑ d.y‿d.add
a∷f32 Triple b∷f32 ← Contraction ⟨x:a,y:b,add:4f32⟩
Try i ←
    i ≡ "0" : f32 Pair f32
    i ≡ "1" : f32 Triple f32
    (0 ↑ [1f32]) Pair (0 ↑ [1f32])
⎕ Main env ⇐
    ⎕ std.io.console.Print Try env.argv[0]
`, 3, "program.hap")
}

func TestRoundedObjects(t *testing.T) {
	if !strings.Contains(run(t, "host"), "FMA=1") {
		t.Skip("raw fused kernel requires a host with FMA")
	}
	for i, program := range []string{
		"a∷f32 AddResidual b∷f32 ⇐ std.math.number.Fma ⟨y:b,x:a,add:¯1f32⟩",
		"a∷f32 AddResidual b∷f32 ⇐ ¯1f32‿b ∑ 1f32‿a",
		"Line p ← p.x‿p.y ∑ p.z‿1f64\na∷f64 AddResidual b∷f64 ⇐ Line ⟨z:a,x:b,y:¯1f64⟩",
	} {
		path := source(t, program+"\n")
		_, obj := nativeOutputNames(filepath.Join(t.TempDir(), fmt.Sprintf("map%d", i)))
		requireText(t, run(t, "kernels", path, "--ir", "-o", obj), "hapanta_AddResidual", "explicit FMA")
	}
	for _, program := range []string{
		"a∷f32 Wrong b∷f32 ⇐ ¯1f32‿b ∑ 1f64‿a",
		"a∷f32 Wrong b∷f32 ⇐ ¯1f32‿b ∑ 2f32‿a",
		"a∷f32 Wrong b∷f32 ⇐ a‿b ∑ a‿b",
		"a∷f32 Wrong b∷f32 ⇐ a‿b‿a ∑ a‿b‿1f32",
		"a∷f32 Wrong b∷f32 ⇐ std.math.number.Fma ⟨x:a,y:b,missing:1f32⟩",
		"Line t ← t.a‿t.b ∑ t.z‿1f32\na∷f32 Wrong b∷f32 ⇐ Line ⟨a:a,b:b,c:a⟩",
	} {
		path := source(t, program+"\n")
		_, obj := nativeOutputNames(filepath.Join(t.TempDir(), "wrong"))
		requireText(t, reject(t, "kernels", path, "-o", obj), "cannot export")
	}
}
