package app

import (
	"encoding/binary"
	"encoding/hex"
	"flag"
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
	"unicode"
	"unicode/utf8"
)

var characterBaseline = flag.String("character-baseline", "", "optional previously installed compiler for char persistence")

func TestCodepoints(t *testing.T) {
	t.Run("values", testScalarWords)
	t.Run("whitespace", testWhitespace)
	t.Run("all", testAllScalars)
	t.Run("arrays", testScalarArrays)
	t.Run("faults", testScalarFaults)
	t.Run("storage", testScalarStorage)
}

// Compare every allowed scalar, including noncharacters and NUL, with
// Go's independent UTF-8 encoder. Binary transport avoids line breaks.
const loadOctetFiles = `a Merge b ← ⊂ (⊃ a) , ⊃ b
⎕ Load stream ←
    ⎕ Read chunks ←
        next ← ⎕ stream std.task.stream.Next ⟨⟩
        next ≡ ⟨end: ⟨⟩⟩ : ⊃ Merge/₂ chunks
        ⟨item: piece⟩ ↞ next
        ⎕ Read chunks , [⊂ piece]
    ⎕ Read [⊂ b""]
⎕ files Contents name ←
    ⟨relative: file⟩ ↞ std.io.path.Relative name
    ⎕ files std.io.fs.WithRead ⟨path: file, run: Load⟩
`

func testAllScalars(t *testing.T) {
	var points, encoded []byte
	for cp := rune(0); cp <= utf8.MaxRune; cp++ {
		if utf8.ValidRune(cp) {
			points = binary.BigEndian.AppendUint32(points, uint32(cp))
			encoded = utf8.AppendRune(encoded, cp)
		}
	}
	const count = 0x110000 - 0x800
	if len(points) != 4*count {
		t.Fatal(len(points))
	}
	tmp := t.TempDir()
	save(t, filepath.Join(tmp, "points"), string(points))
	save(t, filepath.Join(tmp, "expected"), string(encoded))
	save(t, filepath.Join(tmp, "joined"), strings.Join(strings.Fields(string(encoded)), " "))
	app := source(t, loadOctetFiles+`
⎕ Main env ⇐
    raw ← ⎕ env.files Contents "points"
    input ← ⎕ env.files Contents "expected"
    points ← u32 ⊥ 1112064‿4 ⍴ raw
    letters ← char ⊥ points
    expected ← text ⊥ input
    expected ≢ text ⊥ letters : 2
    expected ≢ text ⊥ points : 3
    letters ≢ char ⊥ expected : 4
    points ≢ u32 ⊥ expected : 5
    input ≢ ⊤ std.text.FromScalars std.text.Scalars expected : 6
    raw ≢ , ⊤ u32 ⊥ letters : 7
    joined ← ⎕ env.files Contents "joined"
    joined ≢ ⊤ " " std.text.Join std.text.Words expected : 8
    0
`)
	for _, opts := range bothModes {
		run(t, append([]string{"run", app, "--grant", "files=read:" + tmp}, opts...)...)
	}
}

func testWhitespace(t *testing.T) {
	const body = `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    word ← text ⊥ data
    words ← std.text.Words word
    trimmed ← std.bytes.Hex ⊤ std.text.Trim word
    joined ← std.bytes.Hex ⊤ " " std.text.Join words
    trimmed , "|" , joined , "|" , std.text.Show ≢ words
`
	var inputs, want []string
	add := func(s string) {
		inputs = append(inputs, hex.EncodeToString([]byte(s)))
		fields := strings.Fields(s)
		want = append(want, fmt.Sprintf("%x|%x|%d", strings.TrimSpace(s), strings.Join(fields, " "), len(fields)))
	}
	add("")
	var space []rune
	for cp := rune(0); cp <= utf8.MaxRune; cp++ {
		if unicode.IsSpace(cp) {
			space = append(space, cp)
			add(string([]rune{cp, cp - 1, cp, 'X', cp + 1, cp}))
			add(string([]rune{'A', cp, 'B', cp, cp, 'C'}))
			add(string(cp))
		}
	}
	for c := 0; c < 256; c++ {
		add(" " + string(rune(c)) + " ")
	}
	add(string(space))
	add("\x00\r\nλ \t  三\u200b\u202f✈️  ")
	add(strings.Repeat("\u3000🚀a\u2005b\x00c", 2201))
	add(strings.Repeat("x\t  y z\r\n", 1800))
	rng := rand.New(rand.NewSource(32051))
	for i := 1; i < 138; i++ {
		data := make([]rune, i)
		for j := range data {
			if rng.Intn(3) == 0 {
				data[j] = space[rng.Intn(len(space))]
			} else {
				data[j] = rune(rng.Intn(0xd800))
			}
		}
		add(string(data))
	}
	plan := checkLineApplication(t, body, inputs, want)
	requireText(t, plan, "hp_segment_scalars ", "hp_word_kernel ")
	excludeText(t, plan, "hp_std_text_Runs")
	t.Logf("verified %d trim and word pairs", len(inputs))
}

