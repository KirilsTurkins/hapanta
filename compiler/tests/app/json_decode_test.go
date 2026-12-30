package app

import (
	"encoding/hex"
	"encoding/json"
	"fmt"
	"math"
	"math/rand"
	"strconv"
	"strings"
	"testing"
	"unicode/utf16"
)

const jsonReadRunner = `
row ← ⟨name: text, units: ℤ[slot:n], prices: ℤ[slot:n]⟩
choice ← ⟨item: ℤ⟩ ∪ ⟨item: text⟩ ∪ ⟨item: text[·]⟩
rowset ← ⟨id: i32, words: text[·]⟩
"s" Parse data ← text std.formats.json.Decode data
"z" Parse data ← ℤ std.formats.json.Decode data
"i" Parse data ← i32 std.formats.json.Decode data
"f" Parse data ← f32 std.formats.json.Decode data
"d" Parse data ← f64 std.formats.json.Decode data
"b" Parse data ← flag std.formats.json.Decode data
"u" Parse data ← unit std.formats.json.Decode data
"r" Parse data ← row std.formats.json.Decode data
"c" Parse data ← choice std.formats.json.Decode data
"xs" Parse data ← ℤ[·] std.formats.json.Decode data
"ints" Parse data ← i32[row:·] std.formats.json.Decode data
"words" Parse data ← text[part:·] std.formats.json.Decode data
"flags" Parse data ← flag[row:·] std.formats.json.Decode data
"pair" Parse data ← i32[2] std.formats.json.Decode data
"m" Parse data ← ℤ[row:·, col:·] std.formats.json.Decode data
"e" Parse data ← ℤ[row:·, col:3] std.formats.json.Decode data
"t" Parse data ← rowset[·] std.formats.json.Decode data
"record" Parse data ← ⟨accepted: flag, info: row, result: choice⟩ std.formats.json.Decode data
"flat" Parse data ← ⟨count: ℤ, message: text, ok: flag⟩ std.formats.json.Decode data
Show ⟨malformed: _⟩ ← "!"
Show ⟨decoded: value⟩ ←
    f32 ≡ ∷ value : std.text.Show u32 ⊥ ⊤ value
    f64 ≡ ∷ value : std.text.Show u64 ⊥ ⊤ value
    (std.text.FromUtf8 std.formats.json.Encode value).decoded
Evaluate line ←
    parts ← "|" std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex parts[1]
    Show parts[0] Parse data
`

type jsonMessages struct {
	inputs, expected []string
}

func (m *jsonMessages) add(tag, data, expected string) {
	m.inputs = append(m.inputs, tag+"|"+hex.EncodeToString([]byte(data)))
	m.expected = append(m.expected, expected)
}

func (m *jsonMessages) invalid(tag string, cases ...string) {
	for _, s := range cases {
		m.add(tag, s, "!")
	}
}

func (m *jsonMessages) verify(t *testing.T, runner string) {
	t.Helper()
	plan := jsonLines(t, runner, m.inputs, m.expected)
	requireText(t, plan, "hp_step_reduce", "hp_form_part", "hp_accepts", "hp_recur")
	excludeText(t, plan, "hp_json_decode", "hp_std_json_DecodeWithin")
}

