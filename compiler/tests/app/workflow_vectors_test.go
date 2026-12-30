package app

import (
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math/rand"
	"net/url"
	"strings"
	"testing"
	"time"
)

// Each file of cases runs through two independently compiled applications.
// The expected values come from direct enumeration or the Go standard library.
func TestWorkflowVectors(t *testing.T) {
	t.Run("wire", testWorkflowWire)
	t.Run("text-pairs", testTextPairs)
	t.Run("scalar-pairs", testScalarPairs)
	t.Run("dates", testWorkflowDates)
	t.Run("series", testWorkflowSeries)
	t.Run("array-laws", testArrayLaws)
	t.Run("statistics", testWorkflowStatistics)
	t.Run("joins", testWorkflowJoins)
	t.Run("data-windows", testDataWindows)
	t.Run("data-uuid", testDataUUID)
	t.Run("data-pages", testDataPages)
	t.Run("data-receipts", testDataReceipts)
	t.Run("projection", testWorkflowProjection)
	t.Run("contracts", testWorkflowContracts)
	t.Run("files", testWorkflowFiles)
	t.Run("framing", testFrameBoundaries)
	t.Run("delimiters", testMultiByteFrames)
	t.Run("delimiter-errors", testDelimiterErrors)
	t.Run("documents", testDocumentCursors)
	t.Run("integers", testFixedJSON)
	t.Run("csv", testTypedCSV)
	t.Run("csv-batches", testCSVBatches)
	t.Run("xml", testXMLDocuments)
	t.Run("xml-writers", testXMLWriters)
	t.Run("xml-contracts", testXMLContracts)
	t.Run("yaml", testYAMLDocuments)
}

// Compare two-column inputs with explicit assignments. Equal names can
// be separated by other fields and an empty value is still an assignment.
func testTextPairs(t *testing.T) {
	const runner = `schema ← ⟨key: text, tag: text[·], note: text[·]⟩
fixed ← ⟨key: text, tag: text[row:2], note: text[·]⟩
Plain pair ← ⟨name: pair.name, value: pair.value⟩
Evaluate line ←
    inputs ← (std.uri.ParseQuery line).pairs
    pairs ← Plain¨ inputs
    a ← schema std.web.form.Bind pairs
    b ← fixed std.web.form.Bind pairs
    a ≢ schema std.web.form.Bind inputs : "mismatch"
    b ≢ fixed std.web.form.Bind inputs : "axis"
    ¬ ("valid" ⍙ a).exists : "error"
    (std.text.FromUtf8 std.formats.json.Encode a.valid).decoded
`
	inputs := []string{"key=", "tag=x&key=x&tag=y", "key=%CE%BB&note=a&tag=", "tag=secret", "extra=secret&key=x", "key=x&key=y"}
	expected := []string{
		`{"key":"","note":[],"tag":[]}`,
		`{"key":"x","note":[],"tag":["x","y"]}`,
		`{"key":"λ","note":["a"],"tag":[""]}`,
		"error", "error", "error",
	}
	for n := 0; n <= 65; n++ {
		fields := []string{"key=k"}
		tags, notes := []string{}, []string{}
		for i := 0; i < n; i++ {
			value := fmt.Sprint(i)
			if i%3 == 0 {
				fields = append(fields, "note="+value)
				notes = append(notes, value)
			} else {
				fields = append(fields, "tag="+value)
				tags = append(tags, value)
			}
		}
		wire, err := json.Marshal(map[string]any{"key": "k", "note": notes, "tag": tags})
		if err != nil {
			t.Fatal(err)
		}
		inputs = append(inputs, strings.Join(fields, "&"))
		expected = append(expected, string(wire))
	}
	jsonLines(t, runner, inputs, expected)
}

