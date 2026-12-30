package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

func testJoinQueries(t *testing.T) {
	// The chunk boundaries need not match. Compare in both directions
	// and keep elementwise byte equality separate from identity.
	large := strings.Repeat("β", 20000)
	plan := verifyCells(t, fmt.Sprintf(`pair Left other ← (pair.a , pair.b) ≡ other
other Right pair ← other ≡ pair.a , pair.b
one Both two ← (one.a , one.b) ≡ two.a , two.b
one Diff two ← (one.a , one.b) ≢ two.a , two.b
parts Check value ←
    joined ← parts.a , parts.b
    joined ≢ value.expected : false
    true
parts Text value ← (parts.a , parts.b) = value
parts Unequal value ← (parts.a , parts.b) ≠ value
Width parts ← ≢ parts.a , parts.b
Bytes parts ← ≢ ⊤ parts.a , parts.b
Empty parts ←
    0 = ≢ parts.a , parts.b : true
    false
Any parts ←
    0 ≠ ≢ parts.a , parts.b : true
    false
More p ← (p.a , "" , p.b , "🍰") ≡ "αβγ🍰"
Other x ←
    s ← x.a , x.b
    ⟨len: ≢ s, value: s⟩
a ← ⟨a: "α", b: "βγ"⟩
b ← ⟨a: "αβ", b: "γ"⟩
c ← ⟨a: "α", b: "βδ"⟩
d ← ⟨a: "", b: ""⟩
e ← ⟨a: b"", b: b""⟩
f ← ⟨a: b"xyz", b: b""⟩
g ← ⟨a: b"", b: b"xyz"⟩
h ← ⟨a: b"x", b: b"yz"⟩
big ← "%s"
long ← ⟨a: big, b: "a"⟩
⎕ std.io.console.Print a Left "αβγ"
⎕ std.io.console.Print "αβγ" Right b
⎕ std.io.console.Print a Both b
⎕ std.io.console.Print a Diff c
⎕ std.io.console.Print ¬ (a Both c)
⎕ std.io.console.Print ¬ (b Both d)
⎕ std.io.console.Print d Both d
⎕ std.io.console.Print d Left ""
⎕ std.io.console.Print a Check ⟨expected: "αβγ"⟩
⎕ std.io.console.Print ¬ (a Check ⟨expected: "αβ"⟩)
⎕ std.io.console.Print b Text "αβγ"
⎕ std.io.console.Print c Unequal "αβγ"
⎕ std.io.console.Print (Bytes a) ≡ 6
⎕ std.io.console.Print (Width a) ≡ 1
⎕ std.io.console.Print (Width h) ≡ 3
⎕ std.io.console.Print (Width e) ≡ 0
⎕ std.io.console.Print Empty e
⎕ std.io.console.Print ¬ Empty d
⎕ std.io.console.Print Any f
⎕ std.io.console.Print ¬ Any e
⎕ std.io.console.Print More a
⎕ std.io.console.Print f Both g
⎕ std.io.console.Print h Both f
⎕ std.io.console.Print h Left b"xyz"
⎕ std.io.console.Print (h Text b"xzz") ≡ true‿false‿true
⎕ std.io.console.Print (h Unequal b"xzz") ≡ false‿true‿false
⎕ std.io.console.Print (Other h) ≡ ⟨len: 3, value: b"xyz"⟩
⎕ std.io.console.Print long Left (big , "a")
⎕ std.io.console.Print (Bytes long) ≡ 40001
⎕ std.io.console.Print ¬ (long Left big)
`, large), 30)
	for _, name := range []string{"Left", "Right", "Both", "Diff", "Check", "Text", "Unequal", "Width", "Bytes", "Empty", "Any", "More"} {
		requireText(t, plan, name+"  join observations=1")
	}
	excludeText(t, plan, "Other  join observations=")
	compareFaults(t, `Bad p ←
    p.arg ≡ "0" : (b"x" , p.bad) ≡ b"no"
    p.arg ≡ "1" : (p.bad , b"") ≡ b""
    p.arg ≡ "2" : ≢ b"x" , p.bad
    (b"x" , p.bad) ≢ b"xxxx"
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print true
    ⎕ std.io.console.Print Bad ⟨arg: env.argv[0], bad: ⟨n: 9⟩⟩
`, 4, "program.hap")
}

