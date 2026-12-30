package app

import (
	"bufio"
	"encoding/binary"
	"flag"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"unicode/utf8"
)

var unicodeData = flag.String("unicode-data", "", "directory containing Unicode Character Database conformance files")

func TestUnicodeExamples(t *testing.T) {
	t.Run("transforms", func(t *testing.T) {
		const body = `
⎕ std.io.console.Print (0 ↑ [""]) ≡ std.text.Graphemes ""
⎕ std.io.console.Print ["👩्‍💻"] ≡ std.text.Graphemes "👩्‍💻"
⎕ std.io.console.Print ["👩्‍क"] ≡ std.text.Graphemes "👩्‍क"
⎕ std.io.console.Print ["🇩🇪" ⋄ "🇱🇺" ⋄ "🇬"] ≡ std.text.Graphemes "🇩🇪🇱🇺🇬"
⎕ std.io.console.Print ["A" ⋄ "\r\n" ⋄ "B" ⋄ "\r"] ≡ std.text.Graphemes "A\r\nB\r"
⎕ std.io.console.Print "strasse i̇ ffi σσ" ≡ std.text.FoldCase "Straße İ ﬃ Σς"
⎕ std.io.console.Print "hi, 100" ≡ std.text.FoldCase "HI, 100"
⎕ std.io.console.Print "" ≡ "NFC" std.text.Normalize ""
⎕ std.io.console.Print "각" ≡ "NFC" std.text.Normalize "각"
⎕ std.io.console.Print "각" ≡ "NFD" std.text.Normalize "각"
⎕ std.io.console.Print "Á̕" ≡ "NFC" std.text.Normalize "Á̕"
⎕ std.io.console.Print "A̅́" ≡ "NFC" std.text.Normalize "A̅́"
⎕ std.io.console.Print "̀̕a" ≡ "NFD" std.text.Normalize "̀̕a"
⎕ std.io.console.Print "Åffi" ≡ "NFKC" std.text.Normalize "Åﬃ"
⎕ std.io.console.Print "Åffi" ≡ "NFKD" std.text.Normalize "Åﬃ"
⎕ std.io.console.Print "Åﬃ" ≡ "NFC" std.text.Normalize "Åﬃ"
piece ← ["̀"]
marks ← "" std.text.Join piece[0 × ⍳ 1024]
cluster ← "x" , marks
⎕ std.io.console.Print [cluster] ≡ std.text.Graphemes cluster
⎕ std.io.console.Print ("à" , marks) ≡ "NFC" std.text.Normalize "à" , marks
`
		verifyCells(t, body, strings.Count(body, "⎕ std.io.console.Print"))
	})
	t.Run("badForm", func(t *testing.T) {
		compareFaults(t, `⎕ Main env ⇐
    name ← env.argv[0]
    ⎕ std.io.console.Print name std.text.Normalize "ascii"
`, 1, "unknown normalization form")
	})
}

// Pass the original scalar sequences, including CR, LF and NUL, to a
// compiled application. The test speaks only the public text interface.
type unicodeCases struct {
	words   []string
	rows    []int
	numbers []int
}

func (c *unicodeCases) add(line int, values ...string) {
	c.numbers = append(c.numbers, line)
	c.rows = append(c.rows, len(c.words))
	c.words = append(c.words, values...)
}

func (c *unicodeCases) save(t *testing.T, root, kind string) {
	t.Helper()
	var raw, edges, rows []byte
	for _, word := range c.words {
		edges = binary.BigEndian.AppendUint32(edges, uint32(len(raw)))
		raw = append(raw, word...)
	}
	edges = binary.BigEndian.AppendUint32(edges, uint32(len(raw)))
	for _, start := range c.rows {
		rows = binary.BigEndian.AppendUint32(rows, uint32(start))
	}
	rows = binary.BigEndian.AppendUint32(rows, uint32(len(c.words)))
	save(t, filepath.Join(root, kind+".data"), string(raw))
	save(t, filepath.Join(root, kind+".edges"), string(edges))
	save(t, filepath.Join(root, kind+".rows"), string(rows))
}

