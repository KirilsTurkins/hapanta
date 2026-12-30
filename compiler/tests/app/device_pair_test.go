package app

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const pairedMaps = `▦ x∷f32 Combine y∷f32 ⇐ (x × y) + x - y
▦ x∷f32 Distance y∷f32 ⇐ (x - y) × (x - y)
▦ x∷u8 Tint y∷u8 ⇐ (x ∧∵ 15u8) + y ∧∵ 15u8
▦ x∷u32 Toggle y∷u32 ⇐ x ⊻∵ y
▦ a∷u8[4] Paint b∷u8[4] ⇐ a ∨∵ b[2‿1‿0‿3]
`

const pairedChecks = `
"Multiple inputs retain evaluation order, round once per operation and reuse common expressions" ⊨
    x ← 1f32‿2f32‿3f32
    y ← 4f32‿5f32‿6f32
    1f32‿7f32‿15f32 ≡ x Combine y
    6f32‿7f32‿8f32 ≡ 2f32 Combine y
    1f32‿5f32‿9f32 ≡ x Combine 3f32
    3f32‿3f32‿3f32 ≡ ▦(y - x)
    9f32‿9f32‿9f32 ≡ x Distance y
    x ≡ 1f32‿2f32‿3f32
    y ≡ 4f32‿5f32‿6f32

"A pair of independent byte masks proves a checked sum safe" ⊨
    x ← 255u8‿16u8‿1u8
    y ← 1u8‿33u8‿47u8
    16u8‿1u8‿16u8 ≡ x Tint y
    255u32‿12u32‿65280u32 ≡ 0u32‿5u32‿255u32 Toggle 255u32‿9u32‿65535u32

"A constant RGBA cell extends over a positional image frame" ⊨
    pixels ← 2‿4 ⍴ 1u8‿2u8‿4u8‿64u8‿3u8‿5u8‿7u8‿32u8
    mask ← 0u8‿16u8‿0u8‿128u8
    changed ← mask Paint pixels
    changed ≡ 2‿4 ⍴ 4u8‿18u8‿1u8‿192u8‿7u8‿21u8‿3u8‿160u8
`

func TestDevicePairs(t *testing.T) {
	src := source(t, pairedMaps+pairedChecks)
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	reference := cpu.execute(t, tool(t), "test", src, "--gpu-probe")
	requireText(t, string(reference.stdout), "3 passed")
	requireText(t, string(reference.stderr), "CPU fallback")
	plan := run(t, "explain", src, "--tests", "--ir")
	for _, opt := range bothModes {
		args := append([]string{"test", src, "--gpu-probe"}, opt...)
		res := command{}.execute(t, tool(t), args...)
		if string(res.stdout) != string(reference.stdout) {
			t.Fatalf("execution differs from CPU: %.1024s / %.1024s", res.stdout, reference.stdout)
		}
		if deviceName(plan) != "" {
			requireText(t, plan, "2 fused operations  dyad", "3 fused operations  dyad")
			trace := string(res.stderr)
			if strings.Count(trace, deviceName(plan)+" executed lanes=") != 8 || strings.Count(trace, "arity=2 status=0") != 8 {
				t.Fatalf("missing two-input execution: %.1600s", res.stderr)
			}
			t.Log(strings.TrimSpace(trace))
		}
	}
	bad := source(t, pairedMaps+"answer ← 1f32‿2f32 Combine 4f32‿5f32‿6f32\n")
	for _, env := range []command{cpu, {}} {
		env.failure = true
		result := env.execute(t, tool(t), "run", bad, "--gpu-probe")
		requireText(t, string(result.stderr), "frames do not agree")
		excludeText(t, string(result.stderr), " executed lanes=")
	}
	// A masked result does not justify ignoring an overflowing intermediate.
	unsafeSum := source(t, "▦ F x∷u8 ← (x + 1u8) ∧∵ 0u8\nanswer ← F 255u8\n")
	requireText(t, run(t, "explain", unsafeSum, "--ir"), "no proven map")
	requireText(t, reject(t, "run", unsafeSum), "overflow")
}

func TestDevicePairRelease(t *testing.T) {
	dir := t.TempDir()
	entry := save(t, filepath.Join(dir, "main.hap"), pairedMaps+`
⎕ Main env ⇐
    a ← 2f32‿5f32
    b ← 1f32‿2f32
    c ← a Combine b
    c ≢ 3f32‿13f32 : ⟨status: 1, diagnostic: "bad combine"⟩
    sq ← ▦((a - b) × (a - b))
    sq ≢ 1f32‿9f32 : ⟨status: 1, diagnostic: "bad square"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(dir, "Pairs.hir")
	run(t, "pack", entry, "--require", "argv", "-o", hir)
	if err := os.Remove(entry); err != nil {
		t.Fatal(err)
	}
	result := command{}.execute(t, tool(t), "run", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "--", "complete")
	requireText(t, string(result.stdout), "complete")
	if strings.Count(string(result.stderr), "arity=2") != 2 {
		t.Fatalf("missing marked dyad or expression in HIR: %s", result.stderr)
	}
}
