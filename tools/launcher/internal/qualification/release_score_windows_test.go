package qualification

import (
	"math"
	"sort"
	"strings"
	"testing"
)

// Ratios > 1 mean more work or time than the named reference. Use the
// median paired log ratio within one input. Each input and pass then has
// equal weight in the geometric mean, irrespective of total runtime.
type releaseRatio struct {
	Elapsed, Cycles float64
}
type releaseScore struct {
	Pass                         int
	Case, Family, Size           string
	SystemBusy                   *float64
	ReadyNS, LaunchNS            [4]int64
	ReadyCycles                  [4]uint64
	PeakWorkingSet, PrivateBytes [4]uint64
	Rate                         [4]float64
	Ratios                       map[string]releaseRatio
}
type releaseSpan struct {
	Min, Max releaseRatio
}
type releaseGroup struct {
	Observations, Passes                     int
	Ratios                                   map[string]releaseRatio
	PassRange                                map[string]releaseSpan
	MedianReadyNS, MedianLaunchNS            map[string]int64
	MedianReadyCycles                        map[string]uint64
	MedianPeakWorkingSet, MedianPrivateBytes map[string]uint64
	MedianPerSecond                          map[string]float64 `json:",omitempty"`
}
type releaseSummary struct {
	Groups       map[string]releaseGroup
	ByInput      map[string]releaseGroup
	RepeatCases  []string
	Measurements []releaseScore
}

func middleRatio(logs []float64) float64 {
	sort.Float64s(logs)
	m := len(logs) / 2
	return math.Exp((logs[m] + logs[(len(logs)-1)/2]) / 2)
}

func scoreRelease(t *testing.T, pass int, v releaseTrial) releaseScore {
	t.Helper()
	if len(v.Marks) == 0 || len(v.Marks)%4 != 0 {
		t.Fatal("missing paired measurements")
	}
	group := map[string]releaseRatio{}
	pairs := [][2]int{{1, 0}, {2, 1}, {3, 2}, {3, 0}, {2, 0}}
	for _, p := range pairs {
		numerator, denominator := releaseModes[p[0]], releaseModes[p[1]]
		var elapsed, cycles []float64
		for i := 0; i < len(v.Marks); i += 4 {
			var a, b releaseMark
			for j, m := range v.Marks[i : i+4] {
				if m.Round != i/4+1 || m.Order != j+1 || m.Calls <= 0 || m.Ticks <= 0 || m.Hz <= 0 || m.Cycles == 0 {
					t.Fatal("invalid timing")
				}
				if m.Mode == numerator {
					a = m
				}
				if m.Mode == denominator {
					b = m
				}
			}
			if a.Calls != b.Calls || a.Calls == 0 {
				t.Fatal("unpaired counts")
			}
			elapsed = append(elapsed, math.Log((float64(a.Ticks)/float64(a.Hz))/(float64(b.Ticks)/float64(b.Hz))))
			cycles = append(cycles, math.Log(float64(a.Cycles)/float64(b.Cycles)))
		}
		group[numerator+"/"+denominator] = releaseRatio{middleRatio(elapsed), middleRatio(cycles)}
	}
	s := releaseScore{Pass: pass, Case: v.Case, Family: v.Family, Size: v.Size, SystemBusy: v.Load, ReadyNS: v.ReadyNS, LaunchNS: v.LaunchNS, ReadyCycles: v.ReadyCycles, Ratios: group}
	// A batch contains Calls complete workloads, or Calls replays of N HTTP requests.
	for i, mode := range releaseModes {
		s.PeakWorkingSet[i], s.PrivateBytes[i] = v.FinalMemory[i].PeakWorkingSet, v.FinalMemory[i].Private
		var rates []float64
		for _, m := range v.Marks {
			if m.Mode == mode {
				units := float64(m.Calls)
				if v.Family == "giga" {
					units *= float64(v.N)
				}
				rates = append(rates, math.Log(units*float64(m.Hz)/float64(m.Ticks)))
			}
		}
		s.Rate[i] = middleRatio(rates)
	}
	return s
}

