package app

import (
	"fmt"
	"math/big"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// Use an independent, unclipped CPU reference. Evaluate all three edges
// explicitly and compare rational depths before replacing any fragment.
type screenPoint struct{ x, y, z int64 }
type screenTriangle [3]screenPoint

func signedEdge(a, b, p screenPoint) int64 {
	return (b.x-a.x)*(p.y-a.y) - (b.y-a.y)*(p.x-a.x)
}

func (face screenTriangle) sample(p screenPoint) *big.Rat {
	area := signedEdge(face[0], face[1], face[2])
	if area == 0 {
		return nil
	}
	var numerator big.Int
	for i, vertex := range face {
		w := signedEdge(face[(i+1)%3], face[(i+2)%3], p)
		if w != 0 && (w < 0) != (area < 0) {
			return nil
		}
		numerator.Add(&numerator, new(big.Int).Mul(big.NewInt(w), big.NewInt(vertex.z)))
	}
	return new(big.Rat).SetFrac(&numerator, big.NewInt(area))
}

func renderCase() string {
	const width, height = 7, 5
	faces := []screenTriangle{
		{{-2, 0, 9}, {6, 0, 1}, {0, 5, 4}},    // clipped and sloped
		{{-2, 0, 9}, {0, 5, 4}, {6, 0, 1}},    // equal depth, opposite winding
		{{2, 1, 1}, {2, 4, 0}, {6, 3, 7}},     // occlusion and a smaller sample box
		{{4, 2, -1}, {4, 3, -1}, {4, 4, -1}},  // zero area
		{{8, 1, -1}, {9, 2, -1}, {11, 1, -1}}, // off screen
		{{6, 0, 1}, {0, 5, 4}, {6, 5, -2}},    // shared edges
		{{-1000000000, -1000000000, 999999999}, {1000000000, -1000000000, 999999998}, {0, 1000000000, 999999997}}, // arbitrary precision
		{{0, 0, -4}, {6, 0, -4}, {6, 4, -4}},      // flat, horizontal at the top
		{{6, 4, -5}, {0, 4, -5}, {0, 0, -5}},      // horizontal at the bottom
		{{0, 0, -6}, {1, 4, -9}, {0, 1, -3}},      // empty interior rows
		{{3, 0, -12}, {9, -1, -4}, {-4, -5, -8}},  // only one visible row
		{{0, 3, -17}, {-4, 1, -8}, {-1, 2, -15}},  // only one visible column
		{{-4, 1, -21}, {9, 3, -10}, {12, 3, -18}}, // fractional span boundaries
		{{12, 3, -18}, {9, 3, -10}, {-4, 1, -21}}, // reversed with equal depths
	}
	var colors [width * height][4]byte
	var depths [width * height]*big.Rat
	for i := range depths {
		depths[i] = big.NewRat(1000000001, 1)
		colors[i][3] = 255
	}
	var s strings.Builder
	s.WriteString(`⎕ Main env ⇐
    program ← (std.graphics.shader.Compile "invert").shader
    size ← ⟨width: 7, height: 5, color: 0u8‿0u8‿0u8‿255u8⟩
    frame0 ← (std.graphics.render.Target size).target
`)
	for i, face := range faces {
		input := [4]byte{byte(i*19 + 3), byte(11 + i), byte(i * 27), byte(215 + i)}
		var xyz, rgba, expected, depth []string
		for _, vertex := range face {
			for _, v := range []int64{vertex.x, vertex.y, vertex.z} {
				xyz = append(xyz, strconv.FormatInt(v, 10))
			}
		}
		for _, c := range input {
			rgba = append(rgba, fmt.Sprintf("%du8", c))
		}
		for j := range colors {
			z := face.sample(screenPoint{int64(j % width), int64(j / width), 0})
			if z != nil && z.Cmp(depths[j]) < 0 {
				colors[j] = [4]byte{255 - input[0], 255 - input[1], 255 - input[2], input[3]}
				depths[j] = z
			}
			for _, channel := range colors[j] {
				expected = append(expected, fmt.Sprintf("%du8", channel))
			}
			depth = append(depth, strings.ReplaceAll(depths[j].String(), "/", "r"))
		}
		fmt.Fprintf(&s, "    mesh%d ← ⟨positions: %s, indices: 0‿1‿2⟩\n", i, strings.Join(xyz, "‿"))
		fmt.Fprintf(&s, "    frame%d ← (frame%d std.graphics.render.Draw ⟨mesh: mesh%d, color: %s, shader: program⟩).target\n", i+1, i, i, strings.Join(rgba, "‿"))
		fmt.Fprintf(&s, "    frame%d.image.rgba ≢ %s : ⟨status: 1, diagnostic: \"color at face %d\"⟩\n", i+1, strings.Join(expected, "‿"), i)
		fmt.Fprintf(&s, "    ¬ ∧/ frame%d.depth = %s : ⟨status: 1, diagnostic: \"depth at face %d\"⟩\n", i+1, strings.Join(depth, "‿"), i)
	}
	s.WriteString("    ⟨status: 0, help: env.argv[0]⟩\n")
	return strings.ReplaceAll(s.String(), "-", "¯")
}

func TestDeviceRaster(t *testing.T) {
	dir := t.TempDir()
	src := save(t, filepath.Join(dir, "main.hap"), renderCase())
	masked := command{env: []string{"HAPANTA_GPU=off"}}
	reference := masked.execute(t, tool(t), "run", src, "--grant", "argv", "--", "reference")
	requireText(t, string(reference.stdout), "reference")
	hir := filepath.Join(dir, "Raster.hir")
	run(t, "pack", src, "--require", "argv", "-o", hir)
	if err := os.Remove(src); err != nil {
		t.Fatal(err)
	}
	plan := run(t, "explain", hir, "--allow-unsigned", "--grant", "argv")
	result := command{}.execute(t, tool(t), "run", hir, "--allow-unsigned", "--grant", "argv", "--gpu-probe", "--", "complete")
	requireText(t, string(result.stdout), "complete")
	trace := string(result.stderr)
	requireText(t, trace, "input magnitude exceeds 32767")
	if name := deviceName(plan); name != "" {
		requireText(t, trace, name+" executed lanes=5 arity=4", name+" executed lanes=5 arity=3", name+" executed lanes=4 arity=4", name+" executed lanes=1 arity=1")
	}
	t.Log(strings.TrimSpace(trace))
}
