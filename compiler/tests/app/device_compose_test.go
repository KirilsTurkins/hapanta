package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Qualify an equation, a placement region, imports from std.graphics,
// an alias, a three-call chain and the validated library shader program.
func TestDeviceComposition(t *testing.T) {
	root := t.TempDir()
	src := save(t, filepath.Join(root, "main.hap"), `▦ Swap x∷u8[4] ⇐ x[2‿1‿0‿3]
▦ Negative x∷u8[4] ⇐ x ⊻∵ 255u8‿255u8‿255u8‿0u8
▦ Film x∷u8[4] ⇐ Negative Swap x
▦ Increment x∷i32 ⇐ x + 1i32
▦ Double x∷i32 ⇐ 2i32 × x
▦ One x∷i32 ⇐ Increment Double x
Alias ← Swap
⎕ Main _ ⇐
    a ← 2‿4 ⍴ 10u8‿25u8‿70u8‿139u8‿255u8‿254u8‿253u8‿252u8
    b ← 2‿4 ⍴ 185u8‿230u8‿245u8‿139u8‿2u8‿1u8‿0u8‿252u8
    x ← ¯3i32‿0i32‿9i32
    y ← ¯5i32‿1i32‿19i32
    b ≢ Film a : ⟨status: 1, diagnostic: "film"⟩
    b ≢ ▦(Negative Swap a) : ⟨status: 2, diagnostic: "region"⟩
    b ≢ ▦(std.graphics.shader.Invert std.graphics.shader.SwapRB a) : ⟨status: 3, diagnostic: "library"⟩
    y ≢ One x : ⟨status: 4, diagnostic: "typed"⟩
    y ≢ ▦(Increment Double x) : ⟨status: 5, diagnostic: "typed region"⟩
    c ← 2‿4 ⍴ 245u8‿230u8‿185u8‿139u8‿0u8‿1u8‿2u8‿252u8
    c ≢ ▦(Alias Negative Swap a) : ⟨status: 6, diagnostic: "three calls"⟩
    image ← ⟨width: 2, height: 1, rgba: (, a)⟩
    program ← (std.graphics.shader.Compile "bgra invert").shader
    shaded ← (program std.graphics.shader.Apply ⟨image: image⟩).image
    (, b) ≢ shaded.rgba : ⟨status: 7, diagnostic: "shader program"⟩
    ⟨status: 0⟩`)
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	cpu.execute(t, tool(t), "run", src, "--no-opt")
	hir := filepath.Join(root, "Pixels.hir")
	cpu.execute(t, tool(t), "pack", src, "-o", hir)
	if err := os.Remove(src); err != nil {
		t.Fatal(err)
	}
	plan := run(t, "explain", hir, "--allow-unsigned")
	requireText(t, plan, "fused 2 unary calls into one map", "fused 3 unary calls into one map", "channels 3 to 1 steps")
	local := cpu.execute(t, tool(t), "run", hir, "--allow-unsigned", "--gpu-trace")
	if strings.Contains(plan, "host SIMD") && strings.Count(string(local.stderr), "CPU SIMD lanes=") != 7 {
		t.Fatalf("unfused CPU calls: %s", local.stderr)
	}
	probe := command{}.execute(t, tool(t), "run", hir, "--allow-unsigned", "--gpu-probe")
	if name := deviceName(plan); name != "" {
		trace := string(probe.stderr)
		if strings.Count(trace, name+" executed lanes=2 arity=1") != 5 || strings.Count(trace, name+" executed lanes=3 arity=1") != 2 ||
			strings.Count(trace, " executed lanes=") != 7 {
			t.Fatalf("expected one submission per chain: %s", trace)
		}
	}

	t.Run("overload", func(t *testing.T) {
		src := source(t, `▦ Raise x∷i32 ← x + 1i32
▦ Raise x∷u8 ← x ⊻∵ 1u8
▦ Twice x∷i32 ← 2i32 × x
⎕ Main _ ⇐
    a ← ¯3i32‿0i32‿9i32
    ¯5i32‿1i32‿19i32 ≢ ▦(Raise Twice a) : ⟨status: 1, diagnostic: "overloads"⟩
    ⟨status: 0⟩`)
		excludeText(t, run(t, "explain", src), "unary calls into one map")
		run(t, "run", src, "--gpu-probe")
	})
	t.Run("overflow", func(t *testing.T) {
		src := source(t, `▦ Raise x∷i32 ← x + 1i32
▦ Lower x∷i32 ← 0i32 ⌊ x
x ← 1i32‿2147483647i32
value ← ▦(Lower Raise x)`)
		requireText(t, run(t, "explain", src), "fused 2 unary calls into one map")
		for _, mode := range []string{"--no-opt", "--gpu-probe"} {
			requireText(t, reject(t, "run", src, mode), "i32 overflow", "index 1")
		}
	})
	t.Run("shape", func(t *testing.T) {
		src := source(t, `▦ Pair x∷u8[2] ← x ⊻∵ 15u8
▦ Flip x∷u8 ← x ⊻∵ 1u8
⎕ Main env ⇐
    ⟨bytes: data⟩ ↞ ⎕ env.stdin std.io.ReadAll 16
    result ← ▦(Pair Flip data)
    ⟨status: 0⟩`)
		excludeText(t, run(t, "explain", src, "--grant", "stdin"), "unary calls into one map")
		for _, mode := range []string{"--no-opt", "--gpu-probe"} {
			out := command{failure: true, stdin: []byte("abc")}.execute(t, tool(t), "run", src, "--grant", "stdin", mode)
			requireText(t, string(out.stderr), "axis positional has lengths 2 and 3")
		}
	})
}
