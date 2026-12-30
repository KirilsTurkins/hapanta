//go:build windows

package app

import (
	"flag"
	"fmt"
	"sort"
	"strconv"
	"strings"
	"testing"
)

var callCPU = flag.Int("call-cpu", -1, "allowed logical CPU for call timing, or -1 to inherit the process mask")
var callTiming = flag.Bool("call-timing", false, "report raw per-call times for checked dynamic calls")

// Same source sites and timer for short and long calls. Keep the
// clock pair as a separate observation. Never subtract it from a row.
const dispatchApp = `
Advance d ←
    s Step i ←
        d.input[i] < s.threshold : s
        ⟨threshold: d.next[i], hits: s.hits + 1⟩
    result ← ⟨threshold: 0i32, hits: 0⟩ Step/ ⍳ d.rows
    result.hits

⎕ clock Sample job ←
    Work ← job.operation
    data ← job.data
    ⟨ticks: start⟩ ↞ ⎕ clock std.time.Counter ⟨⟩
    result ← Work data
    ⟨ticks: finish⟩ ↞ ⎕ clock std.time.Counter ⟨⟩
    ⟨answer: result, ticks: finish - start⟩

⎕ clock Baseline ignored ←
    ⟨ticks: start⟩ ↞ ⎕ clock std.time.Counter ⟨⟩
    ⟨ticks: finish⟩ ↞ ⎕ clock std.time.Counter ⟨⟩
    ⟨answer: 0, ticks: finish - start⟩

⎕ clock Observe d ←
    d.control : ⎕ clock Baseline d
    ⎕ clock Sample d

⎕ config Measure s ←
    s.left = 0 : s.total
    lap ← ⎕ config.clock Observe config.job
    lap.answer ≢ config.expected : ↯ "incorrect dynamic call"
    ⎕ config Measure ⟨total: s.total + lap.ticks, left: s.left - 1⟩

⎕ clock Run config ←
    data ← ⟨rows: config.rows, input: config.x, next: config.next⟩
    job ← ⟨control: config.control, operation: Advance, data: data⟩
    total ← ⎕ ⟨clock: clock, expected: config.want, job: job⟩ Measure ⟨total: 0, left: config.calls⟩
    ⎕ std.io.console.Print total

⎕ Main env ⇐
    ⟨ticksPerSecond: hz⟩ ↞ ⎕ env.timer std.time.Frequency ⟨⟩
    hzOut ← ⎕ std.io.console.Print hz
    x ← (i32 ⍕ ⍳ 1024).packed
    next ← x + 7i32
`

func TestCallTiming(t *testing.T) {
	if !*callTiming {
		t.Skip("opt in with -call-timing")
	}
	if *callCPU >= 0 {
		defer bindTestCPU(t, *callCPU)()
	}
	t.Setenv("HAPANTA_WORKERS", "1")
	const rounds = 11
	const calls = 2048
	sizes := []int{-1, 0, 1, 16, 128, 1024}
	env := installed(t)
	var code strings.Builder
	code.WriteString(dispatchApp)
	var order []int
	for r := 0; r <= rounds; r++ {
		for j := range sizes {
			n := sizes[(j+r)%len(sizes)]
			fmt.Fprintf(&code, "    r%d ← ⎕ env.timer Run ⟨rows: %d, x: x, next: next, calls: %d, control: %t, want: %d⟩\n", len(order), max(0, n), calls, n < 0, (max(0, n)+6)/7)
			order = append(order, n)
		}
	}
	code.WriteString("    0\n")
	src := env.write(t, code.String())
	binary := env.build(t, src, "calls", "--grant", "timer", "--max256")
	output, errors := env.invoke(t, binary, "", 0)
	lines := strings.Fields(output)
	if len(lines) != 1+len(order) || errors != "" {
		t.Fatalf("bad timer report %q %q", output, errors)
	}
	read := func(s string) float64 {
		n, err := strconv.ParseUint(s, 10, 64)
		if err != nil || n == 0 {
			t.Fatalf("invalid tick count %q", s)
		}
		return float64(n)
	}
	hz := read(lines[0])
	samples := map[int][]float64{}
	for i, n := range order {
		ns := read(lines[i+1]) * 1e9 / hz / calls
		if i >= len(sizes) {
			samples[n] = append(samples[n], ns)
		}
	}
	for _, n := range sizes {
		a := samples[n]
		sort.Float64s(a)
		label := fmt.Sprintf("%d rows", n)
		if n < 0 {
			label = "clock pair"
		}
		t.Logf("%10s %6.2f ns median (%6.2f to %6.2f)", label, a[len(a)/2], a[0], a[len(a)-1])
	}
}
