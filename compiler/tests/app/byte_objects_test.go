package app

import (
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

var (
	cellLinker = flag.String("cell-linker", "", "MSVC linker")
	cellCRT    = flag.String("cell-crt", "", "MSVC library directory")
	cellSDK    = flag.String("cell-sdk", "", "Windows SDK library directory")
	cellUCRT   = flag.String("cell-ucrt", "", "UCRT library directory")
	cellRunner = flag.String("cell-runner", "", "guarded byte-kernel runner library")
)

func rejectExports(t *testing.T) {
	t.Helper()
	const original = `Split x∷u8[1] ⇐
    digits ← b"0123456789ABCDEF"
    digits[16‿16 ⊤ 256 ⊥ ⊥ x]
`
	for _, edit := range [][2]string{
		{"[1]", "[2]"}, {"[1]", "[·]"}, {"u8", "i8"}, {"16‿16", "2‿2"},
		{"ABCDEF", "ABCDE"}, {"256", "250"}, {"[1]", "[sample:1]"},
		{"    digits[", "    extra ← 1 ÷ 0\n    digits["},
	} {
		app := source(t, strings.ReplaceAll(original, edit[0], edit[1]))
		obj := filepath.Join(filepath.Dir(app), "unsupported.obj")
		err := reject(t, "kernels", app, "-o", obj)
		if _, stat := os.Stat(obj); !os.IsNotExist(stat) || !strings.Contains(err, "cannot export this expression") {
			t.Fatalf("unsupported export %q\n%s", edit, err)
		}
	}
}

func checkByteAssembly(t *testing.T, plan, code string, avx, popcnt bool) {
	t.Helper()
	if !strings.Contains(plan, "hapanta_Sextets  u8.fields  input 3  widths 6 6 6 6") ||
		strings.Count(plan, "u8.pack  input") != 11 || !strings.Contains(plan, "u8.map  domain 256") ||
		strings.Count(plan, "ordered register") != 15 || strings.Count(plan, "transition rows=") != 2 {
		t.Fatal("missing field, packing, table or recurrence kernels")
	}
	wanted := []string{"hapanta_hexdigits:", "hapanta_sextets:"}
	if avx && popcnt {
		if strings.Count(plan, "AVX2 count + POPCNT") != 12 {
			t.Error("expected twelve vector counts")
		}
		wanted = append(wanted, "vpcmpeqb", "vpcmpgtb", "vpmovmskb", "popcnt", "vzeroupper")
	} else if strings.Contains(code, "popcnt") {
		t.Error("unexpected POPCNT")
	}
	if avx {
		wanted = append(wanted, "vpshufb", "vpmulhuw", "vpblendvb", "vpmaddubsw", "vpmaddwd", "vptest", "vzeroupper")
	} else if strings.Contains(code, "ymm") || strings.Contains(code, "vzeroupper") {
		t.Error("unexpected AVX instructions")
	}
	for _, op := range wanted {
		if !strings.Contains(code, op) {
			t.Errorf("missing %s", op)
		}
	}
}

// Link the generated object directly to a guarded host. No Hapanta
// runtime is linked into this executable.
func TestByteObjects(t *testing.T) {
	if *cellLinker == "" {
		t.Skip("use the byte_objects CTest target")
	}
	host := run(t, "host")
	avx, popcnt := strings.Contains(host, "AVX2=1"), strings.Contains(host, "POPCNT=1")
	modes := []string{"native", "max256", "scalar", "sse2"}
	rejectExports(t)
	src, examples, calls := byteObjectExamples()
	app := source(t, src)
	dumpbin := filepath.Join(filepath.Dir(*cellLinker), "dumpbin.exe")
	for _, mode := range modes {
		t.Run(mode, func(t *testing.T) {
			base := filepath.Join(t.TempDir(), mode)
			obj, exe := base+".obj", base+".exe"
			args := []string{"kernels", app, "--ir", "-o", obj}
			if mode != "native" {
				args = append(args, "--"+mode)
			}
			plan := run(t, args...)
			code := strings.ToLower(execute(t, false, dumpbin, "/nologo", "/disasm", obj))
			checkByteAssembly(t, plan, code, avx && (mode == "native" || mode == "max256"), popcnt)
			execute(t, false, *cellLinker, "/nologo", "/machine:x64", "/include:main", "/subsystem:console", "/incremental:no",
				"/out:"+exe, "/libpath:"+*cellCRT, "/libpath:"+*cellSDK, "/libpath:"+*cellUCRT,
				obj, *cellRunner, "kernel32.lib", "crypt32.lib")
			result := command{stdin: examples}.execute(t, exe)
			expected := fmt.Sprintf("%d guarded object calls passed", calls)
			if got := strings.TrimSpace(string(result.stdout)); got != expected {
				t.Fatalf("got %q, want %q", got, expected)
			}
			t.Log(expected)
		})
	}
}
