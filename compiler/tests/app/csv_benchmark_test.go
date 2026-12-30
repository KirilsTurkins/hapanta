package app

import (
	"flag"
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

var csvTiming = flag.Bool("csv-timing", false, "measure complete CSV calls for this and an optional previous compiler")

// Time parsing and validating all fields. The input and the independently
// specified matrix are built before any measurements. Both executables
// receive exactly the same bytes via the same Hapanta source.
func TestCSVBenchmark(t *testing.T) {
	if !*csvTiming {
		t.Skip("opt in with -csv-timing")
	}
	variants := buildTimedApps(t, "csv", *csvBaseline)
	target := directory(t, filepath.Dir(tool(t)), "timings")
	var samples strings.Builder
	fmt.Fprintln(&samples, "method,rows,bytes,variant,round,trial,calls,elapsed_ns,ns_per_byte")
	for _, tc := range []struct {
		name string
		size int
	}{
		{"plain", len("s1,149,strawberry,available\r\n")},
		{"quoted", len("\"a,\"\"1\"\"\",\"line\nend\",β,😀\r\n")},
		{"long", 1024 + len(",42,東京,ok\r\n")},
	} {
		for _, power := range []int{0, 7, 12} {
			n := tc.size << power
			calls := max(2, min(96, (512<<10)/n))
			times := sampleBatches(t, variants, tc.name, power, calls, n, 4, func(name string, round, trial int, ns int64, value float64) {
				fmt.Fprintf(&samples, "%s,%d,%d,%s,%d,%d,%d,%d,%.8f\n", tc.name, 1<<power, n, name, round, trial, calls, ns, value)
			})
			t.Logf("%s %d bytes: %.4f ns/byte", tc.name, n, times[0])
			if len(times) > 1 {
				t.Logf("previous %.4f ns/byte, relative speed %.3fx", times[1], times[1]/times[0])
			}
		}
	}
	save(t, filepath.Join(target, "csv-samples.csv"), samples.String())
}
