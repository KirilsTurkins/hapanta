package app

import (
	"encoding/hex"
	"fmt"
	"regexp"
	"strconv"
	"strings"
	"testing"
)

// A 24-state cycle is just above the independent map budget and fits
// a 12 KiB transition table. Every other seed is stationary. Compare
// all prefixes, including the register loop used on smaller L1 caches.
func TestWideByteStates(t *testing.T) {
	t.Run("stable", testStableIntervals)
	t.Run("paired", testPairedInputs)
	t.Run("packed", testPackedInputs)
	t.Run("masked", testMaskedIntervals)
	var program strings.Builder
	const states = 24
	for _, name := range []string{"Advance", "Checked"} {
		fmt.Fprintf(&program, "%s\n", "s∷u8 "+name+" c∷u8 ←")
		for i := 0; i < states; i++ {
			fmt.Fprintf(&program, "    (s = %du8) ∧ c = %du8 : %du8\n", i, (17*i)%256, (i+1)%states)
		}
		if name == "Checked" {
			// The input corpus excludes this value. An exhaustive
			// transition proof must still detect possible overflow.
			program.WriteString("    c = 251u8 : s + 1u8\n")
		}
		program.WriteString("    s\n")
	}
	program.WriteString(`Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    seed ← data[0]
    bytes ← 1 ↓ data
    a ← seed Advance\ bytes
    b ← seed Checked\ bytes
    a ≢ b : "wrong prefix"
    std.bytes.Hex a
`)
	var input, want []string
	for _, seed := range []int{0, 1, 7, 23, 24, 128, 255} {
		for _, n := range []int{0, 1, 13, 31, 64, 127, 256} {
			state := seed
			raw := []byte{byte(seed)}
			var out []byte
			for i := 0; i < n; i++ {
				c := (i*37 + 9) % 251
				trigger := (17 * state) % 256
				if i%3 != 1 {
					c = trigger
				}
				if c == 251 {
					c = 250
				}
				if state < states && c == trigger {
					state = (state + 1) % states
				}
				raw = append(raw, byte(c))
				out = append(out, byte(state))
			}
			input = append(input, hex.EncodeToString(raw))
			want = append(want, hex.EncodeToString(out))
		}
	}
	plan := checkLineApplication(t, program.String(), input, want)
	requireText(t, plan, "scan with Advance", "scan with Checked", "ordered register scan")
	cache := regexp.MustCompile(`cache KiB L1d/L2/L3=(\d+)/`).FindStringSubmatch(plan)
	if cache == nil {
		t.Fatal("missing host cache report")
	}
	kb, err := strconv.Atoi(cache[1])
	if err != nil {
		t.Fatal(err)
	}
	tables := strings.Count(plan, "transition rows=24")
	// Only the total transition qualifies, even with ample cache.
	if (kb >= 48 && tables != 1) || (kb < 48 && tables != 0) {
		t.Fatalf("got %d tables for L1d=%d KiB", tables, kb)
	}
}

// Seeds 0 and 1 have the same transition row. A successful first
// block starting at zero must emit ones. One interval wraps past 255.
// Check every prefix, not only the final state of a full block.
func testStableIntervals(t *testing.T) {
	const program = `s∷u8 Change c∷u8 ←
    (s ≤ 1u8) ∧ (c ≥ 200u8) ∨ c ≤ 46u8 : 1u8
    s ≤ 1u8 : 2u8
    (s = 2u8) ∧ (c ≥ 50u8) ∧ c ≤ 155u8 : 2u8
    s = 2u8 : 0u8
    s
Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    seed ← raw[0]
    data ← 1 ↓ raw
    prefix ← seed Change\ data
    last ← seed Change/ data
    std.bytes.Hex prefix , [last]
`
	var lines, answers []string
	add := func(seed byte, data []byte) {
		state := seed
		out := make([]byte, 0, len(data)+1)
		for _, c := range data {
			switch state {
			case 0, 1:
				state = 2
				if c >= 200 || c <= 46 {
					state = 1
				}
			case 2:
				if c < 50 || c > 155 {
					state = 0
				}
			}
			out = append(out, state)
		}
		lines = append(lines, hex.EncodeToString(append([]byte{seed}, data...)))
		answers = append(answers, hex.EncodeToString(append(out, state)))
	}
	for _, seed := range []byte{0, 1, 2, 3, 179, 255} {
		for _, n := range []int{0, 1, 7, 8, 15, 16, 30, 31, 32, 33, 39, 40, 41, 63, 64, 65, 95, 96, 97, 129, 513} {
			data := make([]byte, n)
			for i := range data {
				if seed == 2 {
					data[i] = byte(50 + (i*19)%106)
				} else {
					data[i] = byte(200 + (i*23)%103)
				}
			}
			add(seed, data)
		}
	}
	for c := 0; c < 256; c++ {
		for _, seed := range []byte{0, 2} {
			data := make([]byte, 97)
			if seed == 2 {
				for j := range data {
					data[j] = 50
				}
			}
			data[32+c%32] = byte(c)
			add(seed, data)
		}
	}
	plan := checkLineModes(t, tool(t), program, lines, answers, cpuModes)
	requireText(t, plan, "fold with Change", "scan with Change")
	if strings.Contains(run(t, "host"), "AVX2=1") && strings.Count(plan, "AVX2 stable intervals=2") < 2 {
		t.Fatal("missing AVX2 interval proof for scan or fold")
	}
	t.Logf("%d independent scan and fold comparisons", len(lines))
}

