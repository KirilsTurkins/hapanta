//go:build windows || linux

// This driver uses the COFF and ELF readers in objects_windows.go and
// objects_linux.go. The Darwin native and embedding tests live in app.
package main

import (
	"bytes"
	"context"
	"encoding/csv"
	"fmt"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"time"
)

var compiler = os.Args[1]
var join = filepath.Join

func must(e error) {
	if e != nil {
		panic(e)
	}
}
func ensure(ok bool, v ...any) {
	if !ok {
		panic(fmt.Sprint(v...))
	}
}
func contains(s string, items ...string) {
	for _, x := range items {
		ensure(strings.Contains(s, x), "missing ", x)
	}
}
func excludes(s string, items ...string) {
	for _, x := range items {
		ensure(!strings.Contains(s, x), "unexpected ", x)
	}
}
func read(f string) string {
	b, e := os.ReadFile(f)
	must(e)
	return strings.ReplaceAll(strings.TrimPrefix(string(b), "\ufeff"), "\r\n", "\n")
}
func save(f, s string) { must(os.WriteFile(f, []byte(s), 0600)) }
func run(exe string, args ...string) string {
	ctx, cancel := context.WithTimeout(context.Background(), 5*time.Minute)
	defer cancel()
	c := exec.CommandContext(ctx, exe, args...)
	b, e := c.Output()
	if e != nil {
		if x, ok := e.(*exec.ExitError); ok {
			fmt.Fprintln(os.Stderr, string(x.Stderr))
		}
		panic(fmt.Sprintf("%s %q: %v %s", exe, args, e, b))
	}
	return strings.ReplaceAll(string(b), "\r\n", "\n")
}