func testJSONDecodeStrings(t *testing.T) {
	var m jsonMessages
	for _, v := range []string{"", "\n\r\b\f\t", `\/"`, "\x00", "λ", "\u0080\u07ff\u0800\ud7ff\ue000\uffff", "\U00010000🚲\U0010ffff", "e\u0301 é", "<&>", "\u2028\u2029"} {
		literal, err := json.Marshal(v)
		if err != nil {
			t.Fatal(err)
		}
		m.add("s", string(literal), jsonQuoted(v))
		var escaped strings.Builder
		escaped.WriteByte('"')
		for _, unit := range utf16.Encode([]rune(v)) {
			fmt.Fprintf(&escaped, `\u%04X`, unit)
		}
		escaped.WriteByte('"')
		m.add("s", escaped.String(), jsonQuoted(v))
	}
	m.add("s", `"a\/b\\c\"d"`, jsonQuoted("a/b\\c\"d"))
	m.add("s", `"\\uD800"`, jsonQuoted(`\uD800`))
	m.invalid("s", "", " ", "null", "\"", "true", "\"a\"junk", "\\", "\"a\\\"", "\"no closing", "\"\"\"\"",
		`"\u"`, `"\u12"`, `"\uAzzz"`, `"\uD800!"`, `"\uD800\uD800"`, `"\uDC00"`, `"\uD800\u0041"`, `"\x43"`, `"\uDC00\uD800"`)
	for i := 0; i < 256; i++ {
		s := string([]byte{'"', byte(i), '"'})
		if i < 32 || i == '"' || i == '\\' || i >= 128 {
			m.invalid("s", s)
		} else {
			m.add("s", s, s)
		}
		if !strings.ContainsRune(`"\/bfnrt`, rune(i)) {
			m.invalid("s", string([]byte{'"', '\\', byte(i), '"'}))
		}
	}
	for _, bad := range []string{"\xc0\x80", "\xc1\xbf", "\xe0\x80\x80", "\xed\xa0\x80", "\xf0\x80\x80\x80", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80", "\xf0\x9f\x99"} {
		m.invalid("s", "\"prefix"+bad+"\"", "\"ok\""+bad)
	}
	rng := rand.New(rand.NewSource(32875))
	for j := 0; j < 127; j++ {
		var v strings.Builder
		for i := 0; i < j; i++ {
			switch rng.Intn(4) {
			case 0:
				v.WriteRune(rune(rng.Intn(32)))
			case 1:
				v.WriteRune(rune(0x10000 + rng.Intn(0x100000)))
			case 2:
				v.WriteRune(rune(256 + rng.Intn(0xd000)))
			case 3:
				v.WriteString("\"\\")
			}
		}
		wire, err := json.Marshal(v.String())
		if err != nil {
			t.Fatal(err)
		}
		m.add("s", string(wire), jsonQuoted(v.String()))
	}
	m.verify(t, jsonReadRunner)
}

func testJSONFlatRecord(t *testing.T) {
	var m jsonMessages
	for _, v := range []string{"", "yes", "é🪴", "a,b:c{d}[]", `slash\quote"`, "\r\n\x01", strings.Repeat("x", 16384)} {
		for i, number := range []string{"0", "-1", "9999999999", "-9999999999", "10000000000", strings.Repeat("9", 45)} {
			plain := fmt.Sprintf(`{"count":%s,"message":%s,"ok":%t}`, number, jsonQuoted(v), i%2 == 0)
			m.add("flat", plain, plain)
			variant := fmt.Sprintf(` { "message": %s, "ok" :%t, "count": %s } `, jsonQuoted(v), i%2 == 0, number)
			m.add("flat", variant, plain)
		}
	}
	const good = `{"count":0,"message":"ok","ok":true}`
	m.add("flat", strings.Replace(good, ":0", ":-0", 1), good)
	m.add("flat", strings.Replace(good, "message", `m\u0065ssage`, 1), good)
	m.invalid("flat", good+","+good, good+"{}", `{"count":0},{"message":"ok","ok":true}`)
	for _, pair := range [][2]string{
		{":0", ":"}, {":0", ":00"}, {":0", ":-"}, {":0", ":0."}, {":0", ":0e-1"},
		{"message", "count"}, {"message", "miss"}, {`"ok","ok"`, `"ok"x,"ok"`},
		{`"ok","ok"`, `"ok"","ok"`}, {`"ok","ok"`, `,"ok"`}, {"ok\",", "a\x01\","},
		{"true", ""}, {"true", "truee"}, {"true", "FALSE"}, {"true", `"true"`},
	} {
		m.invalid("flat", strings.Replace(good, pair[0], pair[1], 1))
	}
	m.verify(t, jsonReadRunner)
}