// The same two rows produce 8, 11, 16 or 17 distinguishable input
// symbols. Several distinct outputs share a successor row. A table that
// preserves only the successor row would return the wrong prefix bytes.
func testPairedInputs(t *testing.T) {
	var program strings.Builder
	limits := []int{7, 10, 15, 16}
	names := []string{"Small", "Medium", "Large", "Separate"}
	for i, n := range limits {
		fmt.Fprintf(&program, `s∷u8 %s c∷u8 ←
    (s = 0u8) ∧ c = 0u8 : 1u8
    c < %du8 : c
    s = 0u8 : %du8
    0u8
`, names[i], n, n)
	}
	program.WriteString(`Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    seed ← raw[0]
    data ← 1 ↓ raw
`)
	var results []string
	for _, name := range names {
		results = append(results, "(seed "+name+"\\ data)", "[seed "+name+"/ data]")
	}
	fmt.Fprintf(&program, "    std.bytes.Hex %s\n", strings.Join(results, " , "))
	var input, want []string
	add := func(seed byte, data []byte) {
		var out []byte
		for _, n := range limits {
			s := seed
			for _, c := range data {
				switch {
				case s == 0 && c == 0:
					s = 1
				case c < byte(n):
					s = c
				case s == 0:
					s = byte(n)
				default:
					s = 0
				}
				out = append(out, s)
			}
			out = append(out, s)
		}
		input = append(input, hex.EncodeToString(append([]byte{seed}, data...)))
		want = append(want, hex.EncodeToString(out))
	}
	for _, seed := range []byte{0, 1, 255} {
		// Include each possible tail length and both sides of each 32-byte boundary.
		for n := 0; n <= 67; n++ {
			data := make([]byte, n)
			for i := range data {
				data[i] = byte((i*37 + n) % 29)
			}
			add(seed, data)
		}
	}
	for i := 0; i < 256; i++ {
		a, b := byte(i>>4), byte(i&15)
		c := byte(i)
		// Every pair of symbols at a pair boundary in each starting row,
		// plus all 256 byte values in both positions of a pair.
		add(0, []byte{a, b, c, 0, 0, c, 255, 255})
		add(255, []byte{a, b, 0, c, c, 0, 255, 255})
	}
	plan := checkLineModes(t, tool(t), program.String(), input, want, cpuModes)
	for _, n := range []int{8, 11, 16} {
		if strings.Count(plan, fmt.Sprintf("paired byte classes=%d", n)) < 2 {
			t.Fatalf("no matching paired scan and fold for %d symbols", n)
		}
	}
	excludeText(t, plan, "paired byte classes=17")
	t.Logf("%d paired scan and fold comparisons per mode", len(input)*len(limits))
}