func main() {
	extra := options()
	mode := ""
	if len(extra) > 0 {
		mode = extra[0]
	}
	plain, bench := mode == "--plain", mode == "--benchmark"
	out, e := os.MkdirTemp(filepath.Dir(compiler), "machine-")
	must(e)
	defer os.RemoveAll(out)
	if bench {
		out = join(filepath.Dir(compiler), "timings")
		must(os.MkdirAll(out, 0755))
	}
	if mode == "--embedding" {
		obj, exe := join(out, "geometry"+objectSuffix), join(out, "geometry"+exeSuffix)
		run(compiler, "kernels", "compiler/tests/machine/embedding/geometry.hap", "--force", "-o", obj)
		link(obj, exe)
		s := run(exe)
		ensure(strings.TrimSpace(s) == "5\n13\n17\nOverflow at index 1", s)
		return
	}
	if !plain && !bench {
		for _, bad := range []string{"n∷ℤ Wrong xs∷f32[·] ⇐ {9f32}⍣(n) xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {9f64 + ⍵}⍣(n) xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {⍺ + ⍵}⍣(n) xs",
			"n∷ℤ Wrong xs∷i32[·] ⇐ {1i32 + ⍵}⍣(n) xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {1f32 + ⍵}⍣4 xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {1f32 + ⍵}⍣(xs) xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {1f32 + ⍵}⍣(n) n",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {+/ ⍵}⍣(n) xs",
			"n∷ℤ Wrong xs∷f32[·] ⇐ {1f32 + n}⍣(n) xs"} {
			src, obj := join(out, "wrong.hap"), join(out, "wrong"+objectSuffix)
			save(src, bad+"\n")
			cmd := exec.Command(compiler, "kernels", src, "-o", obj)
			_, err := cmd.Output()
			x, ok := err.(*exec.ExitError)
			_, e := os.Stat(obj)
			ensure(ok && x.ExitCode() == 1 && strings.Contains(string(x.Stderr), "cannot export this expression") && os.IsNotExist(e), bad)
		}
	}
	profile := run(compiler, "host")
	if bench {
		contains(profile, "AVX2=1", "POPCNT=1")
	}
	for _, m := range []string{"native", "max256", "sse2", "scalar"} {
		if bench && m == "sse2" {
			continue
		}
		obj, exe := join(out, m+objectSuffix), join(out, m+exeSuffix)
		args := []string{"kernels", "compiler/tests/kernels.hap"}
		if m != "native" {
			args = append(args, "--"+m)
		}
		if !bench {
			args = append(args, "--ir")
		}
		if plain {
			args = append(args, "--no-opt")
		}
		args = append(args, "--force", "-o", obj)
		plan := run(compiler, args...)
		save(join(out, m+".plan"), plan)
		if bench {
			link(obj, exe, extra[1:]...)
			measure(out, exe, m, 51, "hap_median")
			if m == "native" {
				measure(out, exe, "workers", 15, "work_median", "--workers")
				measure(out, exe, "trees", 20, "work_median", "--trees")
				for _, suffix := range []string{"", "1"} {
					if suffix == "1" {
						must(os.Setenv("HAPANTA_WORKERS", "1"))
					}
					measure(out, exe, "gram"+suffix, 10, "gram_median", "--gram")
					measure(out, exe, "products"+suffix, 22, "plan_median", "--products")
				}
				os.Unsetenv("HAPANTA_WORKERS")
			}
			continue
		}
		terms := strings.Fields(strings.Split(strings.TrimSpace(strings.SplitN(plan, "kernel hapanta_Step  i32 map", 2)[1]), "\n\n")[0])
		tail, step := "t3 = + t2 t1 yield t3", "4"
		if plain {
			tail, step = "t3 = literal 0x1 t4 = + t2 t3 yield t4", "5"
		}
		ensure(strings.Join(terms, " ") == "t0 = right t1 = literal 0x1 t2 = + t0 t1 "+tail, terms)
		var panels []string
		if !plain {
			first, e := os.ReadFile(obj)
			must(e)
			run(compiler, args...)
			second, e := os.ReadFile(obj)
			must(e)
			ensure(bytes.Equal(first, second), "nondeterministic object")
			panels = inspectObject(m, profile, plan, obj, first)
		}
		link(obj, exe)
		if len(panels) > 0 {
			contains(run(exe, "--unwind", panels[0], panels[1]), "20 matrix prologue unwind checks passed")
		}
		contains(run(exe, "--step-code", step), "comparisons passed")
		if m == "native" && !plain {
			for _, n := range []int{1, 2, 3, 8} {
				must(os.Setenv("HAPANTA_WORKERS", fmt.Sprint(n)))
				s := run(exe, "--parallel")
				v, e := strconv.Atoi(strings.TrimSpace(strings.Split(s, "worker limit=")[1]))
				must(e)
				ensure(v >= 1 && v <= n, s)
			}
			os.Unsetenv("HAPANTA_WORKERS")
		}
	}
}
func validate(m, profile, plan, meta, a string) {
	has := strings.Contains
	line := func(sym string) string {
		for _, l := range strings.Split(plan, "\n") {
			if strings.HasPrefix(l, "hapanta_"+sym+" ") {
				return l
			}
		}
		panic(sym)
	}
	block := func(sym string) string {
		return strings.Split(strings.SplitN(a, "hapanta_"+sym+":", 2)[1], "hapanta_")[0]
	}
	contains(plan, "reused=1", "fused pairwise sum", "ordered k", "moving sum", "ordered axis sum", "ordered axis scan", "hoisted scalar", "scalar broadcast", "hapanta_Orbit ", "fused minimum", "fused maximum", "i32 checked sum", "i32 checked scan")
	ensure(strings.Count(plan, "register iteration") == 17, "iteration")
	contains(line("Toggle"), "step parity")
	contains(line("Clipped"), "at most one step")
	contains(line("Reorder"), "saved-spills=", "spills=0 ")
	for _, n := range strings.Fields("DownScale UpScaleD Clip ClipD") {
		contains(line(n), "simplified=2 ")
	}
	for _, n := range strings.Fields("FloorI CeilingI SignI BitsI BlendI") {
		contains(line(n), "checks=0 ")
	}
	contains(meta, "hp_partition_hapanta_Three", "hp_partition_hapanta_Bias", "hapanta_requirements")
	for _, n := range []string{"downscale", "upscaled"} {
		contains(block(n), "mul")
		excludes(block(n), "div")
	}
	excludes(a, "vfmadd", "vfnmadd")
	if has(plan, "streaming stores") {
		contains(a, "vmovntps", "vmovntpd", "sfence")
	}
	wide := m == "native" && has(profile, "AVX512F=1")
	if wide {
		contains(plan, "masked tail", "alignment-aware")
		for _, n := range strings.Fields("length distance squaresum squaresumd three four orbit") {
			contains(block(n), "{k1}{z}", "]{k1}", "kmovw")
		}
		excludes(a, "sqrtss", "sqrtsd")
		contains(a, "vshuff32x4", "vshuff64x2", "vpmaxuq", "zmm", "vbroadcastss")
		if has(profile, "AVX512VL=1") {
			contains(plan, "hoisted constants", "register tree=256", "register tree=64", "matrix-vector register transpose", "masked tail up to five packs")
			contains(a, "vpternlogd", "vptestmd", "vpermi2d", "kortestw")
			ensure(strings.Count(plan, "register transpose rows=") == 14 && strings.Count(plan, "paired inputs") == 10, "row tiles")
			l, e := strconv.Atoi(strings.Fields(strings.Split(profile, "smallest L1 data (KiB, 0 if unknown)=")[1])[0])
			must(e)
			if l >= 6 {
				contains(plan, "16 cached packs")
				contains(block("bias"), "zmm31")
			}
			contains(block("matrix"), "zmm31", "kmovw")
		}
	} else {
		contains(a, "sqrtss", "sqrtsd")
	}
	if m == "scalar" {
		excludes(a, "mulps", "mulpd")
	} else {
		contains(plan, "final pack at row edge")
		contains(a, "minps", "minpd", "addps", "paddd")
		ensure(has(a, "movmskps") || has(a, "vptestmd"), "packed arithmetic")
	}
	if (m == "native" || m == "max256") && has(profile, "AVX2=1") {
		contains(a, "vpabsd", "vpmaxud", "vpmuldq", "vptest")
		contains(plan, "unsigned peak")
		if m == "native" && has(profile, "AVX512VL=1") {
			contains(a, "valignd")
			ensure(strings.Count(plan, "exact prefixes=64") == 2, "prefixes")
		} else {
			contains(a, "vperm2i128")
			ensure(strings.Count(plan, "range-checked blocks=64") == 2, "guard")
		}
	}
	if has(profile, "POPCNT=1") {
		if wide {
			contains(a, "vcompressps", "vcompresspd")
		}
		if m == "max256" && has(profile, "AVX2=1") {
			contains(a, "vpermd", "vpmovzxbd")
		}
	}
	if m == "sse2" || m == "max256" || m == "native" && has(profile, "AVX512F=0") {
		ensure(strings.Count(plan, "2/3-row reuse, saved XMM6-13") == 2, "panels")
	}
	if m == "sse2" || m == "scalar" {
		excludes(a, "popcnt", "ymm", "vzeroupper")
	}
	if m != "native" {
		excludes(a, "zmm")
	}
}
func measure(out, exe, name string, n int, key string, args ...string) {
	var rows, samples []string
	for _, s := range strings.Split(strings.TrimSpace(run(exe, append(args, "--samples")...)), "\n") {
		if strings.HasPrefix(s, "sample,") {
			samples = append(samples, s[7:])
		} else {
			rows = append(rows, s)
		}
	}
	data := strings.Join(rows, "\n") + "\n"
	tab, e := csv.NewReader(strings.NewReader(data)).ReadAll()
	must(e)
	v := 3
	if len(args) > 0 {
		v = 2
	}
	ensure(len(tab) == n+1 && len(samples) == n*15*v, name)
	index := -1
	for i, k := range tab[0] {
		if k == key {
			index = i
		}
	}
	ensure(index >= 0, key)
	for _, r := range tab[1:] {
		x, e := strconv.ParseFloat(r[index], 64)
		must(e)
		ensure(x > 0, r)
	}
	save(join(out, name+".csv"), data)
	save(join(out, name+"-samples.csv"), "kernel,work,trial,order,variant,calls,ns_per_work,left_mod64,right_mod64,out_mod64\n"+strings.Join(samples, "\n")+"\n")
}
