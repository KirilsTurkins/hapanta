package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func TestJoinReductions(t *testing.T) {
	t.Run("values", testJoinValues)
	t.Run("delimiters", testJoinDelimiters)
	t.Run("errors", testJoinFaults)
}

const joinEquations = `a Merge b ← ⊂ (⊃ a) , ⊃ b
a Insert b ← a , "·" , b
a Wrong b ← b , a
a Between b ← (a , "<->") , b
sep Capture words ←
    a Place b ← a , sep , b
    Place/₂ words
`

func testJoinValues(t *testing.T) {
	app := source(t, joinEquations+`words ← ["rain" ⋄ "é" ⋄ "" ⋄ "🙂" ⋄ "日本"]
⎕ std.io.console.Print ,/ words
⎕ std.io.console.Print "head" ,/ words
⎕ std.io.console.Print Insert/₂ words
⎕ std.io.console.Print Between/ words
⎕ std.io.console.Print "::" Capture words
⎕ std.io.console.Print "→" std.text.Join words@[token]
⎕ std.io.console.Print "x" std.text.Join []
⎕ std.io.console.Print "x" std.text.Join 0 ↑ [9]
⎕ std.io.console.Print "x" std.text.Join ["alone"]
⎕ std.io.console.Print Wrong/ words
⎕ std.io.console.Print {⍺ , "/" , ⍵}/ words
⎕ std.io.console.Print Insert/ ["alone"]
⎕ std.io.console.Print "head" Insert/ 0 ↑ [""]
⎕ std.io.console.Print 3 Capture ["only"]
pieces ← (⊂ b"abc")‿(⊂ b"")‿(⊂ b"z")‿(⊂ b"!?")
⎕ std.io.console.Print ⊃ Merge/₂ pieces
⎕ std.io.console.Print ⊃ (⊂ b"H") Merge/ pieces
⎕ std.io.console.Print ⊃ Merge/ (⊂ "a")‿(⊂ "bc")
a ← (2‿2 ⍴ 1‿2‿3‿4)@[row,col]
b ← (1‿2 ⍴ 5‿6)@[row,col]
matrix ← ⊃ Merge/₂ (⊂ a)‿(⊂ b)‿(⊂ 0 ↑ b)
⎕ std.io.console.Print matrix ≡ a , b
⎕ std.io.console.Print "€" std.text.Join [4] std.array.Fill "ß"
big ← [20000] std.array.Fill "aβ"
⎕ std.io.console.Print ≢ std.text.Utf8 "::" std.text.Join big
`)
	ir := run(t, "explain", app, "--ir")
	if !strings.Contains(ir, "Join  single allocation concatenation") || strings.Contains(ir, "hp_join_text") || strings.Count(ir, "hp_join_tree") < 4 || strings.Count(ir, "hp_join_fold") < 6 {
		for _, line := range strings.Split(ir, "\n") {
			if strings.Contains(line, "join") || strings.Contains(line, "concatenation") {
				t.Log(line)
			}
		}
		t.Fatal("missing concatenation plan")
	}
	words := []string{"rain", "é", "", "🙂", "日本"}
	expected := []string{strings.Join(words, ""), "head" + strings.Join(words, ""), strings.Join(words, "·"), strings.Join(words, "<->"), strings.Join(words, "::"), strings.Join(words, "→"), "", "", "alone", "日本🙂érain", strings.Join(words, "/"), "alone", "head", "only", "[97 98 99 122 33 63]", "[72 97 98 99 122 33 63]", "abc", "true", "ß€ß€ß€ß", "99998"}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testJoinDelimiters(t *testing.T) {
	plan := verifyCells(t, `a Separate b ← ⊂ (⊃ a) , b"::" , ⊃ b
a Bar b ← ⊂ ((⊃ a) , b"|") , ⊃ b
a Back b ← ⊂ (⊃ b) , b"-" , ⊃ a
Line words ← ⊃ Separate/₂ {⊂ ⊤ ⍵}¨ words
Pipe words ← ⊃ Bar/ {⊂ ⊤ ⍵}¨ words
Reversed words ← ⊃ Back/₂ {⊂ ⊤ ⍵}¨ words
pieces ← (⊂ b"abc")‿(⊂ b"")‿(⊂ b"z")
⎕ std.io.console.Print (Line "a"‿""‿"β"‿"z"‿"") ≡ ⊤ "a::::β::z::"
⎕ std.io.console.Print (Pipe "a"‿""‿"β"‿"z"‿"") ≡ ⊤ "a||β|z|"
⎕ std.io.console.Print (Line [""]) ≡ b""
⎕ std.io.console.Print (Line ""‿"") ≡ b"::"
⎕ std.io.console.Print (Reversed "a"‿"b"‿"c") ≡ b"c-b-a"
⎕ std.io.console.Print (⊃ Separate/₂ pieces) ≡ b"abc::::z"
⎕ std.io.console.Print (⊃ (⊂ b"head") Separate/ pieces) ≡ b"head::abc::::z"
⎕ std.io.console.Print (⊃ Bar/ pieces) ≡ b"abc||z"
`, 8)
	requireText(t, plan, "Line  single allocation concatenation", "Pipe  single allocation concatenation")
	if strings.Contains(plan, "Reversed  single allocation concatenation") {
		t.Fatal("reversed byte reduction was reassociated")
	}
}

func testJoinFaults(t *testing.T) {
	app := source(t, joinEquations+`⎕ Main env ⇐
    name ← env.argv[0]
    name ≡ "empty" : ≢ Insert/₂ 0 ↑ [""]
    name ≡ "capture" : ≢ 7 Capture "a"‿"b"
    name ≡ "rank" : ≢ "," std.text.Join 0‿2 ⍴ []
    name ≡ "wrong" : ≢ "," std.text.Join 1‿2‿3
    name ≡ "mixed" : ≢ ⊃ Merge/ (⊂ [1])‿(⊂ b"a")‿(⊂ ["b"])
    ≢ ⊃ Merge/₂ (⊂ b"ok")‿(⊂ 1)‿(⊂ ["bad"])
`)
	expected := map[string]string{"empty": "identity", "capture": "compatible arrays", "rank": "no matching equation", "wrong": "expected text", "mixed": "compatible arrays", "tree": "compatible arrays"}
	reference := map[string]string{}
	for i, flags := range [][]string{{"--no-opt"}, nil} {
		exe := filepath.Join(filepath.Dir(app), fmt.Sprintf("join%d.exe", i))
		run(t, append([]string{"build", app, "-o", exe, "--grant", "argv"}, flags...)...)
		for mode, phrase := range expected {
			message := execute(t, true, exe, mode)
			if !strings.Contains(message, phrase) || i > 0 && message != reference[mode] {
				t.Errorf("%s diagnostic\n%s\n%s", mode, message, reference[mode])
			}
			reference[mode] = message
		}
	}
}
