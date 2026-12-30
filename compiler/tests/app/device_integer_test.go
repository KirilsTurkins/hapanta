package app

import (
	"bytes"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

const integerMaps = `▦ Square x ⇐ x × x
▦ a Gap b ⇐ ∣ a - b
▦ a Lower b ⇐ a ⌊ b
▦ a Higher b ⇐ a ⌈ b
▦ a Saturate b ⇐
    pair ← a + b
    255 ⌊ pair
▦ Bias x∷ℤ ←
    product ← ¯3 × x
    product - 7
▦ Negative x∷i32 ← -x
▦ Increase x∷i32 ← x + 1i32
▦ Huge x ← x × 1234567890123456789012345
▦ Identity x ←
    ignored ← x + 1i32
    x
`

const integerChecks = `
"One generic equation can choose an exact, fixed or floating specialization" ⊨
    1‿0‿2147395600 ≡ Square ¯1‿0‿46340
    25i32‿4i32 ≡ Square ¯5i32‿2i32
    25f32‿4f32 ≡ Square ¯5f32‿2f32
    2‿7‿21 ≡ ¯4‿2‿11 Gap ¯6‿9‿¯10
    5‿¯7‿¯16 ≡ Bias ¯4‿0‿3
    1i32‿¯2i32 ≡ Negative ¯1i32‿2i32
    ¯1i32‿2i32 ≡ Increase ¯2i32‿1i32

"Signed and unsigned extrema and bounded single-use definitions" ⊨
    255‿255‿10 ≡ 8 Saturate 255‿250‿2
    ¯2147483648i32‿0i32 ≡ ¯2147483648i32‿123i32 Lower 2147483647i32‿0i32
    2147483647‿0 ≡ ¯2147483648‿¯9 Higher 2147483647‿0
    0u8‿81u8 ≡ 255u8‿81u8 Lower 0u8‿82u8
    4294967295u32‿5u32 ≡ 4294967295u32‿2u32 Higher 0u32‿5u32
    a ← ¯1‿2‿¯3
    b ← 4‿5‿6
    0‿3‿0 ≡ ▦(0 ⌈ 5 ⌊ ((a × b) - 7))

"One outlier replays the whole exact operation and keeps arbitrary precision" ⊨
    1‿2147488281‿4 ≡ Square 1‿¯46341‿2
    340282366920938463463374607431768211456 ≡ Square 18446744073709551616
    4294967295 ≡ 2147483647 Gap ¯2147483648
    2469135780246913578024690 ≡ Huge 2
`

func TestDeviceIntegers(t *testing.T) {
	src := source(t, integerMaps+integerChecks)
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	reference := cpu.execute(t, tool(t), "test", src, "--gpu-probe")
	requireText(t, string(reference.stdout), "3 passed")
	plan := run(t, "explain", src, "--tests", "--ir")
	for _, opt := range bothModes {
		result := command{}.execute(t, tool(t), append([]string{"test", src, "--gpu-probe"}, opt...)...)
		if !bytes.Equal(result.stdout, reference.stdout) {
			t.Fatalf("different integer result %.512s / %.512s", result.stdout, reference.stdout)
		}
		if name := deviceName(plan); name != "" {
			requireText(t, plan, "input magnitude <= 46340", "input magnitude <= 2147483648", "no proven map")
			trace := string(result.stderr)
			if executed, refused := strings.Count(trace, name+" executed lanes="), strings.Count(trace, "input magnitude exceeds"); executed != 13 || refused != 3 {
				t.Fatalf("executed %d, out of range %d\n%.2400s", executed, refused, trace)
			}
			t.Log(strings.TrimSpace(trace))
		}
	}
	for _, expr := range []string{"Square 46341i32", "Increase 2147483647i32", "Negative ¯2147483648i32", "Identity 2147483647i32"} {
		bad := source(t, integerMaps+"bad ← "+expr+"\n")
		for _, cmd := range []command{cpu, {}} {
			cmd.failure = true
			result := cmd.execute(t, tool(t), "run", bad, "--gpu-probe")
			requireText(t, string(result.stderr), "overflow")
			excludeText(t, string(result.stderr), " executed lanes=")
		}
	}
}

func TestDeviceIntegerRelease(t *testing.T) {
	dir := t.TempDir()
	entry := save(t, filepath.Join(dir, "main.hap"), integerMaps+`
⎕ Main env ⇐
    a ← ¯6‿7
    s ← Square a
    s ≢ 36‿49 : ⟨status: 1, diagnostic: "bad square"⟩
    t ← 214 Saturate s
    t ≢ 250‿255 : ⟨status: 1, diagnostic: "bad saturation"⟩
    u ← ▦((t - a) × 3)
    u ≢ 768‿744 : ⟨status: 1, diagnostic: "bad inline"⟩
    z ← Square 70000
    z ≢ 4900000000 : ⟨status: 1, diagnostic: "narrowed"⟩
    ⟨status: 0, help: env.argv[0]⟩
`)
	hir := filepath.Join(dir, "Arithmetic.hir")
	run(t, "pack", entry, "--require", "argv", "-o", hir)
	if err := os.Remove(entry); err != nil {
		t.Fatal(err)
	}
	trace := command{}.execute(t, tool(t), "run", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "--", "exact")
	requireText(t, string(trace.stdout), "exact")
	if n := strings.Count(string(trace.stderr), "lanes="); n != 4 {
		t.Fatalf("expected all four specialized calls, got %d: %.800s", n, trace.stderr)
	}
	requireText(t, string(trace.stderr), "input magnitude exceeds 46340")
}
