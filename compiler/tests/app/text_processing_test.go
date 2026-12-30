package app

import (
	"encoding/hex"
	"fmt"
	"path/filepath"
	"regexp"
	"strings"
	"testing"
	"unicode/utf8"
)

// Compare the common regex subset against an independent implementation.
// Convert Go's byte offsets to Hapanta's scalar coordinates before comparing.
func TestTextProcessing(t *testing.T) {
	env := installed(t)
	encode := func(s string) string { return hex.EncodeToString([]byte(s)) }
	for index, flags := range bothModes {
		name := []string{"optimized", "reference"}[index]
		t.Run(name, func(t *testing.T) {
			exe := env.build(t, "library/tests/fixtures/text/processing.hap", "text"+name, append(flags, "--grant", "argv", "--grant", "stdout")...)
			check := func(want string, mode string, values ...string) {
				t.Helper()
				args := []string{mode}
				for _, v := range values {
					args = append(args, encode(v))
				}
				out, err := env.invoke(t, exe, "", 0, args...)
				if got := strings.TrimSpace(out); got != want || err != "" {
					t.Fatalf("%s %q got %q stderr %q, want %q", mode, values, got, err, want)
				}
			}
			probes := []struct{ pattern, word string }{
				{"(a|aa)(b)?", "⭐a"},
				{"^([a-z]+)([\\d_]+)$", "hello_12"},
				{"(\\p{L}+)-(\\d+)", "12雪-23!"},
				{"^(a(b|c)+)(x?)$", "abcc"},
				{"(a+?)(a+)", "aaaa"},
				{"(?:a|b)+$", "xabc"},
				{"^$", ""},
				{"(x{2,3})x", "xxxx"},
				{"(a*)b", "b"},
				{"(a)+b", strings.Repeat("a", 300) + "b"},
				{"(b)", strings.Repeat("a", 300) + "b"},
				{"(a+)(a+)(b)", strings.Repeat("a", 25) + "b"},
				{"(a{0,8})(aa)b", "aaaaab"},
				{"([a-z]+)([a-z]{3})$", "abcde"},
				{"^(\\d+)(\\w+)$", "1234"},
				{"(\\p{L}+)(λ)", "λxλ"},
				{"\\p{Lu}+?", "Aaa"},
				{"^([a-z]*)(\\d*)$", ""},
				{"雪雪", "λ雪雪雪"},
				{"[a-z]+", "123"},
			}
			// Exercise the real chapter titles as well as a synthetic long capture.
			chapter := `([0-9]+)\. \[([^\]]+)\]\(([^)]+)\)`
			lines := read(t, filepath.Join(env.root, "docs", "specification", "README.md"))
			matches := regexp.MustCompile(chapter).FindAllString(string(lines), -1)
			if len(matches) == 0 {
				t.Fatal("no numbered specification entries")
			}
			for _, line := range matches {
				probes = append(probes, struct{ pattern, word string }{chapter, line})
			}
			for _, tc := range probes {
				r := regexp.MustCompile(tc.pattern)
				spans := r.FindStringSubmatchIndex(tc.word)
				var parts []string
				for j := 0; j < len(spans); j += 2 {
					lo, hi := spans[j], spans[j+1]
					if lo < 0 {
						parts = append(parts, "-")
						continue
					}
					parts = append(parts, fmt.Sprintf("%d:%d:%s", utf8.RuneCountInString(tc.word[:lo]), utf8.RuneCountInString(tc.word[:hi]), encode(tc.word[lo:hi])))
				}
				expected := strings.Join(parts, ",")
				if spans == nil {
					expected = "absent"
				}
				check(expected, "search", tc.pattern, tc.word)
			}
			for _, pattern := range []string{"[z-a]", "(a", "a{3,2}", "(?=a)", strings.Repeat("x", 513)} {
				check("invalid", "search", pattern, "abc")
			}
			for _, tc := range []struct{ pattern, word, replacement string }{
				{"(\\w+)=(\\d+)", "a=1 b=20", "$2:$1$$"},
				{"", "雪z", "!"},
				{"a*", "aab", "x"},
			} {
				check(encode(regexp.MustCompile(tc.pattern).ReplaceAllString(tc.word, tc.replacement)), "replace", tc.pattern, tc.word, tc.replacement)
			}
			check("invalid", "replace", "(a)", "a", "$2")
			check("2", "edit", "CA", "ABC")
			check("5", "cells", "雪é👩‍🔬")
			check(encode("STRASSE"), "upper", "Straße")
			check(encode("&lt;&amp;&quot;&#39;&gt;{{value}}"), "escape", "<&\"'>{{value}}")
		})
	}
}

