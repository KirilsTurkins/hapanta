package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

func byteStrand(data []byte) string {
	words := make([]string, len(data))
	for j, c := range data {
		words[j] = strconv.Itoa(int(c)) + "u8"
	}
	if len(words) == 1 {
		return "[" + words[0] + "]"
	}
	return strings.Join(words, "‿")
}

func TestByteFunctions(t *testing.T) {
	var script strings.Builder
	script.WriteString(`HexValue x∷u8 ⇐
    (x ≥ 48u8) ∧ x ≤ 57u8 : x - 48u8
    (x ≥ 97u8) ∧ x ≤ 102u8 : x - 87u8
    (x ≥ 65u8) ∧ x ≤ 70u8 : x - 55u8
    255u8
Outside x∷u8 ← (x < 48u8) ∨ x > 57u8
Clip x∷u8 ← 16u8 ⌈ x ⌊ 200u8
Bit x∷u8 ← x ⊻∵ 91u8
Single x∷u8 ← x = 254u8
Identity x∷u8 ← x
Always x∷u8 ← true
Reduce x∷u8 ←
    x = 0u8 : 3u8
    x = 255u8 : 6u8
    x - 1u8
Flip x∷u8 ← ¬∵ x
ViaAlias ← Flip
Inside x∷u8 ← ¬ Outside x
Escaped x∷u8 ←
    x = 33u8 : 10u8
    HexValue x
Chain x∷u8 ← Escaped ViaAlias x
Choose x∷u8 ←
    Inside x : Reduce x
    Clip x
`)
	digit := func(x int) any {
		switch {
		case x >= '0' && x <= '9':
			return x - '0'
		case x >= 'a' && x <= 'f':
			return x - 'a' + 10
		case x >= 'A' && x <= 'F':
			return x - 'A' + 10
		}
		return 255
	}
	reduced := func(x int) any {
		switch x {
		case 0:
			return 3
		case 255:
			return 6
		}
		return x - 1
	}
	table := []struct {
		name string
		f    func(int) any
	}{
		{"HexValue", digit},
		{"Outside", func(x int) any { return x < 48 || x > 57 }},
		{"Clip", func(x int) any { return max(16, min(200, x)) }},
		{"Bit", func(x int) any { return x ^ 91 }},
		{"Single", func(x int) any { return x == 254 }},
		{"Identity", func(x int) any { return x }},
		{"Always", func(int) any { return true }},
		{"Reduce", reduced},
		{"Flip", func(x int) any { return x ^ 255 }},
		{"Inside", func(x int) any { return x >= 48 && x <= 57 }},
		{"Escaped", func(x int) any {
			if x == 33 {
				return 10
			}
			return digit(x)
		}},
		{"Chain", func(x int) any {
			if x == 222 {
				return 10
			}
			return digit(x ^ 255)
		}},
		{"Choose", func(x int) any {
			if 48 <= x && x <= 57 {
				return reduced(x)
			}
			return max(16, min(200, x))
		}},
	}
	var expected []string
	var data [256]byte
	for i := range data {
		data[i] = byte(i)
	}
	fmt.Fprintf(&script, "data ← %s\n", byteStrand(data[:]))
	for _, op := range table {
		outputs := make([]string, len(data))
		for i := range data {
			outputs[i] = fmt.Sprint(op.f(i))
		}
		for _, n := range []int{1, 31, 32, 33, 128, 255, 256} {
			fmt.Fprintf(&script, "⎕ std.io.console.Print , %s %d ↑ data\n", op.name, n)
			expected = append(expected, "["+strings.Join(outputs[:n], " ")+"]")
		}
		fmt.Fprintf(&script, "⎕ std.io.console.Print , %s 2‿16‿8 ⍴ data\n", op.name)
		expected = append(expected, expected[len(expected)-1])
	}
	app := source(t, script.String())
	if ir := run(t, "explain", app, "--ir"); strings.Count(ir, "u8.map  domain 256") != len(table) {
		t.Fatalf("incomplete byte table proof\n%s", ir)
	}
	for _, opts := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}

	// Only the last byte overflows. Both modes must report its exact index.
	app = source(t, "Step x∷u8 ⇐ x + 1u8\n⎕ std.io.console.Print Step 0u8‿254u8‿255u8\n")
	if strings.Contains(run(t, "explain", app, "--ir"), "u8.map") {
		t.Fatal("overflowing table was accepted")
	}
	actual := reject(t, "run", app)
	if ref := reject(t, "run", app, "--no-opt"); actual != ref || !strings.Contains(actual, "index 2") {
		t.Fatalf("wrong fault\n%s\n%s", actual, ref)
	}
	for _, body := range []string{"x = 0u8 : true\n    x", "amount + x", "x ÷ 1u8"} {
		app = source(t, "amount ← 1u8\nStep x∷u8 ⇐\n    "+body+"\n⎕ std.io.console.Print Step 1u8\n")
		if strings.Contains(run(t, "explain", app, "--ir"), "u8.map") {
			t.Errorf("specialized %s", body)
		}
	}
	app = source(t, "Add x∷u8 ← x + 1u8\nThrough x∷u8 ← Add x\n⎕ std.io.console.Print Through 0u8‿254u8‿255u8\n")
	if strings.Contains(run(t, "explain", app, "--ir"), "u8.map") {
		t.Fatal("a checked helper lost its overflow")
	}
	if got, ref := reject(t, "run", app), reject(t, "run", app, "--no-opt"); got != ref || !strings.Contains(got, "index 2") {
		t.Fatalf("changed fault in helper\n%s\n%s", got, ref)
	}
}

