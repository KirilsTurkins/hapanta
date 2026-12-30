package app

import (
	"flag"
	"fmt"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

var tableTiming = flag.Bool("table-timing", false, "measure verified map and table operations")
var tablePrevious = flag.String("table-baseline", "", "optional previous compiler for map and table timings")
var tableMethods = flag.String("table-methods", "join,build,lookup,group", "map and table operations to time")
var storeTiming = flag.Bool("store-timing", false, "measure verified in-memory key-value operations")
var storeMethods = flag.String("store-methods", "load,replace,exchange,build", "store operations to time")

var unicodeTiming = flag.Bool("unicode-timing", false, "measure full Unicode transformations")
var unicodeBaseline = flag.String("unicode-baseline", "", "previous compiler for Unicode timings")
var unicodeMethods = flag.String("unicode-methods", "ascii,fold,cluster,clean,compose,decompose", "text transformation workloads")

func TestUnicodeBenchmark(t *testing.T) {
	if !*unicodeTiming {
		t.Skip("opt in with -unicode-timing")
	}
	timeOperations(t, "unicode", *unicodeBaseline, *unicodeMethods)
}

type timedApp struct{ name, exe string }

func buildTimedApps(t *testing.T, name, previous string) []timedApp {
	t.Helper()
	variants := []timedApp{{"current", tool(t)}}
	if previous != "" {
		variants = append(variants, timedApp{"previous", previous})
	}
	root := t.TempDir()
	src := timingSource(t, name)
	for j, v := range variants {
		exe := filepath.Join(root, v.name+".exe")
		execute(t, false, v.exe, "build", src, "-o", exe, "--grant", "argv", "--grant", "timer")
		variants[j].exe = exe
	}
	return variants
}

// Rotate the first compiler every round. A nonzero exit means an
// incorrect result even when the program printed some timings already.
func sampleBatches(t *testing.T, variants []timedApp, method string, size, calls, units, rounds int, record func(string, int, int, int64, float64)) []float64 {
	t.Helper()
	times := make([][]float64, len(variants))
	for round := 0; round < rounds; round++ {
		for j := range variants {
			k := (j + round) % len(variants)
			variant := variants[k]
			out := execute(t, false, variant.exe, method, strconv.Itoa(size), strconv.Itoa(calls))
			values := strings.Fields(out)
			if len(values) != 3 {
				t.Fatalf("invalid timings %q", out)
			}
			for trial, s := range values {
				ns, err := strconv.ParseInt(s, 10, 64)
				if err != nil || ns <= 0 {
					t.Fatalf("invalid duration %q", s)
				}
				value := float64(ns) / float64(calls*units)
				times[k] = append(times[k], value)
				record(variant.name, round, trial, ns, value)
			}
		}
	}
	medians := make([]float64, len(times))
	for i, series := range times {
		medians[i] = medianSample(series)
	}
	return medians
}

func TestTableBenchmark(t *testing.T) {
	if !*tableTiming {
		t.Skip("opt in with -table-timing")
	}
	timeOperations(t, "tables", *tablePrevious, *tableMethods)
}

func TestStoreBenchmark(t *testing.T) {
	if !*storeTiming {
		t.Skip("opt in with -store-timing")
	}
	timeOperations(t, "store", *storeBaseline, *storeMethods)
}

func timeOperations(t *testing.T, name, previous, methods string) {
	t.Helper()
	variants := buildTimedApps(t, name, previous)
	target := directory(t, filepath.Dir(tool(t)), "timings")
	var samples strings.Builder
	fmt.Fprintln(&samples, "method,rows,variant,round,trial,calls,elapsed_ns,ns_per_unit")
	for _, method := range strings.Split(methods, ",") {
		for _, n := range []int{4, 128, 4096} {
			units := n
			if method == "lookup" || (name == "store" && method != "build") {
				units = 1
			}
			calls := max(1, min(500, 4096/units))
			times := sampleBatches(t, variants, method, n, calls, units, 4, func(name string, round, trial int, ns int64, value float64) {
				fmt.Fprintf(&samples, "%s,%d,%s,%d,%d,%d,%d,%.8f\n", method, n, name, round, trial, calls, ns, value)
			})
			if len(times) > 1 {
				t.Logf("%s %d current %.3f previous %.3f ns/unit speed %.3fx", method, n, times[0], times[1], times[1]/times[0])
			} else {
				t.Logf("%s %d current %.3f ns/unit", method, n, times[0])
			}
		}
	}
	save(t, filepath.Join(target, name+"-samples.csv"), samples.String())
}
