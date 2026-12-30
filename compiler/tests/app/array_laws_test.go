package app

import (
	"strings"
	"testing"
)

// Use direct indexing and repeated reflections rather than modular folding.
// Enumerate every mask of lengths zero through six, including empty chunks.
func testArrayLaws(t *testing.T) {
	env := installed(t)
	listings := guideListings(t, env.libraryGuide("core/arrays.md"))
	file := env.write(t, strings.Join(listings, "\n\n"))
	for _, mode := range bothModes {
		env.test(t, file, len(listings), mode...)
	}

	const runner = `row ← ⟨items: ℤ[n], valid: flag[n], mode: text, radius: ℤ⟩
Evaluate line ←
    ⟨decoded: d⟩ ↞ row std.formats.json.Decode std.text.Utf8 line
    masked ← std.array.mask.WithMask ⟨items: d.items, valid: d.valid⟩
    joined ← std.array.Concat 3 std.array.Chunks d.items
    grid ← std.array.Neighborhoods d
    restored ← masked std.array.mask.Coalesce ¯9
    reply ← ⟨cells: (, grid), flags: std.array.mask.Valid masked, joined: joined, packed: masked.items, restored: restored, shape: ⍴ grid⟩
    (std.text.FromUtf8 std.formats.json.Encode reply).decoded
`
	var inputs, expected []string
	for n := 0; n <= 6; n++ {
		for mask := 0; mask < 1<<n; mask++ {
			items := make([]int, n)
			valid := make([]bool, n)
			packed := []int{}
			restored := make([]int, n)
			for i := range items {
				items[i] = i*i - 4
				valid[i] = mask&(1<<i) != 0
				restored[i] = -9
				if valid[i] {
					packed = append(packed, items[i])
					restored[i] = items[i]
				}
			}
			for _, mode := range []string{"wrap", "clamp", "reflect"} {
				radius := mask % (2*n + 3)
				cells := []int{}
				for center := range items {
					for x := center - radius; x <= center+radius; x++ {
						k := x
						switch mode {
						case "clamp":
							k = max(0, min(n-1, k))
						case "wrap":
							for k < 0 {
								k += n
							}
							for k >= n {
								k -= n
							}
						case "reflect":
							if n == 1 {
								k = 0
							}
							for k < 0 || k >= n {
								if k < 0 {
									k = -k
								} else {
									k = 2*(n-1) - k
								}
							}
						}
						cells = append(cells, items[k])
					}
				}
				inputs = append(inputs, workflowJSON(t, map[string]any{"items": items, "valid": valid, "mode": mode, "radius": radius}))
				expected = append(expected, workflowJSON(t, map[string]any{"cells": cells, "flags": valid, "joined": items, "packed": packed, "restored": restored, "shape": []int{n, 2*radius + 1}}))
			}
		}
	}
	checkLineApplication(t, runner, inputs, expected)
	t.Logf("%d mask, join and boundary combinations", len(inputs))
}