func testJSONCanonical(t *testing.T) {
	// Generate independent expected bytes and check the equivalence
	// to decoding and encoding at the source level for every message.
	const runner = `row ← ⟨count: ℤ, message: text, ok: flag⟩
limits ← ⟨bytes: 65536, depth: 4, items: 64, digits: 50⟩
Target "text" ← text
Target "array" ← ℤ[·]
Target "nested" ← ⟨body: row⟩
Target "row" ← row
Target "bounded" ← row
Budget mode ←
    mode ≡ "bounded" : ⟨bytes: 128, depth: 2, items: 4, digits: 10⟩
    limits
bytes Checked result ←
    ⟨decoded: value⟩ ↞ result
    bytes ≡ std.formats.json.Encode value : result
    ⟨noncanonical: ⟨⟩⟩
Show ⟨noncanonical: _⟩ ← "different"
Show ⟨malformed: _⟩ ← "malformed"
Show ⟨limit: name⟩ ← "limit:" , name
Show ⟨decoded: _⟩ ← "same"
Evaluate line ←
    parts ← "|" std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex parts[1]
    target ← Target parts[0]
    spec ← ⟨bytes: data, limits: Budget parts[0]⟩
    out ← target std.formats.json.DecodeCanonicalWithin spec
    out ≢ data Checked target std.formats.json.DecodeWithin spec : "disagrees"
    Show out
`
	var m jsonMessages
	for _, v := range []string{"", "é🪴", "a,b:c{d}[]", `slash\quote"`, "\r\n\x01", strings.Repeat("x", 16384)} {
		for _, n := range []string{"0", "-1", "12", "9999999999", "-9999999999", "10000000000", strings.Repeat("9", 45)} {
			for _, b := range []bool{false, true} {
				plain := fmt.Sprintf(`{"count":%s,"message":%s,"ok":%t}`, n, jsonQuoted(v), b)
				m.add("row", plain, "same")
				m.add("row", " "+plain, "different")
				m.add("row", strings.Replace(plain, "count", `c\u006funt`, 1), "different")
				m.add("row", fmt.Sprintf(`{"ok":%t,"message":%s,"count":%s}`, b, jsonQuoted(v), n), "different")
				m.add("nested", `{"body":`+plain+"}", "same")
				m.add("row", plain+"{}", "malformed")
			}
		}
	}
	const plain = `{"count":0,"message":"ok","ok":true}`
	m.add("bounded", plain, "same")
	m.add("bounded", strings.Replace(plain, ":0", ":-0", 1), "different")
	m.add("bounded", strings.Replace(plain, ":0", ":10000000000", 1), "limit:digits")
	m.add("bounded", strings.Repeat(" ", 129), "limit:bytes")
	m.add("row", strings.Replace(plain, ":0", ":01", 1), "malformed")
	m.add("row", strings.Replace(plain, "ok", "\xff", 1), "malformed")
	m.add("row", "", "malformed")
	m.add("text", `"a\u000a"`, "same")
	m.add("text", `"a\n"`, "different")
	m.add("text", `"λ"`, "same")
	m.add("array", "[1,2,-3]", "same")
	m.add("array", "[1, 2,3]", "different")
	m.add("array", "[1,2,]", "malformed")
	jsonLines(t, runner, m.inputs, m.expected)
}

