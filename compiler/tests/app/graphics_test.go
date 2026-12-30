package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Use integer bilinear weights independently of the library's gathering and
// row handling. Sample across the clamped edges, including singleton axes.
func TestTextureCoordinates(t *testing.T) {
	const runner = `shape ← ⟨width: ℤ, height: ℤ, pixels: text, uv: ℤ[·]⟩
Evaluate line ←
    p ← (shape std.formats.json.Decode std.text.Utf8 line).decoded
    input ← ⟨width: p.width, height: p.height, rgba: (std.bytes.Unhex p.pixels).bytes⟩
    coords ← (⌊ (≢ p.uv) ÷ 2)‿2 ⍴ p.uv
    Sample name ←
        t ← (std.graphics.texture.Create ⟨image: input, filter: name⟩).texture
        got ← (t std.graphics.texture.Sample coords).color
        each ← {(t std.graphics.texture.Sample ⍵).color}⍤1 coords
        got ≢ each : "rank mismatch"
        std.bytes.Hex , got
    (Sample "nearest") , "/" , Sample "linear"
`
	rng := rand.New(rand.NewSource(2023))
	var inputs, want []string
	for i := range 64 {
		w, h := 1+i%8, 1+i/8
		pixels := make([]byte, 4*w*h)
		for j := range pixels {
			pixels[j] = byte(rng.Intn(256))
		}
		uv := []int{0, 0, 65535, 65535, 32767, 32768, 32768, 32767, 65536, -1, -1, 65536, 1, 1}
		for range 24 {
			uv = append(uv, rng.Intn(70000)-2000, rng.Intn(70000)-2000)
		}
		var a, b []byte
		const base = 65535
		for j := 0; j < len(uv); j += 2 {
			x := min(base, max(uv[j], 0)) * (w - 1)
			y := min(base, max(uv[j+1], 0)) * (h - 1)
			nearest := 4 * ((x+base/2)/base + w*((y+base/2)/base))
			a = append(a, pixels[nearest:nearest+4]...)
			for c := range 4 {
				sum := 0
				for r, wy := range []int{base - y%base, y % base} {
					for s, wx := range []int{base - x%base, x % base} {
						index := min(w-1, s+x/base) + w*min(h-1, r+y/base)
						sum += int(pixels[4*index+c]) * wx * wy
					}
				}
				b = append(b, byte((sum+base*base/2)/(base*base)))
			}
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"width": w, "height": h, "pixels": hex.EncodeToString(pixels), "uv": uv}))
		want = append(want, fmt.Sprintf("%x/%x", a, b))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Evaluate three signed area functions at each integer sample. This checks
