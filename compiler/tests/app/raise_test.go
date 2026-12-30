package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestRaise(t *testing.T) {
	env := installed(t)
	path := env.write(t, `Count ℤ ⊨ ℤ
Count n∷ℤ ←
    n < 0 : ↯ "negative count"
    2 × n
Describe n ←
    n = 0 : 7
    ↯ "offset " , std.text.Show n
Tail n ←
    n = 0 : ↯ "late λ"
    Tail n - 1
⎕ Open _ ← ⟨opened: 1⟩
⎕ id Use _ ← id
⎕ Close _ ←
    closed ← ⎕ std.io.console.Print "released"
    ↯ "secondary"
⎕ Fail _ ← ↯ "primary"
⎕ Check mode ←
    mode ≡ "scalar" : Count ¯1
    mode ≡ "vector" : Count 0‿4‿¯7‿¯3
    mode ≡ "dynamic" : Describe 18
    mode ≡ "tail" : Tail 20000
    mode ≡ "cleanup" : ⎕ (Open 0) std.task.Using ⟨use: Use, run: Fail, release: Close⟩
    mode ≡ "invalid" : ↯ 12
    mode ≡ "unused" : 42
    mode ≡ "type" : text std.math.number.Parse ""
    mode ≡ "rank" : f64[2] std.math.number.Parse b"7"
    (Describe 0) + Count 4
⎕ Main env ⇐
    reply ← ⎕ Check env.argv[0]
    done ← ⎕ std.io.console.Print reply
    0
`)
	args := []string{"--grant", "argv", "--grant", "stdout"}
	plan := run(t, append([]string{"explain", path, "--ir"}, args...)...)
	requireText(t, plan, "hp_raise_text", "hp_raise ")
	original := map[string]string{}
	for i, opts := range bothModes {
		exe := env.build(t, path, fmt.Sprintf("assert%d", i), append(args, opts...)...)
		for mode, expected := range map[string]string{"ok": "15", "unused": "42"} {
			out, err := env.invoke(t, exe, "", 0, mode)
			if strings.TrimSpace(out) != expected || err != "" {
				t.Fatalf("guard was not skipped for %s\n%s%s", mode, out, err)
			}
		}
		for _, c := range []struct {
			mode, output string
			parts        []string
		}{
			{"scalar", "", []string{"case.hap:3:", "negative count"}},
			{"vector", "", []string{"case.hap:3:", "negative count", "at index 2"}},
			{"dynamic", "", []string{"case.hap:7:", "offset 18"}},
			{"tail", "", []string{"case.hap:9:", "late λ"}},
			{"cleanup", "released\n", []string{"case.hap:16:", "primary"}},
			{"invalid", "", []string{"expected one text"}},
			{"type", "", []string{"Parse requires an integer or floating target"}},
			{"rank", "", []string{"Parse requires a scalar target"}},
		} {
			out, err := env.invoke(t, exe, "", 1, c.mode)
			if out != c.output {
				t.Fatalf("unexpected effects in %s\n%s%s", c.mode, out, err)
			}
			requireText(t, err, c.parts...)
			excludeText(t, err, "secondary")
			if before, ok := original[c.mode]; ok && before != err {
				t.Fatalf("different fault in %s\n%s\n%s", c.mode, before, err)
			}
			original[c.mode] = err
		}
	}
}
