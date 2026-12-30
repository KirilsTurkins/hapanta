package qualification

// Optional release qualification. No timings are written to multi-language
// reports. All four binaries are built by this invocation, in one CPU domain.
import (
	"context"
	"encoding/json"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
	"time"
)

var (
	releaseBaseline = flag.String("release-baseline", "", "previous source compiler from a trusted local snapshot")
	releaseCPU      = flag.Int("release-cpu", 1, "logical CPU for both compilation and execution")
	releasePasses   = flag.Int("release-passes", 2, "independent process groups per input")
	releaseRounds   = flag.Int("release-rounds", 24, "timed rounds per group, multiple of four")
	releaseMS       = flag.Int("release-ms", 5, "target sample duration in milliseconds")
	releaseWarm     = flag.Int("release-warm", 50, "minimum warmup per worker in milliseconds")
	freshImages     = flag.Bool("release-fresh-images", false, "use verified copies in balanced equal-length paths for each pass")
	releaseCases    = flag.String("release-cases", "", "optional comma-separated case IDs")
	releaseSize     = flag.String("release-size", "", "optional small or standard size")
)

type releaseEvidence struct {
	Baseline, Compiler, Support, Go, H2   string
	CPU, Passes, Rounds, TargetMS, WarmMS int
	Modes                                 [4]string
	Fixtures                              map[string]releaseFixture
	Executables                           map[string]string
	SnapshotNS                            map[string]int64
	ObjectChanges                         map[string]objectDifference
	ImageSlots                            [][]int `json:",omitempty"` // mode index in each slot by pass
}

func requireMeasurement(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}

func writeMeasurement(t *testing.T, path string, v any) {
	t.Helper()
	b, err := json.MarshalIndent(v, "", "  ")
	requireMeasurement(t, err)
	requireMeasurement(t, os.WriteFile(path, append(b, '\n'), 0600))
}

func measuredDigest(t *testing.T, path string) string {
	t.Helper()
	b, err := os.ReadFile(path)
	requireMeasurement(t, err)
	return digestBytes(b)
}

func releasePath(root, family, mode string) string {
	if mode == "installed" {
		return filepath.Join(root, family, "local", "Workload.exe")
	}
	return filepath.Join(root, family, mode+".exe")
}

func prepareComparison(t *testing.T, ctx context.Context, baseline, root string, fixtures map[string]releaseFixture) releaseEvidence {
	t.Helper()
	id, err := identifyCompiler(*releaseCompiler)
	requireMeasurement(t, err)
	meta := releaseEvidence{
		Baseline: measuredDigest(t, baseline), Compiler: id.executable, Support: id.support, Go: runtime.Version(), Modes: releaseModes,
		CPU: *releaseCPU, Passes: *releasePasses, Rounds: *releaseRounds, TargetMS: *releaseMS, WarmMS: *releaseWarm,
		Fixtures: fixtures, Executables: map[string]string{}, SnapshotNS: map[string]int64{}, ObjectChanges: map[string]objectDifference{},
	}
	for _, family := range []string{"runner", "giga"} {
		cost := fixtures[family]
		if !cost.FirstBuild.valid(cost.PrepareNS) || !cost.RepairBuild.valid(cost.RepairNS) {
			t.Fatalf("incomplete finalizer measurements for %s: first %+v, repair %+v", family, cost.FirstBuild, cost.RepairBuild)
		}
		dir := filepath.Join(root, family)
		// Replay the exact source arguments used by the current compiler,
		// including the service's launch policy and configuration resource.
		args := append([]string(nil), fixtures[family].Build...)
		args = append(args, "--verbose", "--object", "snapshot.obj", "-o", "snapshot.exe")
		started := time.Now()
		log, err := execute(ctx, dir, baseline, args...)
		meta.SnapshotNS[family] = time.Since(started).Nanoseconds()
		requireMeasurement(t, err)
		requireMeasurement(t, os.WriteFile(filepath.Join(dir, "snapshot.log"), []byte(log), 0600))
		meta.ObjectChanges[family] = compareSnapshot(t, dir)
		for _, mode := range releaseModes {
			meta.Executables[family+"/"+mode] = measuredDigest(t, releasePath(root, family, mode))
		}
	}
	if measuredDigest(t, baseline) != meta.Baseline {
		t.Fatal("baseline compiler changed during build")
	}
	requireMeasurement(t, id.verify(*releaseCompiler))
	return meta
}