// Read each field from a bit stream one bit at a time. This also covers
// fields crossing byte boundaries and eight-byte cells with the high bit set.
func unpackBits(data []byte, widths []int, alphabet []byte) string {
	pos := 0
	var values []string
	for pos < 8*len(data) {
		for _, width := range widths {
			x := 0
			for k := 0; k < width; k++ {
				x = x*2 + int((data[pos/8]>>(7-pos%8))&1)
				pos++
			}
			values = append(values, strconv.Itoa(int(alphabet[x])))
		}
	}
	return "[" + strings.Join(values, " ") + "]"
}

func repeatWidth(bits, n int) []int {
	widths := make([]int, n)
	for i := range widths {
		widths[i] = bits
	}
	return widths
}

func TestByteMaps(t *testing.T) {
	t.Run("layouts", testFieldLayouts)
	t.Run("fallback", testUnsafeLayouts)
}

func testFieldLayouts(t *testing.T) {
	rng := rand.New(rand.NewSource(68129))
	layouts := [][]int{
		{4, 4}, repeatWidth(6, 4), {5, 3, 5, 3}, {2, 3, 2, 1}, repeatWidth(1, 8), {8, 8, 1, 7},
		{7, 7, 2}, {1, 8, 7}, {8, 8, 8}, {3, 3, 3, 3, 3, 1}, {4, 6, 6},
		{8}, repeatWidth(2, 16), repeatWidth(1, 64), {6, 2, 6, 2, 2, 6, 1, 7}, {5, 6, 3, 2},
		{1, 3, 2, 6, 4, 6, 6, 4}, repeatWidth(6, 8),
	}
	var script strings.Builder
	var expected []string
	for index, widths := range layouts {
		tag := string(rune('A' + index))
		name := "Extract" + tag
		bits, largest := 0, 0
		var radices []string
		for _, width := range widths {
			bits += width
			largest = max(largest, width)
			radices = append(radices, strconv.Itoa(1<<width))
		}
		n := bits / 8
		digits := strings.Join(radices, "‿")
		if len(widths) == 1 {
			digits = "[" + digits + "]"
		}
		table := make([]byte, 1<<largest)
		for i, v := range rng.Perm(256)[:len(table)] {
			table[i] = byte(v)
		}
		literal := byteStrand(table)
		if index < 2 {
			table = []byte([]string{"fedcba9876543210", "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_"}[index])
			literal = "b\"" + string(table) + "\""
		}
		annotation, apply := "", name+"⍤1"
		if index%2 == 0 {
			annotation, apply = fmt.Sprintf("∷u8[%d]", n), name
		}
		fmt.Fprintf(&script, "%s part%s ←\n    lut ← %s\n    lut[%s ⊤ 256 ⊥ ⊥ part]\n", name, annotation, literal, digits)
		rows := make([]byte, n*67)
		for i := n; i < 2*n; i++ {
			rows[i] = 255
		}
		for i := 2 * n; i < len(rows); i++ {
			rows[i] = byte(rng.Uint32())
		}
		fmt.Fprintf(&script, "input%s ← %s\n", tag, byteStrand(rows))
		counts := []int{2, 49}
		if index < 5 {
			counts = []int{1, 7, 8, 9, 10, 15, 16, 17, 31, 32, 33, 64, 67}
		}
		for _, count := range counts {
			fmt.Fprintf(&script, "⎕ std.io.console.Print , %s %d‿%d ⍴ %d ↑ input%s\n", apply, count, n, count*n, tag)
			expected = append(expected, unpackBits(rows[:count*n], widths, table))
		}
	}
	app := source(t, script.String())
	ir := run(t, "explain", app, "--ir")
	if strings.Count(ir, "u8.fields") < len(layouts) || !strings.Contains(ir, "hp_byte_kernel") || !strings.Contains(ir, "hp_byte_rank") {
		t.Fatal("missing byte field kernels")
	}
	for _, opts := range [][]string{nil, {"--scalar"}, {"--sse2"}, {"--max256"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
	t.Logf("%d layouts and %d byte arrays in five profiles", len(layouts), len(expected))
}

func testUnsafeLayouts(t *testing.T) {
	const rule = `Pack part ←
    digits ← b"0123456789abcdef"
    digits[16‿16 ⊤ 256 ⊥ ⊥ part]
`
	checks := []struct {
		from, to, data, fault string
		matched               bool
	}{
		{"", "", "2‿2 ⍴ 0u8‿1u8‿255u8‿0u8", "value exceeds radix capacity", true},
		{"abcdef", "abcde", "1‿1 ⍴ [255u8]", "index", false},
		{"16‿16", "15‿15", "1‿1 ⍴ [255u8]", "value exceeds radix capacity", false},
		{"256", "255", "1‿1 ⍴ [255u8]", "digit outside its radix", false},
		{"    digits[", "    extra ← 1 ÷ 0\n    digits[", "1‿1 ⍴ [3u8]", "zero", false},
	}
	for _, v := range checks {
		body := strings.Replace(rule, v.from, v.to, 1)
		app := source(t, body+"⎕ std.io.console.Print Pack⍤1 "+v.data+"\n")
		if strings.Contains(run(t, "explain", app, "--ir"), "hp_byte_rank") != v.matched {
			t.Errorf("wrong match\n%s", body)
		}
		ref := reject(t, "run", app, "--no-opt")
		if actual := reject(t, "run", app); actual != ref || !strings.Contains(actual, v.fault) {
			t.Errorf("wrong fault for %s\n%s\n%s", body, actual, ref)
		}
	}
	app := source(t, rule+"⎕ std.io.console.Print , Pack⍤1 1‿2 ⍴ 0u8‿15u8\n")
	checkLines(t, run(t, "run", app), []string{"[48 102]"})
}