func testJoinPartitions(t *testing.T) {
	// All four part lengths may differ, including zero. For mismatching
	// pairs change one byte before, at or after a chunk boundary.
	const program = `x Match y ← (x.a , x.b) ≡ y.a , y.b
x Other y ← (x.a , x.b) ≢ y.a , y.b
x Many y ← (b"" , x.a , b"" , x.b , b"") ≡ y.a , b"" , y.b
Evaluate line ←
    input ← (std.bytes.Unhex line).bytes
    i ← ⊥ input[0]
    j ← ⊥ input[1]
    n ← ⊥ input[2]
    raw ← 3 ↓ input
    one ← n ↑ raw
    two ← n ↓ raw
    x ← ⟨a: (i ↑ one), b: (i ↓ one)⟩
    y ← ⟨a: (j ↑ two), b: (j ↓ two)⟩
    result ← x Match y
    result ≡ x Other y : ↯ "identity"
    result ≢ x Many y : ↯ "partition"
    result
`
	var inputs, want []string
	for _, n := range []int{0, 1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 65, 161, 255} {
		a := make([]byte, n)
		var cuts []int
		for i := range a {
			a[i] = byte(i * 133)
			if i < 2 || i == n/2 || i == n-1 || i == 16 || i == 32 {
				cuts = append(cuts, i)
			}
		}
		cuts = append(cuts, n)
		for _, i := range cuts {
			for _, j := range cuts {
				add := func(b []byte, expected string) {
					raw := append([]byte{byte(i), byte(j), byte(n)}, a...)
					inputs = append(inputs, hex.EncodeToString(append(raw, b...)))
					want = append(want, expected)
				}
				add(a, "true")
				if n > 0 {
					b := append([]byte(nil), a...)
					b[(i+j)%n] ^= 255
					add(b, "false")
				}
				add(append(a, 0), "false")
			}
		}
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	for _, name := range []string{"Match", "Other", "Many"} {
		requireText(t, plan, name+"  join observations=1")
	}
	t.Logf("verified %d pairs in %d modes", len(inputs), len(cpuModes))
}

func testEncodedJoins(t *testing.T) {
	// All fragments are UTF-8 except the independent byte payload.
	// The byte leaf may be empty, contain a NUL or be malformed UTF-8.
	const declarations = `header Before body ← (⊤ header) , body
body After suffix ← body , ⊤ suffix
header Wrap body ← b"." , (⊤ header) , body , (⊤ header) , b"."
header Frame body ←
    prefix ← "Length=" , (⍕ ≢ body) , ":" , header , "\r\n"
    (std.text.Utf8 prefix) , body
header Pair body ← (⊤ header , "β") , body , ⊤ "🚀" , header
header Shared body ←
    chosen ← ⊤ header
    ⟨encoded: chosen, frame: (chosen , body)⟩
⎕ header Around body ←
    encoded ← ⊤ header
    _ ← ⎕ std.io.console.Print encoded ≡ b"ok"
    encoded , body
⎕ header Saved body ←
    message ← (⊤ header , ":") , body
    _ ← ⎕ std.io.console.Print message ≡ b"x:raw"
    ⟨output: message⟩
`
	var generated strings.Builder
	generated.WriteString(declarations)
	concat := func(count int) string {
		return strings.TrimSuffix(strings.Repeat("x , ", count), " , ")
	}
	fmt.Fprintf(&generated, "x Full body ← (⊤ %s) , body\n", concat(15))
	fmt.Fprintf(&generated, "x Oversized body ← (⊤ %s) , body\n", concat(16))
	generated.WriteString(`raw ← (std.bytes.Unhex "ff00c3").bytes
rejoined ← ⎕ "ok" Around b"bytes"
⎕ std.io.console.Print rejoined ≡ b"okbytes"
record ← ⎕ "x" Saved b"raw"
⎕ std.io.console.Print record.output ≡ b"x:raw"
`)
	count := 4
	verify := func(expression, value string) {
		fmt.Fprintf(&generated, "⎕ std.io.console.Print (%s) ≡ (%s)\n", expression, value)
		count++
	}
	for _, x := range []string{"", "x", "βλ", "é", "🚀🌍", "0123456789abcdef"} {
		h := fmt.Sprintf("%q", x)
		for _, raw := range []string{"b\"\"", "b\"abc\"", "raw"} {
			n := 3
			if raw == "b\"\"" {
				n = 0
			}
			payload := map[string][]byte{"raw": {255, 0, 195}, "b\"abc\"": []byte("abc")}[raw]
			verifyBytes := func(expr string, out string) {
				if out == "" {
					verify(expr, "b\"\"")
					return
				}
				verify(expr, fmt.Sprintf("(std.bytes.Unhex \"%s\").bytes", hex.EncodeToString([]byte(out))))
			}
			p := string(payload)
			verifyBytes(h+" Before "+raw, x+p)
			verifyBytes(raw+" After "+h, p+x)
			verifyBytes(h+" Wrap "+raw, "."+x+p+x+".")
			verifyBytes(h+" Frame "+raw, fmt.Sprintf("Length=%d:%s\r\n", n, x)+p)
			verifyBytes(h+" Pair "+raw, x+"β"+p+"🚀"+x)
		}
	}
	verify("\"z\" Full b\"q\"", "b\"zzzzzzzzzzzzzzzq\"")
	verify("\"z\" Oversized b\"q\"", "b\"zzzzzzzzzzzzzzzzq\"")
	verify("\"hi\" Shared b\"q\"", "⟨encoded:b\"hi\",frame:b\"hiq\"⟩")
	for _, n := range []int{32767, 32768, 32769, 65537} {
		fmt.Fprintf(&generated, "long%d ← \"%s\"\n", n, strings.Repeat("b", n-1))
		verify(fmt.Sprintf("≢ long%d Before b\"!\"", n), fmt.Sprint(n))
		verify(fmt.Sprintf("(long%d Before b\"!\")[¯1]", n), "33u8")
	}
	plan := verifyCellModes(t, generated.String(), count, cpuModes)
	for _, name := range []string{"Before", "After", "Wrap", "Frame", "Pair", "Full", "Saved"} {
		requireText(t, plan, name+"  UTF-8 byte joins=1")
	}
	for _, name := range []string{"Shared", "Around", "Oversized"} {
		excludeText(t, plan, name+"  UTF-8 byte joins=")
	}
	compareFaults(t, declarations+`Bad n ←
    n ≡ "0" : 11 Before b"x"
    n ≡ "1" : b"bad" Before b"x"
    n ≡ "2" : "x" Before "raw"
    n ≡ "3" : b"raw" After 5
    n ≡ "4" : "x" Wrap ⟨wrong: 2⟩
    n ≡ "5" : b"bad" Pair b"raw"
    "ok" Pair ("x"‿"y")
⎕ Main env ⇐
    n ← env.argv[0]
    _ ← ⎕ std.io.console.Print "start"
    n ≡ "7" : ⎕ "ok" Around "bad"
    ⎕ std.io.console.Print Bad n
`, 8, "program.hap")
	t.Logf("verified %d assembled frames and checks in %d modes", count, len(cpuModes))
}
