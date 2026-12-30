package app

import (
	"encoding/hex"
	"encoding/json"
	"flag"
	"fmt"
	"math/rand"
	"path/filepath"
	"slices"
	"strings"
	"testing"
	"unicode/utf8"
)

var csvBaseline = flag.String("csv-baseline", "", "optional previously installed compiler for CSV comparison")

// The application exposes only public results. A feed that succeeds with
// zero rows still carries a matrix width, whereas an error without a
// complete prefix has no rows field.
const csvRunner = `
Rows rows ← ⟨width: (⍴ rows)[1], items: (, rows)⟩
absent ← ⟨width: ¯1, items: 0 ↑ [""]⟩
Answer ⟨rows: r⟩ ← ⟨data: Rows r, reason: "", position: 0⟩
Answer ⟨malformed: p⟩ ← ⟨data: absent, reason: "malformed", position: p⟩
Answer ⟨malformed: p, rows: r⟩ ← ⟨data: Rows r, reason: "malformed", position: p⟩
Answer ⟨limit: l⟩ ← ⟨data: absent, reason: l.name, position: l.position⟩
Answer ⟨limit: l, rows: r⟩ ← ⟨data: Rows r, reason: l.name, position: l.position⟩
⎕ Report value ←
    ⟨decoded: word⟩ ↞ std.text.FromUtf8 std.formats.json.Encode Answer value
    ⎕ std.io.console.Print word

⎕ remaining Continue ⟨state: state, rows: rows⟩ ←
    done ← ⎕ Report ⟨rows: rows⟩
    0 = ≢ remaining : ⎕ Report std.formats.csv.Finish state
    ⟨bytes: data⟩ ↞ std.bytes.Unhex remaining[0]
    ⎕ (1 ↓ remaining) Continue state std.formats.csv.Feed data
⎕ _ Continue ⟨malformed: p⟩ ← ⎕ Report ⟨malformed: p⟩
⎕ _ Continue ⟨malformed: p, rows: r⟩ ← ⎕ Report ⟨malformed: p, rows: r⟩
⎕ _ Continue ⟨limit: l⟩ ← ⎕ Report ⟨limit: l⟩
⎕ _ Continue ⟨limit: l, rows: r⟩ ← ⎕ Report ⟨limit: l, rows: r⟩

Number s ← (ℤ std.math.number.Parse s).number
⎕ Exercise line ←
    codes ← "," std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex codes[5]
    limits ← ⟨bytes: Number codes[0], record: Number codes[1], field: Number codes[2],
        rows: Number codes[3], columns: Number codes[4]⟩
    ⟨bytes: complete⟩ ↞ std.bytes.Unhex "" std.text.Join 5 ↓ codes
    parsed ← ⎕ Report std.formats.csv.Parse complete
    state ← std.formats.csv.Start ⟨dialect: "csv", limits: limits⟩
    ⎕ (6 ↓ codes) Continue state std.formats.csv.Feed data
⎕ Read lines ←
    ⟨item: line⟩ ↞ ⎕ lines std.task.stream.Next ⟨⟩
    result ← ⎕ Exercise line.text
    ⎕ Read lines
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "cases", run: Read⟩
    ⟨end: ⟨⟩⟩ ≡ reply : 0
    failed ← ⎕ std.io.console.Print reply
    1
`

type csvLimits struct {
	bytes, record, field, rows, columns int
}

var generous = csvLimits{1000000, 1000000, 1000000, 1000000, 1000000}

type csvRows struct {
	Width int
	Items []string
}
type csvAnswer struct {
	Data     csvRows
	Reason   string
	Position int
}

// Deliberately use a scalar cursor independent of the array algorithm.
// Keep completed values and the submission that produced each answer.
type csvCursor struct {
	limits                   csvLimits
	pos, start, width, total int
	quote, closing, cr       bool
	column                   []byte
	current                  []string
	pending                  []byte
	need                     int
}