// Compose every three- or four-symbol block in both initial rows.
// Multiple states have the same continuation, so scan output must
// preserve more than row identity.
func testPackedInputs(t *testing.T) {
	var program strings.Builder
	names := []string{"Tiny", "Four", "Five", "Six"}
	for i, name := range names {
		fmt.Fprintf(&program, `s∷u8 %s c∷u8 ←
    (s = 0u8) ∧ c = 0u8 : 1u8
    c < %du8 : c
    s = 0u8 : %du8
    0u8
`, name, i+2, i+2)
	}
	program.WriteString(`Evaluate line ←
    bytes ← (std.bytes.Unhex line).bytes
    seed ← bytes[0]
    data ← 1 ↓ bytes
`)
	var results []string
	for _, name := range names {
		results = append(results, "(seed "+name+"\\ data)", "[seed "+name+"/ data]")
	}
	fmt.Fprintf(&program, "    std.bytes.Hex %s\n", strings.Join(results, " , "))
	var input, want []string
	add := func(seed byte, data []byte) {
		var out []byte
		for i := range names {
			s := seed
			for _, c := range data {
				k := byte(i + 2)
				switch {
				case s == 0 && c == 0:
					s = 1
				case c < k:
					s = c
				case s == 0:
					s = k
				default:
					s = 0
				}
				out = append(out, s)
			}
			out = append(out, s)
		}
		input = append(input, hex.EncodeToString(append([]byte{seed}, data...)))
		want = append(want, hex.EncodeToString(out))
	}
	for _, seed := range []byte{0, 255} {
		for n := 0; n < 100; n++ {
			data := make([]byte, n)
			for i := range data {
				data[i] = byte(i*131 + 17*n)
			}
			add(seed, data)
		}
		for _, n := range []int{3, 4, 5, 6} {
			width := 3
			if n <= 4 {
				width = 4
			}
			entries := 1
			for range width {
				entries *= n
			}
			for key := range entries {
				data := make([]byte, 27+key%18)
				for i := range data {
					data[i] = byte(177*i + key)
				}
				v := key
				for i := range width {
					data[i] = byte(v % n)
					v /= n
				}
				add(seed, data)
			}
		}
	}
	plan := checkLineModes(t, tool(t), program.String(), input, want, cpuModes)
	for n := 3; n <= 6; n++ {
		width := "triple"
		if n <= 4 {
			width = "quadruple"
		}
		if strings.Count(plan, fmt.Sprintf("%s byte classes=%d", width, n)) < 2 {
			t.Fatalf("no matching %s scan and fold for %d symbols", width, n)
		}
	}
	t.Logf("%d packed scan and fold comparisons per mode", len(input)*len(names))
}

// Flag bits 5, 6 and 7 each relate two equal ranges. A one-byte
// exception inside a full vector must resume from the unmodified state.
func testMaskedIntervals(t *testing.T) {
	names := []string{"Letters", "Lanes", "Tags"}
	var program strings.Builder
	var checks []string
	for i, name := range names {
		offset := 32 << i
		fmt.Fprintf(&program, `s∷u8 %s c∷u8 ←
    left ← (c ≥ 1u8) ∧ c ≤ 26u8
    right ← (c ≥ %du8) ∧ c ≤ %du8
    (s ≤ 1u8) ∧ left ∨ right : 1u8
    s ≤ 1u8 : 2u8
    0u8
`, name, 1+offset, 26+offset)
		checks = append(checks, "(seed "+name+"\\ data)", "[seed "+name+"/ data]")
	}
	fmt.Fprintf(&program, `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    seed ← raw[0]
    data ← 1 ↓ raw
    std.bytes.Hex %s
`, strings.Join(checks, " , "))
	var input, want []string
	for i := range names {
		for b := 0; b < 256; b++ {
			data := make([]byte, 64+b%40)
			for j := range data {
				data[j] = byte(1 + j%26 + (j%2)*(32<<i))
			}
			data[32+b%32] = byte(b)
			seed := byte((b >> 5) & 1)
			var out []byte
			for k := range names {
				s := seed
				for _, c := range data {
					x := c &^ byte(32<<k)
					switch {
					case s > 1:
						s = 0
					case 1 <= x && x <= 26:
						s = 1
					default:
						s = 2
					}
					out = append(out, s)
				}
				out = append(out, s)
			}
			input = append(input, hex.EncodeToString(append([]byte{seed}, data...)))
			want = append(want, hex.EncodeToString(out))
		}
	}
	plan := checkLineModes(t, tool(t), program.String(), input, want, cpuModes)
	if strings.Contains(run(t, "host"), "AVX2=1") && strings.Count(plan, "AVX2 stable intervals=1") < 2*len(names) {
		t.Fatal("missing masked stable intervals for scan or fold")
	}
	t.Logf("%d masked scan and fold comparisons per mode", len(input)*len(names))
}
