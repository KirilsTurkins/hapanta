package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
	"unicode/utf8"
)

func TestTextLanguages(t *testing.T) {
	env := installed(t)
	listings := guideListings(t, env.libraryGuide("text/languages.md"))
	for i, flags := range bothModes {
		env.test(t, env.write(t, strings.Join(listings, "\n\n")), 5, flags...)
		exe := env.build(t, "library/tests/fixtures/text/languages.hap", fmt.Sprintf("languages%d", i), append(flags, "--grant", "argv", "--grant", "stdout")...)
		check := func(want string, args ...string) {
			t.Helper()
			out, stderr := env.invoke(t, exe, "", 0, args...)
			if strings.TrimSpace(out) != want || stderr != "" {
				t.Fatalf("mode %d, %q got %q stderr %q, want %q", i, args, out, stderr, want)
			}
		}
		// Known wire bytes catch mutually consistent encoder and decoder errors.
		for _, tc := range []struct{ name, word, wire string }{
			{"windows-1252", "€", "80"},
			{"iso-8859-15", "€", "a4"},
			{"iso-8859-5", "Я", "cf"},
			{"shift-jis", "日本", "93fa967b"},
			{"big5", "中文", "a4a4a4e5"},
			{"euc-kr", "한글", "c7d1b1db"},
			{"gb18030", "中国", "d6d0b9fa"},
			{"gb18030", "😀", "9439fc36"},
			{"utf-32be", "😀", "0001f600"},
			{"utf-32le", "雪", "ea960000"},
		} {
			check(tc.wire, "write", tc.name, tc.word)
			check(hex.EncodeToString([]byte(tc.word)), "read", tc.name, tc.wire)
		}
		check("error 1", "read", "gb18030", "41903081")
		check("error 4", "read", "utf-32be", "0000004100110000")
		check("error 1", "write", "windows-1252", "x雪")
		grammar := "expr = atom { '+' atom }; atom = '雪' / '😀';"
		for _, word := range []string{"雪", "😀+雪", "雪+雪+😀"} {
			check(fmt.Sprintf("%d %d", utf8.RuneCountInString(word), 2+strings.Count(word, "+")), "parse", grammar, word)
		}
		check("mismatch 1", "parse", grammar, "雪+")
		check("invalid 0", "parse", "a = a;", "a")
		check("grammar 4", "parse", "a = b;", "b")
		check("limit", "parse", "a = '(' a ')' | 'x';", strings.Repeat("(", 180)+"x"+strings.Repeat(")", 180))
	}
}
