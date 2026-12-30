package app

import (
	"flag"
	"fmt"
	"math"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

var consoleBaseline = flag.String("console-baseline", "", "optional previous compiler for numeric console inputs")

const consoleApplication = `⎕ ReadInts _ ←
    saved ← std.io.console.ReadI32 ⟨⟩
    items ← ⎕ saved
    ⎕ std.io.console.Print items
⎕ ReadFloats _ ←
    items ← ⎕ std.io.console.ReadF32 ⟨⟩
    ⎕ std.io.console.Print u32 ⊥ ⊤ items
⎕ Main env ⇐
    name ← env.argv[0]
    name ≡ "ints" : ⎕ ReadInts 0
    name ≡ "floats" : ⎕ ReadFloats 0
    0
`

func TestConsoleNumbers(t *testing.T) {
	i := installed(t)
	app := i.write(t, consoleApplication)
	t.Run("plan", func(t *testing.T) {
		ir := run(t, "explain", app, "--grant", "argv", "--ir")
		requireText(t, ir, "hp_segment_record ", "hp_segment_fold ", "hp_convert_column ", "f32 map")
		for _, name := range []string{"ReadI32", "ReadF32"} {
			text := run(t, "source", "std.io.console."+name)
			requireText(t, text, "⎕ "+name+" · ⊨", "⎕ "+name+" input ⇐")
			excludeText(t, text, "native.console."+name)
		}
	})
	for _, compiler := range []string{tool(t), *consoleBaseline} {
		if compiler == "" {
			continue
		}
		modes := bothModes
		title := "current"
		if compiler != tool(t) {
			modes = modes[:1]
			title = "previous"
		}
		for index, mode := range modes {
			t.Run(fmt.Sprintf("%s%d", title, index), func(t *testing.T) {
				exe := filepath.Join(i.work, fmt.Sprintf("reader%s%d.exe", title, index))
				i.invoke(t, compiler, "", 0, append([]string{"build", app, "-o", exe, "--grant", "argv"}, mode...)...)
				read := func(kind, input, answer string) {
					t.Helper()
					out, err := i.invoke(t, exe, input+"\n", 0, kind)
					if err != "" || out != answer+"\n" {
						t.Fatalf("%s read %.240q produced %.300q, want %.300q, error %s", kind, input, out, answer, err)
					}
				}
				bad := func(kind, token string) {
					t.Helper()
					out, err := i.invoke(t, exe, "0\t2 \t"+token+" \t  99 bad-tail\n", 1, kind)
					if out != "" {
						t.Fatal(out)
					}
					requireText(t, err, "invalid numeric input "+token+"\n")
				}
				for _, typ := range []string{"ints", "floats"} {
					read(typ, "", "[]")
					read(typ, " \v \t\f \r ", "[]")
					_, msg := i.invoke(t, exe, "", 1, typ)
					requireText(t, msg, "end of input")
					for _, token := range []string{"+0", "-", "+1", "--0", "0x01", "1_000", "λ", "０", "1\u00a02", "3.4.5", "bad"} {
						bad(typ, token)
					}
				}
				read("ints", " -0\t0007\v-004\f88 \r-2147483648 \t 2147483647  ", "[0 7 -4 88 -2147483648 2147483647]")
				read("ints", strings.Repeat("0", 512)+"31 -"+strings.Repeat("0", 511)+"31", "[31 -31]")
				for _, token := range []string{"2147483648", "-2147483649", "2e2", "-1.0", strings.Repeat("9", 270)} {
					bad("ints", token)
				}
				read("floats", "-0 -.0 -00e1 .0 2. .2 -.3 1e1 1e+1 1e-1 1e-45 0e-1000000000",
					"[2147483648 2147483648 2147483648 0 1073741824 1045220557 3197737370 1092616192 1092616192 1036831949 1 0]")
				read("floats", "Inf -iNF iNFiniTy -INFINITY nan -NaN NAN() -NAN() nan(ind) NaN(InD) NAN(SNAN) -Nan(snan) nan(qnan) nan(1234) nan(abc_d)",
					"[2139095040 4286578688 2139095040 4286578688 2143289344 4290772992 2143289344 4290772992 4290772992 4290772992 2139095041 4286578689 2143289344 2143289344 2143289344]")
				for _, token := range []string{".", "-.", "1e-", "1e-46", "3.5e38", "-1e90", "nan(@)", "nan(", "+inf", "infi", "+-1", "e0", "-e4", "1e2.3", "1e--2", "1E+e", "1ee2", "1e2E0", ".e1", "1e.2"} {
					bad("floats", token)
				}
				rng := rand.New(rand.NewSource(53001))
				ints := make([]int32, 513)
				literals := make([]string, len(ints))
				for k := range ints {
					ints[k] = int32(rng.Uint32())
					literals[k] = strconv.FormatInt(int64(ints[k]), 10)
				}
				read("ints", strings.Join(literals, "\t  "), fmt.Sprint(ints))
				literals = []string{"16777216", "16777217", "-16777217", "0.0000001", "0.00000001", "-10000000000000000", "-.0000000", "1.000000059604644775390625", "1.000000059604644775390626"}
				for k := 0; k < 256; k++ {
					p := fmt.Sprintf("%d.%03d", rng.Intn(10000), rng.Intn(1000))
					if k%2 == 0 {
						p = "-" + p
					}
					literals = append(literals, p)
					f := float64(math.Float32frombits(rng.Uint32()))
					if !math.IsNaN(f) && !math.IsInf(f, 0) {
						literals = append(literals, strconv.FormatFloat(f, 'g', -1, 32))
					}
				}
				// Exercise all boundaries of the exact-power path, including
				// signs of zero and the first coefficient requiring a fallback.
				for _, coefficient := range []string{"0", "-0", "1.", "-.5", "16777216", "16777217", "0.0016777216", "0.00000000001", "-1.6777216"} {
					for exponent := -12; exponent <= 22; exponent++ {
						literals = append(literals, fmt.Sprintf("%sE%+04d", coefficient, exponent))
					}
				}
				var bits []uint32
				for _, v := range literals {
					n, err := strconv.ParseFloat(v, 32)
					if err != nil {
						t.Fatal(err)
					}
					bits = append(bits, math.Float32bits(float32(n)))
				}
				read("floats", strings.Join(literals, "\t"), fmt.Sprint(bits))
			})
		}
	}
}
