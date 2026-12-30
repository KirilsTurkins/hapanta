package app

import (
	"encoding/binary"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestBinaryLayouts(t *testing.T) {
	t.Run("shape", testBinaryShape)
	t.Run("arrays", testBinaryArrays)
	t.Run("faults", testBinaryFaults)
	t.Run("parameters", testFormParameters)
	t.Run("library", testBinaryAPI)
}

// The descriptor is held constant across both empty and nonempty frames.
func testFormParameters(t *testing.T) {
	code := `∷target Read pair∷u8[2] ← target ⊥ pair
Width ∷target ← ≢ ⊤ target
x Check ∷target ← x ∷ target
∷target Choose "zero" ← Width target
∷field Choose "one" ← 1 + Width field
∷target Count n ←
    n = 0 : Width target
    target Count n - 1
⎕ ∷target Show bytes ⇐
    log ← ⎕ std.io.console.Print target Read bytes
    0
⎕ ShowWidth ∷target ⇐
    log ← ⎕ std.io.console.Print Width target
    0
⎕ ∷target Again n ⇐
    n = 0 : ⎕ ShowWidth target
    ⎕ target Again n - 1
⎕ std.io.console.Print Width u64
⎕ std.io.console.Print 3 Check ℤ
⎕ std.io.console.Print i32 Choose "one"
⎕ std.io.console.Print i32 Choose "zero"
⎕ std.io.console.Print u16 Count 8192
⎕ std.io.console.Print i16 Read 2‿2 ⍴ 0u8‿2u8‿255u8‿255u8
⎕ std.io.console.Print u16 Read 0‿2 ⍴ b""
⎕ std.io.console.Print (u16 Read u8[·,2]) ≡ u16[·]
⎕ std.io.console.Print (∷ u16 Read 0‿2 ⍴ b"") ≡ u16[0]
⎕ u16 Show 0u8‿7u8
⎕ u32 Again 4096
`
	expected := []string{"8", "3", "5", "4", "2", "[2 -1]", "[]", "true", "true", "7", "4"}
	app := source(t, code)
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
	for i, bad := range []struct{ code, issue string }{
		{`Width ∷target ← ≢ ⊤ target
Width 1u32`, "expected a form argument"},
		{`Width ∷target ← ≢ ⊤ target
Width ∷item ← 0`, "overlapping equations"},
		{`Width ∷target ← ≢ ⊤ target
Width x ← 0`, "inconsistent cell axes"},
		{`⎕ ∷target Load input ⇐ 0
⎕ u32 Load u8[4]`, "a form query cannot invoke a request"},
		{`Width ∷a[4] ← 1`, "a form parameter needs one name"},
	} {
		app := source(t, bad.code+"\n")
		for _, opts := range bothModes {
			if actual := reject(t, append([]string{"check", app}, opts...)...); !strings.Contains(actual, bad.issue) {
				t.Fatalf("invalid role %d: %s", i, actual)
			}
		}
	}
	compareFaults(t, `Width ∷target ← ≢ ⊤ target
Id x ← x
Try i ←
    i ≡ "0" : Width Id 1u8
    i ≡ "1" : (Id 3) std.bytes.ReadBig b"abc"
    i ≡ "2" : i32[2] std.bytes.ReadBig b"ab"
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 3, "")
}

func testBinaryAPI(t *testing.T) {
	app := source(t, `⎕ std.io.console.Print i16 std.bytes.ReadBig b"AB"
⎕ std.io.console.Print i16 std.bytes.ReadLittle b"AB"
⎕ std.io.console.Print u16 std.bytes.UnpackBig b"ABCD"
⎕ std.io.console.Print u16 std.bytes.UnpackLittle b"ABCD"
⎕ std.io.console.Print u64 std.bytes.UnpackLittle b"ABCD"
⎕ std.io.console.Print std.bytes.PackBig 258i16‿¯1i16
⎕ std.io.console.Print std.bytes.PackLittle 258i16‿¯1i16
⎕ std.io.console.Print f32 std.bytes.ReadBig 63u8‿128u8‿0u8‿0u8
`)
	expected := []string{"⟨read: 16706⟩", "⟨read: 16961⟩", "⟨read: [16706 17220]⟩", "⟨read: [16961 17475]⟩", "⟨wrongSize: 4⟩", "[1 2 255 255]", "[2 1 255 255]", "⟨read: 1⟩"}
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), expected)
	}
}

func testBinaryShape(t *testing.T) {
	app := source(t, `"Order and width" ⊨
    (⊤ 258u16) ≡ 1u8‿2u8
    (⊤ ¯2i16) ≡ 255u8‿254u8
    (i16 ⊥ 255u8‿254u8) ≡ ¯2i16
    (⊤ 1f32) ≡ 63u8‿128u8‿0u8‿0u8
    (f32 ⊥ 63u8‿128u8‿0u8‿0u8) ≡ 1f32
    (⌽⍤1 ⊤ 258u16) ≡ 2u8‿1u8
    (u16 ⊥ ⌽⍤1 2u8‿1u8) ≡ 258u16

"Form queries" ⊨
    (⊤ u64[·]) ≡ u8[·,8]
    (⊤ i32[2,3]) ≡ u8[2,3,4]
    (⊤ f32[byte:2,byte1:3]) ≡ u8[byte:2,byte1:3,byte2:4]
    (i16 ⊥ u8[2,·]) ≡ i16[2]
    (u32 ⊥ u8[row:2,col:3,byte:4]) ≡ u32[row:2,col:3]
    (i32 ⊥ ⌽⍤1 u8[·,4]) ≡ i32[·]
    (∷ i64 ⊥ 0‿8 ⍴ b"") ≡ i64[0]
    (∷ ⊤ i64 ⊥ 0‿8 ⍴ b"") ≡ u8[0,8]

"Axes and sharing" ⊨
    x ← (2‿2 ⍴ 1i16‿258i16‿3i16‿¯4i16)@[row,col]
    y ← ⊤ x
    (∷y) ≡ u8[row:2,col:2,byte:2]
    (i16 ⊥ y) ≡ x
    (i16 ⊥ ⌽⍤1 ⌽⍤1 y) ≡ x
    (⌽⍤1 y) ≡ ⊤ (i16 ⊥ ⌽⍤1 y)
    (u16 ⊥ (std.text.Utf8 "_AB")[1…3]) ≡ 16706u16
    (i16 ⊥ ⌽⍤1 (std.text.Utf8 "_AB")[1…3]) ≡ 16961i16

"Radix interoperability" ⊨
    (2 ⊥ 1‿1‿0) ≡ 6
    (2 ⊥ ⌽⍤1 1‿1‿0) ≡ 3
    (2‿2‿2 ⊤ 5) ≡ 1‿0‿1
    (⌽⍤1 2‿3 ⍴ 1‿2‿3‿4‿5‿6) ≡ 2‿3 ⍴ 3‿2‿1‿6‿5‿4
`)
	ir := run(t, "explain", app, "--tests", "--ir")
	requireText(t, ir, "hp_pack_swap", "hp_pack_little", "hp_decode_swap", "hp_decode_little", "hp_borrow_utf8", "binary.swap")
	for _, opts := range bothModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "4 passed")
	}
}

// Independently construct each wire image from bits. Round trips alone
// cannot detect a symmetric error in the reader and writer.
func binaryField(order binary.ByteOrder, width uint, bits uint64) []byte {
	dst := make([]byte, width/8)
	switch width {
	case 8:
		dst[0] = byte(bits)
	case 16:
		order.PutUint16(dst, uint16(bits))
	case 32:
		order.PutUint32(dst, uint32(bits))
	case 64:
		order.PutUint64(dst, bits)
	default:
		panic("bad word size")
	}
	return dst
}

func testBinaryArrays(t *testing.T) {
	rng := rand.New(rand.NewSource(931267))
	var code strings.Builder
	forms := append(integerForms(), machineInt{"f32", 32, false}, machineInt{"f64", 64, false})
	for _, f := range forms {
		lo, hi := f.bounds()
		xs := []uint64{lo, hi, 0, 1, f.mask(), 1 << (f.width - 1)}
		// Quiet/signalling NaNs, signed zeroes, infinities and subnormals.
		if f.width == 32 {
			xs = append(xs, 0x7f800012, 0x7fc08010, 0x7f800000, 0xff800000)
		}
		if f.width == 64 {
			xs = append(xs, 0x7ff0000000000012, 0x7ff8008000000000, 0x7ff0000000000000, 0xfff0000000000000)
		}
		for len(xs) < 79 {
			xs = append(xs, rng.Uint64()&f.mask())
		}
		var be, le []byte
		for _, x := range xs {
			be = append(be, binaryField(binary.BigEndian, f.width, x)...)
			le = append(le, binaryField(binary.LittleEndian, f.width, x)...)
		}
		w := f.width / 8
		fmt.Fprintf(&code, `"Layout %[1]s" ⊨
    big ← %[2]s
    little ← %[3]s
    first ← %[4]d‿%[5]d ⍴ big
    second ← %[4]d‿%[5]d ⍴ little
    (⊤ %[1]s ⊥ ⌽⍤1 second) ≡ first
    (⌽⍤1 ⊤ %[1]s ⊥ first) ≡ second
    (∷ %[1]s ⊥ first) ≡ %[1]s[%[4]d]
`, f.name, byteStrand(be), byteStrand(le), len(xs), w)
		if f.name[0] != 'f' {
			fmt.Fprintf(&code, `    values ← %s
    (⊤ values) ≡ first
    (⌽⍤1 ⊤ values) ≡ second
    (%s ⊥ first) ≡ values
    (%s ⊥ ⌽⍤1 second) ≡ values
`, f.strand(xs), f.name, f.name)
		}
		// Unaligned byte ranges exercise every short tail at both vector
		// widths. Decode and encode use opposite byte orders here.
		code.WriteString("    source ← 11u8‿22u8‿33u8 , big\n")
		for n := 0; n <= 38; n++ {
			bytes := n * int(w)
			fmt.Fprintf(&code, `    (, ⌽⍤1 ⊤ %s ⊥ %d‿%d ⍴ source[3…%d]) ≡ %d ↑ little
`, f.name, n, w, 3+bytes, bytes)
		}
		code.WriteString("\n")
	}
	app := source(t, code.String())
	for _, opts := range cpuModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "10 passed")
	}
}

func testBinaryFaults(t *testing.T) {
	compareFaults(t, `Id x ← x
Try i ←
    i ≡ "0" : ⊤ 123
    i ≡ "1" : ⊤ "abc"‿"def"
    i ≡ "2" : u16 ⊥ 1u8
    i ≡ "3" : i32 ⊥ b"abc"
    i ≡ "4" : f32 ⊥ 2‿4 ⍴ 1‿2‿3‿4‿5‿6‿7‿8
    i ≡ "5" : u16[2] ⊥ b"ab"
    i ≡ "6" : i32 ⊥ ⌽⍤1 1u8
    i ≡ "7" : f64 ⊥ ⌽⍤1 b"1234567"
    i ≡ "8" : 10 ⊥ ⌽⍤1 1 ↓ 0‿3‿10
    i ≡ "9" : (Id 10) ⊥ 1 ↓ 0‿3‿10
    i ≡ "10" : u16 ⊥ 0‿3 ⍴ b""
    i ≡ "11" : ⌽⍤1 ⊤ 0.1
    i ≡ "12" : i32 ⊥ ⌽⍤1 2 ↓ b"a"
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 13, "")
}