func testScalarWords(t *testing.T) {
	// Hex transport keeps embedded controls and the empty string observable.
	body := `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    word ← text ⊥ data
    codes ← u32 ⊥ word
    letters ← char ⊥ word
    data ≢ ⊤ word : "packing"
    data ≢ std.text.Utf8 word : "bytes"
    word ≢ text ⊥ codes : "codes"
    word ≢ text ⊥ letters : "letters"
    word ≢ std.text.FromScalars letters : "joined"
    letters ≢ std.text.Scalars word : "split"
    letters ≢ char ⊥ codes : "characters"
    codes ≢ u32 ⊥ letters : "points"
    word ≢ text ⊥ 1 ↓ [0u32] , codes : "slice"
    std.text.Show codes
`
	rng := rand.New(rand.NewSource(971823))
	var input, want []string
	var points []rune
	add := func(values []rune) {
		input = append(input, hex.EncodeToString([]byte(string(values))))
		want = append(want, fmt.Sprint(values))
	}
	add(nil)
	for _, x := range []rune{0, 1, 7, 9, 10, 13, 31, 32, 34, 65, 92, 126, 127, 128, 255, 256, 0x7ff, 0x800, 0x20ac, 0xd7ff, 0xe000, 0xfeff, 0xfffe, 0xffff, 0x10000, 0x10ffff} {
		add([]rune{x})
		points = append(points, x)
	}
	add(points)
	for n := 0; n < 128; n++ {
		var values []rune
		for len(values) < n {
			r := rune(rng.Int31n(utf8.MaxRune + 1))
			if utf8.ValidRune(r) {
				values = append(values, r)
			}
		}
		add(values)
	}
	add([]rune(strings.Repeat("💡\x00नλa", 800)))
	plan := checkLineApplication(t, body, input, want)
	excludeText(t, plan, "hp_std_text_Scalars", "hp_std_text_FromScalars", "hp_std_text_Utf8")
}

func testScalarArrays(t *testing.T) {
	app := source(t, `letters ← 'β'‿'A'‿'😀'‿'β'
codes ← 946u32‿65u32‿128512u32‿946u32
"Character words, labels and form queries" ⊨
    (u32 ⊥ letters) ≡ codes
    (char ⊥ codes) ≡ letters
    (char ⊥ 65u32) ≡ 'A'
    (u32 ⊥ 'β') ≡ 946u32
    (∷ ⊤ text) ≡ u8[·]
    (∷ char ⊥ text) ≡ char[·]
    (∷ u32 ⊥ text) ≡ u32[·]
    (∷ text ⊥ char[·]) ≡ text
    (∷ text ⊥ u32[·]) ≡ text
    (∷ text ⊥ u8[·]) ≡ text
    (∷ u32 ⊥ char[depot:2,day:4]) ≡ u32[depot:2,day:4]
    table ← (2‿2 ⍴ codes)@[row,col]
    (char ⊥ table) ≡ (2‿2 ⍴ letters)@[row,col]
    (u32 ⊥ char ⊥ table) ≡ table
    (⌽⍤1 ⊤ "λ🎉") ≡ ⌽ b"λ🎉"
    (text ⊥ ⌽⍤1 ⌽ b"λ🎉") ≡ "λ🎉"
"Grades, equality, comparison, set operations and storage sharing" ⊨
    (⍋ letters) ≡ 1‿0‿3‿2
    (⍒ letters) ≡ 2‿0‿3‿1
    (letters ≥ 'β') ≡ true‿false‿true‿true
    (letters = 'A') ≡ false‿true‿false‿false
    (∪ letters) ≡ 'β'‿'A'‿'😀'
    (letters ⍳ '😀') ≡ ⟨found: 2⟩
    (letters ⍳ 'γ') ≡ ⟨absent: ⟨⟩⟩
    (text ⊥ letters) ≡ "βA😀β"
    matrix ← [letters ⋄ letters]
    (char[2,4] ↑ (⊂ letters)‿(⊂ letters)) ≡ ⟨mixed: matrix⟩
    item ← ⟨glyph: char⟩
    ⟨mixed: rows⟩ ↞ item[2] ↑ (⊂ ⟨glyph: 'β'⟩)‿(⊂ ⟨glyph: 'A'⟩)
    rows.glyph ≡ 'β'‿'A'
    (↑ ⟨id: 1‿2‿3‿4, glyph: letters⟩).glyph ≡ letters
    raw ← u32 ⊥ letters
    mutated ← {55296u32}⌾_[1] raw
    mutated[1] ≡ 55296u32
    letters[1] ≡ 'A'
    changed ← {'x'}⌾_[1] char ⊥ raw
    changed[1] ≡ 'x'
    raw ≡ codes
    (text ⊥ char ⊥ 1 ↓ 0u32‿65u32‿946u32) ≡ "Aβ"
`)
	for _, opts := range cpuModes {
		requireText(t, run(t, append([]string{"test", app}, opts...)...), "2 passed")
	}
}