func testScalarPairs(t *testing.T) {
	const runner = `schema ← ⟨count: ℤ, label: text, ok: flag, tag: text[·]⟩
Plain pair ← ⟨name: pair.name, value: pair.value⟩
Evaluate line ←
    inputs ← (std.uri.ParseQuery line).pairs
    value ← schema std.web.form.Bind Plain¨ inputs
    value ≢ schema std.web.form.Bind inputs : "different"
    ¬ ("valid" ⍙ value).exists : "error"
    (std.text.FromUtf8 std.formats.json.Encode value.valid).decoded
`
	inputs := []string{"count=7&label=&ok=true&ok=false", "label=a&ok=true", "count=1&ok=true&label=b&extra=x"}
	expected := []string{"error", "error", "error"}
	for _, sample := range []struct {
		word  string
		valid bool
	}{
		{"0", true}, {"-2", true}, {"1152921504606846976", true}, {"1872988398290086543212847890324578923456789390", true},
		{"7.0", false}, {"1e2", false}, {"+2", false}, {"", false}, {"--8", false}, {"０", false},
	} {
		for _, ok := range []string{"false", "true", "", "1", "False"} {
			inputs = append(inputs, "tag=a&ok="+ok+"&label=%CE%BB&count="+url.QueryEscape(sample.word)+"&tag=b")
			want := "error"
			if sample.valid && (ok == "false" || ok == "true") {
				want = fmt.Sprintf(`{"count":%s,"label":"λ","ok":%s,"tag":["a","b"]}`, sample.word, ok)
			}
			expected = append(expected, want)
		}
	}
	jsonLines(t, runner, inputs, expected)
}

func testWorkflowWire(t *testing.T) {
	const runner = `"b" Check bytes ←
    code ← std.bytes.Base64Url bytes
    code , "|" , std.bytes.Hex (std.bytes.Unbase64Url code).bytes
"q" Check bytes ← std.uri.FormatQuery (std.uri.ParseQuery (std.text.FromUtf8 bytes).decoded).pairs
"f" Check bytes ← std.uri.FormatForm (std.uri.ParseForm (std.text.FromUtf8 bytes).decoded).pairs
Evaluate line ←
    parts ← "|" std.text.Split line
    parts[0] Check (std.bytes.Unhex parts[1]).bytes
`
	var m jsonMessages
	for n := 0; n <= 128; n++ {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(n + 67*i)
		}
		m.add("b", string(data), base64.RawURLEncoding.EncodeToString(data)+"|"+hex.EncodeToString(data))
	}
	queryEscape := func(x string) string { return strings.ReplaceAll(url.QueryEscape(x), "+", "%20") }
	formEscape := func(x string) string { return strings.NewReplacer("%2A", "*", "~", "%7E").Replace(url.QueryEscape(x)) }
	for _, key := range []string{"q", "", "x+y", "a%b", "👩‍🔬"} {
		for _, value := range []string{"", " ", "+", "a=1&b=2", "*/~", "λ✅", "%2526", "\x00", "\n", "?:@,#"} {
			pair := func(escape func(string) string) string { return escape(key) + "=" + escape(value) }
			// Query escapes are also valid form input. The encoders differ on spaces, * and ~.
			raw := pair(queryEscape)
			m.add("q", raw+"&flag&"+raw, raw+"&flag&"+raw)
			m.add("f", raw+"&flag&"+raw, pair(formEscape)+"&flag=&"+pair(formEscape))
		}
	}
	checkLineApplication(t, runner, m.inputs, m.expected)
	t.Logf("%d encodings", len(m.inputs))
}