func releaseMeans(scores []releaseScore) map[string]releaseRatio {
	sums := make(map[string]releaseRatio)
	for _, s := range scores {
		for k, ratio := range s.Ratios {
			p := sums[k]
			sums[k] = releaseRatio{p.Elapsed + math.Log(ratio.Elapsed), p.Cycles + math.Log(ratio.Cycles)}
		}
	}
	n := float64(len(scores))
	for k, total := range sums {
		sums[k] = releaseRatio{math.Exp(total.Elapsed / n), math.Exp(total.Cycles / n)}
	}
	return sums
}

// Compare complete independent passes. The range shows repeatability
// on this host. It is not a statistical confidence interval.
func describeRelease(scores []releaseScore) releaseGroup {
	g := releaseGroup{Observations: len(scores), Ratios: releaseMeans(scores), PassRange: map[string]releaseSpan{}, MedianReadyNS: map[string]int64{}}
	byPass := map[int][]releaseScore{}
	g.MedianPeakWorkingSet, g.MedianPrivateBytes = map[string]uint64{}, map[string]uint64{}
	g.MedianLaunchNS, g.MedianReadyCycles = map[string]int64{}, map[string]uint64{}
	var ready, launch, cycles, peak, private [4][]uint64
	for _, s := range scores {
		byPass[s.Pass] = append(byPass[s.Pass], s)
		for i, ns := range s.ReadyNS {
			ready[i] = append(ready[i], uint64(ns))
			launch[i] = append(launch[i], uint64(s.LaunchNS[i]))
			cycles[i] = append(cycles[i], s.ReadyCycles[i])
			peak[i] = append(peak[i], s.PeakWorkingSet[i])
			private[i] = append(private[i], s.PrivateBytes[i])
		}
	}
	median := func(values []uint64) uint64 {
		sort.Slice(values, func(i, j int) bool { return values[i] < values[j] })
		return (values[(len(values)-1)/2] + values[len(values)/2]) / 2
	}
	for i, v := range ready {
		g.MedianPeakWorkingSet[releaseModes[i]] = median(peak[i])
		g.MedianPrivateBytes[releaseModes[i]] = median(private[i])
		g.MedianReadyNS[releaseModes[i]] = int64(median(v))
		g.MedianLaunchNS[releaseModes[i]] = int64(median(launch[i]))
		g.MedianReadyCycles[releaseModes[i]] = median(cycles[i])
	}
	g.Passes = len(byPass)
	for _, pass := range byPass {
		for k, r := range releaseMeans(pass) {
			p, ok := g.PassRange[k]
			if !ok {
				p = releaseSpan{r, r}
			} else {
				p.Min = releaseRatio{min(p.Min.Elapsed, r.Elapsed), min(p.Min.Cycles, r.Cycles)}
				p.Max = releaseRatio{max(p.Max.Elapsed, r.Elapsed), max(p.Max.Cycles, r.Cycles)}
			}
			g.PassRange[k] = p
		}
	}
	return g
}

func summarizeRelease(t *testing.T, scores []releaseScore) releaseSummary {
	t.Helper()
	summary := releaseSummary{Groups: map[string]releaseGroup{}, ByInput: map[string]releaseGroup{}, Measurements: scores}
	families, inputs := map[string][]releaseScore{}, map[string][]releaseScore{}
	for _, s := range scores {
		families["all"] = append(families["all"], s)
		families[s.Family] = append(families[s.Family], s)
		key := s.Case + "-" + s.Size
		inputs[key] = append(inputs[key], s)
	}
	for family, rows := range families {
		group := describeRelease(rows)
		summary.Groups[family] = group
		for k, r := range group.Ratios {
			t.Logf("%s %s %.4fx elapsed %.4fx worker cycles", family, k, r.Elapsed, r.Cycles)
		}
	}
	// Include apparent gains and the same-code control: both can flag
	// unstable inputs. The threshold schedules a recheck, never a verdict.
	repeat := map[string]bool{}
	for key, rows := range inputs {
		g := describeRelease(rows)
		// Avoid averaging rates for unrelated problems.
		g.MedianPerSecond = map[string]float64{}
		for i, mode := range releaseModes {
			var v []float64
			for _, row := range rows {
				v = append(v, row.Rate[i])
			}
			sort.Float64s(v)
			g.MedianPerSecond[mode] = (v[(len(v)-1)/2] + v[len(v)/2]) / 2
		}
		summary.ByInput[key] = g
		for _, r := range g.Ratios {
			if math.Abs(r.Elapsed-1) >= .05 || math.Abs(r.Cycles-1) >= .05 {
				repeat[rows[0].Case] = true
			}
		}
	}
	for id := range repeat {
		summary.RepeatCases = append(summary.RepeatCases, id)
	}
	sort.Strings(summary.RepeatCases)
	if len(repeat) > 0 {
		t.Logf("repeat inputs with at least 5%% movement: -release-cases %s", strings.Join(summary.RepeatCases, ","))
	}
	return summary
}

