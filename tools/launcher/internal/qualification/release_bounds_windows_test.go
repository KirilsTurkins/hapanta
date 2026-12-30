package qualification

import (
	"fmt"
	"math"
	"sort"
	"strings"
	"testing"
)

// Independent experimental units are passes with fresh process groups.
// A round, an HTTP request, or a call in a batch is not an independent trial.
// Assume independent passes with a common distribution for each input.
// This quantifies repeatability on one host. It cannot remove power,
// contention, thermal or order bias, or predict a different CPU.
type releaseInterval struct {
	Median       float64
	Lower, Upper float64 `json:",omitempty"`
}
type releaseEstimate struct {
	Installed, Control releaseInterval
	Outcome            string
}
type releaseBounds struct {
	Limit                 float64
	Elapsed, WorkerCycles releaseEstimate
}
type releaseStudy struct {
	Passes, Comparisons, LowerRank, UpperRank int
	FamilyConfidence                          float64
	Results                                   map[string]releaseBounds
}

// For n independent observations, the number on one side of the
// population median has a binomial tail with p = 1/2 (ties conservative).
// Choose the tightest pair of observed ranks whose two tails fit the
// Bonferroni budget. Return zero when even the extreme ranks won't do.
// Ranks are one-based. Comparisons includes both metrics and the
// identical-code control at every input and suite.
func coverageRank(n, comparisons int) int {
	if n < 1 || n > 64 || comparisons < 1 {
		return 0
	}
	budget := .05 / (2 * float64(comparisons))
	prob, sum := math.Ldexp(1, -n), 0.0
	for k := 0; k < n; k++ {
		sum += prob
		if sum > budget {
			return k
		}
		prob *= float64(n-k) / float64(k+1)
	}
	return 0
}

func interval(values []float64, rank int) releaseInterval {
	sort.Float64s(values)
	n := len(values)
	out := releaseInterval{Median: math.Sqrt(values[(n-1)/2] * values[n/2])}
	if rank > 0 {
		out.Lower, out.Upper = values[rank-1], values[n-rank]
	}
	return out
}

func estimateChange(installed, control []float64, limit float64, rank int) releaseEstimate {
	out := releaseEstimate{Installed: interval(installed, rank), Control: interval(control, rank)}
	switch {
	case rank == 0:
		out.Outcome = "too few passes"
	case out.Control.Lower < 1/limit || out.Control.Upper > limit:
		out.Outcome = "control unresolved"
	case out.Installed.Upper < limit:
		out.Outcome = "within margin"
	case out.Installed.Lower >= limit:
		out.Outcome = "above margin"
	default:
		out.Outcome = "unresolved"
	}
	return out
}

func boundRelease(t *testing.T, scores []releaseScore) releaseStudy {
	t.Helper()
	// Construct observations in pass order before sorting each metric.
	byInput := map[string][]releaseScore{}
	passes := 0
	for _, s := range scores {
		key := s.Case + "-" + s.Size
		if s.Pass != len(byInput[key])+1 || s.Family == "" {
			t.Fatal("duplicate, missing or unordered release observation", key, s.Pass)
		}
		byInput[key] = append(byInput[key], s)
		passes = max(passes, s.Pass)
	}
	if passes == 0 || passes > 64 {
		t.Fatal("expected 1 to 64 completed passes")
	}
	groups := map[string][][]releaseScore{}
	for key, rows := range byInput {
		if len(rows) != passes {
			t.Fatal("incomplete coverage of", key)
		}
		for _, s := range rows {
			for _, name := range []string{"suite/" + s.Family, "input/" + key} {
				if groups[name] == nil {
					groups[name] = make([][]releaseScore, passes)
				}
				groups[name][s.Pass-1] = append(groups[name][s.Pass-1], s)
			}
		}
	}
	study := releaseStudy{Passes: passes, Comparisons: 4 * len(groups), Results: map[string]releaseBounds{}, FamilyConfidence: .95}
	study.LowerRank = coverageRank(study.Passes, study.Comparisons)
	if study.LowerRank != 0 {
		study.UpperRank = passes + 1 - study.LowerRank
	}
	counts := make(map[string]int)
	for key, rows := range groups {
		var wall, cycles, sameWall, sameCycles []float64
		for _, group := range rows {
			// Sum in a stable order even on reverse-order passes.
			sort.Slice(group, func(i, j int) bool {
				return group[i].Case+"-"+group[i].Size < group[j].Case+"-"+group[j].Size
			})
			r := releaseMeans(group)
			x, y := r["installed/snapshot"], r["installed/release-host"]
			if !(x.Elapsed > 0 && x.Cycles > 0 && y.Elapsed > 0 && y.Cycles > 0) {
				t.Fatal("missing comparison or control", key)
			}
			wall, cycles = append(wall, x.Elapsed), append(cycles, x.Cycles)
			sameWall, sameCycles = append(sameWall, y.Elapsed), append(sameCycles, y.Cycles)
		}
		margin := 1.03
		if strings.HasPrefix(key, "suite/") {
			margin = 1.01
		}
		result := releaseBounds{Limit: margin,
			Elapsed:      estimateChange(wall, sameWall, margin, study.LowerRank),
			WorkerCycles: estimateChange(cycles, sameCycles, margin, study.LowerRank)}
		study.Results[key] = result
		counts[result.Elapsed.Outcome]++
	}
	t.Logf("%d passes, %d simultaneous intervals, ranks %d and %d, elapsed outcomes %v", passes, study.Comparisons, study.LowerRank, study.UpperRank, counts)
	return study
}

func TestReleaseIntervals(t *testing.T) {
	// At n=5 both extreme tails already total 1/16. At n=6
	// the extremes have 2/64 mass and the next ranks have 14/64.
	if coverageRank(5, 1) != 0 || coverageRank(6, 1) != 1 || coverageRank(24, 476) != 3 {
		t.Fatal("incorrect binomial tail or multiplicity correction")
	}
	values := []float64{1, 1.02, 1.05, 1, 1.12, 1, 1.03}
	if got := interval(values, 2); got.Lower != 1 || got.Upper != 1.05 || got.Median != 1.02 {
		t.Fatal("bounds do not match ordered observations", got)
	}
	var rows []releaseScore
	for pass := 1; pass <= 24; pass++ {
		for i := 0; i < 3; i++ {
			v := releaseScore{Pass: pass, Case: fmt.Sprint(i), Size: "small", Family: "micro",
				Ratios: map[string]releaseRatio{
					"installed/snapshot":     {[]float64{1, 1.05, 1}[i], 1.006},
					"installed/release-host": {[]float64{1, 1, 1.04}[i], 1},
				}}
			rows = append(rows, v)
		}
	}
	s := boundRelease(t, rows)
	if s.Comparisons != 16 || s.Passes != 24 || s.Results["input/0-small"].Elapsed.Outcome != "within margin" ||
		s.Results["input/1-small"].Elapsed.Outcome != "above margin" || s.Results["input/2-small"].Elapsed.Outcome != "control unresolved" ||
		s.Results["suite/micro"].WorkerCycles.Outcome != "within margin" || s.Results["suite/micro"].Limit != 1.01 ||
		math.Abs(s.Results["suite/micro"].Elapsed.Installed.Median-math.Cbrt(1.05)) > 1.e-12 {
		t.Fatal("wrong process grouping or uncertainty decision", s)
	}
	if s := boundRelease(t, rows[:6]); s.LowerRank != 0 || s.Results["input/0-small"].Elapsed.Outcome != "too few passes" {
		t.Fatal("short trial incorrectly treated as conclusive", s)
	}
}
