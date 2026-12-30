package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func TestComputedForms(t *testing.T) {
	t.Run("dimensions", testDimensions)
	t.Run("sampling", testSampleLoop)
}

func testDimensions(t *testing.T) {
	program := source(t, `Fits options ←
    Read row∷i32[+options.width] ← +/ row
    Read options.input
packet Check bytes ← bytes ∷ u8[packet.length]
Shape n ← ⍴ f32[row:+n, col:n + 1]
Vector n ← ≢ i32[+n]
Bad start ← start Check b"x"
⎕ Main env ⇐
    mode ← env.argv[0]
    mode ≡ "negative" : Vector ¯1
    mode ≡ "wrong" : Vector "x"
    mode ≡ "rank" : Vector 1‿2
    mode ≡ "length" : ≢ Bad ⟨length: 2⟩
    mode ≡ "mismatch" : Fits ⟨width: 2, input: 1i32‿2i32‿3i32⟩
    mode ≡ "large" : Vector 9223372036854775808
    first ← ⎕ std.io.console.Print Shape 3
    second ← ⎕ std.io.console.Print (⟨length: 3⟩ Check b"abc") ≡ b"abc"
    third ← ⎕ std.io.console.Print Fits ⟨width: 2, input: 2‿2 ⍴ 1i32‿2i32‿3i32‿4i32⟩
    fourth ← ⎕ std.io.console.Print Vector 1000000000000
    blank ← [] ∷ i32[≢ b""]
    fifth ← ⎕ std.io.console.Print blank ≡ ([] ∷ i32[0])
    x ← (2‿3 ⍴ ⍳ 6)@[row,col]
    y ← x ∷ ℤ[row:≢ x, col:≢ b"abc"]
    sixth ← ⎕ std.io.console.Print y ≡ x
    0
`)
	expect := map[string]string{"negative": "nonnegative length", "wrong": "one ℤ index", "rank": "one ℤ index", "length": "lengths 2 and 1", "mismatch": "lengths", "large": "integer out of range"}
	errors := map[string]string{}
	for i, flags := range [][]string{nil, {"--no-opt"}} {
		exe := filepath.Join(filepath.Dir(program), executableName(fmt.Sprintf("shapes%d", i)))
		run(t, append([]string{"build", program, "-o", exe, "--grant", "argv"}, flags...)...)
		checkLines(t, execute(t, false, exe, "ok"), []string{"[3 4]", "true", "[3 7]", "1000000000000", "true", "true"})
		for key, phrase := range expect {
			problem := execute(t, true, exe, key)
			if !strings.Contains(problem, phrase) || i > 0 && errors[key] != problem {
				t.Errorf("%s diagnostic\n%s\n%s", key, problem, errors[key])
			}
			errors[key] = problem
		}
	}
	for _, test := range []struct{ expr, phrase string }{
		{"i32[⎕ std.io.console.Print 3]", "a form dimension cannot perform a request"},
		{"i32[1‿2]", "one ℤ length"},
		{"i32[1 … 3]", "one ℤ length"},
	} {
		path := source(t, "bad ← "+test.expr+"\n")
		if output := reject(t, "check", path); !strings.Contains(output, test.phrase) {
			t.Errorf("wrong error for %s\n%s", test.expr, output)
		}
	}
}

func testSampleLoop(t *testing.T) {
	program := source(t, `⎕ Exercise t ←
    Sleep i ← t.timer std.time.Sleep ⟨nanoseconds: i + 1⟩
    Echo i ← i
    result ← ⎕ t.timer std.dev.bench.Sample ⟨work: Sleep, count: 1000⟩
    more ← ⎕ t.timer std.dev.bench.Sample ⟨work: Echo, count: 10⟩
    ⟨slept: +/ result.nanoseconds, pure: +/ more.nanoseconds⟩
⎕ Main env ⇐
    mode ← env.argv[0]
    mode ≡ "empty" : ⎕ env.clock std.dev.bench.Sample ⟨work: 42, count: 0⟩
    mode ≡ "bad" : ⎕ env.timer std.dev.bench.Sample ⟨work: 42, count: ¯9⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime ⟨start: ⟨unixNanoseconds: 0⟩, run: Exercise⟩
    a ← ⎕ std.io.console.Print session.reply
    b ← ⎕ std.io.console.Print ≢ ⍸ session.trace.event ∊ ["sleep"]
    c ← ⎕ std.io.console.Print ≢ ⍸ session.trace.event ∊ ["measure"]
    0
`)
	grants := []string{"--grant", "argv", "--grant", "timer", "--grant", "clock"}
	ir := run(t, append([]string{"explain", program, "--ir"}, grants...)...)
	if !strings.Contains(ir, "hp_tail_join") || strings.Contains(ir, "hp_std_bench_Sample") {
		t.Fatalf("expected a compiled sampling loop\n%s", ir)
	}
	for i, flags := range [][]string{nil, {"--no-opt"}} {
		exe := filepath.Join(filepath.Dir(program), executableName(fmt.Sprintf("samples%d", i)))
		args := append([]string{"build", program, "-o", exe}, grants...)
		run(t, append(args, flags...)...)
		checkLines(t, execute(t, false, exe, "ok"), []string{"⟨pure: 0, slept: 500500⟩", "1000", "2020"})
		for key, phrase := range map[string]string{"empty": "expected a timer", "bad": "expected a nonnegative length"} {
			if err := execute(t, true, exe, key); !strings.Contains(err, phrase) {
				t.Errorf("wrong error for %s\n%s", key, err)
			}
		}
	}
}