func TestReleaseAggregates(t *testing.T) {
	const comparison = "installed/snapshot"
	row := func(pass int, id string, value float64, ns int64) releaseScore {
		return releaseScore{Pass: pass, Case: id, Size: "small", Family: "micro", ReadyNS: [4]int64{ns, ns, ns, ns},
			LaunchNS: [4]int64{3: ns / 5}, ReadyCycles: [4]uint64{3: uint64(ns * 16)},
			Ratios: map[string]releaseRatio{comparison: {value, 1 / value}}}
	}
	s := summarizeRelease(t, []releaseScore{
		row(1, "a", 1, 30), row(1, "b", 1, 10),
		row(2, "a", 4, 90), row(2, "b", 1, 20),
	})
	g := s.Groups["micro"]
	if g.Passes != 2 || g.Observations != 4 || g.MedianReadyNS["installed"] != 25 ||
		g.MedianLaunchNS["installed"] != 5 || g.MedianReadyCycles["installed"] != 400 ||
		g.PassRange[comparison] != (releaseSpan{releaseRatio{1, .5}, releaseRatio{2, 1}}) ||
		math.Abs(g.Ratios[comparison].Elapsed-math.Sqrt2) > 1e-12 ||
		s.ByInput["a-small"].Ratios[comparison].Elapsed != 2 || strings.Join(s.RepeatCases, ",") != "a" {
		t.Fatal("incorrect weighting, time to readiness or pass variation", s)
	}
}

func TestReleaseOrder(t *testing.T) {
	order := releaseOrder(12017, 24)
	for i := 0; i < len(order); i += 4 {
		var positions, transitions [4][4]int
		for _, row := range order[i : i+4] {
			for j, id := range row {
				positions[j][id]++
				if j > 0 {
					transitions[row[j-1]][id]++
				}
			}
		}
		for a := range positions {
			for b := range positions[a] {
				if positions[a][b] != 1 || a != b && transitions[a][b] != 1 {
					t.Fatal("unbalanced crossover")
				}
			}
		}
	}
	// The two controls deliberately run on different tick scales.
	var trial releaseTrial
	for i, row := range order {
		for j, id := range row {
			v := releaseMark{Round: i + 1, Order: j + 1, Calls: 5, Mode: releaseModes[id], Ticks: 100, Hz: 1000, Cycles: 8000}
			if id == 1 {
				v.Hz = 500
				v.Cycles = 4000
			}
			if id == 3 {
				v.Hz = 2000
				v.Ticks = 200
			}
			if id == 2 && i == 0 {
				v.Ticks = 1
			}
			trial.Marks = append(trial.Marks, v)
		}
	}
	trial.FinalMemory[3].PeakWorkingSet = 123456
	s := scoreRelease(t, 1, trial)
	if s.PeakWorkingSet[3] != 123456 || math.Abs(s.Rate[0]-50) > 1e-8 || math.Abs(s.Rate[1]-25) > 1e-8 {
		t.Fatal("wrong process memory or rate", s)
	}
	trial.Family, trial.N = "giga", 10
	if math.Abs(scoreRelease(t, 1, trial).Rate[3]-500) > 1e-8 {
		t.Fatal("wrong HTTP throughput")
	}
	if s.Ratios["source-host/snapshot"] != (releaseRatio{2, .5}) || s.Ratios["installed/release-host"] != (releaseRatio{1, 1}) {
		t.Fatal("paired ratios or outlier handling changed", s)
	}
}
