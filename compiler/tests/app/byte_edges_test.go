package app

import (
	"encoding/hex"
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

// All relation, operand order, truth and direction combinations must
// preserve the distance from the chosen end, including absent results.
func testByteEdges(t *testing.T) {
	var source strings.Builder
	source.WriteString(`Render ⟨absent: marker⟩ ← "x"
Render ⟨found: k⟩ ← ⍕ k
Describe row ←
    a ← Render row.first
    b ← Render row.last
    c ← Render row.skip
    d ← Render row.tail
    a , "/" , b , "/" , c , "/" , d
`)
	var runs []string
	var names []string
	for _, op := range []string{"=", "≠", "<", "≤", ">", "≥"} {
		for _, expr := range []string{"raw " + op + " 127u8", "127u8 " + op + " raw"} {
			name := fmt.Sprintf("Observe%d", len(runs))
			names = append(names, name)
			fmt.Fprintf(&source, `%s raw ←
    marks ← %s
    ⟨first: (marks ⍳ true), last: ((⌽ marks) ⍳ true), skip: (marks ⍳ false), tail: ((⌽ marks) ⍳ false)⟩
`, name, expr)
			runs = append(runs, "(Describe "+name+" raw)")
		}
	}
	source.WriteString("Evaluate line ←\n    raw ← 1 ↓ (std.bytes.Unhex line).bytes\n    " + strings.Join(runs, ` , "/" , `) + "\n")
	var inputs, answers []string
	add := func(data []byte) {
		var want []string
		for _, pred := range []func(byte, byte) bool{
			func(a, b byte) bool { return a == b }, func(a, b byte) bool { return a != b },
			func(a, b byte) bool { return a < b }, func(a, b byte) bool { return a <= b },
			func(a, b byte) bool { return a > b }, func(a, b byte) bool { return a >= b },
		} {
			for _, swap := range []bool{false, true} {
				for _, truth := range []bool{true, false} {
					first, last := "x", "x"
					for i, a := range data {
						b := byte(127)
						if swap {
							a, b = b, a
						}
						if pred(a, b) == truth {
							if first == "x" {
								first = strconv.Itoa(i)
							}
							last = strconv.Itoa(len(data) - 1 - i)
						}
					}
					want = append(want, first, last)
				}
			}
		}
		inputs = append(inputs, "ff"+hex.EncodeToString(data))
		answers = append(answers, strings.Join(want, "/"))
	}
	rng := rand.New(rand.NewSource(2318))
	for _, n := range []int{0, 1, 2, 7, 8, 15, 16, 31, 32, 33, 63, 64, 65, 257, 4096} {
		for _, level := range []byte{0, 126, 127, 128, 255} {
			data := make([]byte, n)
			for i := range data {
				data[i] = level
			}
			add(data)
			if n > 2 {
				data[n*2/3] = 127
				data[n/3] = 255 - level
				add(data)
			}
		}
		data := make([]byte, n)
		_, _ = rng.Read(data)
		add(data)
	}
	ir := checkLineApplication(t, source.String(), inputs, answers)
	for _, name := range names {
		requireText(t, ir, name+"  byte edge searches=4")
	}
	t.Logf("verified %d distances", len(inputs)*len(names)*4)
}

func testByteEdgeUses(t *testing.T) {
	plan := verifyCells(t, `Keep xs ←
    bits ← xs ≤ 32u8
    ⟨front: bits ⍳ false, back: (⌽ bits) ⍳ false, bits: bits⟩
Strip xs ←
    bits ← xs ≤ 32u8
    head ← bits ⍳ false
    head ≡ ⟨absent: ⟨⟩⟩ : b""
    end ← (≢ xs) - ((⌽ bits) ⍳ false).found
    xs[head.found…end]
⎕ std.io.console.Print (Keep b"  A B ") ≡ ⟨front: ⟨found: 2⟩, back: ⟨found: 1⟩, bits: true‿true‿false‿true‿false‿true⟩
⎕ std.io.console.Print (Strip b"  A B ") ≡ b"A B"
⎕ std.io.console.Print (Strip b"") ≡ b""
⎕ std.io.console.Print (Strip b"  ") ≡ b""
`, 4)
	requireText(t, plan, "Strip  byte edge searches=2")
	excludeText(t, plan, "Keep  byte edge searches=")
	compareFaults(t, `Last xs ←
    bits ← xs ≤ 32u8
    _ ← bits ⍳ true
    ((⌽ bits) ⍳ false).found
⎕ Main env ⇐
    ⎕ std.io.console.Print Last b"    "
`, 1, "program.hap")
}
