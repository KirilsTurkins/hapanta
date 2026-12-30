package app

import (
	"encoding/base64"
	"encoding/binary"
	"encoding/hex"
	"flag"
	"fmt"
	"math/rand"
	"os"
	"path/filepath"
	"slices"
	"strconv"
	"strings"
	"testing"
)

// The current six-language suite lives in tools/benchmarker. These opt-in
// compiler diagnostics require their own historical .hap input programs.
var timingSources = flag.String("timing-sources", "", "source directory for historical timing programs")

func timingSource(t *testing.T, name string) string {
	t.Helper()
	if *timingSources == "" {
		t.Fatal("set -timing-sources to a matching archive of the historical Hapanta programs")
	}
	return filepath.Join(*timingSources, name+".hap")
}

var libraryReference = flag.String("library-reference", "", "optimized C executable for the optional application benchmark")

func medianSample(samples []float64) float64 {
	x := slices.Clone(samples)
	slices.Sort(x)
	return (x[(len(x)-1)/2] + x[len(x)/2]) / 2
}

// An opt-in measurement, with no speed assertions in the conformance suite.
// Each language warms the copy of the input it will actually use. Rotate
// through all six process orders and preserve every individual observation.
func TestLibraryBenchmark(t *testing.T) {
	if *libraryReference == "" {
		t.Skip("requires -library-reference and -timing-sources from a matching historical build")
	}
	if host := run(t, "host"); !strings.Contains(host, "AVX2=1") {
		t.Fatal("the tuned C benchmark was built for AVX2")
	}
	outputDir := filepath.Join(filepath.Dir(tool(t)), "timings")
	if err := os.MkdirAll(outputDir, 0755); err != nil {
		t.Fatal(err)
	}
	root := t.TempDir()
	exe := filepath.Join(root, "library.exe")
	app := timingSource(t, "library")
	run(t, "build", app, "-o", exe, "--grant", "argv", "--grant", "timer", "--grant", "files=read:"+root)
	var raw, summary strings.Builder
	raw.WriteString("method,bytes,variant,round,order,trial,calls,elapsed_ns,ns_per_byte\n")
	summary.WriteString("method,bytes,hapanta_ns_per_byte,c_ns_per_byte,tuned_c_ns_per_byte,c_over_hapanta,tuned_c_over_hapanta\n")
	rng := rand.New(rand.NewSource(7441))
	for _, n := range []int{257, 16384, 262143, 1048576} {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(rng.Uint32())
		}
		input := filepath.Join(root, "input")
		biased := slices.Clone(data)
		shifted := make([]byte, n)
		for j := range biased {
			if biased[j] == 255 {
				biased[j] = 254
			}
			shifted[j] = biased[j] + 1
		}
		words := data[:n&^3]
		adjacent := make([]byte, len(words))
		layout := floatLayout{32, 1 << 31, 0x7f800000, 1 << 22}
		for j := 0; j < len(words); j += 4 {
			x := binary.LittleEndian.Uint32(words[j:])
			binary.LittleEndian.PutUint32(adjacent[j:], uint32(layout.next(uint64(x), 0)))
		}
		for _, task := range []struct {
			name, tuned, expected string
			payload               []byte
		}{
			{"hex", "hex_avx2", hex.EncodeToString(data), data},
			{"base64", "base64_pairs", base64.StdEncoding.EncodeToString(data), data},
			{"increment", "increment_avx2", string(shifted), biased},
			{"next", "next_avx2", string(adjacent), words},
		} {
			n := len(task.payload)
			save(t, input, string(task.payload))
			expected := save(t, filepath.Join(root, "expected"), task.expected)
			calls := max(4, min(512, (4<<20)/n))
			const trials = 3
			var times [3][]float64
			for round, order := range [][3]int{{0, 1, 2}, {2, 1, 0}, {1, 2, 0}, {0, 2, 1}, {2, 0, 1}, {1, 0, 2}} {
				for j, variant := range order {
					name := []string{"hapanta", "c", task.tuned + "_reuse"}[variant]
					path, method := exe, task.name
					if variant > 0 {
						path = *libraryReference
					}
					if variant == 2 {
						method = task.tuned
					}
					args := []string{method, strconv.Itoa(calls), strconv.Itoa(trials)}
					if variant > 0 {
						args = append(args, input, expected)
					}
					out := execute(t, false, path, args...)
					fields := strings.Fields(out)
					if len(fields) != trials {
						t.Fatalf("bad measurement %s, %d bytes: %q", name, n, out)
					}
					for trial, s := range fields {
						ns, err := strconv.ParseInt(s, 10, 64)
						if err != nil || ns <= 0 {
							t.Fatalf("invalid duration %q", s)
						}
						value := float64(ns) / float64(calls*n)
						times[variant] = append(times[variant], value)
						fmt.Fprintf(&raw, "%s,%d,%s,%d,%d,%d,%d,%d,%.8f\n", task.name, n, name, round, j, trial, calls, ns, value)
					}
				}
			}
			hap, plain, tuned := medianSample(times[0]), medianSample(times[1]), medianSample(times[2])
			row := fmt.Sprintf("%s,%d,%.5f,%.5f,%.5f,%.3f,%.3f", task.name, n, hap, plain, tuned, plain/hap, tuned/hap)
			t.Log(row)
			fmt.Fprintln(&summary, row)
		}
	}
	save(t, filepath.Join(outputDir, "library-samples.csv"), raw.String())
	save(t, filepath.Join(outputDir, "library.csv"), summary.String())
}