func testWorkflowDates(t *testing.T) {
	const runner = `DateText d ← (std.calendar.FormatDate d).formatted
Evaluate line ←
    fields ← "/" std.text.Split line
    d ← (std.calendar.ParseDate fields[0]).parsed
    by ← (ℤ std.math.number.Parse fields[1]).number
    days ← (d std.calendar.AddDays by).date
    months ← (d std.calendar.AddMonths by).date
    weekday ← std.text.Show (std.calendar.Weekday d).weekday
    length ← std.text.Show (std.calendar.MonthLength d).days
    span ← std.text.Show (d std.calendar.DaysBetween months).days
    "/" std.text.Join (DateText days)‿(DateText months)‿weekday‿length‿span
`
	var inputs, expected []string
	for _, year := range []int{4, 99, 100, 399, 400, 1582, 1600, 1899, 1900, 1969, 1970, 1999, 2000, 2024, 2100, 2400, 9997} {
		for month := time.January; month <= time.December; month++ {
			d := time.Date(year, month+1, 0, 0, 0, 0, 0, time.UTC)
			for _, shift := range []int{-13, -1, 1, 13} {
				days := d.AddDate(0, 0, shift)
				first := time.Date(year, month+time.Month(shift), 1, 0, 0, 0, 0, time.UTC)
				last := first.AddDate(0, 1, -1)
				months := first.AddDate(0, 0, min(d.Day(), last.Day())-1)
				weekday := (int(d.Weekday())+6)%7 + 1
				inputs = append(inputs, fmt.Sprintf("%s/%d", d.Format(time.DateOnly), shift))
				expected = append(expected, fmt.Sprintf("%s/%s/%d/%d/%d", days.Format(time.DateOnly), months.Format(time.DateOnly), weekday, d.Day(), (months.Unix()-d.Unix())/86400))
			}
		}
	}
	checkLineApplication(t, runner, inputs, expected)
	t.Logf("%d month ends", len(inputs))
}

func workflowJSON(t *testing.T, x any) string {
	t.Helper()
	raw, err := json.Marshal(x)
	if err != nil {
		t.Fatal(err)
	}
	return string(raw)
}

func testWorkflowSeries(t *testing.T) {
	const runner = `sample ← ⟨items: ℤ[sample:n], starts: flag[sample:n], width: ℤ⟩
Evaluate line ←
    ⟨decoded: data⟩ ↞ sample std.formats.json.Decode std.text.Utf8 line
    rolling ← data.width std.array.RollingSum data.items
    segmented ← data.starts std.array.SegmentedSum data.items
    (std.text.FromUtf8 std.formats.json.Encode ⟨rolling: rolling, segmented: segmented⟩).decoded
`
	var inputs, expected []string
	rng := rand.New(rand.NewSource(7519))
	for _, n := range []int{0, 1, 2, 3, 7, 8, 17, 31, 64, 127, 256} {
		for _, width := range []int{1, 2, 3, 8, max(1, n), n + 1} {
			items, heads := make([]int, n), make([]bool, n)
			for i := range items {
				items[i] = rng.Intn(2001) - 1000
				heads[i] = rng.Intn(5) == 0
			}
			rolling, segmented := []int{}, []int{}
			for i := range items {
				if i+1 >= width {
					sum := 0
					for _, v := range items[i+1-width : i+1] {
						sum += v
					}
					rolling = append(rolling, sum)
				}
				sum := items[i]
				if i > 0 && !heads[i] {
					sum += segmented[i-1]
				}
				segmented = append(segmented, sum)
			}
			inputs = append(inputs, workflowJSON(t, map[string]any{"items": items, "starts": heads, "width": width}))
			expected = append(expected, workflowJSON(t, map[string]any{"rolling": rolling, "segmented": segmented}))
		}
	}
	checkLineApplication(t, runner, inputs, expected)
	t.Logf("%d rolling and segmented series", len(inputs))
}

