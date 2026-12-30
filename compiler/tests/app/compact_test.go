package app

import (
	"fmt"
	"strings"
	"testing"
)

func TestCompact(t *testing.T) {
	t.Run("select", testCompactWords)
	t.Run("text", testCompactText)
	t.Run("sums", testCompactSums)
	t.Run("faults", testCompactFaults)
}

func testCompactWords(t *testing.T) {
	var body strings.Builder
	body.WriteString(`x Pick tags ← x[tags < 128u8]
x Other tags ← x[127u8 < tags]
x Keep tags ← x[tags ≠ 0u8]
x All tags ← x[tags ≥ 0u8]
x Empty tags ← x[tags < 0u8]
"Combine comparisons with selection on matching and dynamic forms" ⊨
    flags ← b"abc" = 97u8
    (flags Pick 0u8‿128u8‿2u8) ≡ true‿false
    (("α"‿"β"‿"γ") Pick 0u8‿128u8‿2u8) ≡ "α"‿"γ"
    ((2‿2 ⍴ b"abcd") Pick 255u8‿1u8) ≡ 1‿2 ⍴ b"cd"
    ((1f32‿2f32‿3f32)@[row] Pick 0u8‿128u8‿2u8) ≡ (1f32‿3f32)@[row]
    ((1f64‿2f64‿3f64)@[row] Pick (0u8‿128u8‿2u8)@[row]) ≡ (1f64‿3f64)@[row]
    ((1‿2‿3) Pick 0u8‿128u8‿2u8) ≡ 1‿3
    ((char ⊥ "Aβ🌎") Pick 0u8‿128u8‿2u8) ≡ char ⊥ "A🌎"
    (∷ u32[3] Pick u8[3]) ≡ u32[·]
    ((↑ ⟨index: 4‿5‿6, byte: b"xyz"⟩) Pick 0u8‿128u8‿2u8).byte ≡ b"xz"
`)
	var mask []byte
	for i := 0; i < 268; i++ {
		mask = append(mask, byte(i*73+251))
	}
	fmt.Fprintf(&body, "tags ← %s\n", byteStrand(mask))
	for _, f := range integerForms() {
		var values []uint64
		for i := range mask {
			values = append(values, (uint64(i)*0xd6e8feb86659fd93+0xb03973209e684195)&f.mask())
		}
		fmt.Fprintf(&body, "source%s ← %s\n", f.name, f.strand(values))
		for _, n := range []int{0, 1, 2, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 66, 95, 96, 97, 127, 128, 129, 255, 256, 257} {
			var lower, upper, keep []uint64
			for i, v := range values[5 : 5+n] {
				key := mask[i+3]
				if key < 128 {
					lower = append(lower, v)
				} else {
					upper = append(upper, v)
				}
				if key != 0 {
					keep = append(keep, v)
				}
			}
			fmt.Fprintf(&body, "\"%s compact %d\" ⊨\n    x ← source%s[5…%d]\n    y ← tags[3…%d]\n", f.name, n, f.name, n+5, n+3)
			fmt.Fprintf(&body, "    (x Pick y) ≡ %s\n    (x Other y) ≡ %s\n    (x Keep y) ≡ %s\n", f.strand(lower), f.strand(upper), f.strand(keep))
			fmt.Fprintf(&body, "    (x All y) ≡ x\n    (x Empty y) ≡ (0 ↑ x)\n")
		}
	}
	env := installed(t)
	app := env.write(t, body.String())
	plan := env.compiler(t, "explain", app, "--tests", "--ir")
	checkPlan(t, plan, exactly(5, "hp_byte_select "))
	for _, opts := range cpuModes {
		env.test(t, app, 193, opts...)
	}
}

func testCompactText(t *testing.T) {
	app := source(t, `points Make tags ← text ⊥ points[tags > 0u8]
Codes data ← u32 ⊥ text ⊥ data
Letters data ← char ⊥ text ⊥ data
"Select before checking scalar values, and validate bytes after selection" ⊨
    tags ← 1u8‿0u8‿1u8‿0u8‿1u8
    (65u32‿55296u32‿946u32‿4294967295u32‿127757u32 Make tags) ≡ "Aβ🌍"
    (206u8‿0u8‿178u8‿255u8‿65u8 Make tags) ≡ "βA"
    ((char ⊥ "A0β1🌍") Make tags) ≡ "Aβ🌍"
    ((0 ↑ [9u32]) Make b"") ≡ ""
    (b"" Make b"") ≡ ""
    (b"abc" Make 0u8‿0u8‿0u8) ≡ ""
    (Codes 1 ↓ b"Xabcβ🌍") ≡ 97u32‿98u32‿99u32‿946u32‿127757u32
    (Codes u32 ⊥ "xβ") ≡ 120u32‿946u32
    (Codes char ⊥ "xβ") ≡ 120u32‿946u32
    (Letters b"abcβ🌍") ≡ char ⊥ "abcβ🌍"
    (Letters 120u32‿946u32) ≡ char ⊥ "xβ"
    (Letters char ⊥ "xβ") ≡ char ⊥ "xβ"
    (∷ Letters u8[4]) ≡ char[·]
    (∷ Codes char[3]) ≡ u32[·]
    (∷ u32[3] Make u8[3]) ≡ text
"Large filters with a partly used final mask" ⊨
    values ← 16389 ↑ {⍵ , ⍵}⍣13 65u32‿55296u32‿127757u32
    tags ← 16389 ↑ {⍵ , ⍵}⍣13 1u8‿0u8‿1u8
    (values Make tags) ≡ text ⊥ 10926 ↑ {⍵ , ⍵}⍣13 65u32‿127757u32
    (Codes b"1234567890123456λabcde🌍ZZ1234567890123456") ≡ u32 ⊥ "1234567890123456λabcde🌍ZZ1234567890123456"
`)
	plan := run(t, "explain", app, "--tests", "--ir")
	requireText(t, plan, "hp_utf8_points ", "hp_byte_select_text ")
	for _, opts := range cpuModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "2 passed")
	}
}

func testCompactFaults(t *testing.T) {
	compareFaults(t, `x Make tags ← text ⊥ x[tags > 0u8]
x Pick tags ← x[2u8 < tags]
Codes bytes ← u32 ⊥ text ⊥ bytes
Try id ←
    id ≡ "0" : 0u32‿65u32‿55296u32 Make 0u8‿1u8‿1u8
    id ≡ "1" : 0u8‿206u8‿178u8 Make 0u8‿1u8‿0u8
    id ≡ "2" : b"abcd" Make b"ab"
    id ≡ "3" : b"abc"@[a] Make b"abc"@[a]
    id ≡ "4" : b"abc"@[a] Make b"abc"@[b]
    id ≡ "5" : b"abc" Pick b"abc"@[b]
    id ≡ "6" : b"abc" Pick "text"
    id ≡ "7" : 1f64 Pick b"x"
    id ≡ "8" : 1i32‿2i32 Make b"ab"
    id ≡ "9" : Codes b"abcdefghij" , 128u8‿255u8
    id ≡ "10" : Codes 1 ↓ 0u32‿1114112u32
    id ≡ "11" : Codes 1 ↓ b"βabc"
    id ≡ "12" : Codes b"abc"@[tag]
    id ≡ "13" : Codes 65
    id ≡ "14" : Codes 2‿2 ⍴ b"abcd"
    id ≡ "15" : Codes b"abcdefg" , 240u8‿159u8
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 16, "")
}
