package app

import (
	"bytes"
	"fmt"
	"strings"
	"testing"
)

// Exercise short vectors, precise final loads, overlapping tails, scalar
// extension on either side, repeated values and positional pixel cells.
// The same cases run with all CPU ceilings and the original equations.
func TestDeviceHostLoops(t *testing.T) {
	var src strings.Builder
	src.WriteString(pairedMaps + integerMaps + coordinateMap + pairedChecks + integerChecks)
	src.WriteString(`
▦ Complement x ← ¬∵ x
▦ a Flip b ← a ⊻∵ b
`)
	for _, n := range []int{1, 3, 7, 8, 9, 15, 16, 17, 31, 32, 33, 63, 64, 65, 129, 1009} {
		k := n / 4
		fmt.Fprintf(&src, `
"Host tail %d" ⊨
    copies ← %d‿%d‿%d‿%d
    data ← copies ▽ 0u8‿1u8‿2u8‿255u8
    negative ← Complement data
    (copies ▽ 255u8‿254u8‿253u8‿0u8) ≡ negative
    data ≡ negative Flip 255u8
    data ≡ 255u8 Flip negative
    (copies ▽ 1u8‿2u8‿3u8‿16u8) ≡ data Tint 1u8
    (copies ▽ 0u8‿1u8‿2u8‿0u8) ≡ data Lower negative
    (copies ▽ 255u8‿254u8‿253u8‿255u8) ≡ data Higher negative
    floats ← copies ▽ 1f32‿2f32‿4f32‿8f32
    (copies ▽ 5f32‿7f32‿11f32‿19f32) ≡ 3f32 Combine floats
    (copies ▽ 4f32‿1f32‿1f32‿25f32) ≡ floats Distance 3f32
    ints ← copies ▽ ¯7i32‿0i32‿4i32‿22i32
    (copies ▽ 7i32‿0i32‿¯4i32‿¯22i32) ≡ Negative ints
    (copies ▽ 10i32‿3i32‿1i32‿19i32) ≡ ints Gap 3i32
    (copies ▽ 49i32‿0i32‿16i32‿484i32) ≡ Square ints
    z ← copies ▽ ¯7‿0‿4‿22
    (copies ▽ ¯11‿3‿11‿47) ≡ Plane ⟨x: 3, y: z, dx: 2, dy: ¯1⟩
    data ≡ copies ▽ 0u8‿1u8‿2u8‿255u8
`, n, k, k, k, n-3*k)
	}
	file := source(t, src.String())
	local := command{env: []string{"HAPANTA_GPU=off"}}
	reference := local.execute(t, tool(t), "test", file, "--no-opt")
	plan := local.execute(t, tool(t), "explain", file, "--tests")
	for _, ceiling := range []string{"", "--max256", "--sse2", "--scalar"} {
		args := []string{"test", file, "--gpu-trace"}
		if ceiling != "" {
			args = append(args, ceiling)
		}
		got := local.execute(t, tool(t), args...)
		if !bytes.Equal(got.stdout, reference.stdout) {
			t.Fatalf("host path changed results at %q: %.500s", ceiling, got.stdout)
		}
		trace := string(got.stderr)
		excludeText(t, trace, " executed lanes=")
		if ceiling == "--scalar" || ceiling == "--sse2" {
			excludeText(t, trace, "CPU SIMD")
		} else if strings.Contains(string(plan.stdout), "host SIMD") {
			for _, n := range []int{1, 3, 31, 32, 33, 63, 64, 65, 129, 1009} {
				requireText(t, trace, fmt.Sprintf("CPU SIMD lanes=%d ", n))
			}
			requireText(t, trace, "CPU SIMD lanes=1009 arity=4", "input magnitude exceeds 46340")
			t.Logf("CPU vector loops at %q handled %d maps", ceiling, strings.Count(trace, "CPU SIMD"))
		}
	}
}

// Every combination of two byte inputs plus an odd tail. The u8 masks
// bound every intermediate. Bit 7 of one lane must never reach the next.
func TestDeviceProducts(t *testing.T) {
	var values []string
	for i := 0; i < 256; i++ {
		values = append(values, fmt.Sprintf("%du8", i))
	}
	const n = 65536 + 3
	expected := make([]byte, n*5)
	for i := 0; i < n; i++ {
		x, y := byte(i>>8)&15, byte(i)&15
		expected[i] = x * y
		expected[n+i] = y * y
		expected[n*2+i] = y * 17
		expected[n*3+i] = 9 * y
		expected[n*4+i] = y * 11
	}
	src := source(t, fmt.Sprintf(`▦ x∷u8 Shade y∷u8 ⇐ (x ∧∵ 15u8) × y ∧∵ 15u8
▦ Curve x∷u8 ⇐
    low ← x ∧∵ 15u8
    low × low
▦ Expand x∷u8 ⇐ (x ∧∵ 15u8) × 17u8

⎕ Main env ⇐
    palette ← %s
    i ← ⍳ 65539
    a ← palette[256 ∣ ⌊ i ÷ 256]
    b ← palette[256 ∣ i]
    pixels ← (a Shade b) , (Curve b) , (Expand b) , (9u8 Shade b) , (b Shade 11u8)
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write pixels
    0
`, strings.Join(values, "‿")))
	plan := run(t, "explain", src, "--grant", "stdout")
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	check := func(cmd command, mode string) string {
		t.Helper()
		out := cmd.execute(t, tool(t), "run", src, "--grant", "stdout", mode)
		if !bytes.Equal(out.stdout, expected) {
			for i, b := range out.stdout {
				if i >= len(expected) || b != expected[i] {
					t.Fatalf("%s, incorrect byte %d of product %d", mode, i%n, i/n)
				}
			}
			t.Fatalf("%s, output has %d bytes, want %d", mode, len(out.stdout), len(expected))
		}
		return string(out.stderr)
	}
	host := check(cpu, "--gpu-trace")
	if strings.Contains(plan, "host SIMD") && strings.Count(host, "CPU SIMD lanes=65539") != 5 {
		t.Fatalf("unfused products: %s", host)
	}
	if name := deviceName(plan); name != "" {
		trace := check(command{}, "--gpu-probe")
		if strings.Count(trace, name+" executed lanes=65539") != 5 {
			t.Fatalf("missing device products: %s", trace)
		}
	}
}
