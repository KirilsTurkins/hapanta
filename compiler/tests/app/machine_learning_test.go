package app

import (
	"fmt"
	"math"
	"strconv"
	"strings"
	"testing"
)

// Compare the two differentiation directions with independently evaluated
// partials, and check learning primitives against direct scalar algorithms.
func TestMachineLearning(t *testing.T) {
	env := installed(t)
	var src strings.Builder
	scalar := func(x float64) string {
		return strings.ReplaceAll(strconv.FormatFloat(x, 'f', -1, 64), "-", "¯") + "f64"
	}
	vector := func(xs []float64) string {
		cells := make([]string, len(xs))
		for i, v := range xs {
			cells[i] = scalar(v)
		}
		return strings.Join(cells, "‿")
	}
	src.WriteString(`x Near y ← ∧/ , (∣ x - y) < 0.00000001f64
ops ← [
    ⟨op: "mul", a: 0, b: 1⟩ ⋄ ⟨op: "sin", a: 3, b: 0⟩ ⋄ ⟨op: "exp", a: 0, b: 0⟩ ⋄
    ⟨op: "add", a: 4, b: 5⟩ ⋄ ⟨op: "add", a: 1, b: 2⟩ ⋄ ⟨op: "div", a: 6, b: 7⟩ ⋄
    ⟨op: "mul", a: 0, b: 0⟩ ⋄ ⟨op: "mul", a: 1, b: 1⟩ ⋄ ⟨op: "add", a: 9, b: 10⟩ ⋄
    ⟨op: "log", a: 11, b: 0⟩ ⋄ ⟨op: "pow", a: 0, b: 1⟩
]
Graph x ← ⟨x: x, constants: [2f64], steps: ops, outputs: 8‿12‿13⟩
`)
	count := 0
	start := func(name string) { count++; fmt.Fprintf(&src, "\n%q ⊨\n", name) }
	line := func(format string, args ...any) { fmt.Fprintf(&src, "    "+format+"\n", args...) }
	for _, x := range []float64{0.25, 1, 1.875} {
		for _, y := range []float64{-1.25, 0, 1.5} {
			start(fmt.Sprintf("Analytic products at %g, %g", x, y))
			c := math.Cos(x * y)
			d := y + 2
			u := math.Sin(x*y) + math.Exp(x)
			h := math.Pow(x, y)
			r := x*x + y*y
			dx := []float64{(c*y + math.Exp(x)) / d, 2 * x / r, y * math.Pow(x, y-1)}
			dy := []float64{(c*x*d - u) / (d * d), 2 * y / r, h * math.Log(x)}
			tangent := make([]float64, 3)
			for i := range tangent {
				tangent[i] = dx[i]*2 - dy[i]
			}
			dot := func(v []float64) float64 { return -3*v[0] + v[1] + 0.5*v[2] }
			line("p ← Graph %s‿%s", scalar(x), scalar(y))
			line("j ← (std.math.autodiff.Jacobian p).jacobian")
			line("j.value Near %s", vector([]float64{u / d, math.Log(r), h}))
			line("j.derivative Near ⍉ [%s ⋄ %s]", vector(dx), vector(dy))
			line("(p std.math.autodiff.JVP 2f64‿¯1f64).jvp.product Near %s", vector(tangent))
			line("(p std.math.autodiff.VJP ¯3f64‿1f64‿0.5f64).vjp.product Near %s‿%s", scalar(dot(dx)), scalar(dot(dy)))
			line("t ← (std.math.autodiff.Linearize p).linear")
			line("Pull ← t.pull")
			line("Push ← t.push")
			line("t.value Near j.value")
			line("(Push 0f64‿1f64).product Near %s", vector(dy))
			line("(Pull 1f64‿0f64‿0f64).product Near %s‿%s", scalar(dx[0]), scalar(dy[0]))
			line("(Pull 0f64‿1f64‿0f64).product Near %s‿%s", scalar(dx[1]), scalar(dy[1]))
		}
	}
	start("Repeated adaptive updates use the previous moments and parameter")
	line("s0 ← (std.ml.optimizer.Start [2f64]).state")
	w, m, v := 2.0, 0.0, 0.0
	for j, g := range []float64{0, 3, -7, 0.1, -0.75, 2} {
		k := j + 1
		m = 0.8*m + 0.2*g
		v = 0.9*v + 0.1*g*g
		ghat := m / (1 - math.Pow(0.8, float64(k)))
		vhat := v / (1 - math.Pow(0.9, float64(k)))
		w -= 0.02 * (ghat/(math.Sqrt(vhat)+1e-8) + 0.01*w)
		line("s%d ← (s%d std.ml.optimizer.AdamW ⟨rate: 0.02f64, beta1: 0.8f64, beta2: 0.9f64, epsilon: 0.00000001f64, weightDecay: 0.01f64, gradient: [%s]⟩).state", k, j, scalar(g))
		line("s%d.parameters[0] Near %s", k, scalar(w))
	}
	start("Three-dimensional convolution across multiple input channels")
	x := make([]float64, 2*2*3*4)
	for i := range x {
		x[i] = float64((5*i+2)%13) - 5
	}
	weights := make([]float64, 2*2*2*2)
	for i := range weights {
		weights[i] = float64((i*i+3*i+1)%7) - 2
	}
	var expected []float64
	for oy := 0; oy < 2; oy++ {
		for ox := 0; ox < 2; ox++ {
			var sum float64
			for ch := 0; ch < 2; ch++ {
				for dz := 0; dz < 2; dz++ {
					for dy := 0; dy < 2; dy++ {
						for dx := 0; dx < 2; dx++ {
							at := ((ch*2+dz)*3+oy+dy)*4 + ox*2 + dx
							sum += x[at] * weights[((ch*2+dz)*2+dy)*2+dx]
						}
					}
				}
			}
			expected = append(expected, sum)
		}
	}
	line("a ← 1‿2‿2‿3‿4 ⍴ %s", vector(x))
	line("kernel ← 1‿2‿2‿2‿2 ⍴ %s", vector(weights))
	line("c ← (std.ml.tensor.Convolve ⟨input: a, kernel: kernel, stride: 1‿1‿2⟩).tensor")
	line("(⍴ c) ≡ 1‿1‿1‿2‿2")
	line("(, c) Near %s", vector(expected))

	start("ROC area matches pairwise concordance including half credit for ties")
	scores := []float64{0, 0, 2, 1, 3, 7, 6, 6, 4}
	var wins, pairs float64
	for i, a := range scores {
		if i%2 == 0 {
			continue
		}
		for j, b := range scores {
			if j%2 != 0 {
				continue
			}
			pairs++
			if a > b {
				wins++
			} else if a == b {
				wins += .5
			}
		}
	}
	line("curve ← ((2 ∣ ⍳ 9) std.ml.metrics.ROC %s).curve", vector(scores))
	line("(std.ml.metrics.AUC curve).auc Near %s", scalar(wins/pairs))
	start("Fitting only the training partition preserves an affine response")
	src.WriteString(`    x ← 10‿1 ⍴ ⍳ 10
    y ← (f64 ⍕ 1 + 3 × ⍳ 10).packed
    Score fold ←
        ⟨standardized: data⟩ ↞ std.ml.preprocessing.Standardize x[fold.train]
        ⟨model: f⟩ ↞ std.ml.regression.Ridge ⟨x: data.values, y: y[fold.train], lambda: 0f64⟩
        ⟨values: query⟩ ↞ data.model std.ml.preprocessing.Transform x[fold.test]
        ⟨values: prediction⟩ ↞ f std.ml.regression.Predict query
        ⟨loss: loss⟩ ↞ y[fold.test] std.ml.loss.MSE prediction
        ⟨score: loss.value⟩
    report ← (std.ml.validation.CrossValidate ⟨score: Score, k: 4, count: 10, seed: 33⟩).validation
    report.mean Near 0f64
    4 = ≢ report.scores
`)
	start("Ill-shaped and invalid queries fail before model use")
	line("p ← Graph 1f64‿¯2f64")
	line("(\"invalid\" ⍙ std.math.autodiff.Jacobian p).exists")
	line("(\"invalid\" ⍙ std.ml.validation.TrainTestSplit ⟨seed: 1, count: 4, testSize: 0⟩).exists")
	line("s ← (std.ml.optimizer.Start [1f64]).state")
	line("(\"invalid\" ⍙ s std.ml.optimizer.SGD ⟨rate: 0f64, gradient: [0f64], momentum: 0f64⟩).exists")
	path := env.write(t, src.String())
	for _, mode := range bothModes {
		env.test(t, path, count, mode...)
	}
}