func testJSONDecodeNumbers(t *testing.T) {
	var m jsonMessages
	for _, kind := range []string{"z", "i", "f", "d"} {
		m.invalid(kind, "", " ", "\r\n", "+3", "-", " --", "--2", ".1", "2.", "-.2", "00", "02", "-03", "2.x", "1.e3", "1.3e", "1e+", "e2", "3ee+4", "[2]", "1 2", "1,3", "1\n4", "1a", "NaN", "-Infinity", "0X10", "0x1.2p2", "1\u00a0", "1\x00", "3_5", "null", "true", "\"3\"", "１")
	}
	for _, kind := range []string{"z", "i"} {
		m.invalid(kind, "3e0", "-0.0", "1e-1", "1.000000", "0.1")
		m.add(kind, " -0\r\n", "0")
		for _, s := range []string{"0", "-2", "17", "2147483647", "-2147483648"} {
			m.add(kind, "\t"+s+" \n", s)
		}
	}
	for _, s := range []string{"2147483648", "-2147483649", "-9223372036854775808", strings.Repeat("9", 1024)} {
		m.add("z", s, s)
		m.invalid("i", s)
	}
	rng := rand.New(rand.NewSource(98021))
	nums := []string{"0", "-0", "-0e500", "-0.0E-999", "0.2", "7E+2", "3.4e38", "3.5e38", "7e-46", "8e-46", "1.000000059604644775390625000000000001", "1e-80", "1e308", "1e309", "2e-324", "5e-324", "1e-5000", "-1.7976931348623157e308"}
	for i := 0; i < 170; i++ {
		f := math.Float64frombits(rng.Uint64())
		if !math.IsNaN(f) && !math.IsInf(f, 0) {
			nums = append(nums, strconv.FormatFloat(f, 'g', -1, 64))
		}
		nums = append(nums, fmt.Sprintf("-%d.%03de%+d", rng.Intn(10000), rng.Intn(1000), rng.Intn(100)-50))
	}
	for _, s := range nums {
		for _, width := range []int{32, 64} {
			kind := "f"
			if width == 64 {
				kind = "d"
			}
			v := decimalBits(t, s, width)
			if v == "range" {
				v = "!"
			}
			m.add(kind, s, v)
		}
	}
	m.verify(t, jsonReadRunner)
}

func testJSONVectors(t *testing.T) {
	var m jsonMessages
	for _, tag := range []string{"ints", "flags", "words", "xs"} {
		m.add(tag, "[]", "[]")
		m.invalid(tag, "[,]", "[", " ]", "[[[]]]", "[x]", "1", "[null]", "[ ]x", "[", "[}", "[,,]", "][]")
	}
	rng := rand.New(rand.NewSource(37015))
	for _, n := range []int{1, 2, 3, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 123, 128, 129, 255} {
		ints, flags, words := make([]string, n), make([]string, n), make([]string, n)
		for i := range ints {
			ints[i] = strconv.FormatInt(int64(int32(rng.Uint32())), 10)
			flags[i] = strconv.FormatBool(rng.Intn(2) == 1)
			words[i] = jsonQuoted(strings.Repeat("ü🥝", rng.Intn(12)))
		}
		for _, ex := range []struct {
			tag   string
			items []string
		}{{"ints", ints}, {"xs", ints}, {"flags", flags}, {"words", words}} {
			raw := "[" + strings.Join(ex.items, ",") + "]"
			m.add(ex.tag, raw, raw)
			m.add(ex.tag, "[ "+strings.Join(ex.items, ",\t")+"\n]", raw)
			m.invalid(ex.tag, raw[:len(raw)-1]+",]", "[,"+raw[1:])
			m.add(ex.tag, raw+" ", raw)
		}
	}
	for _, s := range []string{"-2147483648", "2147483647", "0", "12", "-352", "999999999", "1000000000"} {
		m.add("ints", "[-0,"+s+",1]", "[0,"+s+",1]")
	}
	for _, s := range []string{"-2147483649", "2147483648", "-9000000000", "9999999999", "10000000000", "-9999999999999999999999999999999999999999"} {
		m.invalid("ints", "[1,"+s+",1]")
		m.add("xs", "[1,"+s+",1]", "[1,"+s+",1]")
	}
	for _, s := range []string{"-0.1", "+1", ".1", "01", "00", "02", "--1", "-00", "-", "1.", "1e0", "1 2", "0x2", "null", "[4]", "true"} {
		m.invalid("ints", "[1,"+s+",1]")
		m.invalid("xs", "["+s+"]")
	}
	for _, s := range []string{"t", "fals", "True", "FALSE", "truefalse", "1", "truee", "trues", "ffalse", " true false ", "\"true\""} {
		m.invalid("flags", "[true,"+s+",false]")
	}
	for _, s := range []string{"", " ", ",", ", ,", "\"", "\\", "\x00", "\x1f", "\t", "λ東京,🦊", "a,b,c", "\U0010ffff"} {
		raw, _ := json.Marshal(s)
		m.add("words", `["a",`+string(raw)+`,"b"]`, `["a",`+jsonQuoted(s)+`,"b"]`)
	}
	for _, s := range []string{`[""]`, `["","a b",""]`, `["[",":","]"]`, `["a,b"]`, `["a, b","a"]`} {
		m.add("words", s, s)
	}
	m.invalid("words", `["a","b]`, `["a""b"]`, `["a"x,"b"]`, `a`, "[\"a\x1f\"]", `["\z"]`, `["bad\ud800"]`)
	m.invalid("pair", "[1]", "[1,2,3]", "[1,2,3,4]")
	m.add("pair", "[1,2]", "[1,2]")
	plan := jsonLines(t, jsonReadRunner, m.inputs, m.expected)
	requireText(t, plan, "hp_segment_fold", "hp_filtered_text", "hp_byte_positions")
}

