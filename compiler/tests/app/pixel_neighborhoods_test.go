package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"testing"
)

// Use explicit rectangular neighborhoods with independent boundary clamps.
// No row prefixes, axis exchanges or separable passes enter the oracle.
func TestPixelWindows(t *testing.T) {
	const runner = `input ← ⟨width: ℤ, height: ℤ, radius: ℤ, pixels: text, toW: ℤ, toH: ℤ⟩
Evaluate line ←
    data ← (input std.formats.json.Decode std.text.Utf8 line).decoded
    bytes ← (std.bytes.Unhex data.pixels).bytes
    p ← ⟨width: data.width, height: data.height, rgba: bytes⟩
    gray ← data.height‿data.width ⍴ bytes[4 × ⍳ data.height × data.width]
    radius ← data.radius
    smooth ← (p std.image.filter.Blur radius).image.rgba
    dark ← , (radius std.image.morphology.Erode gray).plane
    light ← , (radius std.image.morphology.Dilate gray).plane
    contrast ← , std.image.histogram.Equalize gray
    reverse ← (p std.image.transform.Flip "width").image.rgba
    spin ← (p std.image.transform.Rotate 270).image.rgba
    opaque ← (std.image.Metadata p).info.opaque
    mask ← (p std.image.compose.Mask gray).image.rgba
    blend ← (p std.image.compose.Composite ⟨x: ¯1, y: 1, image: p⟩).image.rgba
    doubled ← (p std.image.transform.Resize ⟨width: (2 × data.width), height: data.height, method: "linear"⟩).image.rgba
    target ← ⟨width: data.toW, height: data.toH, method: "linear"⟩
    scaled ← (p std.image.transform.Resize target).image.rgba
    std.bytes.Hex scaled , smooth , dark , light , contrast , reverse , spin , mask , blend , doubled , [(u8 ⍕ ≢ ⍸ [opaque]).packed]
`
	var inputs, want []string
	rng := rand.New(rand.NewSource(711))
	for i := range 64 {
		w, h := 1+rng.Intn(10), 1+rng.Intn(9)
		if i%7 == 0 {
			w = 1
		}
		if i%9 == 0 {
			h = 1
		}
		r := []int{0, 1, 2, 3, 4, 7, 10, 15}[i%8]
		p := make([]byte, 4*w*h)
		rng.Read(p)
		for j := 3; j < len(p); j += 4 {
			if i%5 == 0 {
				p[j] = 255
			} else if (j/4)%3 == 0 {
				p[j] = 0
			}
			if i%8 == 0 {
				p[j-3] = 72
			}
		}
		tw, th := 1+rng.Intn(14), 1+rng.Intn(11)
		inputs = append(inputs, workflowJSON(t, map[string]any{"toW": tw, "toH": th, "width": w, "height": h, "radius": r, "pixels": hex.EncodeToString(p)}))
		at := func(x, y int) int { return 4 * (max(0, min(w-1, x)) + w*max(0, min(h-1, y))) }
		round := func(n, d int) byte { return byte((2*n + d) / (2 * max(1, d))) }
		count := (2*r + 1) * (2*r + 1)
		var hist [256]int
		for j := 0; j < len(p); j += 4 {
			hist[p[j]]++
		}
		first := 0
		for first < 256 && hist[first] == 0 {
			first++
		}
		for j := 1; j < 256; j++ {
			hist[j] += hist[j-1]
		}
		smooth := make([]byte, len(p))
		dark, light, eq := make([]byte, w*h), make([]byte, w*h), make([]byte, w*h)
		flip, spin, mask := make([]byte, len(p)), make([]byte, len(p)), make([]byte, len(p))
		blend := append([]byte(nil), p...)
		resize := make([]byte, 2*len(p))
		opaque := byte(1)
		for y := range h {
			for x := range w {
				j := at(x, y)
				var sum [3]int
				lo, hi := byte(255), byte(0)
				for yy := y - r; yy <= y+r; yy++ {
					for xx := x - r; xx <= x+r; xx++ {
						k := at(xx, yy)
						for c := range 3 {
							sum[c] += int(p[k+c])
						}
						lo, hi = min(lo, p[k]), max(hi, p[k])
					}
				}
				for c := range 3 {
					smooth[j+c] = round(sum[c], count)
				}
				smooth[j+3] = p[j+3]
				if p[j+3] != 255 {
					opaque = 0
				}
				dark[j/4], light[j/4] = lo, hi
				eq[j/4] = p[j]
				if hist[first] != w*h {
					eq[j/4] = round(255*(hist[p[j]]-hist[first]), w*h-hist[first])
				}
				copy(flip[at(w-1-x, y):], p[j:j+4])
				copy(spin[4*((w-1-x)*h+y):], p[j:j+4])
				copy(mask[j:], p[j:j+4])
				mask[j+3] = round(int(p[j+3])*int(p[j]), 255)
				if x < w-1 && y > 0 {
					k := at(x+1, y-1)
					a, b := int(p[k+3])*255, int(p[j+3])*(255-int(p[k+3]))
					for c := range 3 {
						blend[j+c] = round(a*int(p[k+c])+b*int(p[j+c]), a+b)
					}
					blend[j+3] = round(a+b, 255)
				}
				for side := range 2 {
					k := at(x+2*side-1, y)
					a, b := 3*int(p[j+3]), int(p[k+3])
					for c := range 3 {
						resize[2*j+4*side+c] = round(a*int(p[j+c])+b*int(p[k+c]), a+b)
					}
					resize[2*j+4*side+3] = round(a+b, 4)
				}
			}
		}
		// Compute the four area weights directly as integer products.
		// Centering an output sample can put its left edge below zero.
		scaled := make([]byte, 0, 4*tw*th)
		axis := func(idx, src, dst int) (int, int) {
			v := (2*idx+1)*src - dst
			q := v / (2 * dst)
			if v < 0 {
				q = -1
			}
			return q, v - 2*dst*q
		}
		for y := range th {
			top, dy := axis(y, h, th)
			for x := range tw {
				left, dx := axis(x, w, tw)
				var sums [4]int
				for yy, wy := range []int{2*th - dy, dy} {
					for xx, wx := range []int{2*tw - dx, dx} {
						j := at(left+xx, top+yy)
						a := wx * wy * int(p[j+3])
						for c := range 3 {
							sums[c] += a * int(p[j+c])
						}
						sums[3] += a
					}
				}
				for c := range 3 {
					scaled = append(scaled, round(sums[c], sums[3]))
				}
				scaled = append(scaled, round(sums[3], 4*tw*th))
			}
		}
		want = append(want, fmt.Sprintf("%x%x%x%x%x%x%x%x%x%x%02x", scaled, smooth, dark, light, eq, flip, spin, mask, blend, resize, opaque))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Exhaust all 3x3 patterns, including diagonal-only and one-cell
// bridges. A queue gives independent labels in first-seen order.
func TestPixelLabels(t *testing.T) {
	const runner = `
Evaluate word ←
    plane ← 3‿3 ⍴ 0u8 ≠ (std.bytes.Unhex word).bytes
    Results k ←
        r ← (k std.image.features.Components plane).regions
        (u8 ⍕ ([r.count] , , r.labels)).packed
    std.bytes.Hex (Results 4) , Results 8
`
	var inputs, want []string
	for bits := range 512 {
		cells := make([]byte, 9)
		for i := range cells {
			cells[i] = byte(bits >> i & 1)
		}
		var out []byte
		for _, conn := range []int{4, 8} {
			labels := make([]byte, len(cells))
			count := byte(0)
			for start := range cells {
				if cells[start] == 0 || labels[start] != 0 {
					continue
				}
				count++
				labels[start] = count
				todo := []int{start}
				for len(todo) > 0 {
					j := todo[0]
					todo = todo[1:]
					for dy := -1; dy <= 1; dy++ {
						for dx := -1; dx <= 1; dx++ {
							if conn == 4 && dx*dy != 0 {
								continue
							}
							x, y := j%3+dx, j/3+dy
							if x < 0 || x >= 3 || y < 0 || y >= 3 {
								continue
							}
							k := 3*y + x
							if cells[k] == 0 || labels[k] != 0 {
								continue
							}
							labels[k] = count
							todo = append(todo, k)
						}
					}
				}
			}
			out = append(out, count)
			out = append(out, labels...)
		}
		inputs = append(inputs, hex.EncodeToString(cells))
		want = append(want, hex.EncodeToString(out))
	}
	checkLineApplication(t, runner, inputs, want)
}