func unicodePoints(t *testing.T, s string) string {
	t.Helper()
	var word strings.Builder
	for _, cp := range strings.Fields(s) {
		v, err := strconv.ParseUint(cp, 16, 32)
		if err != nil || !utf8.ValidRune(rune(v)) {
			t.Fatalf("bad code point %q", cp)
		}
		word.WriteRune(rune(v))
	}
	return word.String()
}

func officialUnicode(t *testing.T, kind string) unicodeCases {
	t.Helper()
	name := map[string]string{"break": "auxiliary/GraphemeBreakTest.txt", "word": "auxiliary/WordBreakTest.txt", "sentence": "auxiliary/SentenceBreakTest.txt", "special": "SpecialCasing.txt", "fold": "CaseFolding.txt", "norm": "NormalizationTest.txt"}[kind]
	file, err := os.Open(filepath.Join(*unicodeData, name))
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	scanner := bufio.NewScanner(file)
	var c unicodeCases
	line := 0
	for scanner.Scan() {
		line++
		body, _, _ := strings.Cut(scanner.Text(), "#")
		body = strings.TrimSpace(body)
		if body == "" || strings.HasPrefix(body, "@") {
			continue
		}
		fields := strings.Split(body, ";")
		switch kind {
		case "norm":
			if len(fields) < 5 {
				t.Fatalf("%s:%d missing normalization column", name, line)
			}
			var cells []string
			for _, f := range fields[:5] {
				cells = append(cells, unicodePoints(t, f))
			}
			c.add(line, cells...)
		case "special":
			if len(fields) < 5 {
				t.Fatalf("%s:%d missing special case columns", name, line)
			}
			// Contextual rules need surrounding scalars. Those have dedicated Hapanta cases.
			if strings.TrimSpace(fields[4]) == "" {
				c.add(line, unicodePoints(t, fields[0]), unicodePoints(t, fields[1]), unicodePoints(t, fields[2]), unicodePoints(t, fields[3]))
			}
		case "fold":
			if len(fields) < 3 {
				t.Fatalf("%s:%d missing mapping", name, line)
			}
			mode := strings.TrimSpace(fields[1])
			if mode == "F" || mode == "C" {
				c.add(line, unicodePoints(t, fields[0]), unicodePoints(t, fields[2]))
			}
		case "break", "word", "sentence":
			parts := strings.Split(body, "÷")
			if len(parts) < 3 || parts[0] != "" || parts[len(parts)-1] != "" {
				t.Fatalf("%s:%d incomplete break sequence", name, line)
			}
			var clusters []string
			for _, part := range parts[1 : len(parts)-1] {
				clusters = append(clusters, unicodePoints(t, strings.ReplaceAll(part, "×", " ")))
			}
			c.add(line, append([]string{strings.Join(clusters, "")}, clusters...)...)
		}
	}
	if err := scanner.Err(); err != nil {
		t.Fatal(err)
	}
	if len(c.rows) < map[string]int{"norm": 20000, "fold": 1600, "special": 100, "break": 800, "word": 1900, "sentence": 500}[kind] {
		t.Fatalf("incomplete %s, only %d rows", name, len(c.rows))
	}
	return c
}