func testJSONDecodeContainers(t *testing.T) {
	var m jsonMessages
	for _, s := range []string{"true", "false"} {
		m.add("b", " \r"+s+"\t ", s)
	}
	m.invalid("b", "0", "False", "tru", "TrUE", "true,", "true2", "false null", "\"true\"")
	m.add("u", " \t{ \n }", "{}")
	m.invalid("u", "null", "[]", "{,}", "", `{"a":1}`, "{} {}")
	m.add("m", "[ [ 1, 2 ],\t [-3,4] ]", "[[1,2],[-3,4]]")
	m.add("m", "[[],[]]", "[[],[]]")
	m.add("e", "[]", "[]")
	m.invalid("m", "[]", "[[1],[2,3]]", "[[],[0]]", "[1,2]", "[[1,2],]", "[[null]]")
	m.invalid("e", "[[]]", "[[0,1]]", "[1,2,3]")
	m.invalid("xs", "[,1]", "[2,,1]", "[1,]", "[1 2]", "[1] []", "[false]", "[0,1", "]")
	for _, s := range []string{"[]", "[-3,2,8]", "[0]", "[" + strings.Repeat("3,", 1023) + "7]"} {
		m.add("xs", s, s)
	}
	m.invalid("r", `{"name":"a","prices":[],"units":[1]}`, `{"name":"a","prices":[1],"units":[]}`,
		`{"name":"a","prices":[],"units":[],"name":"b"}`, `{"name":"a","prices":[],"units":[],"\u006eame":"b"}`,
		`{"name":0,"prices":[],"units":[]}`, `{"name":"x","prices":[],"units":[],"x":1}`,
		`{"name":"x","prices":[]}`, `{"name":"x","prices":[],"units":[],}`, `{name:"x"}`,
		`{"name":"x" "prices":[],"units":[]}`, `{"name"="x","prices":[],"units":[]}`, `{"":8}`, `{"a.b":8}`,
		`{"\u0000":0}`, `{"unknown":null}`, `{"name":null}`, "[]", "{}", "")
	for _, s := range []string{`{"item":7}`, `{"item":"λ"}`, `{"item":["a","b"]}`, `{"item":[]}`} {
		m.add("c", s, s)
	}
	m.invalid("c", `{"item":null}`, `{"item":true}`, `{"item":[1]}`, `{"item":"a","item":2}`, "[]", "{}", "true")
	m.add("t", `[{"words":["a"],"id":3},{"id":1,"words":["b"]}]`, `[{"id":3,"words":["a"]},{"id":1,"words":["b"]}]`)
	rng := rand.New(rand.NewSource(7110))
	for n := 0; n < 64; n++ {
		var units, prices []string
		for i := 0; i < n; i++ {
			units = append(units, strconv.Itoa(rng.Intn(80)))
			prices = append(prices, strconv.Itoa(rng.Intn(10000)-5000))
		}
		u, p := "["+strings.Join(units, ",")+"]", "["+strings.Join(prices, ",")+"]"
		name := jsonQuoted(fmt.Sprintf("€\t%d \"☃\"", n))
		input := fmt.Sprintf(` { "units" : %s , "name":%s, "prices":%s } `, u, name, p)
		want := fmt.Sprintf(`{"name":%s,"prices":%s,"units":%s}`, name, p, u)
		m.add("r", input, want)
		m.add("record", `{"result":{"item":["x"]},"info":`+input+`,"accepted":true}`,
			`{"accepted":true,"info":`+want+`,"result":{"item":["x"]}}`)
	}
	complete := `{"info":{"units":[1],"name":"☃\uD83C\uDF19","prices":[3]},"accepted":false,"result":{"item":"ok"}}`
	for end := 0; end < len(complete); end++ {
		m.invalid("record", complete[:end])
	}
	m.add("record", complete, `{"accepted":false,"info":{"name":"☃🌙","prices":[3],"units":[1]},"result":{"item":"ok"}}`)
	m.verify(t, jsonReadRunner)
}

