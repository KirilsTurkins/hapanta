package app

import (
	"bytes"
	"fmt"
	"path/filepath"
	"sort"
	"testing"
)

// All variants execute the same checked program. Hapanta measures only
// the call, including data movement and result construction. Validate the
// returned values outside that interval. A fresh process is used for each
// sequence. Only its first map incurs a possible cold context opening.
func BenchmarkDevicePlacement(b *testing.B) {
	source := filepath.Join("testdata", "placement.hap")
	off := command{env: []string{"HAPANTA_GPU=off"}}
	plan := command{}.execute(b, tool(b), "explain", source, "--grant", "timer", "--grant", "stdout")
	hardware := deviceName(string(plan.stdout))
	for _, mode := range []string{"CPU", "Auto", "Probe"} {
		b.Run(mode, func(b *testing.B) {
			exe := filepath.Join(b.TempDir(), "Measures.exe")
			options := []string{"build", source, "-o", exe, "--grant", "timer", "--grant", "stdout"}
			var cmd command
			if mode == "CPU" {
				cmd = off
			}
			if mode == "Probe" {
				if hardware == "" {
					b.Skip("no qualified local GPU")
				}
				options = append(options, "--gpu-probe")
			}
			cmd.execute(b, tool(b), options...)
			b.ResetTimer()
			for i := 0; i < b.N; i++ {
				measured := cmd.execute(b, exe)
				b.StopTimer()
				if mode == "Probe" && !bytes.Contains(measured.stderr, []byte(hardware+" executed lanes=")) {
					b.Fatalf("no native execution on %s: %.400s", hardware, measured.stderr)
				}
				if mode != "Probe" && len(measured.stderr) != 0 {
					b.Fatalf("unexpected output %.400s", measured.stderr)
				}
				reportDeviceTimings(b, measured.stdout, i == 0)
				b.StartTimer()
			}
		})
	}
}

func reportDeviceTimings(b *testing.B, out []byte, log bool) {
	b.Helper()
	reader := bytes.NewReader(out)
	var hz int64
	if _, err := fmt.Fscan(reader, &hz); err != nil || hz < 1 {
		b.Fatalf("missing counter frequency: %.200s", out)
	}
	if log {
		b.Logf("%12s %10s %14s %14s", "map", "lanes", "first (µs)", "median (µs)")
	}
	for _, n := range []int{3, 256, 8192, 65536} {
		for _, name := range []string{"Flip", "Blend", "Adjust", "Distance", "Square", "Tone", "Mix", "Invert"} {
			var label string
			if _, err := fmt.Fscan(reader, &label); err != nil || label != name {
				b.Fatalf("expected %s, got %q", name, label)
			}
			want := n * 4
			if name == "Invert" {
				want = n
			}
			var samples [7]float64
			for i := range samples {
				var ticks int64
				var lanes int
				if _, err := fmt.Fscan(reader, &ticks, &lanes); err != nil || ticks < 0 || lanes != want {
					b.Fatalf("%s, bad sample %d for %d lanes: %d %d %v", name, i, want, ticks, lanes, err)
				}
				samples[i] = float64(ticks) * 1e6 / float64(hz)
			}
			if log {
				sort.Float64s(samples[1:])
				b.Logf("%12s %10d %14.2f %14.2f", name, want, samples[0], (samples[3]+samples[4])/2)
			}
		}
	}
	var extra string
	if _, err := fmt.Fscan(reader, &extra); err == nil {
		b.Fatalf("extra sample %q", extra)
	}
}
