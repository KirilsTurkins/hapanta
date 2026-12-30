package app

import (
	"fmt"
	"math"
	"strings"
	"testing"
)

// Drive the recurrence at a fixed count and compare it with the closed-form
// exponential. No host scheduler, timers or platform-dependent counters.
func TestResourceLoad(t *testing.T) {
	env := installed(t)
	var suite strings.Builder
	suite.WriteString(`Step state ←
    state.left = 0 : state.values
    ⟨load: v⟩ ↞ state.values std.os.resource.Load state.count
    Step state ∪ ⟨values: v, left: state.left - 1⟩
`)
	samples := []int{1, 2, 12, 60, 180, 720, 3600}
	for _, ticks := range samples {
		target := func(seconds float64) float64 {
			return 5 + (23-5)*math.Exp(-5*float64(ticks)/seconds)
		}
		fmt.Fprintf(&suite, `
"Sample the resource curve for %d periods" ⊨
    start ← 23f64‿23f64‿23f64
    want ← %.17ff64‿%.17ff64‿%.17ff64
    actual ← Step ⟨count: 5, values: start, left: %d⟩
    actual ⍰ f64[3]
    ∧/ (∣ actual - want) < 0.000000000001f64
`, ticks, target(60), target(300), target(900), ticks)
	}
	file := env.write(t, suite.String())
	for _, mode := range bothModes {
		env.test(t, file, len(samples), mode...)
	}
}
