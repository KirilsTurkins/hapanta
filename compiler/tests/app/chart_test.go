package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Every scalar at each corner is in [-2, 2]. Twelfths represent all
// edge fractions exactly. Check ordering, zero and both saddle choices.
func TestContourCells(t *testing.T) {
	const runner = `Evaluate line ←
    cells ← (ℤ[4] std.formats.json.Decode std.text.Utf8 line).decoded
    chart ← ⊃ 0 std.ui.chart.Contours 2‿2 ⍴ cells
    values ← ⌊ 12 × , chart.segments
    0 = ≢ values : "empty"
    "," std.text.Join std.text.Show¨ values
`
	var inputs, want []string
	xy := [4][2]int{{0, 0}, {1, 0}, {1, 1}, {0, 1}}
	for k := range 625 {
		x := k
		var grid [4]int
		for i := range grid {
			grid[i] = x%5 - 2
			x /= 5
		}
		values := [4]int{grid[0], grid[1], grid[3], grid[2]}
		var edges []int
		for i, v := range values {
			if (v >= 0) != (values[(i+1)%4] >= 0) {
				edges = append(edges, i)
			}
		}
		if len(edges) == 4 && values[0]*values[2] < values[1]*values[3] {
			edges = []int{0, 3, 1, 2}
		}
		var coords []string
		for _, i := range edges {
			j := (i + 1) % 4
			for axis := range 2 {
				distance := xy[j][axis] - xy[i][axis]
				coord := 12*xy[i][axis] + 12*distance*values[i]/(values[i]-values[j])
				coords = append(coords, fmt.Sprint(coord))
			}
		}
		if len(coords) == 0 {
			coords = []string{"empty"}
		}
		inputs = append(inputs, workflowJSON(t, grid))
		want = append(want, strings.Join(coords, ","))
	}
	checkLineApplication(t, runner, inputs, want)
}

func TestHistogramBins(t *testing.T) {
	const runner = `shape ← ⟨edges: ℤ[·], values: ℤ[·]⟩
Evaluate line ←
    chart ← ⊃ std.ui.chart.Histogram (shape std.formats.json.Decode std.text.Utf8 line).decoded
    all ← [chart.underflow] , chart.counts , [chart.overflow]
    "," std.text.Join std.text.Show¨ all
`
	rng := rand.New(rand.NewSource(513))
	var inputs, want []string
	for i := range 128 {
		edges := []int{-23}
		for range 1 + i%19 {
			edges = append(edges, edges[len(edges)-1]+1+rng.Intn(10))
		}
		values := make([]int, 0)
		if i%7 != 0 {
			for _, e := range edges {
				values = append(values, e, e, e-1, e+1)
			}
			for range 10 + i {
				values = append(values, rng.Intn(140)-40)
			}
		}
		counts := make([]int, len(edges)+1)
		for _, v := range values {
			j := 0
			for j < len(edges) && v >= edges[j] {
				j++
			}
			if v == edges[len(edges)-1] {
				j--
			}
			counts[j]++
		}
		var result []string
		for _, c := range counts {
			result = append(result, fmt.Sprint(c))
		}
		inputs = append(inputs, workflowJSON(t, map[string]any{"edges": edges, "values": values}))
		want = append(want, strings.Join(result, ","))
	}
	checkLineApplication(t, runner, inputs, want)
}