// Check scalar costs against a dense reference that explicitly considers
// all earlier matching endpoints for each unrestricted transposition.
func TestScalarDistances(t *testing.T) {
	env := installed(t)
	distance := func(left, right string, swap bool) int {
		a, b := []rune(left), []rune(right)
		d := make([][]int, len(a)+1)
		for i := range d {
			d[i] = make([]int, len(b)+1)
			d[i][0] = i
		}
		for j := range d[0] {
			d[0][j] = j
		}
		for i, x := range a {
			for j, y := range b {
				sub := d[i][j]
				if x != y {
					sub++
				}
				best := min(sub, d[i][j+1]+1, d[i+1][j]+1)
				if swap {
					for u := 0; u < i; u++ {
						if a[u] != y {
							continue
						}
						for v := 0; v < j; v++ {
							if b[v] == x {
								best = min(best, d[u][v]+i-u+j-v-1)
							}
						}
					}
				}
				d[i+1][j+1] = best
			}
		}
		return d[len(a)][len(b)]
	}
	words := []string{""}
	for size := 1; size <= 4; size++ {
		for mask := 0; mask < 1<<size; mask++ {
			s := ""
			for i := 0; i < size; i++ {
				s += []string{"a", "雪"}[mask>>i&1]
			}
			words = append(words, s)
		}
	}
	words = append(words, "CA", "ABC", "a雪💡é", "éa💡e\u0301", "雪💡éa", "baba", "bbca")
	var cases strings.Builder
	fmt.Fprintf(&cases, "words ← [%s]\n", `"`+strings.Join(words, `" ⋄ "`)+`"`)
	for i, word := range words {
		fmt.Fprintf(&cases, "\"Scalar distances from word %d\" ⊨\n", i)
		for _, name := range []string{"Levenshtein", "DamerauLevenshtein"} {
			var want []string
			for _, other := range words {
				want = append(want, fmt.Sprint(distance(word, other, name == "DamerauLevenshtein")))
			}
			fmt.Fprintf(&cases, "    %s ≡ {words[%d] std.text.distance.%s ⍵}¨ words\n", strings.Join(want, "‿"), i, name)
		}
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, len(words), mode...)
	}
}

// Compare the shared regular language without relying on matching
// capture or anchor semantics between the two pattern dialects.
func TestPatternLanguage(t *testing.T) {
	env := installed(t)
	words := []string{"", "雪", "a雪", "雪雪a", "λab", "é", "aab雪b", "abababa"}
	for size := 1; size <= 5; size++ {
		for mask := 0; mask < 1<<size; mask++ {
			word := ""
			for i := 0; i < size; i++ {
				word += []string{"a", "b"}[mask>>i&1]
			}
			words = append(words, word)
		}
	}
	patterns := []string{
		"a*", "a{0}", "a{2,4}", "a{3,}", "[ab]*a", "[ab]{1,3}a?b*",
		"a?b+a{0,2}", "a*b*", "a{0,2}a{2,3}", "(a|aa){1,2}b?",
		"(ab|ba)*[ab]{2}", "([^b]|a)*a", "(a|)b*", "[a雪]+", "[^a]{1,3}",
		"(a?b?)*", "(a|aab)+b", "(a|b)*aa(aa|b)?", ".*b",
	}
	var cases strings.Builder
	fmt.Fprintf(&cases, "words ← [%s]\n", `"`+strings.Join(words, `" ⋄ "`)+`"`)
	for i, pat := range patterns {
		fmt.Fprintf(&cases, "\"Portable repetition %d\" ⊨\n", i)
		for _, op := range []string{"Match", "Search"} {
			re := regexp.MustCompile(pat)
			if op == "Match" {
				re = regexp.MustCompile("^(" + pat + ")$")
			}
			results := make([]string, len(words))
			for j, w := range words {
				results[j] = fmt.Sprint(re.MatchString(w))
			}
			fmt.Fprintf(&cases, "    %s ≡ {%q std.text.iregexp.%s ⍵}¨ words\n", strings.Join(results, "‿"), pat, op)
		}
	}
	path := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, path, len(patterns), mode...)
	}
}
