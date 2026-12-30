package app

import (
	"bytes"
	"encoding/csv"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math/big"
	"math/rand"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Rebuild a compact document from individual keys and scalar spans. The
// independently serialized object supplies the correct order, escapes and
// values. Punctuation inside strings must not contribute index positions.
func testDocumentCursors(t *testing.T) {
	const runner = `limits ← ⟨depth: 128, items: 4096, bytes: 65536, digits: 256⟩
Render node ←
    kind ← std.formats.json.Kind node
    Object _ ←
        pairs ← (std.formats.json.Entries node).entries
        Field pair ←
            child ← (node std.formats.json.At pair.key).found
            (std.formats.json.Raw child) ≢ std.formats.json.Raw pair.value : ↯ "incorrect field"
            name ← (std.text.FromUtf8 std.formats.json.Encode pair.key).decoded
            name , ":" , Render child
        0 = ≢ pairs : "{}"
        "{" , ("," std.text.Join Field¨ pairs) , "}"
    Array _ ←
        items ← (std.formats.json.Elements node).elements
        Item i ←
            child ← (node std.formats.json.At i).found
            (std.formats.json.Raw child) ≢ std.formats.json.Raw items[i] : ↯ "incorrect item"
            Render child
        0 = ≢ items : "[]"
        "[" , ("," std.text.Join Item¨ ⍳ ≢ items) , "]"
    kind ≡ "object" : Object ⟨⟩
    kind ≡ "array" : Array ⟨⟩
    (std.text.FromUtf8 std.formats.json.Raw node).decoded
⍝ Count a deep chain in tail position so the driver does not consume
⍝ a native stack frame for every bracket of the validated document.
n Depth node ←
    (std.formats.json.Kind node) ≡ "null" : std.text.Show n
    ⟨elements: items⟩ ↞ std.formats.json.Elements node
    1 ≠ ≢ items : ↯ "expected one child per level"
    (n + 1) Depth items[0]
Evaluate line ←
    fields ← "|" std.text.Split line
    bytes ← (std.bytes.Unhex fields[1]).bytes
    result ← std.formats.json.ParseWithin ⟨bytes: bytes, limits: limits⟩
    ¬ ("parsed" ⍙ result).exists : "!"
    fields[0] ≡ "deep" : 0 Depth result.parsed
    Render result.parsed
`
	rng := rand.New(rand.NewSource(42511))
	var sample func(depth int) any
	sample = func(depth int) any {
		if depth > 0 {
			switch rng.Intn(5) {
			case 0, 1:
				obj := map[string]any{}
				n := rng.Intn(4)
				for i := 0; i < n; i++ {
					key := []string{"", "nested", "λ/雪,]\"{"}[i]
					obj[key] = sample(depth - 1)
				}
				return obj
			case 2, 3:
				list := make([]any, rng.Intn(5))
				for i := range list {
					list[i] = sample(depth - 1)
				}
				return list
			}
		}
		atoms := []any{nil, true, false, "snow 🪐", "[]\n}{,\\\"", ":", 42, json.Number("1.23400e+212"), json.Number("-0")}
		return atoms[rng.Intn(len(atoms))]
	}
	var cases jsonMessages
	for n := 0; n < 72; n++ {
		value := sample(1 + n%5)
		body, err := json.MarshalIndent(value, "", "\t")
		if err != nil {
			t.Fatal(err)
		}
		var want bytes.Buffer
		if err := json.Compact(&want, body); err != nil {
			t.Fatal(err)
		}
		cases.add("index", " \t"+string(body)+" \r\n", want.String())
	}
	// Visit every sibling using both positional or named selection and
	// iteration. Include adjacent empty containers at the same depth.
	for _, n := range []int{31, 257} {
		fields := make(map[string]any, n)
		rows := make([]any, n)
		for i := range rows {
			fields[fmt.Sprintf("field %d, λ", i)] = i
			rows[i] = []any{map[string]int{"n": i}, []int{}, map[string]int{}}
		}
		for _, v := range []any{fields, rows} {
			raw := workflowJSON(t, v)
			cases.add("index", raw, raw)
		}
	}
	for _, n := range []int{8, 24, 64, 127} {
		raw := strings.Repeat("[", n) + "null" + strings.Repeat("]", n)
		cases.add("deep", raw, strconv.Itoa(n))
	}
	for _, invalid := range []string{"[1,,2]", `{"x":true,}`, "true false", "[", `[false {"y":1}]`, "0.", "1e+"} {
		if json.Valid([]byte(invalid)) {
			t.Fatal("invalid fixture is legal JSON")
		}
		cases.invalid("bad", invalid)
	}
	ir := jsonLines(t, runner, cases.inputs, cases.expected)
	if n := strings.Count(ir, "hp_index_rule "); n < 2 {
		t.Fatalf("want prepared lookups for containers and object names, got %d", n)
	}
}

func testFixedJSON(t *testing.T) {
	const runner = `Type "i8" ← i8
Type "u8" ← u8
Type "i16" ← i16
Type "u16" ← u16
Type "i32" ← i32
Type "u32" ← u32
Type "i64" ← i64
Type "u64" ← u64
limits ← ⟨bytes: 4096, depth: 2, items: 8, digits: 32⟩
∷cell Decode bytes ←
    request ← ⟨bytes: bytes, limits: limits⟩
    result ← cell[item:·] std.formats.json.DecodeWithin request
    ⟨parsed: root⟩ ↞ std.formats.json.ParseWithin request
    result ≢ cell[item:·] std.formats.json.As root : ↯ "integer paths disagree"
    ("malformed" ⍙ result).exists : "!"
    (std.text.FromUtf8 std.formats.json.Encode result.decoded).decoded
Evaluate line ←
    parts ← "|" std.text.Split line
    (Type parts[0]) Decode (std.bytes.Unhex parts[1]).bytes
`
	var cases jsonMessages
	for _, size := range []int{8, 16, 32, 64} {
		for _, kind := range []string{"u", "i"} {
			one := big.NewInt(1)
			end := new(big.Int).Lsh(one, uint(size))
			low := new(big.Int)
			if kind == "i" {
				end.Rsh(end, 1)
				low.Neg(end)
			}
			high := new(big.Int).Sub(end, one)
			under := new(big.Int).Sub(low, one)
			name := kind + strconv.Itoa(size)
			good := fmt.Sprintf("[%s,0,%s]", low, high)
			cases.add(name, good, good)
			cases.add(name, fmt.Sprintf("[ %s, 0, %s ]", low, high), good)
			cases.invalid(name, "[0,"+end.String()+"]", "["+under.String()+",1]", "[2.5]", "[1e1]")
		}
	}
	jsonLines(t, runner, cases.inputs, cases.expected)
}

func testTypedCSV(t *testing.T) {
	const runner = `entry ← ⟨id: i32, active: flag, day: std.calendar.date, title: text⟩
Report row ←
    word ← std.bytes.Hex std.text.Utf8 row.title
    date ← (std.calendar.FormatDate row.day).formatted
    (std.text.Show row.id) , "/" , (std.text.Show row.active) , "/" , date , "/" , word
Evaluate line ←
    parts ← "|" std.text.Split line
    data ← (std.bytes.Unhex parts[1]).bytes
    ⟨records: rows⟩ ↞ entry std.formats.csv.Decode data
    round ← entry std.formats.csv.Decode std.formats.csv.Encode rows
    round ≢ ⟨records: rows⟩ : ↯ "typed table did not round trip"
    0 = ≢ rows : "empty"
    ";" std.text.Join Report¨ rows
`
	rng := rand.New(rand.NewSource(6439))
	headers := []string{"id", "active", "day", "title"}
	words := []string{"", " leading", " ", "x,y", "\n", "a\r\nb", "\"quoted\"", "⚙🪐λ", "x\x00y"}
	var cases jsonMessages
	for n := 0; n < 48; n++ {
		perm := rng.Perm(len(headers))
		var raw bytes.Buffer
		writer := csv.NewWriter(&raw)
		write := func(row []string) {
			items := make([]string, len(perm))
			for j, k := range perm {
				items[j] = row[k]
			}
			if err := writer.Write(items); err != nil {
				t.Fatal(err)
			}
		}
		write(headers)
		var values []string
		for i := 0; i < n%13; i++ {
			day := time.Date(2024, 2, 20+i, 0, 0, 0, 0, time.UTC).Format(time.DateOnly)
			word := words[rng.Intn(len(words))]
			fields := []string{fmt.Sprint(int32(rng.Uint32())), strconv.FormatBool(i%2 == 0), day, word}
			write(fields)
			values = append(values, strings.Join(fields[:3], "/")+"/"+hex.EncodeToString([]byte(word)))
		}
		writer.Flush()
		if err := writer.Error(); err != nil {
			t.Fatal(err)
		}
		if len(values) == 0 {
			values = []string{"empty"}
		}
		cases.add("csv", raw.String(), strings.Join(values, ";"))
	}
	checkLineApplication(t, runner, cases.inputs, cases.expected)
	t.Logf("%d typed CSV files", len(cases.inputs))
}
