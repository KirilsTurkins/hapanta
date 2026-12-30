package app

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestDevicePlacement(t *testing.T) {
	dir := t.TempDir()
	src := save(t, filepath.Join(dir, "main.hap"), `
▦ Complement x ← ¬∵ x
▦ a Mix b ← a ⊻∵ b
⎕ Main env ⇐
    pixel ← std.graphics.shader.Invert 10u8‿20u8‿30u8‿40u8
    pixel ≢ 245u8‿235u8‿225u8‿40u8 : ⟨status: 1, diagnostic: "bad pixel"⟩
    data ← 4097‿4097‿4097 ▽ 0u8‿127u8‿255u8
    flipped ← Complement data
    data ≢ Complement flipped : ⟨status: 1, diagnostic: "bad tail"⟩
    data ≢ 255u8 Mix flipped : ⟨status: 1, diagnostic: "bad broadcast"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(dir, "Placement.hir")
	run(t, "pack", src, "--require", "argv", "-o", hir)
	args := []string{"build", hir, "--allow-unsigned", "--grant", "argv"}
	reject(t, append(args, "--gpu-trace", "--gpu-probe", "-o", filepath.Join(dir, "duplicate.exe"))...)
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	name := deviceName(plan)
	if name != "" {
		requireText(t, plan, "adaptive placement", "work CPU")
	}
	exe, raw, quiet := filepath.Join(dir, "trace.exe"), filepath.Join(dir, "probe.exe"), filepath.Join(dir, "plain.exe")
	run(t, append(args, "--gpu-trace", "-o", exe)...)
	run(t, append(args, "--gpu-probe", "-o", raw)...)
	run(t, append(args, "-o", quiet)...)
	for _, path := range []string{src, hir} {
		if err := os.Remove(path); err != nil {
			t.Fatal(err)
		}
	}
	plain := command{}.execute(t, quiet, "done")
	auto := command{}.execute(t, exe, "done")
	probe := command{}.execute(t, raw, "done")
	if len(plain.stderr) != 0 || !bytes.Equal(plain.stdout, auto.stdout) || !bytes.Equal(plain.stdout, probe.stdout) {
		t.Fatalf("placement changed observable output: %q %q %q %q", plain.stderr, plain.stdout, auto.stdout, probe.stdout)
	}
	log := string(auto.stderr)
	if name == "" {
		if strings.Contains(plan, "host SIMD") {
			requireText(t, log, "CPU SIMD lanes=1 ", "CPU SIMD lanes=12291 ")
		} else {
			requireText(t, log, "CPU fallback")
		}
		excludeText(t, log, " executed lanes=")
		return
	}
	requireText(t, log, "CPU selected lanes=1 arity=1", "lanes=12291 arity=1", "bytes=24582",
		"lanes=12291 arity=2 vectors=1 chunks=1 bytes=24583", "state=cold", "samples=cpu/-", "queued=0ns reason=one-vector")
	excludeText(t, log, " executed lanes=")
	if strings.Count(log, "Hapanta GPU observed CPU lanes=12291") != 3 {
		t.Fatalf("did not account for each eligible call once: %s", log)
	}
	requireText(t, string(probe.stderr), name+" executed lanes=1 ", name+" executed lanes=12291 ", "wait=", "setup=", "commands=")
	t.Log(strings.TrimSpace(log))
}

// Identical shapes do not imply identical costs. The byte rule already
// has a compiler-proved lookup table. The exact rule simplifies six
// intermediates into two instructions but still packs and widens results.
// Do not assert wall-clock thresholds or the speed of a particular card.
func TestDeviceFeedback(t *testing.T) {
	file := source(t, `▦ Tone x∷u8 ⇐
    low ← x ∧∵ 15u8
    low × low

▦ Mix x ⇐
    a ← 1 + x
    b ← 2 + x
    c ← 3 + x
    d ← 4 + x
    e ← 5 + x
    f ← 6 + x
    a + b + c + d + e + f

▦ Variation x ⇐
    a ← 5 + x
    b ← 2 + x
    c ← 3 + x
    d ← 4 + x
    e ← 5 + x
    f ← 6 + x
    a + b + c + d + e + f

⎕ Main env ⇐
    copies ← 65537‿65537‿65537
    a ← copies ▽ 1u8‿245u8‿15u8
    result ← Tone a
    result ≢ copies ▽ 1u8‿25u8‿225u8 : ⟨status: 1, diagnostic: "tone"⟩
    other ← Tone result
    other ≢ copies ▽ 1u8‿81u8‿1u8 : ⟨status: 2, diagnostic: "tone again"⟩
    packed ← copies ▽ 3‿0‿¯4
    wide ← Mix packed
    wide ≢ copies ▽ 39‿21‿¯3 : ⟨status: 3, diagnostic: "mix"⟩
    second ← Mix wide
    second ≢ copies ▽ 255‿147‿3 : ⟨status: 4, diagnostic: "second"⟩
    third ← Mix second
    third ≢ copies ▽ 1551‿903‿39 : ⟨status: 5, diagnostic: "third"⟩
    fourth ← Mix third
    fourth ≢ copies ▽ 9327‿5439‿255 : ⟨status: 6, diagnostic: "fourth"⟩
    shifted ← Variation packed
    shifted ≢ copies ▽ 43‿25‿1 : ⟨status: 7, diagnostic: "shift"⟩
    ⟨status: 0, help: "done"⟩
`)
	plan := run(t, "explain", file)
	requireText(t, plan, "proved all 256 byte inputs")
	for _, ceiling := range []string{"", "--sse2"} {
		args := []string{"run", file, "--gpu-trace"}
		if ceiling != "" {
			args = append(args, ceiling)
		}
		result := command{}.execute(t, tool(t), args...)
		requireText(t, string(result.stdout), "done")
		if name := deviceName(plan); name != "" {
			trace := string(result.stderr)
			host := "table"
			if ceiling == "" && strings.Contains(plan, "host SIMD") {
				host = "simd"
			}
			requireText(t, trace, "CPU selected lanes=196611 arity=1 vectors=1 chunks=1 bytes=393222",
				"host="+host, "samples=cpu/-")
			if strings.Count(trace, "bytes=393222") != 2 || strings.Count(trace, "Hapanta GPU observed ") != 7 {
				t.Fatalf("unaccounted selection: %s", trace)
			}
			for _, choice := range strings.Split(trace, "\n") {
				if strings.Contains(choice, "bytes=393222") {
					requireText(t, choice, "host="+host)
				}
			}
			// Never prescribe the winner or a time. If we reached a
			// warm device, its measurements should reach the next map.
			if strings.Contains(trace, name+" selected") {
				requireText(t, trace, name+" executed lanes=196611", "measured wait=", "commands=")
			}
			if strings.Contains(trace, "state=resident") && strings.Count(trace, name+" executed lanes=196611") >= 3 {
				requireText(t, trace, "traffic=observed")
			}
			t.Logf("CPU ceiling %q\n%s", ceiling, strings.TrimSpace(trace))
		}
	}
}
