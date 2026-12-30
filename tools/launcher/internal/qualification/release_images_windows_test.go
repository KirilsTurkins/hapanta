package qualification

import (
	"fmt"
	"os"
	"path/filepath"
	"testing"
)

type timingImages map[string][4]string

// A process restart alone can leave a build tied to one backing file
// throughout a study. In the separate fresh-image experiment rotate every
// mode through the same four slots. Preserve all bytes including the local
// receipt. Copies are private to the pass and outside the timed interval.
func imagesForPass(t *testing.T, root string, evidence releaseEvidence, pass int) timingImages {
	t.Helper()
	images := timingImages{}
	for _, family := range []string{"runner", "giga"} {
		var paths [4]string
		for i, mode := range releaseModes {
			paths[i] = releasePath(root, family, mode)
		}
		images[family] = paths
	}
	if len(evidence.ImageSlots) == 0 {
		return images
	}
	dir := t.TempDir()
	for slot, index := range evidence.ImageSlots[pass-1] {
		for _, family := range []string{"runner", "giga"} {
			paths := images[family]
			path := filepath.Join(dir, family, fmt.Sprint(slot), "Workload.exe")
			requireMeasurement(t, os.MkdirAll(filepath.Dir(path), 0700))
			data, err := os.ReadFile(paths[index])
			requireMeasurement(t, err)
			requireMeasurement(t, os.WriteFile(path, data, 0700))
			key := family + "/" + releaseModes[index]
			check := func() {
				if measuredDigest(t, path) != evidence.Executables[key] {
					t.Fatalf("changed image for %s in pass %d", key, pass)
				}
			}
			check()
			t.Cleanup(check)
			paths[index] = path
			images[family] = paths
		}
	}
	return images
}

func TestReleaseImageSlots(t *testing.T) {
	root := t.TempDir()
	meta := releaseEvidence{Executables: map[string]string{}}
	for _, family := range []string{"runner", "giga"} {
		for _, mode := range releaseModes {
			key := family + "/" + mode
			path := releasePath(root, family, mode)
			requireMeasurement(t, os.MkdirAll(filepath.Dir(path), 0700))
			requireMeasurement(t, os.WriteFile(path, []byte(key), 0600))
			meta.Executables[key] = measuredDigest(t, path)
		}
	}
	originals := imagesForPass(t, root, meta, 1)
	meta.ImageSlots = releaseOrder(9409, 4)
	for pass, order := range meta.ImageSlots {
		images := imagesForPass(t, root, meta, pass+1)
		for family, copies := range images {
			for slot, index := range order {
				got := copies[index]
				base := originals[family][index]
				src, err := os.Stat(base)
				requireMeasurement(t, err)
				dst, err := os.Stat(got)
				requireMeasurement(t, err)
				if base != releasePath(root, family, releaseModes[index]) ||
					os.SameFile(src, dst) || measuredDigest(t, got) != measuredDigest(t, base) ||
					filepath.Base(filepath.Dir(got)) != fmt.Sprint(slot) ||
					filepath.Base(got) != "Workload.exe" || len(got) != len(copies[0]) {
					t.Fatalf("wrong file for %s slot %d, pass %d", family, slot, pass+1)
				}
			}
		}
	}
}