// clipped scanlines and strict depth comparisons for both winding orders.
func TestTriangleCoverage(t *testing.T) {
	const runner = `black ← 0u8‿0u8‿0u8‿255u8
target ← (std.graphics.render.Target ⟨width: 9, height: 7, color: black⟩).target
clipped ← target ∪ ⟨depth: ([63] ▽ [0r1])⟩
shader ← (std.graphics.shader.Compile "invert").shader
Evaluate line ←
    positions ← (ℤ[9] std.formats.json.Decode std.text.Utf8 line).decoded
    mesh ← ⟨positions: positions, indices: 0‿1‿2⟩
    spec ← ⟨mesh: mesh, color: black, shader: shader⟩
    picture ← (clipped std.graphics.render.Draw spec).target.image
    std.bytes.Hex picture.rgba[4 × ⍳ 63]
`
	rng := rand.New(rand.NewSource(831))
	var inputs, want []string
	for i := range 128 {
		var p [9]int
		for j := 0; j < len(p); j += 3 {
			p[j], p[j+1], p[j+2] = rng.Intn(20)-6, rng.Intn(16)-5, rng.Intn(9)-4
		}
		if i%7 == 0 {
			p[4] = p[1]
		}
		if i%11 == 0 {
			p[3] = p[0]
			p[4] = p[1]
		}
		edge := func(a, b, x, y int) int {
			return (p[b]-p[a])*(y-p[a+1]) - (p[b+1]-p[a+1])*(x-p[a])
		}
		area := edge(0, 3, p[6], p[7])
		var out []byte
		for y := range 7 {
			for x := range 9 {
				u, v, w := edge(3, 6, x, y), edge(6, 0, x, y), edge(0, 3, x, y)
				z := u*p[2] + v*p[5] + w*p[8]
				var c byte
				if area != 0 && u*area >= 0 && v*area >= 0 && w*area >= 0 && z*area < 0 {
					c = 255
				}
				out = append(out, c)
			}
		}
		inputs = append(inputs, workflowJSON(t, p))
		want = append(want, hex.EncodeToString(out))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Compare clustering against a direct lookup of the first vertex in each
// grid cell. Negative coordinates must round toward negative infinity.
func TestVertexClusters(t *testing.T) {
	const runner = `spec ← ⟨positions: ℤ[·], indices: ℤ[·], cell: ℤ⟩
Evaluate line ←
    mesh ← (spec std.formats.json.Decode std.text.Utf8 line).decoded
    result ← std.graphics.mesh.Simplify mesh
    ("collapsed" ⍙ result).exists : "collapsed"
    tri ← (std.graphics.mesh.Triangles result.mesh).triangles
    "," std.text.Join std.text.Show¨ , tri
`
	rng := rand.New(rand.NewSource(379))
	var inputs, want []string
	for i := range 96 {
		cell := 1 + i%10
		var positions, indices []int
		clusters := map[[3]int]int{}
		var rep []int
		for j := range 3 + rng.Intn(24) {
			var key [3]int
			for k := range 3 {
				x := rng.Intn(11) - 5
				positions = append(positions, x)
				key[k] = x / cell
				if x%cell < 0 {
					key[k]--
				}
			}
			if _, ok := clusters[key]; !ok {
				clusters[key] = j
			}
			rep = append(rep, clusters[key])
		}
		var values []string
		for range 1 + rng.Intn(12) {
			a, b, c := rng.Intn(len(rep)), rng.Intn(len(rep)), rng.Intn(len(rep))
			indices = append(indices, a, b, c)
			a, b, c = rep[a], rep[b], rep[c]
			if a == b || b == c || a == c {
				continue
			}
			for _, vertex := range []int{a, b, c} {
				for _, x := range positions[3*vertex : 3*vertex+3] {
					values = append(values, fmt.Sprint(x))
				}
			}
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"positions": positions, "indices": indices, "cell": cell}))
		if len(values) == 0 {
			values = []string{"collapsed"}
		}
		want = append(want, strings.Join(values, ","))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Evaluate the Bernstein form with integers. The production curve uses
// Horner coefficients and must round ties toward positive infinity.
func TestCubicPaths(t *testing.T) {
	const runner = `shape ← ⟨steps: ℤ, points: ℤ[8]⟩
Evaluate line ←
    p ← (shape std.formats.json.Decode std.text.Utf8 line).decoded
    out ← (p.steps std.graphics.vector.Bezier p.points).points
    "," std.text.Join std.text.Show¨ out
`
	rng := rand.New(rand.NewSource(141))
	var inputs, want []string
	for i := range 96 {
		n := 1 + i%32
		var p [8]int
		for j := range p {
			p[j] = rng.Intn(61) - 30
		}
		var result []string
		denom := n * n * n
		for b := 0; b <= n; b++ {
			a := n - b
			for c := range 2 {
				sum := p[c]*a*a*a + 3*p[c+2]*a*a*b + 3*p[c+4]*a*b*b + p[c+6]*b*b*b
				q, r := sum/denom, sum%denom
				if 2*r >= denom {
					q++
				} else if 2*r < -denom {
					q--
				}
				result = append(result, fmt.Sprint(q))
			}
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"steps": n, "points": p}))
		want = append(want, strings.Join(result, ","))
	}
	checkLineApplication(t, runner, inputs, want)
}

