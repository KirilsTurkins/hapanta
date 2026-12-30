package app

import (
	"bytes"
	"encoding/json"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func deviceName(plan string) string {
	if strings.Contains(plan, "NVIDIA sm_75 SASS") {
		return "NVIDIA sm_75"
	}
	if strings.Contains(plan, "Intel Xe-LP EU ISA") {
		return "Intel Xe-LP"
	}
	return ""
}

// GPU placement remains visible in source tools. Debugging keeps CPU
// checkpoints at the original names and expressions, including a region.
func TestDeviceTooling(t *testing.T) {
	dir := t.TempDir()
	src := save(t, filepath.Join(dir, "main.hap"), `⍝ Scale a vector.
▦ Twice x∷i32 ⇐ x + x
Offset x ← ▦(Twice x)
⎕ Main _ ⇐
    a ← Offset 7i32‿12i32
    a ≢ 14i32‿24i32 : ⟨status: 1, diagnostic: "wrong result"⟩
    ⟨status: 0⟩
`)
	view := readReport(t, run(t, "inspect", src))
	if len(view.Diagnostics) != 0 {
		t.Fatal(view.Diagnostics)
	}
	twice := view.symbol(t, 1, "Twice")
	if twice.UTF16Column != 2 || twice.Signature != "▦ Twice x ∷ i32" || twice.Documentation != "Scale a vector." {
		t.Fatalf("placement obscured the definition: %+v", twice)
	}
	if len(view.Calls) != 2 || view.Calls[0].Line != 2 || view.Calls[0].UTF16Column != 13 ||
		view.Calls[0].Valence != 1 || view.Calls[0].Callee != twice.Binding {
		t.Fatalf("missing call inside the region: %+v", view.Calls)
	}
	exe, sites := filepath.Join(dir, "debug.exe"), filepath.Join(dir, "debug.json")
	run(t, "build", src, "--debug", "--debug-map", sites, "-o", exe)
	checkDeviceModules(t, exe, "", nil)
	command{}.execute(t, exe)
	var points []checkpoint
	if err := json.Unmarshal(read(t, sites), &points); err != nil {
		t.Fatal(err)
	}
	if len(points) < 2 || points[0].Name != "Twice" || !points[0].Entry || points[0].DeclarationColumn != 3 ||
		points[0].Line != 2 || points[0].Column != 17 || points[0].EndColumn != 22 ||
		points[1].Name != "Offset" || !points[1].Entry || points[1].Line != 3 || points[1].Column != 12 || points[1].EndColumn != 22 {
		t.Fatalf("invalid marked source locations: %+v", points)
	}
}

const deviceVerbs = `▦ Flip pixel∷u8[4] ⇐ pixel ⊻∵ 255u8‿255u8‿255u8‿0u8
Swap pixel∷u8[4] ⇐ pixel[2‿1‿0‿3]
▦ Negative plane∷u8[row:h,col:w] ⇐ 255u8 - plane
▦ Adjust x∷f32 ⇐ 0.25f32 + 2f32 × x
▦ Square x∷f32 ⇐ x × x
▦ Mask x∷u32 ⇐ x ∧∵ 255u32
▦ Total x ⇐ +/ x
`

func TestDeviceCompilation(t *testing.T) {
	root := t.TempDir()
	save(t, filepath.Join(root, "filters.hap"), deviceVerbs)
	tests := save(t, filepath.Join(root, "main.hap"), `
"Positional frames, passing a marked verb and calling an ordinary helper in a region" ⊨
    a ← 10u8‿20u8‿30u8‿40u8
    b ← 0u8‿255u8‿1u8‿128u8
    frame ← 1‿2‿4 ⍴ a , b
    Filter ← here.filters.Flip
    flipped ← Filter frame
    ▦(here.filters.Swap flipped) ≡ 1‿2‿4 ⍴ 225u8‿235u8‿245u8‿40u8‿254u8‿0u8‿255u8‿128u8
    frame ≡ Filter flipped
    a ≡ 10u8‿20u8‿30u8‿40u8
    empty ← 2‿0‿4 ⍴ b""
    empty ≡ Filter empty

"Named arrays, computed values, fused arithmetic and ordinary fallback" ⊨
    p ← [0u8‿127u8‿255u8 ⋄ 128u8‿1u8‿254u8]@[row,col]
    f ← here.filters.Negative p
    f ≡ [255u8‿128u8‿0u8 ⋄ 127u8‿254u8‿1u8]@[row,col]
    p ≡ ▦(255u8 - f)
    x ← 1f32‿2f32‿3f32
    2.25f32‿4.25f32‿6.25f32 ≡ here.filters.Adjust x
    1f32‿4f32‿9f32 ≡ here.filters.Square x
    1u32‿2u32‿3u32 ≡ here.filters.Mask 257u32‿258u32‿259u32
    6 ≡ here.filters.Total 1‿2‿3
`)
	run(t, "check", tests)
	plan := run(t, "explain", tests, "--tests", "--ir")
	requireText(t, plan, "hp_device_rule", "CPU fallback")
	denied := command{env: []string{"HAPANTA_GPU=off"}}
	masked := denied.execute(t, tool(t), "test", tests, "--gpu-probe")
	requireText(t, string(masked.stdout), "passed")
	requireText(t, string(masked.stderr), "CPU fallback")
	excludeText(t, string(masked.stderr), " executed lanes=")
	result := command{}.execute(t, tool(t), "test", tests, "--gpu-probe")
	if deviceName(plan) != "" {
		trace := string(result.stderr)
		requireText(t, trace, deviceName(plan)+" executed lanes=2", deviceName(plan)+" executed lanes=6", deviceName(plan)+" executed lanes=3")
		excludeText(t, trace, "CPU fallback")
		if strings.Count(trace, " executed lanes=") < 8 {
			t.Fatalf("unexecuted GPU path: %s", trace)
		}
		t.Log(strings.TrimSpace(trace))
	} else {
		requireText(t, plan, "no compatible execution adapter")
		t.Log("verified no-device path")
	}
	t.Run("diagnostics", func(t *testing.T) {
		bad := save(t, filepath.Join(root, "bad.hap"), `Report flagged ←
    flagged : here.filters.Negative [1u8‿2u8 ⋄ 3u8‿4u8]@[row,item]
    [0u8‿0u8 ⋄ 0u8‿0u8]@[row,col]
answer ← Report false
`)
		requireText(t, reject(t, "check", bad), "missing axis col")
		for _, body := range []string{
			"▦ ⎕ Read value ← value\n", "⎕ ▦ Read value ← value\n",
			"x ← ▦ 1\n", "▦ x ← 2\n", "x ← ▦(+)\n",
			"⎕ F x ← ▦(⎕ std.io.console.Print x)\n",
			"⎕ F x ← ▦(1 + ⎕ std.io.console.Print x)\n",
			"▦ F x ← std.io.console.Print x\n",
		} {
			reject(t, "check", source(t, body))
		}
	})
}

func TestDeviceRelease(t *testing.T) {
	root := t.TempDir()
	src := save(t, filepath.Join(root, "main.hap"), `▦ Negative plane∷u8[·] ← 255u8 - plane
⎕ Main env ⇐
    a ← 0u8‿127u8‿255u8
    x ← Negative a
    x ≢ 255u8‿128u8‿0u8 : ⟨status: 1, diagnostic: "bad map"⟩
    a ≢ ▦(255u8 - x) : ⟨status: 1, diagnostic: "bad region"⟩
    pixel ← std.graphics.shader.Invert 10u8‿20u8‿30u8‿40u8
    pixel ≢ 245u8‿235u8‿225u8‿40u8 : ⟨status: 1, diagnostic: "bad shader"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(root, "Filters.hir")
	env := command{env: []string{"HAPANTA_GPU=off"}}
	env.execute(t, tool(t), "pack", src, "--require", "argv", "-o", hir)
	again := filepath.Join(root, "repeat.hir")
	run(t, "pack", src, "--require", "argv", "--id", "Filters", "-o", again)
	if !bytes.Equal(read(t, again), read(t, hir)) {
		t.Fatal("publisher visibility leaked into HIR")
	}
	if bytes.Contains(read(t, hir), []byte{0x7f, 'E', 'L', 'F', 2, 1, 1}) {
		t.Fatal("device binary leaked into HIR")
	}
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	requireText(t, plan, "GPU")
	exe := filepath.Join(root, "local.exe")
	run(t, "build", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "-o", exe)
	if err := os.Remove(src); err != nil {
		t.Fatal(err)
	}
	native := command{}.execute(t, exe, "pixel")
	requireText(t, string(native.stdout), "pixel")
	forced := env.execute(t, exe, "CPU")
	requireText(t, string(forced.stdout), "CPU")
	requireText(t, string(forced.stderr), "CPU fallback")
	if deviceName(plan) != "" {
		requireText(t, string(native.stderr), deviceName(plan)+" executed lanes=")
		excludeText(t, string(native.stderr), "CPU fallback")
	}
	dest := t.TempDir()
	wrapper := filepath.Join(dest, "Filters.exe")
	run(t, "bundle", hir, "--allow-unsigned", "-o", wrapper)
	if err := os.Remove(hir); err != nil {
		t.Fatal(err)
	}
	var prepared struct{ Native struct{ Device uint32 } }
	args := []string{"--quiet", "--allow-unsigned", "--root", filepath.Join(dest, "cache"), "--grant", "argv"}
	first := env.execute(t, wrapper, append([]string{"--hapanta", "prepare"}, args...)...)
	if err := json.Unmarshal(first.stdout, &prepared); err != nil || prepared.Native.Device != 1 {
		t.Fatalf("CPU only generation: %v %.1400s", err, first.stdout)
	}
	launch := append([]string{"--hapanta", "run"}, args...)
	installed := command{isolated: true, dir: dest}.execute(t, wrapper, append(launch, "--", "native")...)
	requireText(t, string(installed.stdout), "native")
	if deviceName(plan) != "" {
		// Switch between two genuinely available backends. The launcher
		// must forward the selection to its isolated compiler and reuse
		// the resulting generation before we remove the second device.
		if deviceName(plan) == "NVIDIA sm_75" && os.Getenv("HAPANTA_GPU") == "" {
			other := command{env: []string{"HAPANTA_GPU=intel"}, isolated: true, dir: dest}
			src := save(t, filepath.Join(dest, "probe.hap"), "▦ Mask x∷u8 ← ¬∵ x\ny ← Mask 35u8\n")
			probe := other.execute(t, tool(t), "explain", src)
			if deviceName(string(probe.stdout)) == "Intel Xe-LP" {
				switched := other.execute(t, wrapper, append(launch, "--", "second")...)
				requireText(t, string(switched.stdout), "second")
				requireText(t, string(switched.stderr), "Hardware changed")
				reused := other.execute(t, wrapper, append(launch, "--", "reused")...)
				requireText(t, string(reused.stdout), "reused")
				excludeText(t, string(reused.stderr), "Hardware changed")
				t.Log("recompiled from NVIDIA to Intel and reused the Intel generation")
			}
		}
		// Loss of an optional accelerator must not block a verified
		// host implementation even when staging is unavailable.
		blocked := save(t, filepath.Join(dest, "no-staging"), "file")
		noStage := command{env: []string{"HAPANTA_GPU=off", "TEMP=" + blocked, "TMP=" + blocked}}
		kept := noStage.execute(t, wrapper, append(launch, "--", "offline")...)
		requireText(t, string(kept.stdout), "offline")
		requireText(t, string(kept.stderr), "Hardware changed", "existing CPU implementation")
	}
	removed := env.execute(t, wrapper, append(launch, "--", "removed")...)
	requireText(t, string(removed.stdout), "removed")
	if deviceName(plan) != "" {
		requireText(t, string(installed.stderr), "Hardware changed")
		requireText(t, string(removed.stderr), "Hardware changed")
	}
}