func testWorkflowJoins(t *testing.T) {
	const runner = `entry ← ⟨id: ℤ, pos: ℤ⟩
query ← ⟨a: entry[sale:·], b: entry[target:·]⟩
Evaluate line ←
    ⟨decoded: data⟩ ↞ query std.formats.json.Decode std.text.Utf8 line
    plan ← ⟨rows: data.a, key: _.id, lookup: data.b, by: _.id, limit: 8192⟩
    parts ← std.data.table.PartitionJoin plan
    ⟨joined: pairs⟩ ↞ std.data.table.InnerJoin plan
    groups ← std.data.table.GroupJoin plan
    ⟨joined: full⟩ ↞ std.data.table.FullJoin plan
    Count row ← ≢ row.right
    counts ← Count¨ groups
    output ← ⟨counts: counts, fullLeft: full.left.valid, fullRight: full.right.valid, left: pairs.left.pos, matched: parts.matched.pos,
        right: pairs.right.pos, unmatched: parts.unmatched.pos⟩
    (std.text.FromUtf8 std.formats.json.Encode output).decoded
`
	rng := rand.New(rand.NewSource(715))
	type row struct {
		ID  int `json:"id"`
		Pos int `json:"pos"`
	}
	rows := func(n int) []row {
		out := make([]row, n)
		for i := range out {
			out[i] = row{rng.Intn(7), i}
		}
		return out
	}
	var inputs, expected []string
	for _, a := range []int{0, 1, 2, 3, 8, 25, 48} {
		for _, b := range []int{0, 1, 4, 12, 23} {
			left, right := rows(a), rows(b)
			inputs = append(inputs, workflowJSON(t, map[string]any{"a": left, "b": right}))
			counts, x, y, matched, unmatched := make([]int, a), []int{}, []int{}, []int{}, []int{}
			fullLeft, fullRight, used := []bool{}, []bool{}, make([]bool, b)
			for i, u := range left {
				for j, v := range right {
					if u.ID == v.ID {
						counts[i]++
						used[j] = true
						fullLeft, fullRight = append(fullLeft, true), append(fullRight, true)
						x = append(x, i)
						y = append(y, j)
					}
				}
				if counts[i] > 0 {
					matched = append(matched, i)
				} else {
					unmatched = append(unmatched, i)
					fullLeft, fullRight = append(fullLeft, true), append(fullRight, false)
				}
			}
			for _, hit := range used {
				if !hit {
					fullLeft, fullRight = append(fullLeft, false), append(fullRight, true)
				}
			}
			expected = append(expected, workflowJSON(t, map[string]any{"counts": counts, "fullLeft": fullLeft, "fullRight": fullRight, "left": x, "matched": matched, "right": y, "unmatched": unmatched}))
		}
	}
	checkLineApplication(t, runner, inputs, expected)
	t.Logf("%d table pairs", len(inputs))
}

func testWorkflowProjection(t *testing.T) {
	const runner = `target ← ⟨id: ℤ⟩
limits ← ⟨bytes: 65536, depth: 128, items: 4096, digits: 256⟩
Render ⟨decoded: data⟩ ← std.text.Show data.id
Render ⟨malformed: _⟩ ← "!"
Render ⟨limit: name⟩ ← name
Evaluate line ←
    parts ← "|" std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex parts[1]
    Render target std.formats.json.ProjectWithin ⟨bytes: data, limits: limits⟩
`
	var m jsonMessages
	for _, n := range []int{0, 1, 2, 3, 5, 8, 15, 16, 63, 64, 127, 256} {
		ignored := map[string]any{}
		for i := 0; i < n; i++ {
			ignored[fmt.Sprintf("field %d", i)] = []any{true, nil, -1.25, []any{"λ /\\\"", "😀"}}
		}
		m.add("ok", workflowJSON(t, map[string]any{"a": ignored, "id": n, "z": false}), fmt.Sprint(n))
	}
	complete := `{"a":[true,null,{"a":"escaped \" and \\ snow \u2744","b":-2.1e+9}],"id":13,"z":[1,2,3]}`
	for i := 0; i < len(complete); i++ {
		m.invalid("incomplete", complete[:i])
	}
	m.add("complete", complete, "13")
	for _, nested := range []int{30, 64, 125, 126, 127} {
		want := "7"
		if nested == 127 {
			want = "depth"
		}
		m.add("nested", `{"id":7,"z":`+strings.Repeat("[", nested)+"null"+strings.Repeat("]", nested)+"}", want)
	}
	m.invalid("bad", `{"id":1,"z":[1,,2]}`, `{"id":1,"a":1,"z":2,"\u0061":0}`,
		`{"z":{"q":{},"q":[]},"id":1}`, "{\"id\":1,\"z\":\"\xff\"}")
	jsonLines(t, runner, m.inputs, m.expected)
}

