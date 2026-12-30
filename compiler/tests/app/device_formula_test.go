package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// A closed graph can reuse named calculations while preserving the original
// language input order, including a dyadic call that is used more than once.
func TestDeviceFormula(t *testing.T) {
	dir := t.TempDir()
	src := save(t, filepath.Join(dir, "main.hap"), `▦ Inc a∷i32 ⇐ a + 1i32
▦ Square a∷i32 ⇐ a × a
▦ a∷i32 Delta b∷i32 ⇐ a - b
▦ a∷i32 Compare b∷i32 ⇐
    rise ← Inc a
    gap ← rise Delta b
    gap × gap
▦ a∷u8[4] Paint b∷u8[4] ⇐ a ∨∵ b[2‿1‿0‿3]
▦ a∷u8[4] Film b∷u8[4] ⇐
    mix ← a Paint b
    std.graphics.shader.Invert mix
Diff ← Delta
⎕ Main _ ⇐
    a ← 1i32‿¯4i32‿8i32
    b ← 6i32‿1i32‿¯1i32
    c ← 1i32‿0i32‿2i32
    d ← 16i32‿16i32‿100i32
    d ≢ a Compare b : ⟨status: 1, diagnostic: "block"⟩
    d ≢ ▦(Square (Inc a) Delta b) : ⟨status: 2, diagnostic: "region"⟩
    ¯6i32‿¯6i32‿8i32 ≢ ▦(a Diff Inc b) : ⟨status: 3, diagnostic: "alias"⟩
    ¯10i32‿¯10i32‿18i32 ≢ ▦((a Delta b) + a Delta b) : ⟨status: 4, diagnostic: "reused"⟩
    ¯3i32‿¯4i32‿12i32 ≢ ▦((a Delta b) + Inc c) : ⟨status: 5, diagnostic: "three"⟩
    1i32‿1i32‿1i32 ≢ ▦((Inc a) Delta a) : ⟨status: 6, diagnostic: "same input"⟩
    pixels ← 2‿4 ⍴ 1u8‿2u8‿4u8‿64u8‿3u8‿5u8‿7u8‿32u8
    mask ← 0u8‿16u8‿0u8‿128u8
    expected ← 2‿4 ⍴ 251u8‿237u8‿254u8‿192u8‿248u8‿234u8‿252u8‿160u8
    expected ≢ mask Film pixels : ⟨status: 7, diagnostic: "pixel broadcast"⟩
    expected ≢ ▦(std.graphics.shader.Invert mask Paint pixels) : ⟨status: 8, diagnostic: "import"⟩
    ⟨status: 0⟩`)
	off := command{env: []string{"HAPANTA_GPU=off"}}
	off.execute(t, tool(t), "run", src, "--no-opt")
	hir := filepath.Join(dir, "Formula.hir")
	off.execute(t, tool(t), "pack", src, "-o", hir)
	if err := os.Remove(src); err != nil {
		t.Fatal(err)
	}
	plan := run(t, "explain", hir, "--allow-unsigned")
	requireText(t, plan, "fused 2 marked calls into one map", "fused 3 marked calls into one map")
	local := off.execute(t, tool(t), "run", hir, "--allow-unsigned", "--gpu-trace")
	if strings.Contains(plan, "host SIMD") && strings.Count(string(local.stderr), "CPU SIMD lanes=") != 8 {
		t.Fatalf("unfused CPU calls: %s", local.stderr)
	}
	probed := command{}.execute(t, tool(t), "run", hir, "--allow-unsigned", "--gpu-probe")
	if name := deviceName(plan); name != "" {
		trace := string(probed.stderr)
		for key, want := range map[string]int{"3 arity=2": 4, "3 arity=3": 1, "3 arity=1": 1, "2 arity=2": 2} {
			if n := strings.Count(trace, name+" executed lanes="+key+" "); n != want {
				t.Fatalf("want %d calls with %s, got %d\n%s", want, key, n, trace)
			}
		}
		if strings.Count(trace, " executed lanes=") != 8 {
			t.Fatalf("extra dispatches: %s", trace)
		}
	}

	t.Run("overflow", func(t *testing.T) {
		bad := source(t, `▦ a∷i32 Difference b∷i32 ← a - b
a ← 1i32‿2147483647i32
b ← 2i32‿¯1i32
value ← ▦(0i32 ⌊ a Difference b)`)
		requireText(t, run(t, "explain", bad), "fused 1 marked call into one map")
		for _, mode := range []string{"--no-opt", "--gpu-probe"} {
			requireText(t, reject(t, "run", bad, mode), "i32 overflow", "index 1")
		}
	})

	// In a region, indexing the array selects whole rows. Only the body
	// of a typed pixel equation may treat these as channel selectors.
	t.Run("rows", func(t *testing.T) {
		rows := source(t, `▦ Negative x∷u8[4] ← x ⊻∵ 255u8‿255u8‿255u8‿0u8
"Row selection is not channel selection" ⊨
    a ← 4‿4 ⍴ 1u8‿2u8‿3u8‿4u8‿5u8‿6u8‿7u8‿8u8‿9u8‿10u8‿11u8‿12u8‿13u8‿14u8‿15u8‿16u8
    expected ← Negative a[2‿1‿0‿3]
    expected ≡ ▦(Negative a[2‿1‿0‿3])`)
		excludeText(t, run(t, "explain", rows, "--tests"), "marked call into one map")
		requireText(t, run(t, "test", rows, "--gpu-probe"), "1 passed")
	})
}
