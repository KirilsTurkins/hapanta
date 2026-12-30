package app

import (
	"encoding/base64"
	"encoding/hex"
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

// Serialize the expected wire values independently. Include display-string
// controls as octets, keeping ordinary strings and tokens in their own domains.
func TestStructuredFields(t *testing.T) {
	var inputs, expected []string
	check := func(kind, word, result string) {
		inputs = append(inputs, kind+" "+hex.EncodeToString([]byte(word)))
		expected = append(expected, result)
	}
	bad := "!invalid"
	for _, word := range []string{"", "-", "+1", ".", "1.", "1.2300", "1234567890123.0", "1234567890123456", "@1.0", "@-",
		"?", "?2", "?10", ":?=", ":A:", ":%20:", ":Y A==:", ":AA\nA:", ":***:", ":Y=AA:", ":AA===:", ":==:",
		"a,", "(1)", "foo;A", "A;2k", "a;key=", "a;key=(1)", "_start", "a\t", "\t1", "bad\x00", "føø", "\"tab\t\"",
		`"unclosed`, `"bad\q"`, `"last\"`, `%"%"`, `%"%A0"`, `%"%c3%A9"`, `%"%x0"`, `%"%ff"`, `%"%c0%80"`, `%"%ed%a0%80"`, `%"é"`} {
		check("item", word, bad)
	}
	for _, word := range []string{",", "a,", "(,)", "(a,b)", "(?1\tb)", "(a)(b)", "(a,)", "(() )", "(;a)", "(1);A=a", "a,,b", "a,  ", "a;b="} {
		check("list", word, bad)
	}
	for _, word := range []string{"Upper", "-a", "1a", "a=", "a=,b", "a=b,", "a\t=b", "a= b", "a=2, (x)", "a==1", "a=1;b=2;c=(z)"} {
		check("dictionary", word, bad)
	}
	for _, sample := range [][3]string{
		{"item", "  -000.010  ", "-0.01"}, {"item", "@-0001", "@-1"}, {"item", "-0.000", "0.0"}, {"item", "-000", "0"},
		{"item", "@999999999999999", "@999999999999999"}, {"item", "-999999999999.999", "-999999999999.999"},
		{"item", `%"%41%5c%22%25"`, `%"A\%22%25"`}, {"item", `""`, `""`}, {"item", `%""`, `%""`},
		{"item", ":Zh==:", ":Zg==:"}, {"item", ":Zh:", ":Zg==:"}, {"item", ":Zm9:", ":Zm8=:"},
		{"list", "   ", ""}, {"dictionary", "", ""}, {"list", "(  ) ,\t( 1  2.00  )  ", "(), (1 2.0)"},
		{"dictionary", "a=1, b=2, a=?1;x=2;x=3, c=?0, b=4", "a;x=3, b=4, c=?0"},
		{"dictionary", "x=5;  a=1;z;b;x;z=?0", "x=5;a=1;z=?0;b;x"},
	} {
		check(sample[0], sample[1], sample[2])
	}

	rng := rand.New(rand.NewSource(9651))
	for n := 0; n < 200; n++ {
		data := make([]byte, n)
		rng.Read(data)
		padded := base64.StdEncoding.EncodeToString(data)
		check("item", ":"+strings.TrimRight(padded, "=")+":", ":"+padded+":")
		whole := rng.Int63n(1_000_000_000_000)
		frac := rng.Intn(1000)
		decimals := fmt.Sprintf("%03d", frac)
		brief := strings.TrimRight(decimals, "0")
		if brief == "" {
			brief = "0"
		}
		num := strconv.FormatInt(whole, 10)
		check("list", num+"."+decimals+" ,  -"+num+"."+decimals, num+"."+brief+", -"+num+"."+brief)
		var fields []string
		for j := 0; j < 2+(n%13); j++ {
			fields = append(fields, fmt.Sprintf("a%d=(%d token);v;next=%d", j, n, j))
		}
		check("dictionary", strings.Join(fields, ",\t"), strings.Join(fields, ", "))
	}
	var display strings.Builder
	display.WriteString(`%"`)
	for _, b := range []byte(strings.Repeat("λ\x00😃%\\\"a", 512)) {
		if 32 <= b && b <= 126 && b != '"' && b != '%' {
			display.WriteByte(b)
		} else {
			fmt.Fprintf(&display, "%%%02x", b)
		}
	}
	display.WriteByte('"')
	check("item", display.String(), display.String())
	for _, v := range []string{"x", `\\`, `\"`, `abc \"\\ ,`} {
		word := `"` + strings.Repeat(v, 2048) + `"`
		check("item", word, word)
	}
	check("item", strings.Repeat(" ", 65535)+"a", "a")
	check("item", strings.Repeat(" ", 65536)+"a", "!limit")
	check("item", `"`+strings.Repeat("x", 65534)+`"`, `"`+strings.Repeat("x", 65534)+`"`)

	ir := checkLineApplication(t, `Evaluate line ←
    ⟨cut: input⟩ ↞ " " std.text.Cut line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex input.after
    parsed ← input.before std.http.structured.Parse text ⊥ data
    parsed ≡ ⟨invalid: ⟨⟩⟩ : "!invalid"
    parsed ≡ ⟨limit: "bytes"⟩ : "!limit"
    ⟨field: field⟩ ↞ parsed
    (std.http.structured.Write field).value
`, inputs, expected)
	requireText(t, ir, "Display  expanded ASCII into final text")
	t.Logf("verified %d structured field cases", len(inputs))
}