// Enumerate all permitted break sets for short sequences. Compare costs
// and break positions, including zero heights and ties.
func TestPageBreaks(t *testing.T) {
	const runner = `shape ← ⟨room: ℤ, heights: ℤ[·], keep: flag[·], penalties: ℤ[·], cost: ℤ, last: ℤ⟩
Evaluate line ←
    p ← (shape std.formats.json.Decode std.text.Utf8 line).decoded
    Block i ← ⊂ ⟨height: p.heights[i], keep: p.keep[i], penalty: p.penalties[i]⟩
    result ← std.graphics.layout.Paginate ⟨height: p.room, blocks: Block¨ ⍳ ≢ p.heights, pageCost: p.cost, lastPercent: p.last⟩
    ("infeasible" ⍙ result).exists : "infeasible"
    (std.text.Show result.pages.cost) , "/" , "," std.text.Join std.text.Show¨ result.pages.ends
`
	rng := rand.New(rand.NewSource(511))
	var inputs, want []string
	for i := range 96 {
		n, room := 1+i%9, 4+rng.Intn(9)
		cost, last := rng.Intn(13), []int{0, 35, 100, 150}[i%4]
		heights, keep, penalties := make([]int, n), make([]bool, n), make([]int, n)
		for j := range n {
			heights[j] = rng.Intn(room + 1)
			keep[j] = rng.Intn(4) == 0
			penalties[j] = rng.Intn(6)
		}
		best := -1
		var answer string
		var search func(int, int, []string)
		search = func(start, paid int, ends []string) {
			left := room
			for j := start; j < n; j++ {
				left -= heights[j]
				if left < 0 {
					return
				}
				if j+1 < n && keep[j] {
					continue
				}
				end := append(ends, fmt.Sprint(j+1))
				subtotal := paid + cost + penalties[j]
				if j+1 < n {
					search(j+1, subtotal+left*left, end)
					continue
				}
				total := subtotal + last*left*left/100
				if best < 0 || total < best {
					best = total
					answer = fmt.Sprint(total) + "/" + strings.Join(end, ",")
				}
			}
		}
		search(0, 0, nil)
		if best < 0 {
			answer = "infeasible"
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"room": room, "heights": heights, "keep": keep, "penalties": penalties, "cost": cost, "last": last}))
		want = append(want, answer)
	}
	checkLineApplication(t, runner, inputs, want)
}

// Check inclusive disk edges, half-open rectangles and exact endpoint
// rounding in one pass over the whole reference image.
func TestCanvasSpans(t *testing.T) {
	const runner = `shape ← ⟨x: ℤ, y: ℤ, w: ℤ, h: ℤ, r: ℤ, a: ℤ[2], b: ℤ[2]⟩
base ← (std.graphics.canvas.Create ⟨width: 11, height: 7, color: 0u8‿0u8‿0u8‿0u8⟩).image
Evaluate line ←
    p ← (shape std.formats.json.Decode std.text.Utf8 line).decoded
    g ← (base std.graphics.canvas.Gradient ⟨from: p.a, to: p.b, first: 3u8‿4u8‿245u8‿70u8, last: 254u8‿5u8‿40u8‿120u8⟩).image
    r ← (g std.graphics.canvas.Rectangle ⟨x: p.x, y: p.y, width: p.w, height: p.h, color: 4u8‿1u8‿4u8‿5u8⟩).image
    d ← (r std.graphics.canvas.Circle ⟨x: p.x, y: p.y, radius: p.r, color: 30u8‿40u8‿50u8‿255u8⟩).image
    std.bytes.Hex d.rgba
`
	var inputs, want []string
	rng := rand.New(rand.NewSource(714))
	for i := range 96 {
		x, y := rng.Intn(24)-7, rng.Intn(21)-7
		w, h, r := rng.Intn(15), rng.Intn(10), i%8
		a := [2]int{rng.Intn(23) - 6, rng.Intn(21) - 6}
		b := [2]int{rng.Intn(23) - 6, rng.Intn(21) - 6}
		if a == b {
			b[0]++
		}
		dx, dy := b[0]-a[0], b[1]-a[1]
		denom := dx*dx + dy*dy
		var raw []byte
		for v := range 7 {
			for u := range 11 {
				px, py := u-x, v-y
				if px*px+py*py <= r*r {
					raw = append(raw, 30, 40, 50, 255)
					continue
				}
				if px >= 0 && px < w && py >= 0 && py < h {
					raw = append(raw, 4, 1, 4, 5)
					continue
				}
				f := min(denom, max(0, (u-a[0])*dx+(v-a[1])*dy))
				for j, lo := range []int{3, 4, 245, 70} {
					hi := []int{254, 5, 40, 120}[j]
					raw = append(raw, byte((lo*(denom-f)+hi*f+denom/2)/denom))
				}
			}
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"x": x, "y": y, "w": w, "h": h, "r": r, "a": a, "b": b}))
		want = append(want, hex.EncodeToString(raw))
	}
	checkLineApplication(t, runner, inputs, want)
}