const budgetRunner = `choice ← ⟨item: ℤ⟩ ∪ ⟨item: text[·]⟩ ∪ ⟨item: text⟩
"a" Schema x ← ℤ[·]
"c" Schema x ← choice
"f" Schema x ← f64
"t" Schema x ← text
"m" Schema x ← ℤ[·,·]
"i" Schema x ← ℤ
Value word ← (ℤ std.math.number.Parse word).number
Show ⟨decoded: _⟩ ← "ok"
Show ⟨limit: name⟩ ← name
Show ⟨malformed: _⟩ ← "!"
Evaluate line ←
    parts ← "|" std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex parts[1]
    args ← "," std.text.Split parts[0]
    limits ← ⟨bytes: Value args[1], depth: Value args[2], items: Value args[3], digits: Value args[4]⟩
    target ← args[0] Schema 0
    Show target std.formats.json.DecodeWithin ⟨limits: limits, bytes: data⟩
`

func testJSONBudgets(t *testing.T) {
	var m jsonMessages
	add := func(kind, input string, bytes, depth, items, digits int, want string) {
		m.add(fmt.Sprintf("%s,%d,%d,%d,%d", kind, bytes, depth, items, digits), input, want)
	}
	for bytes := 5; bytes <= 6; bytes++ {
		for depth := 0; depth <= 3; depth++ {
			for items := 0; items <= 4; items++ {
				for digits := 0; digits <= 3; digits++ {
					want := "ok"
					switch {
					case bytes < 6:
						want = "bytes"
					case depth < 1:
						want = "depth"
					case items == 0:
						want = "items"
					case depth < 2:
						want = "depth"
					case items < 2:
						want = "items"
					case digits < 2:
						want = "digits"
					case items < 3:
						want = "items"
					}
					add("a", "[12,3]", bytes, depth, items, digits, want)
				}
			}
		}
	}
	for _, s := range []string{"00", "01", "-03", "1e", "-1.e", "1?22", "1,23", "1e+-2", "--9999"} {
		add("f", s, 100, 1, 1, 1, "!")
	}
	for _, s := range []string{"12.", "-1.0x", "1e33?", "1.2e+", "11.0e500", "-92z"} {
		add("f", s, 100, 1, 1, 1, "digits")
	}
	add("i", "0.1", 100, 1, 1, 1, "digits")
	add("i", "0.1", 100, 1, 1, 2, "!")
	add("a", "[1,]", 100, 2, 2, 1, "items")
	add("a", "[1,]", 100, 2, 3, 1, "!")
	add("a", "[1x,23]", 100, 2, 3, 1, "!")
	add("a", "[1x,23]", 100, 1, 1, 0, "depth")
	add("a", "[1x,23]", 100, 2, 1, 0, "items")
	add("t", `"\u1234"`, 100, 1, 1, 0, "ok")
	add("t", `1234567`, 100, 1, 1, 0, "!")
	add("f", "-1.2e+03", 100, 1, 1, 4, "ok")
	add("f", "-1.2e+03", 100, 1, 1, 3, "digits")
	add("m", "[[1,2],[3,4]]", 100, 3, 7, 1, "ok")
	add("m", "[[1,2],[3,4]]", 100, 3, 6, 1, "items")
	add("m", "[[1,2],[3,4]]", 100, 2, 2, 1, "depth")
	add("t", "bad\xff", 3, 0, 0, 0, "bytes")
	add("t", "bad\xff", 4, 0, 0, 0, "!")
	add("t", "", 0, 0, 0, 0, "!")
	add("t", "\t ", 2, 0, 0, 0, "depth")
	for _, input := range []string{`{"item":"λ"}`, `{"item":1}`, `{"item":[]}`} {
		add("c", input, len(input), 2, 2, 1, "ok")
		add("c", input, len(input), 2, 1, 1, "items")
		add("c", input, len(input), 1, 1, 1, "depth")
		add("c", input, len(input)-1, 1, 1, 0, "bytes")
	}
	add("c", `{"item":["x","y"]}`, 100, 3, 4, 0, "ok")
	add("c", `{"item":["x","y"]}`, 100, 3, 3, 0, "items")
	add("c", `{"item":["x","y"]}`, 100, 2, 4, 0, "depth")
	m.verify(t, budgetRunner)
}

