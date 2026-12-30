package app

import (
	"fmt"
	"path/filepath"
	"testing"
)

// Exercise compact input, unaligned slices and a trailing block that
// ends at the physical end of the allocation. The expected values come
// from the independent byte sequence, including both endpoints.
func TestStreamingSums(t *testing.T) {
	env := installed(t)
	program := loadOctetFiles + `
Total x∷i32[·] ← +/ x
Affine x∷i32[·] ← +/ 3i32 - 2i32 × x
⎕ Main env ⇐
    bytes ← ⎕ env.files Contents "samples"
    column ← (i32 ⍕ (i64 ⍕ bytes).packed).packed
    a ← ⎕ std.io.console.Print Total column
    b ← ⎕ std.io.console.Print Total 117 ↓ column
    c ← ⎕ std.io.console.Print Affine 17 ↓ column
    d ← ⎕ std.io.console.Print Affine ¯5 ↓ column
    0
`
	src := env.write(t, program)
	folder := t.TempDir()
	data := make([]byte, 3*1024*1024+117)
	var state uint32 = 360518
	for i := range data {
		state = 1664525*state + 1013904223
		data[i] = byte(state >> 25)
	}
	save(t, filepath.Join(folder, "samples"), string(data))
	total := func(a []byte) int {
		sum := 0
		for _, v := range a {
			sum += int(v)
		}
		return sum
	}
	affine := func(a []byte) int { return 3*len(a) - 2*total(a) }
	want := fmt.Sprintf("%d\n%d\n%d\n%d", total(data), total(data[117:]), affine(data[17:]), affine(data[:len(data)-5]))
	for i, opts := range [][]string{nil, {"--max256"}, {"--scalar"}} {
		args := append([]string{"--grant", "files=read:" + folder}, opts...)
		bin := env.build(t, src, fmt.Sprintf("sum%d", i), args...)
		env.success(t, bin, "", want)
	}
}