func (c *csvCursor) read(data []byte, finish bool) csvAnswer {
	fields := []string{}
	reply := func(reason string, at int) csvAnswer {
		width := c.width
		if reason != "" && len(fields) == 0 {
			width = -1
		}
		return csvAnswer{csvRows{width, fields}, reason, at}
	}
	end := func(row bool, at int) string {
		if row && c.total == c.limits.rows {
			return "rows"
		}
		if len(c.current) == c.limits.columns {
			return "columns"
		}
		c.current = append(c.current, string(c.column))
		c.column = nil
		c.closing = false
		if !row {
			if c.width > 0 && len(c.current) >= c.width {
				return "malformed"
			}
			return ""
		}
		if c.width == 0 {
			c.width = len(c.current)
		}
		if c.width != len(c.current) {
			return "malformed"
		}
		fields = append(fields, c.current...)
		c.current = nil
		c.total++
		c.start = at + 1
		return ""
	}
	for _, b := range data {
		p := c.pos
		if p == c.limits.bytes {
			return reply("bytes", p)
		}
		if p-c.start == c.limits.record {
			return reply("record", p)
		}
		c.pos++
		if c.cr {
			if b != '\n' {
				return reply("malformed", p-1)
			}
			c.cr = false
			if reason := end(true, p); reason != "" {
				if reason == "malformed" {
					return reply(reason, p-1)
				}
				return reply(reason, p)
			}
			continue
		}
		if c.need > 0 {
			lead := p - len(c.pending)
			if !utf8.RuneStart(b) {
				c.pending = append(c.pending, b)
				c.need--
				if c.need == 0 {
					if !utf8.Valid(c.pending) {
						return reply("malformed", lead)
					}
					c.pending = nil
				}
			} else {
				return reply("malformed", lead)
			}
		} else if b >= 128 {
			switch {
			case b < 0xc2 || b >= 0xf5:
				return reply("malformed", p)
			case b < 0xe0:
				c.need = 1
			case b < 0xf0:
				c.need = 2
			default:
				c.need = 3
			}
			c.pending = []byte{b}
		}
		if c.quote {
			if b == '"' {
				c.quote, c.closing = false, true
				continue
			}
		} else if b == '"' {
			if len(c.column) > 0 && !c.closing {
				return reply("malformed", p)
			}
			c.quote = true
			if !c.closing {
				continue
			}
			c.closing = false
		} else if b == ',' || b == '\n' {
			if reason := end(b == '\n', p); reason != "" {
				return reply(reason, p)
			}
			continue
		} else if b == '\r' {
			c.cr = true
			continue
		} else if c.closing {
			return reply("malformed", p)
		}
		if len(c.column) == c.limits.field {
			return reply("field", p)
		}
		c.column = append(c.column, b)
	}
	if finish {
		if len(c.pending) > 0 {
			return reply("malformed", c.pos-len(c.pending))
		}
		if c.cr {
			return reply("malformed", c.pos-1)
		}
		if c.quote {
			return reply("malformed", c.pos)
		}
		if c.pos != c.start {
			if reason := end(true, c.pos); reason != "" {
				return reply(reason, c.pos)
			}
		}
	}
	return reply("", 0)
}

type csvObservation struct {
	answer csvAnswer
	line   int
	part   int
}
type csvInputs struct {
	text  strings.Builder
	want  []csvObservation
	lines int
}

