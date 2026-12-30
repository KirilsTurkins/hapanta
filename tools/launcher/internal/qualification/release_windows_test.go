package qualification

// Release qualification uses the current benchmark sources and the real
// application configuration. It never substitutes timings into reports.
import (
	"bytes"
	"context"
	"crypto/sha256"
	"debug/pe"
	"encoding/binary"
	"encoding/json"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

var releaseVerifier = flag.String("release-verifier", "", "optional HIR and local IR equivalence test executable")
var releaseArtifacts = flag.String("release-artifacts", "", "new, empty directory for optional local parity measurements")

type releaseBuildCost struct {
	AdmissionNS, SupportNS, MachineNS int64
	CompileNS, LinkNS, OutputNS       int64
	PeakWorkingSet                    uint64
}

func (cost releaseBuildCost) valid(elapsed int64) bool {
	for _, duration := range []int64{cost.AdmissionNS, cost.SupportNS, cost.MachineNS, cost.CompileNS, cost.LinkNS, cost.OutputNS} {
		if duration <= 0 || duration > elapsed {
			return false
		}
		elapsed -= duration
	}
	return cost.PeakWorkingSet > 0
}

type generationReport struct {
	Identity string
	Version  string
	Profile  string
	Native   struct {
		Build                                     releaseBuildCost
		Identity, Instructions, SHA256            string
		Bytes, Code, Contract                     int
		Affinity                                  uint64
		AVX, AVX2, AVX512F, AVX512VL, FMA, POPCNT bool
	}
	Warnings []string
}

type fixup struct {
	Offset  uint32
	Type    uint16
	Section int16
	Name    string
	Target  uint32
}

func loadSection(t *testing.T, path, name string) ([]byte, []fixup) {
	t.Helper()
	f, err := pe.Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	s := f.Section(name)
	if s == nil {
		t.Fatalf("%s has no %s", path, name)
	}
	data, err := s.Data()
	if err != nil {
		t.Fatal(err)
	}
	if s.VirtualSize > 0 && int(s.VirtualSize) < len(data) {
		data = data[:s.VirtualSize]
	}
	refs := make([]fixup, len(s.Relocs))
	for i, r := range s.Relocs {
		if int(r.SymbolTableIndex) >= len(f.COFFSymbols) {
			t.Fatalf("out-of-range symbol for fixup %d in %s", i, path)
		}
		sym := f.COFFSymbols[r.SymbolTableIndex]
		target, err := sym.FullName(f.StringTable)
		if err != nil {
			t.Fatal(err)
		}
		ref := fixup{r.VirtualAddress, r.Type, sym.SectionNumber, target, sym.Value}
		// Private positions and symbol names occupy different amounts
		// of literal storage in a development vs. a public object.
		// Never normalize code, imports, unwinding or the linked image.
		if sym.SectionNumber > 0 && f.Sections[sym.SectionNumber-1].Name == ".rdata" {
			ref.Name, ref.Target = ".rdata", 0
		}
		refs[i] = ref
	}
	return data, refs
}
func requireCode(t *testing.T, path, other, name string) []byte {
	t.Helper()
	a, ar := loadSection(t, path, name)
	b, br := loadSection(t, other, name)
	if len(a) == 0 || !bytes.Equal(a, b) || len(ar) != len(br) {
		t.Fatalf("%s differs, %d/%d bytes, %d/%d fixups, %s and %s", name, len(a), len(b), len(ar), len(br), path, other)
	}
	for i := range ar {
		if ar[i] != br[i] {
			t.Fatalf("fixup %d (%+v vs %+v) changed between %s and %s", i, ar[i], br[i], path, other)
		}
	}
	return a
}

// Both routes issue their own local DPAPI receipt. Its sealed bytes
// vary, but the contract flags, size, offset and all other bytes of the
// final executable (including code, addresses and data) must agree.
func requireImage(t *testing.T, direct, installed string, report generationReport) {
	t.Helper()
	c := report.Native.Contract
	canonical := func(path string) []byte {
		data, err := os.ReadFile(path)
		if err != nil {
			t.Fatal(err)
		}
		if path == installed && report.Native.SHA256 != fmt.Sprintf("%x", sha256.Sum256(data)) {
			t.Fatal("installed file digest differs from its record")
		}
		if len(data) != report.Native.Bytes || c <= 0 || c+44 > len(data) || string(data[c:c+4]) != "HAP7" {
			t.Fatalf("missing local startup contract at %d in %s", c, path)
		}
		n := int(binary.LittleEndian.Uint32(data[c+16:]))
		if n < 1 || n > 4096 || c+44+n > len(data) {
			t.Fatal("out-of-bounds local receipt")
		}
		clear(data[c+44 : c+44+n])
		return data
	}
	a, b := canonical(direct), canonical(installed)
	if !bytes.Equal(a, b) {
		for i := range a {
			if a[i] != b[i] {
				t.Fatalf("full and launcher PE differ at file byte %#x", i)
			}
		}
	}
	t.Logf("%d image bytes, SHA-256 excluding sealed receipt %x", len(a), sha256.Sum256(a))
}

type releaseFixture struct {
	Source, Resource, Profile, Identity      string
	Build                                    []string
	SourceNS, ReleaseNS, PackageNS, BundleNS int64
	PrepareNS, RepairNS                      int64
	HIRBytes, BundleBytes, ActiveBytes       int64
	FirstBuild, RepairBuild                  releaseBuildCost
}

func TestInstalledPrograms(t *testing.T) {
	prepareReleases(t)
}

func prepareReleases(t *testing.T) (string, map[string]releaseFixture) {
	t.Helper()
	if *releaseCompiler == "" {
		t.Skip("requires -release-compiler")
	}
	root := *releaseArtifacts
	if root == "" {
		root = t.TempDir()
	} else if !filepath.IsAbs(root) {
		t.Fatal("release output must be absolute")
	} else if err := os.Mkdir(root, 0700); err != nil {
		t.Fatal(err)
	}
	ctx, cancel := context.WithTimeout(context.Background(), 12*time.Minute)
	defer cancel()
	compiler, err := filepath.Abs(*releaseCompiler)
	if err != nil {
		t.Fatal(err)
	}
	tool, err := identifyCompiler(compiler)
	if err != nil {
		t.Fatal(err)
	}
	t.Setenv("HAPANTA_WORKERS", "1")
	t.Log("compiler", tool.executable, "native support and library", tool.support)
	fixtures := make(map[string]releaseFixture)
	for _, family := range []string{"runner", "giga"} {
		t.Run(family, func(t *testing.T) {
			dir := filepath.Join(root, family)
			fingerprint, files := stageSource(t, ctx, compiler, family, dir)
			t.Log("source", fingerprint, "resource", files.resourceSHA256)
			call := func(program string, args ...string) string {
				t.Helper()
				out, err := execute(ctx, dir, program, args...)
				if err != nil {
					t.Fatal(err)
				}
				return out
			}
			write := func(name string, b []byte) {
				t.Helper()
				if err := os.WriteFile(filepath.Join(dir, name), b, 0600); err != nil {
					t.Fatal(err)
				}
			}
			hir := "Workload.hir"
			args := []string{"pack", files.hapanta, "-o", hir}
			var grants, resources []string
			policy := map[string]string{}
			for _, g := range files.grants {
				role, value, _ := strings.Cut(g, "=")
				args = append(args, "--require", role)
				grants = append(grants, "--grant", g)
				policy[role] = value
			}
			if files.resource != "" {
				resources = []string{"--resource", "settings=hapanta/" + files.resource}
			}
			fixture := releaseFixture{Source: fingerprint, Resource: files.resourceSHA256}
			started := time.Now()
			call(compiler, append(args, resources...)...)
			fixture.PackageNS = time.Since(started).Nanoseconds()
			if *releaseVerifier != "" {
				args := []string{filepath.Dir(compiler), "--compare", files.hapanta, hir}
				t.Log(call(*releaseVerifier, append(args, files.grants...)...))
			}
			manifest := call(compiler, "inspect-release", hir, "--json")
			write("manifest.json", []byte(manifest))
			var release struct {
				Identity     string
				Modules      []json.RawMessage
				Sites, Links int
			}
			if err := json.Unmarshal([]byte(manifest), &release); err != nil {
				t.Fatal(err)
			}
			t.Logf("%d modules, %d sites, %d links", len(release.Modules), release.Sites, release.Links)
			var native []byte
			for _, ceiling := range []string{"host", "max256", "sse2", "scalar"} {
				for _, route := range []string{"source", "release"} {
					name := route + "-" + ceiling
					build := []string{"build"}
					if route == "source" {
						build = append(build, files.hapanta)
						build = append(build, resources...)
					} else {
						build = append(build, hir, "--allow-unsigned")
					}
					if ceiling != "host" {
						build = append(build, "--"+ceiling)
					}
					build = append(build, grants...)
					if ceiling == "host" && route == "source" {
						fixture.Build = append([]string(nil), build...)
					}
					build = append(build, "--verbose", "--object", name+".obj", "-o", name+".exe")
					started = time.Now()
					report := call(compiler, build...)
					dt := time.Since(started).Nanoseconds()
					if ceiling == "host" {
						if route == "source" {
							fixture.SourceNS = dt
						} else {
							fixture.ReleaseNS = dt
						}
					}
					write(name+".log", []byte(report))
				}
				dev, pub := filepath.Join(dir, "source-"+ceiling+".obj"), filepath.Join(dir, "release-"+ceiling+".obj")
				text := requireCode(t, dev, pub, ".text")
				requireCode(t, dev, pub, ".pdata")
				requireCode(t, dev, pub, ".xdata")
				if ceiling == "host" {
					native = text
				}
				t.Logf("%s  instruction bytes %d  sha256 %x", ceiling, len(text), sha256.Sum256(text))
			}
			wrapper := filepath.Join(dir, "Workload.exe")
			started = time.Now()
			bundled := call(compiler, "bundle", hir, "--allow-unsigned", "-o", wrapper)
			fixture.BundleNS = time.Since(started).Nanoseconds()
			t.Log(bundled)
			policyBytes, err := json.Marshal(policy)
			if err != nil {
				t.Fatal(err)
			}
			write("roles.json", policyBytes)
			store := filepath.Join(dir, "local")
			direct, active := filepath.Join(dir, "release-host.exe"), filepath.Join(store, "Workload.exe")
			install := func(name, action string) (generationReport, int64) {
				t.Helper()
				args := []string{"--hapanta", action, "--quiet", "--allow-unsigned", "--root", store, "--policy", filepath.Join(dir, "roles.json")}
				started := time.Now()
				output := call(wrapper, args...)
				ns := time.Since(started).Nanoseconds()
				write(name, []byte(output))
				var installed generationReport
				requireMeasurement(t, json.Unmarshal([]byte(output), &installed))
				actual := installed.Native
				if len(installed.Warnings) > 0 || actual.Affinity == 0 || actual.Identity != release.Identity || installed.Identity != release.Identity ||
					actual.Instructions != fmt.Sprintf("%x", sha256.Sum256(native)) || actual.Code != len(native) {
					t.Fatal("launcher and direct host plan differ", output)
				}
				requireImage(t, direct, active, installed)
				return installed, ns
			}
			first, elapsed := install("initial.json", "prepare")
			fixture.PrepareNS = elapsed
			installed, elapsed := install("generation.json", "repair")
			fixture.RepairNS = elapsed
			fixture.FirstBuild, fixture.RepairBuild = first.Native.Build, installed.Native.Build
			if first.Profile != installed.Profile || first.Native.Affinity != installed.Native.Affinity {
				t.Fatal("repair changed the native target")
			}
			fileBytes := func(path string) int64 {
				fi, err := os.Stat(path)
				requireMeasurement(t, err)
				return fi.Size()
			}
			actual := installed.Native
			fixture.HIRBytes, fixture.BundleBytes, fixture.ActiveBytes = fileBytes(filepath.Join(dir, hir)), fileBytes(wrapper), fileBytes(active)
			linked := requireCode(t, direct, active, ".htext")
			if len(linked) != len(native) {
				t.Fatal("incorrect linked code section length")
			}
			fixture.Identity, fixture.Profile = installed.Identity, installed.Profile
			fixtures[family] = fixture
			t.Logf("installed %s  %d bytes  linked code sha256 %x", installed.Profile, actual.Bytes, sha256.Sum256(linked))
		})
	}
	if err := tool.verify(compiler); err != nil {
		t.Fatal(err)
	}
	if len(fixtures) != 2 {
		t.Fatal("missing verified application")
	}
	return root, fixtures
}