func testScalarFaults(t *testing.T) {
	compareFaults(t, `Identity x ← x
Try id ←
    id ≡ "0" : char ⊥ 55296u32
    id ≡ "1" : char ⊥ 1114111u32‿57343u32‿1114112u32
    id ≡ "2" : text ⊥ [1114112u32]
    id ≡ "3" : text ⊥ [4294967295u32]
    id ≡ "4" : text ⊥ 1 ↓ 0u8‿65u8‿237u8‿160u8‿128u8
    id ≡ "5" : text ⊥ 1 ↓ 0u8‿240u8‿159u8
    id ≡ "6" : text ⊥ 1 ↓ 0u8‿192u8‿128u8
    id ≡ "7" : u32 ⊥ Identity ["abc"]
    id ≡ "8" : char ⊥ [1i32]
    id ≡ "9" : text ⊥ b"abc"@[row]
    id ≡ "10" : text ⊥ 2‿2 ⍴ b"abcd"
    id ≡ "11" : text ⊥ 'β'
    id ≡ "12" : text ⊥ 2‿1 ⍴ 'a'‿'β'
    id ≡ "13" : text[2] ⊥ [65u32]
    id ≡ "14" : char[3] ⊥ [65u32]
    id ≡ "15" : std.text.Scalars Identity 32
    id ≡ "16" : std.text.FromScalars Identity ["not a character"]
    id ≡ "17" : std.text.Utf8 Identity [1u32]
    id ≡ "18" : ⌽⍤1 ⊤ Identity 'β'
    id ≡ "19" : text ⊥ 1 ↓ 1u32‿2u32‿55296u32
    0
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 20, "")
}

// Old and new compilers must agree on both the sorted database key
// encoding and the stored row. Always reopen in a different process.
func testScalarStorage(t *testing.T) {
	app := source(t, `glyphs ← std.storage.db.Table ⟨name: "glyphs", key: _.id, row: ⟨id: char, letters: char[·]⟩⟩
schema ← std.storage.db.Schema ⟨version: 1, tables: [glyphs], indexes: [], relations: []⟩
value ← ⟨id: '🪐', letters: 'λ'‿'A'‿'🍎'‿'ß'⟩
⎕ Save env ←
    ⟨planned: plan⟩ ↞ ⎕ env.migrate std.storage.db.Plan schema
    ⟨migrated: 1⟩ ↞ ⎕ env.migrate std.storage.db.Migrate ⟨plan: plan, approve: plan.checksum⟩
    ⟨inserted: row⟩ ↞ ⎕ env.database std.storage.db.Insert ⟨table: glyphs, value: value⟩
    row ≢ value : 2
    0
⎕ Load env ←
    ⟨found: row⟩ ↞ ⎕ env.database std.storage.db.Find ⟨table: glyphs, key: '🪐'⟩
    row ≢ value : 2
    0
⎕ Main env ⇐
    env.argv[0] ≡ "save" : ⎕ Save env
    ⎕ Load env
`)
	root := t.TempDir()
	older := *characterBaseline
	if older == "" {
		older = tool(t)
	}
	for j, compilers := range [][2]string{{older, tool(t)}, {tool(t), older}} {
		db := filepath.Join(root, fmt.Sprintf("data-%d.hapdb", j))
		for k, compiler := range compilers {
			path := filepath.Join(root, fmt.Sprintf("check-%d-%d.exe", j, k))
			args := []string{"build", app, "-o", path, "--grant", "database=" + db, "--grant", "migrate=" + db, "--grant", "argv"}
			if k == 1 && compiler == tool(t) {
				args = append(args, "--no-opt")
			}
			execute(t, false, compiler, args...)
			execute(t, false, path, []string{"save", "load"}[k])
		}
	}
}
