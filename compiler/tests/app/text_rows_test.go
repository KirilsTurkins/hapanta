package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const rowProgram = `Quote x ←
    x = 33u8 : "λ!"
    x = 120u8 : ""
    text ⊥ [x]
Project s ←
    raw ← ⊤ s
    0 = ≢ raw : "_"
    ¬ raw[1] ∊ b"BC" : ""
    one ← text ⊥ [raw[0]]
    code ← text ⊥ raw[2…9]
    rest ← "" std.text.Join Quote¨ 9 ↓ raw
    "[" , one , ":" , code , "]" , rest
FromBytes file ← ⊤ "|" std.text.Join Project¨ ";" std.text.Split text ⊥ file
FromText source ← "|" std.text.Join Project¨ ";" std.text.Split source
FromVector rows ← "|" std.text.Join Project¨ rows
`

func TestNativeTextRows(t *testing.T) {
	var rows, expected []string
	var random = rand.New(rand.NewSource(3194))
	for k := 0; k < 110; k++ {
		if k%11 == 0 {
			rows = append(rows, "")
			expected = append(expected, "_")
			continue
		}
		var rest, printed strings.Builder
		for j := 0; j < 1+random.Intn(80); j++ {
			b := "!_ xq"[random.Intn(5)]
			rest.WriteByte(b)
			if b == '!' {
				printed.WriteString("λ!")
			} else if b != 'x' {
				printed.WriteByte(b)
			}
		}
		id := fmt.Sprintf("%07d", k)
		level := "ABCD"[k%4 : k%4+1]
		rows = append(rows, "z"+level+id+rest.String())
		item := ""
		if level == "B" || level == "C" {
			item = "[z:" + id + "]" + printed.String()
		}
		expected = append(expected, item)
	}
	rows = append(rows, "")
	expected = append(expected, "_")
	app := source(t, rowProgram+"s ← "+strconv.Quote(strings.Join(rows, ";"))+`
⎕ std.io.console.Print text ⊥ FromBytes ⊤ s
⎕ std.io.console.Print FromText s
⎕ std.io.console.Print FromVector ";" std.text.Split s
⎕ std.io.console.Print FromText "Λ;zA;zB1234567!;zB1234567x;"
⎕ std.io.console.Print FromText ""
`)
	plan := run(t, "explain", app, "--ir")
	checkPlan(t, plan, exactly(3, "hp_try_rows"), exactly(2, "split and projected text rows"))
	answer := strings.Join(expected, "|")
	for _, mode := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), []string{
			answer, answer, answer, "||[z:1234567]λ!|[z:1234567]|_", "_",
		})
	}
	compareFaults(t, rowProgram+`Fail "0" ← FromBytes b"aC1234567x;b"
Fail "1" ← FromBytes b"aB123"
Fail "2" ← FromBytes b"aB1234567!" , [255u8]
Fail "3" ← FromText "aB1234567λ"
⎕ Main env ⇐
    printed ← ⎕ std.io.console.Print Fail env.argv[0]
    0
`, 4, ".hap:")
}