// Select each failure after launch to exercise checked applications. A
// compile error or a fault of the wrong kind must fail this test.
func testWorkflowContracts(t *testing.T) {
	const runner = `Changed _ ← "different"
Number _ ← 1
Bad "width" ← 0 std.array.RollingSum 1‿2
Bad "series-rank" ← 1 std.array.RollingSum [1‿2 ⋄ 3‿4]
Bad "inexact" ← 1 std.array.RollingSum 1f64‿2f64
Bad "segment-size" ← [true] std.array.SegmentedSum 1‿2
Bad "mask-shape" ← std.array.mask.WithMask ⟨items: (1‿2 ⍴ 3‿4), valid: true‿false⟩
Bad "mask-axis" ← std.array.mask.WithMask ⟨items: (1‿2)@[key], valid: (true‿false)@[id]⟩
Bad "mask-short" ← ⟨items: [1], valid: true‿true⟩ std.array.mask.Coalesce 0
Bad "mask-extra" ← ⟨items: 1‿2, valid: true‿false⟩ std.array.mask.Coalesce 0
Bad "scalar-fragment" ← std.array.Concat [⊂ 3]
Bad "trailing-shape" ← std.array.Concat (⊂ (1‿2 ⍴ 1‿2))‿(⊂ (1‿1 ⍴ [4]))
Bad "empty-fragment" ← std.array.Concat (⊂ b"")‿(⊂ [1])
Bad "replacement" ← ⟨items: [1], valid: [true]⟩ std.array.mask.Coalesce [2]
Bad "replacement-form" ← ⟨items: [1], valid: [true]⟩ std.array.mask.Coalesce "n/a"
Bad "near-rank" ← std.array.Neighborhoods ⟨items: (1‿1 ⍴ [4]), radius: 0, mode: "clamp"⟩
Bad "flags" ← (true‿false)@[time] std.array.SegmentedSum (1‿2)@[price]
Bad "radius" ← std.array.Neighborhoods ⟨items: [], radius: ¯1, mode: "wrap"⟩
Bad "mode" ← std.array.Neighborhoods ⟨items: [], radius: 1, mode: "fill"⟩
Bad "weights" ← std.math.stats.WeightedMean ⟨items: 1‿2, weights: [1]⟩
Bad "paired" ← std.math.stats.FitLine ⟨x: (1‿2)@[day], y: (3‿4)@[hour]⟩
Bad "schema" ← ⟨item: ⟨id: ℤ⟩⟩ std.web.form.Bind []
⎕ Read "scan" ←
    cursor ← (std.task.stream.From [0]) std.task.stream.Scan ⟨initial: 0, step: Changed⟩
    ⎕ cursor std.task.stream.Next ⟨⟩
⎕ Read "predicate" ←
    cursor ← (std.task.stream.From [0]) std.task.stream.TakeWhile ⟨test: Number⟩
    ⎕ cursor std.task.stream.Next ⟨⟩
⎕ Run key ←
    key ∊ "scan"‿"predicate" : ⎕ Read key
    Bad key
⎕ Main _ ⇐
    name ← ⎕ std.io.console.ReadLine ⟨⟩
    _ ← ⎕ Run name
    0
`
	env := installed(t)
	src := env.write(t, runner)
	for _, opts := range bothModes {
		app := env.build(t, src, "contracts"+strings.Join(opts, ""), opts...)
		for _, c := range []struct{ key, why string }{
			{"width", "expected positive window width"},
			{"series-rank", "expected a vector"},
			{"inexact", "expected exact or fixed integer series"},
			{"segment-size", "segment flags must match the input axis"},
			{"mask-shape", "mask shape must match items"},
			{"mask-axis", "mask axes must match items"},
			{"mask-short", "packed item count must match mask"},
			{"mask-extra", "packed item count must match mask"},
			{"scalar-fragment", "Concat expects boxed arrays"},
			{"trailing-shape", "concatenation requires compatible arrays"},
			{"empty-fragment", "concatenation requires compatible arrays"},
			{"replacement", "mask replacement must be scalar"},
			{"replacement-form", "concatenation requires compatible arrays"},
			{"near-rank", "expected a vector"},
			{"flags", "segment flags must match the input axis"},
			{"radius", "negative neighborhood radius"},
			{"mode", "unknown boundary mode"},
			{"weights", "paired samples must have equal lengths"},
			{"paired", "paired samples must have the same axis"},
			{"schema", "Bind requires scalar or vector"},
			{"scan", "expected ℤ, got text"},
			{"predicate", "expected flag, got ℤ"},
		} {
			env.fails(t, app, c.key+"\n", c.why)
		}
	}
}
