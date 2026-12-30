package app

import (
	"fmt"
	"testing"
)

// Negative observations, absent replacement rows and an overflowing
// seed distinguish conditional updates from unconditional reads.
func TestCountProjection(t *testing.T) {
	env := installed(t)
	const source = `
Project d ←
    s Insert i ←
        d.x[i] ≥ s.limit : s
        ⟨limit: d.y[i], observed: s.observed + 1⟩
    result ← ⟨limit: ¯9i32, observed: ¯8589934592⟩ Insert/ ⍳ d.n
    result.observed
Wide d ←
    s Insert i ←
        d.x[i] ≠ s.limit : s
        ⟨limit: d.y[i], observed: s.observed + 1⟩
    result ← ⟨limit: 42i32, observed: 9223372036854775806⟩ Insert/ ⍳ d.n
    result.observed
`
	src := env.write(t, source+`
⎕ std.io.console.Print Project ⟨n: 0, x: [1i32], y: [3i32]⟩
⎕ std.io.console.Print Project ⟨n: 4, x: ¯10i32‿1i32‿3i32‿¯2i32, y: [¯3i32]⟩
⎕ std.io.console.Print Project ⟨n: 4, x: ¯10i32‿¯3i32‿¯4i32‿¯8i32, y: ¯3i32‿1i32‿¯5i32‿1i32⟩
⎕ std.io.console.Print Wide ⟨n: 3, x: 42i32‿41i32‿40i32, y: 41i32‿40i32‿39i32⟩
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Project  checked native loop", "bounded conditional updates")
	for i, mode := range bothModes {
		bin := env.build(t, src, fmt.Sprintf("mode%d", i), mode...)
		env.success(t, bin, "", "-8589934592\n-8589934591\n-8589934589\n9223372036854775809")
	}
	compareFaults(t, source+`
Bad "0" ← ⟨n: 2, x: ¯10i32‿¯11i32, y: [1i32]⟩
Bad "1" ← ⟨n: 3, x: ¯10i32‿¯11i32, y: 1i32‿42i32‿9i32⟩
⎕ Main env ⇐
    ⎕ std.io.console.Print Project Bad env.argv[0]
`, 2, "outside axis")
}