type releaseInput struct {
	c    releaseCase
	size string
}

func inputsForComparison(t *testing.T) ([]releaseInput, bool) {
	t.Helper()
	ids := map[string]bool{}
	if *releaseCases != "" {
		for _, s := range strings.Split(*releaseCases, ",") {
			ids[s] = false
		}
	}
	var inputs []releaseInput
	http := false
	for _, c := range catalog(t) {
		if len(ids) > 0 {
			if _, ok := ids[c.ID]; !ok {
				continue
			}
			ids[c.ID] = true
		}
		http = http || c.HTTP()
		for _, size := range []string{"small", "standard"} {
			if *releaseSize == "" || *releaseSize == size {
				inputs = append(inputs, releaseInput{c, size})
			}
		}
	}
	for k, found := range ids {
		if !found {
			t.Fatalf("unknown case %q", k)
		}
	}
	if len(inputs) == 0 {
		t.Fatal("empty input selection")
	}
	return inputs, http
}

func TestReleasePerformance(t *testing.T) {
	if *releaseBaseline == "" {
		t.Skip("requires -release-baseline")
	}
	if *releaseCompiler == "" || !filepath.IsAbs(*releaseArtifacts) {
		t.Fatal("specify -release-compiler and a fresh absolute -release-artifacts directory")
	}
	cpu, passes, rounds, target, warm := *releaseCPU, *releasePasses, *releaseRounds, *releaseMS, *releaseWarm
	if cpu < 0 || cpu >= 64 || passes < 1 || passes > 64 || rounds < 4 || rounds > 256 || rounds%4 != 0 || target < 1 || target > 100 || warm < 10 || warm > 1000 {
		t.Fatal("invalid processor, passes, rounds, sample duration or warmup")
	}
	inputs, http := inputsForComparison(t)
	baseline, err := filepath.Abs(*releaseBaseline)
	requireMeasurement(t, err)
	restore, err := lockCPU(cpu)
	requireMeasurement(t, err)
	defer restore()
	t.Setenv("HAPANTA_WORKERS", "1")
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	root, fixtures := prepareReleases(t)
	meta := prepareComparison(t, ctx, baseline, root, fixtures)
	var host databaseHost
	if http {
		host, meta.H2 = comparisonDB(t, ctx, root)
	}
	if *freshImages {
		meta.ImageSlots = releaseOrder(9409, (passes+3)/4*4)[:passes]
	}
	writeMeasurement(t, filepath.Join(root, "artifacts.json"), meta)
	var scores []releaseScore
	for pass := 1; pass <= passes; pass++ {
		if !t.Run(fmt.Sprintf("%02d", pass), func(t *testing.T) {
			images := imagesForPass(t, root, meta, pass)
			dir := filepath.Join(root, fmt.Sprintf("pass-%02d", pass))
			requireMeasurement(t, os.Mkdir(dir, 0700))
			for i := range inputs {
				index := i
				// Reverse workload order on alternate passes to vary thermal history.
				if pass%2 == 0 {
					index = len(inputs) - 1 - i
				}
				v := inputs[index]
				name := v.c.ID + "-" + v.size
				// Each trial has its own working directory and worker processes.
				// Finish the pass so one failure cannot hide later cases. The
				// enclosing subtest rejects incomplete passes before the summary.
				t.Run(name, func(t *testing.T) {
					trial := timeRelease(t, ctx, images, host, v.c, v.size, pass, cpu, rounds, target, warm)
					writeMeasurement(t, filepath.Join(dir, name+".json"), trial)
					scores = append(scores, scoreRelease(t, pass, trial))
					t.Logf("%03d %s %s %d calls %d rounds", i+1, trial.Family, name, trial.Marks[0].Calls, rounds)
				})
			}
		}) {
			t.FailNow()
		}
	}
	if len(scores) != passes*len(inputs) {
		t.Fatal("incomplete passes")
	}
	for key, expected := range meta.Executables {
		family, mode, _ := strings.Cut(key, "/")
		if measuredDigest(t, releasePath(root, family, mode)) != expected {
			t.Fatal("worker changed during measurement", key)
		}
	}
	summary := summarizeRelease(t, scores)
	writeMeasurement(t, filepath.Join(root, "comparison.json"), summary)
	writeMeasurement(t, filepath.Join(root, "bounds.json"), boundRelease(t, scores))
	t.Logf("verified %d inputs across %d passes and four builds", len(inputs), passes)
}
