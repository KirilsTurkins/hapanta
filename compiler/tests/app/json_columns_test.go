package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const jsonColumnsRunner = `entry ← ⟨active: flag, id: i32, name: text, units: ℤ⟩
simple ← ⟨id: i32, label: text⟩
"rows" Parse bytes ← entry[row:·] std.formats.json.Decode bytes
"flat" Parse bytes ← simple[·] std.formats.json.Decode bytes
"pair" Parse bytes ← simple[batch:2] std.formats.json.Decode bytes
toggle ← ⟨enabled: flag⟩
symbolic ← ⟨("a:b"): text, ("γ"): ℤ⟩
"flags" Parse bytes ← toggle[·] std.formats.json.Decode bytes
"symbols" Parse bytes ← symbolic[·] std.formats.json.Decode bytes
Render ⟨decoded: data⟩ ← (std.text.FromUtf8 std.formats.json.Encode data).decoded
Render ⟨malformed: _⟩ ← "!"
Evaluate line ←
    parts ← "|" std.text.Split line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex parts[1]
    Render parts[0] Parse data
`

func testJSONColumns(t *testing.T) {
	var m jsonMessages
	rng := rand.New(rand.NewSource(6176345))
	for _, n := range []int{1, 2, 3, 7, 8, 15, 16, 17, 31, 32, 33, 63, 64, 65, 123, 128, 129, 257} {
		var rows, canonical []string
		order := rng.Perm(4)
		for i := 0; i < n; i++ {
			name := []string{"", "éA", "🌍", "a,b,c", "{x:y}", "[1,2,3]", " } { ", "a:b,c→z", " ,:}{[] "}[i%9]
			if i%10 == 9 {
				name = strings.Repeat("β", i%19)
			}
			active, id, units := rng.Intn(2) == 0, int32(rng.Uint32()), rng.Int63n(9999999999)-4000000000
			parts := []string{
				fmt.Sprintf(`"active":%t`, active), fmt.Sprintf(`"id":%d`, id),
				`"name":` + jsonQuoted(name), fmt.Sprintf(`"units":%d`, units),
			}
			canonical = append(canonical, "{"+strings.Join(parts, ",")+"}")
			var field []string
			for _, k := range order {
				field = append(field, parts[k])
			}
			rows = append(rows, "{"+strings.Join(field, ",")+"}")
		}
		raw := "[" + strings.Join(rows, ",") + "]"
		want := "[" + strings.Join(canonical, ",") + "]"
		m.add("rows", raw, want)
		if n <= 17 {
			rows[n-1] = canonical[n-1]
			m.add("rows", "["+strings.Join(rows, ",")+"]", want)
			m.add("rows", "[ "+strings.Join(rows, ",\n ")+" ]", want)
			m.invalid("rows", raw[:len(raw)-1]+",]", "[,"+raw[1:], raw[:len(raw)-2]+"]")
		}
	}
	for _, tag := range []string{"flat", "rows", "flags", "symbols"} {
		m.add(tag, "[]", "[]")
	}
	m.add("symbols", `[{"γ":-0,"a:b":"a,b:c"},{"γ":11,"a:b":"🌾"}]`, `[{"a:b":"a,b:c","γ":0},{"a:b":"🌾","γ":11}]`)
	for _, s := range []string{
		`[{"id":-2147483648,"label":""},{"id":2147483647,"label":"λ"}]`,
		`[{"id":1,"label":"line\u000aone"},{"id":-1,"label":"abc\""}]`,
		`[{"id":2,"label":"λ"},{"id":3,"label":"},{"}]`,
	} {
		m.add("pair", s, s)
	}
	m.invalid("pair", "[]", `[{"id":1,"label":"a"}]`, `[{"id":1,"label":""},{"id":2,"label":""},{"id":3,"label":""}]`)
	m.add("flat", `[{"\u0069d":-0,"label":"\/"},{"label":"💡","id":9}]`, `[{"id":0,"label":"/"},{"id":9,"label":"💡"}]`)
	const row = `{"id":42,"label":"abc"}`
	for _, bad := range []string{
		`{}`, `{id:1,"label":"ok"}`, `{"ID":42,"label":"x"}`, `{"id":1}`, `{"id":1,"id":2}`,
		`{"id":1,"label":"" "x"}`, `{"id":,"label":"a"}`, `{"id":5,"label":}`, `{"id":0,"label":,"x":1}`,
		`{"id":1,"label":"""x"}`, `{"id":1,"label":"x"y}`, `{"id":1,"label":"x":1}`,
		`{"id":1,"label":"abc","id":1}`, `{"id":1,"label":"" "label":""}`,
		`{"id":1,"la.bel":"a"}`, `{"id":1,"\u0069d":2}`, `{"id":7,"":""}`,
		`{"id":1,"label":"\q"}`, `{"id":1,"label":[] }`, `{"id":1,"label":[}`,
		`{"id":1,"name":""}`, `{"id":1,"label":null}`, `{"id":1,"label":false}`,
		`{"id":-2147483649,"label":""}`, `{"id":2147483648,"label":""}`,
		`{"id":+, "label":""}`, `{"id":01,"label":""}`, `{"id":0.0,"label":""}`,
		`{"id":"12","label":""}`, `{"id":0,"label":"a` + "\x00" + `b"}`,
		row + ",", row + "#", ":" + row, "'" + row + "'", "[" + row + "]", "[]", "false", "null",
	} {
		m.invalid("flat", "["+bad+"]", "["+row+","+bad+","+row+"]", "["+row+","+bad+"]")
	}
	for i := 0; i < len(row); i++ {
		// Deleting digits or text contents can leave a valid row.
		if strings.ContainsRune("{}\":,", rune(row[i])) {
			m.invalid("flat", "["+row+","+row[:i]+row[i+1:]+","+row+"]")
		}
	}
	m.invalid("flat", "["+row+" "+row+"]", "["+row+";, "+row+"]", "["+row+"a,"+row+"]", "["+row+",x"+row+"]",
		`[{"id":1},{"id":1,"label":"x","label":"y"}]`)
	for _, flag := range []string{"false", "true"} {
		wire := strings.Repeat(`{"enabled":`+flag+"},", 257)
		wire = "[" + strings.TrimSuffix(wire, ",") + "]"
		m.add("flags", wire, wire)
	}
	for _, flag := range []string{"", "t", "truee", "False", "0", "12", "null", `"true"`, "f alse", " true false"} {
		m.invalid("flags", `[{"enabled":true},{"enabled":`+flag+"}]")
	}
	plan := jsonLines(t, jsonColumnsRunner, m.inputs, m.expected)
	requireText(t, plan, "hp_segment_text ", "hp_segment_fold ", "hp_step_reduce ")
	excludeText(t, plan, "hp_json_decode", "hp_std_json_DecodeWithin")
}

func testJSONColumnLimits(t *testing.T) {
	const runner = `pair ← ⟨id: i32, value: text⟩
"r" Schema x ← pair[row:·]
` + budgetRunner
	var m jsonMessages
	for _, n := range []int{1, 3, 15, 32} {
		rows := strings.Repeat(`{"value":"🌍","id":-2147483648},`, n)
		raw := "[" + strings.TrimSuffix(rows, ",") + "]"
		add := func(bytes, depth, items, digits int, want string) {
			m.add(fmt.Sprintf("r,%d,%d,%d,%d", bytes, depth, items, digits), raw, want)
		}
		add(len(raw), 3, 1+3*n, 10, "ok")
		add(len(raw)-1, 3, 1+3*n, 10, "bytes")
		add(len(raw), 3, 3*n, 10, "items")
		add(len(raw), 2, 1+3*n, 10, "depth")
		add(len(raw), 3, 1+3*n, 9, "digits")
		add(len(raw), 3, 3, 1, "items")
	}
	m.verify(t, runner)
}