func testJSONDeep(t *testing.T) {
	var body strings.Builder
	body.WriteString(`limits ← ⟨bytes: 4096, depth: 128, items: 128, digits: 3⟩
wide ← ⟨bytes: 4096, depth: 129, items: 129, digits: 3⟩
"Wire depth starts at one, independent of implementation recursion" ⊨
`)
	for _, rank := range []int{1, 2, 63, 64, 96, 125, 126, 127, 128} {
		shape := "ℤ[" + strings.Repeat("1,", rank-1) + "1]"
		wire := "b\"" + strings.Repeat("[", rank) + "7" + strings.Repeat("]", rank) + "\""
		if rank <= 127 {
			fmt.Fprintf(&body, "    ⟨decoded: value%d⟩ ↞ %s std.formats.json.DecodeWithin ⟨limits: limits, bytes: %s⟩\n", rank, shape, wire)
			fmt.Fprintf(&body, "    (∷ value%d) ≡ %s\n    (std.formats.json.Encode value%d) ≡ %s\n", rank, shape, rank, wire)
		} else {
			fmt.Fprintf(&body, "    (%s std.formats.json.Decode %s) ≡ ⟨malformed: ⟨⟩⟩\n", shape, wire)
			fmt.Fprintf(&body, "    (%s std.formats.json.DecodeWithin ⟨limits: limits, bytes: %s⟩) ≡ ⟨limit: \"depth\"⟩\n", shape, wire)
			fmt.Fprintf(&body, "    (%s std.formats.json.DecodeWithin ⟨limits: wide, bytes: %s⟩) ≡ ⟨malformed: ⟨⟩⟩\n", shape, wire)
		}
	}
	body.WriteString(`choice ← ⟨left: ℤ⟩ ∪ ⟨right: text⟩
payload ← ⟨result: choice, samples: ℤ[slot:·]⟩
table ← payload[row:·]
"Typed assembly preserves nested alternatives and ragged fields" ⊨
    input ← b"[{\"result\":{\"left\":4},\"samples\":[1]},{\"result\":{\"right\":\"ok\"},\"samples\":[2,3]}]"
    ⟨decoded: rows⟩ ↞ table std.formats.json.Decode input
    rows ⍰ table
    rows[0].result ≡ ⟨left: 4⟩
    rows[1].result ≡ ⟨right: "ok"⟩
    rows[1].samples ≡ (2‿3)@[slot]
    (std.formats.json.Encode rows) ≡ input
    ⟨decoded: results⟩ ↞ choice[2] std.formats.json.Decode b"[{\"left\":42},{\"right\":\"hi\"}]"
    results[0] ≡ ⟨left: 42⟩
    results[1] ≡ ⟨right: "hi"⟩
    (std.formats.json.Encode results) ≡ b"[{\"left\":42},{\"right\":\"hi\"}]"
"Check trailing lengths and shared extent variables" ⊨
    ⟨decoded: blank⟩ ↞ ℤ[row:·,col:3] std.formats.json.Decode b"[]"
    (∷ blank) ≡ ℤ[row:0,col:3]
    ⟨decoded: pair⟩ ↞ i32[row:·,col:2] std.formats.json.Decode b"[[1,2],[3,4]]"
    (∷ pair) ≡ i32[row:2,col:2]
    items ← b"[{\"x\":[1]},{\"x\":[1,2]}]"
    variable ← ⟨x: ℤ[col:·]⟩
    fixed ← ⟨x: ℤ[col:n]⟩
    ⟨decoded: ragged⟩ ↞ variable[·] std.formats.json.Decode items
    (∷ ragged) ≡ variable[2]
    (fixed[·] std.formats.json.Decode items) ≡ ⟨malformed: ⟨⟩⟩
    (ℤ[row:n,col:n] std.formats.json.Decode b"[[1,2]]") ≡ ⟨malformed: ⟨⟩⟩
    (ℤ[row:n,col:n] std.formats.json.Decode b"[[1,2],[3,4]]") ≡ ⟨decoded: [1‿2 ⋄ 3‿4]@[row,col]⟩
"Record names can include whitespace, quotes and Unicode" ⊨
    field ← "🌍\" λ"
    sample ← ⟨(field): "南", other: true⟩
    wire ← std.formats.json.Encode sample
    ((∷ sample) std.formats.json.Decode wire) ≡ ⟨decoded: sample⟩
    (text std.formats.json.Decode b"\"ok\""@[payload]) ≡ ⟨decoded: "ok"⟩
`)
	env := installed(t)
	path := env.write(t, body.String())
	for _, mode := range bothModes {
		env.test(t, path, 4, mode...)
	}
}

