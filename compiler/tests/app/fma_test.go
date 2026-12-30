package app

import (
	"bytes"
	"debug/pe"
	"encoding/json"
	"fmt"
	"math/big"
	"math/rand"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

// Compute the exact sum of the unrounded product and the addend. Convert
// directly to the target width so binary32 avoids double rounding.
func (g *expressionSource) fma(a, b, c float64) float64 {
	v := new(big.Rat).SetFloat64(a)
	v.Mul(v, new(big.Rat).SetFloat64(b))
	v.Add(v, new(big.Rat).SetFloat64(c))
	if g.width == 32 {
		f, _ := v.Float32()
		return float64(f)
	}
	f, _ := v.Float64()
	return f
}

func (g *expressionSource) fmaCases(out, application *strings.Builder) {
	kind := fmt.Sprintf("f%d", g.width)
	fmt.Fprintf(out, `a∷%[1]s Test%[1]s b∷%[1]s ←
    u ← a + b
    v ← a - b
    w ← a × b
    t ← b × b
    r ← a × a
    p ← std.math.number.Fma ⟨x: w, y: t, add: r⟩
    q ← std.math.number.Fma ⟨x: p, y: u, add: v⟩
    (((((((a + b) + u) + v) + w) + t) + r) + p) + q
a∷%[1]s Keep%[1]s b∷%[1]s ←
    z ← std.math.number.Fma ⟨x: a, y: b, add: a + b⟩
    (z + a) - b
`, kind)
	const n = 97
	var x, y, answers, keep [n]float64
	round := g.rounded
	for i := range x {
		a, b := round(8*g.rng.Float64()-4), round(8*g.rng.Float64()-4)
		x[i], y[i] = a, b
		u, v, w, t, r := round(a+b), round(a-b), round(a*b), round(b*b), round(a*a)
		p := g.fma(w, t, r)
		q := g.fma(p, u, v)
		// The narrow register plan must spill several live intermediates.
		z := u
		for _, k := range []float64{u, v, w, t, r, p, q} {
			z = round(z + k)
		}
		answers[i] = z
		keep[i] = round(round(g.fma(a, b, u)+a) - b)
	}
	if application != nil {
		fmt.Fprintf(application, `    x%[1]s ← %[2]s
    y%[1]s ← %[3]s
    (x%[1]s Test%[1]s y%[1]s) ≢ %[4]s : ⟨status: 1, diagnostic: "Test%[1]s rounding"⟩
    (x%[1]s Keep%[1]s y%[1]s) ≢ %[5]s : ⟨status: 2, diagnostic: "Keep%[1]s rounding"⟩
`, kind, g.strand(x[:]), g.strand(y[:]), g.strand(answers[:]), g.strand(keep[:]))
		return
	}
	fmt.Fprintf(out, `"Rounding %s" ⊨
    a ← %s
    b ← %s
    (a Test%s b) ≡ %s
    (a Keep%s b) ≡ %s
`, kind, g.strand(x[:]), g.strand(y[:]), kind, g.strand(answers[:]), kind, g.strand(keep[:]))
}

func TestFMA(t *testing.T) {
	if *cellLinker == "" {
		t.Skip("requires MSVC path from CTest -cell-linker")
	}
	bin := filepath.Join(filepath.Dir(*cellLinker), "dumpbin.exe")
	g := expressionSource{rng: rand.New(rand.NewSource(27391))}
	var out strings.Builder
	for _, width := range []int{32, 64} {
		g.width = width
		g.fmaCases(&out, nil)
	}
	env := installed(t)
	path := env.write(t, out.String())
	host := run(t, "host")
	for _, mode := range cpuModes {
		name := "native"
		if len(mode) > 0 {
			name = mode[0][2:]
		}
		t.Run(name, func(t *testing.T) {
			obj := filepath.Join(env.work, name+".obj")
			plan := env.test(t, path, 2, append([]string{"--object", obj}, mode...)...)
			asm := strings.ToLower(execute(t, false, bin, "/nologo", "/disasm", obj))
			fused := (name == "native" || name == "max256") && strings.Contains(host, "FMA=1")
			if fused != strings.Contains(plan, "explicit FMA") || fused != strings.Contains(asm, "vfmadd") {
				t.Fatalf("FMA plan or code disagrees with host\n%s\n%s", host, plan)
			}
			if fused {
				requireText(t, asm, "vfmadd213", "vfmadd231", "ps ", "pd ")
				wide := name == "native" && strings.Contains(host, "AVX512F=1")
				if wide {
					requireText(t, asm, "{k1}{z}", "kmovw")
				} else {
					requireText(t, asm, "ss ", "sd ")
				}
				extended := wide && strings.Contains(host, "AVX512VL=1")
				if extended {
					requireText(t, asm, "zmm16")
				}
				spills := false
				for _, line := range strings.Split(plan, "\n") {
					if !strings.Contains(line, "explicit FMA") {
						continue
					}
					if extended {
						requireText(t, line, "spills=0", "masked tail")
					}
					if !strings.Contains(line, "spills=0") {
						spills = true
					}
				}
				if name == "max256" && !spills {
					t.Fatalf("spill path was skipped\n%s", plan)
				}
			}
			t.Log("verified 388 single-rounding results")
		})
	}
}

// A publisher may lack FMA. Ship the equations just once and demand
// correct single rounding both with and without local fused instructions.
func TestReleaseFMA(t *testing.T) {
	if *cellLinker == "" {
		t.Skip("requires MSVC path from CTest -cell-linker")
	}
	dumpbin := filepath.Join(filepath.Dir(*cellLinker), "dumpbin.exe")
	g := expressionSource{rng: rand.New(rand.NewSource(27391))}
	var out, body strings.Builder
	for _, width := range []int{32, 64} {
		g.width = width
		g.fmaCases(&out, &body)
	}
	out.WriteString("⎕ Main env ⇐\n")
	out.WriteString(body.String())
	out.WriteString("    ⟨status: 0, help: \"388 results verified\"⟩\n")
	dir := t.TempDir()
	path := save(t, filepath.Join(dir, "main.hap"), out.String())
	release := filepath.Join(dir, "Round.hir")
	run(t, "pack", path, "-o", release)
	if err := os.Remove(path); err != nil {
		t.Fatal(err)
	}
	host := run(t, "host")
	for _, mode := range cpuModes {
		name := "native"
		if len(mode) != 0 {
			name = mode[0][2:]
		}
		t.Run(name, func(t *testing.T) {
			obj, native := filepath.Join(dir, name+".obj"), filepath.Join(dir, name+".exe")
			plan := run(t, append([]string{"explain", release, "--allow-unsigned", "--ir-before"}, mode...)...)
			run(t, append([]string{"build", release, "--allow-unsigned", "--object", obj, "-o", native}, mode...)...)
			requireText(t, execute(t, false, native), "388 results verified")
			asm := strings.ToLower(execute(t, false, dumpbin, "/nologo", "/disasm", obj))
			fused := (name == "native" || name == "max256") && strings.Contains(host, "FMA=1")
			if strings.Contains(asm, "vfmadd") != fused || strings.Contains(plan, "explicit FMA") != fused {
				t.Fatalf("release froze a target-specific FMA decision: host %s, plan %t, machine code %t", host, strings.Contains(plan, "explicit FMA"), strings.Contains(asm, "vfmadd"))
			}
			if fused {
				requireText(t, plan, "hp_guarded_map")
			}
		})
	}
	t.Run("launcher", func(t *testing.T) {
		// The receipt and .hdata vary per publication. Compare the entire
		// linked instruction stream, including resolved helper references.
		text := func(path string) []byte {
			t.Helper()
			image, err := pe.Open(path)
			if err != nil {
				t.Fatal(err)
			}
			defer image.Close()
			section := image.Section(".htext")
			if section == nil || section.VirtualSize == 0 {
				t.Fatal("no application code", path)
			}
			data, err := section.Data()
			if err != nil || len(data) < int(section.VirtualSize) {
				t.Fatal("missing application code", err)
			}
			return data[:section.VirtualSize]
		}
		work := t.TempDir()
		bundle, direct := filepath.Join(work, "Round.exe"), filepath.Join(dir, "direct.exe")
		run(t, "build", release, "--allow-unsigned", "-o", direct)
		run(t, "bundle", release, "--allow-unsigned", "-o", bundle)
		if err := os.Remove(release); err != nil {
			t.Fatal(err)
		}
		offline := command{isolated: true, dir: work}
		destination := filepath.Join(work, "local")
		report := offline.execute(t, bundle, "--hapanta", "prepare", "--quiet", "--allow-unsigned", "--root", destination)
		var reply struct {
			Native   *struct{ FMA bool }
			Warnings []string
		}
		if err := json.Unmarshal(report.stdout, &reply); err != nil || reply.Native == nil || len(reply.Warnings) != 0 ||
			reply.Native.FMA != strings.Contains(host, "FMA=1") {
			t.Fatalf("unexpected installed FMA requirements: %v %.1400s", err, report.stdout)
		}
		if err := os.Remove(bundle); err != nil {
			t.Fatal(err)
		}
		active := filepath.Join(destination, "Round.exe")
		if !bytes.Equal(text(direct), text(active)) {
			t.Fatal("launcher changed the local FMA implementation")
		}
		out := offline.execute(t, active)
		requireText(t, string(out.stdout), "388 results verified")
		t.Logf("installed FMA=%t, all 388 results verified", reply.Native.FMA)
	})
}
