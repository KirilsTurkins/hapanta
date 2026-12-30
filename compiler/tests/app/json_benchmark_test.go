package app

import (
	"flag"
	"fmt"
	"path/filepath"
	"slices"
	"strings"
	"testing"
)

var jsonTiming = flag.Bool("json-timing", false, "time complete, checked JSON decodes")
var jsonMethods = flag.String("json-methods", "plain,escape,integers,words,flags,objects", "JSON workflows to time")

func TestJSONBenchmark(t *testing.T) {
	if !*jsonTiming {
		t.Skip("opt in with -json-timing")
	}
	variants := buildTimedApps(t, "json", *jsonBaseline)
	target := directory(t, filepath.Dir(tool(t)), "timings")
	var samples strings.Builder
	fmt.Fprintln(&samples, "method,items,bytes,variant,round,trial,calls,elapsed_ns,ns_per_byte")
	for _, tc := range []struct {
		name, wire string
		list       bool
		power      int
	}{
		{"plain", "abcdEFGH", false, 14},
		{"escape", `blå\n\"\uD83C\uDF0D`, false, 8},
		{"integers", "-17529", true, 10},
		{"words", `"fruit-β"`, true, 10},
		{"flags", "true", true, 10},
		{"objects", `{"active":true,"id":17529,"name":"fruit-β"}`, true, 8},
	} {
		if !slices.Contains(strings.Split(*jsonMethods, ","), tc.name) {
			continue
		}
		for _, power := range []int{0, tc.power} {
			n := 1 << power
			size := 2 + n*len(tc.wire)
			if tc.list {
				size += n - 1
			}
			calls := max(1, min(48, 1024/n))
			times := sampleBatches(t, variants, tc.name, power, calls, size, 4, func(name string, round, trial int, ns int64, value float64) {
				fmt.Fprintf(&samples, "%s,%d,%d,%s,%d,%d,%d,%d,%.8f\n", tc.name, n, size, name, round, trial, calls, ns, value)
			})
			if len(times) > 1 {
				t.Logf("%s %d B current %.3f previous %.3f ns/byte speed %.3fx", tc.name, size, times[0], times[1], times[1]/times[0])
			} else {
				t.Logf("%s %d B current %.3f ns/byte", tc.name, size, times[0])
			}
		}
	}
	if strings.Count(samples.String(), "\n") <= 1 {
		t.Fatal("no benchmarks selected")
	}
	save(t, filepath.Join(target, "json-samples.csv"), samples.String())
}
