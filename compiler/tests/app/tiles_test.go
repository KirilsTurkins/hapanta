package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const tileFunctions = `
picture ← ⟨x: ℤ, y: ℤ, values: u8[·]⟩
energy ← ⟨x: ℤ, y: ℤ, sums: i32[·]⟩
file ReadFrame start ←
    prefix ← file[start…start + 8]
    stop ← (⍸ prefix = 10u8)[0]
    shape ← stop ↑ prefix
    sep ← (⍸ shape = 44u8)[0]
    x ← 10 ⊥ (sep ↑ shape) - 48u8
    y ← 10 ⊥ ((sep + 1) ↓ shape) - 48u8
    p ← start + 1 + stop
    end ← p + x × y
    ⟨x: x, y: y, values: file[p…end]⟩
Reduce image∷picture ←
    w ← image.x
    source ← (i32 ⍕ image.values).packed
    cols ← ⌊ w ÷ 2
    rows ← ⌊ image.y ÷ 2
    origins ← (2 × w) × ⍳ rows
    at ← , origins +⌜ 2 × ⍳ cols
    total ← source[at] + source[at + w] + source[at + 1] + source[at + 1 + w]
    ⟨x: cols, y: rows, sums: total⟩
Contrast reduced∷energy ←
    average ← (⊥ +/ reduced.sums) ÷ ≢ reduced.sums
    mask ← (⊥ reduced.sums) ≥ ⌈ average
    out ← {203u8 + ⍵}⌾_[⍸ mask] ([≢ mask] ▽ [0u8])
    reduced.y‿reduced.x ⍴ out
Panel bytes ←
    stride ← ⌊ (≢ bytes) ÷ 6
    Draw i ←
        frame ← bytes ReadFrame (stride × i)
        Contrast Reduce frame
    panels ← Draw⍤0 (2‿3 ⍴ ⍳ 6)
    , 0‿2‿1‿3 ⍉ panels
`

func TestTiledReductions(t *testing.T) {
	env := installed(t)
	src := env.write(t, tileFunctions+`
input ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
answer ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print answer ≡ Panel input
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Panel  tiled block mean")
	exes := []string{env.build(t, src, "native"), env.build(t, src, "scalar", "--scalar"), env.build(t, src, "plain", "--no-opt")}
	rng := rand.New(rand.NewSource(1687))
	for _, size := range [][2]int{{2, 2}, {3, 5}, {19, 6}, {31, 11}, {32, 7}, {63, 9}, {64, 8}, {65, 11}, {70, 7}, {129, 10}} {
		w, h := size[0], size[1]
		cols, rows := w/2, h/2
		data := []byte{}
		output := make([]byte, 6*cols*rows)
		for k := 0; k < 6; k++ {
			data = append(data, fmt.Sprintf("%d,%d\n", w, h)...)
			groups := make([]int, cols*rows)
			total := 0
			for y := 0; y < h; y++ {
				for x := 0; x < w; x++ {
					v := rng.Intn(256)
					if k == 0 {
						v = 0
					}
					if k == 1 {
						v = 255
					}
					if k == 2 {
						v = 10
					}
					data = append(data, byte(v))
					if x >= cols*2 || y >= rows*2 {
						continue
					}
					groups[(y/2)*cols+x/2] += v
					total += v
				}
			}
			for j, sum := range groups {
				if sum*len(groups) >= total {
					y := k/3*rows + j/cols
					x := k%3*cols + j%cols
					output[y*3*cols+x] = 203
				}
			}
		}
		var input strings.Builder
		for _, xs := range [][]byte{data, output} {
			for _, x := range xs {
				fmt.Fprintf(&input, "%d ", x)
			}
			input.WriteByte('\n')
		}
		for _, exe := range exes {
			env.success(t, exe, input.String(), "true")
		}
	}
	bad := strings.Replace(tileFunctions, "source[at + 1 + w]", "source[at + 1]", 1)
	excludeText(t, env.compiler(t, "explain", env.write(t, bad+"\n⎕ std.io.console.Print Panel b\"2,2\\n1234\"\n"), "--ir"), "Panel  tiled block mean")
}