const unicodeApp = loadOctetFiles + `
Word part ← text ⊥ ⊃ part
Numbers data ← u32 ⊥ (⌊ (≢ data) ÷ 4)‿4 ⍴ data
data Cluster i ←
    i = data.count : ¯1
    start ← data.rows[i]
    end ← data.rows[i + 1]
    expected ← data.items[(start + 1u32)…end]
    Segments word ←
        data.kind ≡ "sentence" : std.text.segment.Sentences word
        data.kind ≡ "word" : std.text.segment.Words word
        std.text.Graphemes word
    expected ≢ Segments data.items[start] : i
    data Cluster i + 1
data Special i ←
    i = data.count : ¯1
    j ← 4 × i
    word ← data.items[j]
    data.items[j + 1] ≢ std.text.Lower word : i
    data.items[j + 2] ≢ std.text.Title word : i
    data.items[j + 3] ≢ std.text.Upper word : i
    data Special i + 1
data Fold i ←
    i = data.count : ¯1
    start ← 2 × i
    data.items[start + 1] ≢ std.text.FoldCase data.items[start] : i
    data Fold i + 1
data Normalize i ←
    i = data.count : ¯1
    start ← 5 × i
    input ← data.items[start + data.column]
    data.items[start + data.canon] ≢ "NFC" std.text.Normalize input : i
    data.items[start + data.canon + 1] ≢ "NFD" std.text.Normalize input : i
    data.items[start + 3] ≢ "NFKC" std.text.Normalize input : i
    data.items[start + 4] ≢ "NFKD" std.text.Normalize input : i
    data Normalize i + 1
data Verify kind ←
    kind ∊ "break"‿"sentence"‿"word" : (data ∪ ⟨kind: kind⟩) Cluster 0
    kind ≡ "special" : data Special 0
    kind ≡ "fold" : data Fold 0
    data Normalize 0
Canon column ←
    column < 3 : 1
    3
⎕ Main env ⇐
    name ← env.argv[0]
    raw ← ⎕ env.files Contents name , ".data"
    edges ← ⎕ env.files Contents name , ".edges"
    indexes ← ⎕ env.files Contents name , ".rows"
    stops ← Numbers edges
    rows ← Numbers indexes
    words ← Word¨ ⟨start: ¯1 ↓ stops, stop: 1 ↓ stops⟩ ⊆ raw
    sample ← (ℤ std.math.number.Parse env.argv[1]).number
    data ← ⟨items: words, rows: rows, count: (≢ rows) - 1, column: sample, canon: Canon sample⟩
    ⎕ std.io.console.Print data Verify name
`

func TestUnicodeData(t *testing.T) {
	if *unicodeData == "" {
		t.Skip("requires Unicode data")
	}
	i := installed(t)
	dir := t.TempDir()
	cases := make(map[string]unicodeCases)
	for _, kind := range []string{"break", "word", "sentence", "special", "fold", "norm"} {
		input := officialUnicode(t, kind)
		if kind == "norm" {
			// A line feed is a non-combining starter with no composition
			// pairs. It isolates the five expected results for each row.
			// Repeat every comparison on long strings to exercise bulk
			// composition and any fallback for non-adjacent marks.
			total := len(input.rows)
			for first := 0; first < total; first += 32 {
				var joined [5]string
				end := min(first+32, total)
				for column := range joined {
					parts := make([]string, 0, end-first)
					for _, row := range input.rows[first:end] {
						parts = append(parts, input.words[row+column])
					}
					joined[column] = strings.Join(parts, "\n")
				}
				input.add(input.numbers[first], joined[:]...)
			}
			t.Logf("%d individual normalization rows plus %d batches", total, len(input.rows)-total)
		}
		input.save(t, dir, kind)
		cases[kind] = input
		t.Logf("%s: %d rows", kind, len(input.rows))
	}
	source := i.write(t, unicodeApp)
	for index, mode := range bothModes {
		name := []string{"optimized", "reference"}[index]
		t.Run(name, func(t *testing.T) {
			exe := i.build(t, source, "unicode"+name, append(mode, "--grant", "argv", "--grant", "files=read:"+dir)...)
			for _, kind := range []string{"break", "word", "sentence", "special", "fold", "norm"} {
				for column := range map[string]int{"break": 1, "word": 1, "sentence": 1, "special": 1, "fold": 1, "norm": 5}[kind] {
					t.Run(fmt.Sprintf("%s%d", kind, column), func(t *testing.T) {
						out, err := i.invoke(t, exe, "", 0, kind, strconv.Itoa(column))
						row, e := strconv.Atoi(strings.TrimSpace(out))
						c := cases[kind]
						if e != nil || err != "" || row >= len(c.rows) || row < -1 {
							t.Fatalf("invalid result %q %q", out, err)
						}
						if row >= 0 {
							start := c.rows[row]
							stop := len(c.words)
							if row+1 < len(c.rows) {
								stop = c.rows[row+1]
							}
							t.Fatalf("line %d, input column %d: %q", c.numbers[row], column, c.words[start:stop])
						}
					})
				}
			}
		})
	}
}