func (s *csvInputs) add(l csvLimits, parts ...string) {
	s.lines++
	fmt.Fprintf(&s.text, "%d,%d,%d,%d,%d", l.bytes, l.record, l.field, l.rows, l.columns)
	for _, part := range parts {
		fmt.Fprintf(&s.text, ",%s", hex.EncodeToString([]byte(part)))
	}
	s.text.WriteByte('\n')
	all := csvCursor{limits: generous}
	whole := all.read([]byte(strings.Join(parts, "")), true)
	if whole.Reason != "" {
		whole.Data = csvRows{Width: -1}
	}
	s.want = append(s.want, csvObservation{whole, s.lines, -1})
	c := csvCursor{limits: l}
	for i, part := range parts {
		got := c.read([]byte(part), false)
		s.want = append(s.want, csvObservation{got, s.lines, i})
		if got.Reason != "" {
			return
		}
	}
	s.want = append(s.want, csvObservation{c.read(nil, true), s.lines, len(parts)})
}
func (s *csvInputs) generate() {
	for _, data := range []string{"", "x,", ",", ",\n", "a\r\n", "é,λ\r\nβ,😀", "\"a\nb\",\"z\"\"q\"", "a,b\r\nc\r\n", "a,b\nc", "row\nbad\"", "x\ry", "a\r", "\"x\"junk", "\"bad", "a\n,\n", "a\nb\nc\n", "\ufeffname,\x00\r\n", "a,\xe2", "a,\xf0\x90\x80", "a,\xc0\x80", "a,\xed\xa0\x80", "a,\xe0\x81\x80", "a,\xf4\x90\x80\x80", "a,\xf5\x90\x80\x80", "\"a\",\xe1\n", "\"\"\"\"\r\n"} {
		for j := 0; j <= len(data); j++ {
			s.add(generous, data[:j], data[j:])
		}
	}
	for j := 0; j <= 15; j++ {
		for which := 0; which < 5; which++ {
			l := generous
			*([]*int{&l.bytes, &l.record, &l.field, &l.rows, &l.columns}[which]) = j
			s.add(l, "x,\"a", "\"\"b\r", "\nβ\"\r", "\n", "y,z")
			s.add(l, "a,b\nc,d\nx,\"z\"\n")
		}
	}
	rng := rand.New(rand.NewSource(38795))
	for j := 0; j < 320; j++ {
		l := generous
		if j%2 == 0 {
			l = csvLimits{rng.Intn(33), rng.Intn(28), rng.Intn(12), rng.Intn(5), rng.Intn(6)}
		}
		var bytes strings.Builder
		alphabet := []string{"a", "b", "a", "b", "c", "x", "0", "\x00", "\t", "λ", "😀", ",", ",", "\r\n", "\n", "\"", "\""}
		if j%3 == 0 {
			alphabet = append(alphabet, "\r", "\xf0", "\xa0", "\xed", "\x80", "\xf4")
		}
		n := rng.Intn(28)
		for k := 0; k < n; k++ {
			bytes.WriteString(alphabet[rng.Intn(len(alphabet))])
		}
		data := bytes.String()
		a := rng.Intn(len(data) + 1)
		b := a + rng.Intn(len(data)-a+1)
		s.add(l, data[:a], data[a:b], data[b:])
	}
}

func testCSVPositions(t *testing.T) {
	src := source(t, `
start ← std.formats.csv.Start ⟨positions: true⟩
p ← start std.formats.csv.Feed b"\"é,\",\"h"
q ← p.state std.formats.csv.Feed b"i\"\r\nβ,y\nz,x"
r ← p.state std.formats.csv.Feed b"ello\"\nx,y\nbad\""
s ← std.formats.csv.Finish q.state
⎕ std.io.console.Print p.positions
⎕ std.io.console.Print q.positions
⎕ std.io.console.Print s.positions
⎕ std.io.console.Print r.positions
⎕ std.io.console.Print r.malformed
⎕ std.io.console.Print q.rows ≡ ["é,"‿"hi" ⋄ "β"‿"y"]
⎕ std.io.console.Print r.rows ≡ ["é,"‿"hello" ⋄ "x"‿"y"]
⎕ std.io.console.Print s.rows ≡ 1‿2 ⍴ "z"‿"x"
⎕ std.io.console.Print (std.formats.csv.Finish p.state).malformed
⎕ std.io.console.Print (std.formats.csv.Finish start).positions
⎕ std.io.console.Print (∷ p.state) ≡ ∷ start
⎕ std.io.console.Print start
`)
	p := `"é,","h`
	q := p + "i\"\r\n"
	r := p + "ello\"\n"
	qm, rm := q+"β,y\n", r+"x,y\n"
	expected := []string{"[]", fmt.Sprintf("[0 %d]", len(q)), fmt.Sprintf("[%d]", len(qm)), fmt.Sprintf("[0 %d]", len(r)),
		fmt.Sprint(len(rm) + 3), "true", "true", "true", fmt.Sprint(len(p)), "[]", "true", "resource"}
	plan := run(t, "explain", src, "--ir")
	requireText(t, plan, "hp_step_reduce", "ordered scan with Mark", "hp_segment_length", "hp_filtered_text", "hp_seal_box", "hp_seal_open")
	excludeText(t, plan, "hp_std_csv_")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", src}, opts...)...), expected)
	}
	for _, expr := range []string{"(std.formats.csv.Start ⟨⟩).current", "std.formats.csv.Finish ⟨current: 7⟩", `(⟨mode: 0u8⟩) std.formats.csv.Feed b"x"`} {
		msg := reject(t, "run", source(t, "x ← "+expr))
		if !strings.Contains(msg, "seal") && !strings.Contains(msg, "field") {
			t.Fatalf("bad state %s: %s", expr, msg)
		}
	}
}

