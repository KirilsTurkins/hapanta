package app

import (
	"bytes"
	"strings"
	"testing"
)

const linearProgram = `▦ Narrow x∷i32 ⇐
    intermediate ← x + 2147483600i32
    intermediate - 2147483598i32

▦ Mix x ⇐
    a ← 1 + x
    b ← 2 + x
    c ← 3 + x
    d ← 4 + x
    e ← 5 + x
    f ← 6 + x
    a + b + c + d + e + f

▦ a∷ℤ Combine b∷ℤ ←
    c ← (a + 11) - b
    d ← a + (b - 3)
    c + (d + c)
`

// The scheduled host graph can use eight arguments even on a machine
// with only five volatile vector registers available for intermediates.
func TestDeviceSimplification(t *testing.T) {
	src := source(t, linearProgram+`
"Preserve the domain, operand order and independence of bindings" ⊨
    ¯45i32‿2i32‿49i32 ≡ Narrow ¯47i32‿0i32‿47i32
    ¯46i32‿49i32 ≡ Narrow ¯48i32‿47i32
    ¯3‿21‿51 ≡ Mix ¯4‿0‿5
    600000000000000000021 ≡ Mix 100000000000000000000
    20‿6‿41 ≡ 2‿¯4‿7 Combine 5‿1‿¯1
    n ← 17‿17‿17
    x ← n ▽ ¯2‿0‿1
    a ← 1
    b ← 2
    c ← 3
    d ← 4
    e ← 5
    f ← 6
    g ← 7
    z ← ▦(a - b - c - d - e - f - g - x)
    z ≡ n ▽ 6‿4‿3
    v ← ▦((a × b) - ((c × d) - ((e × f) - (g × x))))
    v ≡ n ▽ 34‿20‿13
`)
	fail := source(t, linearProgram+"bad ← Narrow 1i32‿48i32‿3i32\n")
	cpu := command{env: []string{"HAPANTA_GPU=off"}}
	reference := cpu.execute(t, tool(t), "test", src, "--no-opt")
	plan := run(t, "explain", src, "--tests")
	requireText(t, plan, "affine 11 to 2 steps", "affine 2 to 1 steps")
	for _, mode := range []struct {
		cmd     command
		options []string
	}{{cpu, []string{"--gpu-trace"}}, {cpu, []string{"--gpu-trace", "--max256"}}, {command{}, []string{"--gpu-probe"}}} {
		result := mode.cmd.execute(t, tool(t), append([]string{"test", src}, mode.options...)...)
		if !bytes.Equal(reference.stdout, result.stdout) {
			t.Fatalf("different result %q / %q", reference.stdout, result.stdout)
		}
		trace := string(result.stderr)
		if mode.cmd.env != nil && strings.Contains(plan, "host SIMD") {
			if strings.Count(trace, "CPU SIMD lanes=51 arity=8") != 2 {
				t.Fatalf("eight-input scheduling did not produce both vector loops: %s", trace)
			}
		}
		if name := deviceName(plan); mode.cmd.env == nil && name != "" {
			requireText(t, trace, name+" executed lanes=3 arity=1", name+" executed lanes=3 arity=2", "input magnitude exceeds 47")
		}
		cmd := mode.cmd
		cmd.failure = true
		rejected := cmd.execute(t, tool(t), append([]string{"run", fail}, mode.options...)...)
		requireText(t, string(rejected.stderr), "overflow")
		excludeText(t, string(rejected.stderr), " executed lanes=")
	}
}
