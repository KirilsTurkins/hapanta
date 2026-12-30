package app

import (
	"bytes"
	"fmt"
	"math"
	"strings"
	"testing"
)

// Compute normalized premultiplied terms directly from Porter-Duff source
// and destination factors. The library uses rational byte weights instead.
func compositePixel(mode string, src, dst []byte) []byte {
	s, d := float64(src[3])/255*.75, float64(dst[3])/255
	a, b := 1., 1.-s
	switch mode {
	case "clear":
		a, b = 0, 0
	case "copy":
		b = 0
	case "sourceIn":
		a, b = d, 0
	case "sourceOut":
		a, b = 1-d, 0
	case "sourceAtop":
		a = d
	case "destinationOver":
		a, b = 1-d, 1
	case "destinationIn":
		a, b = 0, s
	case "destinationOut":
		a = 0
	case "destinationAtop":
		a, b = 1-d, s
	case "xor":
		a = 1 - d
	}
	alpha := a*s + b*d
	round := func(v float64) byte { return byte(math.Floor(v*255 + .5 + 1e-10)) }
	if mode == "copy" {
		return []byte{src[0], src[1], src[2], round(s)}
	}
	if alpha == 0 && mode == "over" {
		return dst
	}
	out := []byte{0, 0, 0, round(alpha)}
	if alpha != 0 {
		for k := range 3 {
			x, y := float64(src[k])/255, float64(dst[k])/255
			mix := x
			switch mode {
			case "multiply":
				mix = x * y
			case "screen":
				mix = 1 - (1-x)*(1-y)
			case "darken":
				mix = math.Min(x, y)
			case "lighten":
				mix = math.Max(x, y)
			}
			out[k] = round((a*s*(x*(1-d)+mix*d) + b*d*y) / alpha)
		}
	}
	return out
}

func checkCanvas(t *testing.T) {
	modes := []string{"clear", "copy", "over", "sourceIn", "sourceOut", "sourceAtop", "destinationOver", "destinationIn", "destinationOut", "destinationAtop", "xor", "multiply", "screen", "darken", "lighten"}
	input := make([]byte, 280)
	for i := range input {
		input[i] = byte(i*151 + 71)
		if i%4 == 3 {
			j := i / 4
			if j >= 35 {
				j = (j - 35) / 7
			}
			input[i] = []byte{0, 1, 64, 127, 128, 254, 255}[j%7]
		}
	}
	var expected []byte
	for _, mode := range modes {
		for j := 0; j < 35; j++ {
			x, y := j%7, j/7
			foreground := input[4*j : 4*j+4]
			background := input[140+4*j : 144+4*j]
			pixel := background
			if x < 2 || x >= 5 || y < 1 || y >= 4 {
				pixel = compositePixel(mode, foreground, background)
			}
			expected = append(expected, pixel...)
		}
	}
	env := installed(t)
	program := env.write(t, fmt.Sprintf(`
⎕ Main env ⇐
    ⟨bytes: data⟩ ↞ ⎕ env.stdin std.io.ReadAll 280
    front ← ⟨width: 7, height: 5, rgba: 140 ↑ data⟩
    back ← front ∪ ⟨rgba: 140 ↓ data⟩
    outer ← (⊂ ⟨move: 0‿0⟩)‿(⊂ ⟨line: 7‿0⟩)‿(⊂ ⟨line: 7‿5⟩)‿(⊂ ⟨line: 0‿5⟩)
    inner ← (⊂ ⟨move: 2‿1⟩)‿(⊂ ⟨line: 5‿1⟩)‿(⊂ ⟨line: 5‿4⟩)‿(⊂ ⟨line: 2‿4⟩)
    Draw op ←
        spec ← ⟨commands: (outer , inner), brush: front, opacity: 3 ÷ 4, composite: op⟩
        (back std.graphics.canvas.Path spec).image.rgba
    pixels ← , Draw¨ std.text.Words "%s"
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write pixels
    0
`, strings.Join(modes, " ")))
	for _, flags := range bothModes {
		opts := append([]string{"--force", "--grant", "stdin", "--grant", "stdout"}, flags...)
		exe := env.build(t, program, "canvas", opts...)
		out := command{isolated: true, dir: env.root, stdin: input}.execute(t, exe)
		if len(out.stderr) != 0 || len(out.stdout) != len(expected) {
			t.Fatalf("got %d bytes, stderr %q", len(out.stdout), out.stderr)
		}
		for i, op := range modes {
			got, want := out.stdout[140*i:140*(i+1)], expected[140*i:140*(i+1)]
			if !bytes.Equal(got, want) {
				t.Fatalf("%s got %x want %x", op, got, want)
			}
		}
	}
}