func testJSONLimitFaults(t *testing.T) {
	path := source(t, `zero ← ⟨depth: 0, bytes: 0, items: 0, digits: 0⟩
Wrong mode ←
    mode ≡ "label" : ℤ std.formats.json.DecodeWithin ⟨limits: zero, bytes: b"0"@[payload]⟩
    mode ≡ "type" : ℤ std.formats.json.Decode "0"
    mode ≡ "rank" : ℤ std.formats.json.Decode 1‿1 ⍴ b"0"
    caps ← zero ∪ ⟨(mode): ¯1⟩
    ℤ std.formats.json.DecodeWithin ⟨limits: caps, bytes: b"0"⟩
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Wrong env.argv[0]
    0
`)
	env := installed(t)
	saved := map[string]string{}
	for i, opts := range bothModes {
		exe := env.build(t, path, fmt.Sprintf("limits%d", i), append([]string{"--grant", "argv"}, opts...)...)
		for _, id := range strings.Fields("label type rank depth bytes items digits") {
			answer := command{exit: 1}.execute(t, exe, id)
			if len(answer.stdout) != 0 {
				t.Fatalf("output on bad limits %s", answer.stdout)
			}
			err := string(answer.stderr)
			fragment := "negative JSON limit"
			switch id {
			case "label":
				fragment = "positional JSON bytes"
			case "type", "rank":
				fragment = "target form and a byte vector"
			}
			requireText(t, err, fragment)
			if before := saved[id]; before != "" && before != err {
				t.Fatalf("%s changed\n%s\n%s", id, before, err)
			}
			saved[id] = err
		}
	}
}
