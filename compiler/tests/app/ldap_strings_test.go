package app

import (
	"bytes"
	"encoding/hex"
	"strings"
	"testing"
)

// Use the ASCII spelling selected by the library, then parse each result
// back through the independent DN and assertion grammars. A cut through a
// run of backslashes can change whether a comma starts another RDN.
func TestLDAPStrings(t *testing.T) {
	const code = `Raw s ← (std.bytes.Unhex s).bytes
Encode bytes ←
    dn ← std.ldap.dn.Escape bytes
    assertion ← std.ldap.filter.Escape bytes
    ⟨bytes: copy⟩ ↞ std.ldap.dn.Unescape dn
    copy ≢ bytes : "dn"
    ⟨dn: tree⟩ ↞ std.ldap.dn.Parse "cn=" , dn , ",dc=test"
    2 ≠ ≢ tree : "separator"
    ((⊃ (⊃ tree[0])[0]).value ≢ bytes) : "rdn"
    ⟨filter: f⟩ ↞ std.ldap.filter.Parse "(cn=" , assertion , ")"
    f.value ≢ bytes : "filter"
    "ok " , dn , "|" , assertion
Decode word ←
    r ← "bytes" ⍙ std.ldap.dn.Unescape word
    ¬ r.exists : "invalid"
    "ok " , std.bytes.Hex r.value
Evaluate line ←
    raw ← std.text.Utf8 line
    input ← Raw text ⊥ 1 ↓ raw
    raw[0] = 69u8 : Encode input
    Decode text ⊥ input
`
	escape := func(b []byte, dn bool) string {
		const digits = "0123456789ABCDEF"
		var buf strings.Builder
		for i, c := range b {
			edge := i == 0 && (c == '#' || c == ' ') || c == ' ' && i == len(b)-1
			switch {
			case dn && (edge || strings.IndexByte("\"+,;<>\\", c) >= 0):
				buf.WriteByte('\\')
				buf.WriteByte(c)
			case c < 32 || c >= 127 || !dn && strings.IndexByte("()*\\", c) >= 0:
				buf.WriteByte('\\')
				buf.WriteByte(digits[c>>4])
				buf.WriteByte(digits[c&15])
			default:
				buf.WriteByte(c)
			}
		}
		return buf.String()
	}
	var rows, want []string
	check := func(b []byte) {
		rows = append(rows, "E"+hex.EncodeToString(b))
		want = append(want, "ok "+escape(b, true)+"|"+escape(b, false))
	}
	check(nil)
	for i := 0; i < 256; i++ {
		check([]byte{byte(i)})
	}
	for _, n := range []int{2, 7, 31, 32, 63, 64, 127, 128, 191, 192, 193, 256, 1024, 4096} {
		check(bytes.Repeat([]byte{'\\'}, n))
		check([]byte("#" + strings.Repeat("x\\,+*", n/5) + " "))
		b := make([]byte, n)
		for i := range b {
			b[i] = byte(73*i + n)
		}
		check(b)
	}
	for _, bad := range []string{"#", "#0", " x", "x ", "x\x00", ",", "\"", "+", ";", "<", ">", "\\", "\\g5", "\\1", "x\\2#", "\\Ab\\", "a\\\\ ", "a\\\\,b", "\\#\\\\+"} {
		rows = append(rows, "D"+hex.EncodeToString([]byte(bad)))
		want = append(want, "invalid")
	}
	for _, pair := range [][2]string{{"\\aF\\f0", "aff0"}, {"\\ ", "20"}, {"\\=", "3d"}, {"\\0D\\0a", "0d0a"}, {"a\\\\\\,", "615c2c"}, {"x#", "7823"}, {"\\00", "00"}, {"é", "c3a9"}} {
		rows = append(rows, "D"+hex.EncodeToString([]byte(pair[0])))
		want = append(want, "ok "+pair[1])
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d LDAP DN and filter values", len(rows))
}

// RFC 4518 section 2.6 treats a run of spaces as two between
// non-space characters. A telephone separator is insignificant only
// when it has no combining mark. Include every ASCII control at both
// edges as well as between words.
func TestLDAPPrepare(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    modes ← "ignore"‿"exact"‿"numeric"‿"telephone"
    value ← (modes[⊥ raw[0]] std.ldap.match.Prepare text ⊥ 1 ↓ raw).prepared
    "ok " , std.bytes.Hex std.text.Utf8 value
`
	var rows, want []string
	check := func(mode byte, word string) {
		rows = append(rows, hex.EncodeToString(append([]byte{mode}, word...)))
		var out []byte
		compact := mode >= 2
		gap := false
		for _, b := range []byte(word) {
			switch {
			case b >= 9 && b <= 13 || b == ' ':
				gap = true
				continue
			case b < 32 || b == 127 || mode == 3 && b == '-':
				continue
			case (mode == 0 || mode == 2) && b >= 'A' && b <= 'Z':
				b += 'a' - 'A'
			}
			if !compact {
				if len(out) == 0 {
					out = append(out, ' ')
				} else if gap {
					out = append(out, ' ', ' ')
				}
			}
			out = append(out, b)
			gap = false
		}
		if !compact {
			if len(out) == 0 {
				out = append(out, ' ')
			}
			out = append(out, ' ')
		}
		want = append(want, "ok "+hex.EncodeToString(out))
	}
	for mode := byte(0); mode < 4; mode++ {
		check(mode, "")
		check(mode, strings.Repeat("aA\t-    ", 256))
		for i := 0; i < 128; i++ {
			x := string(rune(i))
			check(mode, x+"A"+x+x+"B"+x)
		}
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d space, control, folding and separator combinations", len(rows))
}