func testCSVReader(t *testing.T) {
	src := source(t, `
csv ← std.data.pipeline.Csv ⟨columns: "k"‿"v", batch: 2, limits: ⟨record: 20⟩⟩
⎕ Consume batch ←
    batch.position = 0 : ⟨commit: batch.rows.k⟩
    batch.rows.v ≡ "c"‿"d" : ⟨commit: true⟩
    ⟨bad: batch.rows⟩
⎕ Copy input ← ⎕ std.data.pipeline.Run ⟨source: input, stages: [csv], limit: 1, bytes: 4096, consume: Consume⟩
⎕ Read bytes ←
    events ← (⊂ ⟨item: bytes⟩)‿(⊂ ⟨end: ⟨⟩⟩)
    ⟨observed: read⟩ ↞ ⎕ std.dev.test.WithSource ⟨events: events, run: Copy⟩
    read.reply
⎕ Main _ ⇐
    valid ← ⎕ Read b"1,a\n2,b\n3,c\n4,d\n"
    a ← ⎕ std.io.console.Print valid
    bad ← ⎕ Read b"1,a\n2,b\n3,c\n4,d\n5,z\"\n"
    b ← ⎕ std.io.console.Print bad
    partial ← ⎕ Read b"1,a\n2,b\n3,c\n4\r\n"
    c ← ⎕ std.io.console.Print partial
    0
`)
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", src}, opts...)...), []string{
			"⟨complete: ⟨bytes: 16, committed: 4, read: 4⟩⟩",
			"⟨interrupted: ⟨bytes: 21, committed: 4, detail: ⟨malformed: 19⟩, position: 4, read: 4, reason: malformed⟩⟩",
			"⟨interrupted: ⟨bytes: 15, committed: 2, detail: ⟨malformed: 13⟩, position: 3, read: 3, reason: malformed⟩⟩",
		})
	}
}

func TestCSV(t *testing.T) {
	t.Run("positions", testCSVPositions)
	t.Run("pipeline", testCSVReader)
	t.Run("lowering", func(t *testing.T) {
		src := source(t, `⎕ std.io.console.Print std.formats.csv.Parse b"a,b,c\n"
`)
		plan := run(t, "explain", src, "--ir")
		requireText(t, plan, "hp_step_reduce ", "hp_filtered_widths ", "hp_filtered_text ", "hp_utf8_guard ", "hp_block_shape ")
		excludeText(t, plan, "hp_std_csv_")
	})
	var inputs csvInputs
	inputs.generate()
	dir := t.TempDir()
	data := inputs.text.String()
	save(t, filepath.Join(dir, "cases"), data)
	src := source(t, csvRunner)
	args := []string{"run", src, "--grant", "files=read:" + dir}
	verify := func(t *testing.T, exe string, flags ...string) {
		t.Helper()
		output := execute(t, false, exe, append(args, flags...)...)
		lines := strings.Split(strings.TrimSuffix(output, "\n"), "\n")
		if len(lines) != len(inputs.want) {
			t.Fatalf("got %d replies for %d files, want %d\n%.350s", len(lines), inputs.lines, len(inputs.want), output)
		}
		for j, s := range lines {
			var got csvAnswer
			if err := json.Unmarshal([]byte(s), &got); err != nil {
				t.Fatalf("%v decoding %q", err, s)
			}
			at := inputs.want[j]
			want := at.answer
			if got.Reason != want.Reason || got.Position != want.Position || got.Data.Width != want.Data.Width || !slices.Equal(got.Data.Items, want.Data.Items) {
				t.Fatalf("case %d, chunk %d: %s\ngot %#v\nwant %#v", at.line, at.part, strings.Split(data, "\n")[at.line-1], got, want)
			}
		}
		t.Logf("%d replies from %d files", len(lines), inputs.lines)
	}
	if *csvBaseline != "" {
		t.Run("previous", func(t *testing.T) { verify(t, *csvBaseline) })
	}
	t.Run("native", func(t *testing.T) { verify(t, tool(t)) })
	t.Run("reference", func(t *testing.T) { verify(t, tool(t), "--no-opt") })
}
