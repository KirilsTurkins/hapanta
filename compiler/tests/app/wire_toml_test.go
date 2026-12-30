package app

import (
	"fmt"
	"strings"
)

// Build independent TOML inputs. Compare exact normalized bytes, including
// the sign of negative zero and quoted components containing a dot.
func tomlWireCases(out *strings.Builder) int {
	n := 0
	pair := func(input, want string) {
		fmt.Fprintf(out, `"TOML canonical values %d" ⊨
    input ← text ⊥ (std.bytes.Unhex "%x").bytes
    ⟨settings: rows⟩ ↞ std.formats.toml.Parse input
    ⟨formatted: word⟩ ↞ std.formats.toml.Format rows
    std.dev.test.Require (text ⊥ (std.bytes.Unhex "%x").bytes) std.dev.expect.Equal word
    ⟨settings: rows⟩ ≡ std.formats.toml.Parse word
`, n, input, want)
		n++
	}
	pair("[rack.'a.b']\r\n'first slot'=07:30\r\nend=2024-02-29 12:45z", "rack.\"a.b\".\"first slot\" = 07:30:00\nrack.\"a.b\".end = 2024-02-29T12:45:00Z")
	pair("[[a]]\nx = 0xff\n[a.b]\nlabel = 'λ'\n[[a]]\nx = -0e0", "a = [{x = 255, b.label = \"λ\"}, {x = -0.0}]")
	pair("n = {\nx=1, # comment\ny=[+inf, -nan, 1_000.0],\n}", "n = {x = 1, y = [+inf, -nan, 1000.0]}")
	for _, width := range []int{254, 255, 256, 257, 511, 512, 1025} {
		// Split the two literal quotes, escape and closing triple over
		// different positions relative to a scanner window.
		prefix := strings.Repeat("x", width)
		pair("name = \"\"\""+prefix+"\"\"z\\U0001F642\"\"\"", "name = \""+prefix+"\\\"\\\"z🙂\"")
		pair("key=\""+prefix+"\\xE9\"", "key = \""+prefix+"é\"")
	}
	for i, chunk := range []string{"x=1\r", "x=00", "x=[0, ,3]", "x={a=1,a.b=2}", "x=2024-02-30", "x=\"\\U00110000\"", "x=12:61", "x=[[[[[1]]]]", "x=1 # bad\x7f"} {
		input := strings.Repeat("# ok\r\n", i) + chunk
		fmt.Fprintf(out, `"TOML invalid physical line %d" ⊨
    input ← text ⊥ (std.bytes.Unhex "%x").bytes
    ⟨invalid: %d⟩ ≡ std.formats.toml.Parse input
`, i+1, input, i+1)
		n++
	}
	return n
}
