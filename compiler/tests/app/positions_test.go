package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestTypedPositions(t *testing.T) {
	t.Run("vectors", testPositionVectors)
	t.Run("uses", testPositionUses)
	t.Run("faults", testPackedPositionFaults)
}

func testPositionVectors(t *testing.T) {
	data := make([]byte, 311)
	for i := range data {
		data[i] = byte(i*191 + 55)
	}
	var body strings.Builder
	fmt.Fprintf(&body, "data ← %s\n", byteStrand(data))
	var expected []string
	for _, f := range integerForms() {
		fmt.Fprintf(&body, `Locate%s n ←
    block ← n ↑ 5 ↓ data
    a ← %s ⍸ block ≥ 127u8
    b ← %s ⍸ 127u8 > block
    ⟨a: a, b: b, picked: block[a]⟩
`, f.name, f.name, f.name)
		_, maxIndex := f.bounds()
		for _, n := range []int{0, 1, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 123, 127, 128, 129, 255, 256, 257, 301} {
			if n > 0 && uint64(n-1) > maxIndex {
				continue
			}
			var a, b []int
			var picked []byte
			for i, c := range data[5 : 5+n] {
				if c >= 127 {
					a = append(a, i)
					picked = append(picked, c)
				} else {
					b = append(b, i)
				}
			}
			fmt.Fprintf(&body, "⎕ std.io.console.Print Locate%s %d\n", f.name, n)
			expected = append(expected, fmt.Sprintf("⟨a: %v, b: %v, picked: %v⟩", a, b, picked))
		}
	}
	app := source(t, body.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_byte_positions "); n != 16 {
		t.Fatalf("expected 16 fused comparisons, got %d\n%s", n, ir)
	}
	for _, opts := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testPositionUses(t *testing.T) {
	app := source(t, `∷target Collect xs ← target ⍸ xs = 42u8
∷target Keep mask ← target ⍸ mask
"Explicit integer forms and shared masks" ⊨
    mask ← (true‿false‿true)@[week]
    (i16 Keep mask) ≡ 0i16‿2i16
    (ℤ Keep mask) ≡ 0‿2
    (∷ u64 Keep flag[·]) ≡ u64[·]
    (u16 Collect b"x*xy*") ≡ 1u16‿4u16
    (ℤ Collect b"x*xy*") ≡ 1‿4
    (∷ u32 Collect u8[37]) ≡ u32[·]
    ((u8 ⍸ false‿false) ≡ 0 ↑ [1u8])
    (i8 ⍸ (⍳ 1000) ≤ 127) ≡ (i8 std.math.number.Convert ⍳ 128).converted
"Read cells, slices, columns and large virtual arrays with integer selectors" ⊨
    data ← 4‿8‿15‿16
    data[¯2i8] ≡ 15
    data[1u16…¯1i32] ≡ 8‿15
    data[2u32‿1u32‿2u32] ≡ 15‿8‿15
    data[¯1i64‿0i64‿¯2i64] ≡ 16‿4‿15
    m ← (2‿2 ⍴ data)@[row,col]
    m[col:1u64] ≡ (8‿16)@[row]
    m[row:0i16‿1i16] ≡ m
    (⍳ 100000)[9u64‿1027u64] ≡ 9‿1027
    ((⍳ 22)[1u32…5u32]) ≡ 1‿2‿3‿4
"Lens updates use the same positions and detect aliases" ⊨
    original ← 4‿8‿15‿16
    a ← {⍵ + 1}⌾_[¯2i8] original
    b ← {⍵ + 1}⌾_[1u16…¯1i32] a
    c ← {⍵ + 1}⌾_[2u64‿0u64] b
    a ≡ 4‿8‿16‿16
    b ≡ 4‿9‿17‿16
    c ≡ 5‿9‿18‿16
    original ≡ 4‿8‿15‿16
`)
	for _, opts := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "3 passed")
	}
}

func testPackedPositionFaults(t *testing.T) {
	compareFaults(t, `Identity x ← x
data ← 1‿2‿3
Pick id ←
    id ≡ "0" : u8 ⍸ (Identity 257 ⍴ b"a") = 97u8
    id ≡ "1" : i8 ⍸ 70u8 < Identity 129 ⍴ b"a"
    id ≡ "2" : i8 ⍸ (⍳ 1000) > 400
    id ≡ "3" : u16 ⍸ Identity [3]
    id ≡ "4" : u32 ⍸ 1u8 = Identity 7
    id ≡ "5" : u32 ⍸ 1u8 = Identity 4u8
    id ≡ "6" : u32 ⍸ 1u8 = Identity 2‿2 ⍴ b"abcd"
    id ≡ "7" : f32 ⍸ 2u8 = Identity b"xx"
    id ≡ "8" : u32[3] ⍸ false‿true
    id ≡ "9" : (Identity 2) ⍸ 10u8 ≤ Identity b"abc"
    id ≡ "10" : data[3u16]
    id ≡ "11" : data[¯4i32]
    id ≡ "12" : data[18446744073709551615u64]
    id ≡ "13" : data[1u16…0i8]
    id ≡ "14" : {⍵ + 1}⌾_[¯1i64‿2i64] data
    id ≡ "15" : 1 ↑ data[2u32‿3u32]
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Pick env.argv[0]
    0
`, 16, "")
}
