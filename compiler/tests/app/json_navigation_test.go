package app

import (
	"encoding/json"
	"fmt"
	"strings"
	"testing"
)

// Use a token stream independent of the marker index. Go's object decoder
// normally accepts repeated names, so enforce this contract explicitly.
// The generated alphabet is UTF-8 and contains no surrogate escapes.
func distinctJSON(s string) bool {
	if !json.Valid([]byte(s)) {
		return false
	}
	d := json.NewDecoder(strings.NewReader(s))
	d.UseNumber()
	var value func() bool
	value = func() bool {
		v, err := d.Token()
		if err != nil {
			return false
		}
		delim, compound := v.(json.Delim)
		if !compound {
			return true
		}
		names := make(map[string]bool)
		for d.More() {
			if delim == '{' {
				key, err := d.Token()
				if err != nil || names[key.(string)] {
					return false
				}
				names[key.(string)] = true
			}
			if !value() {
				return false
			}
		}
		_, err = d.Token()
		return err == nil
	}
	return value()
}

func testJSONNavigation(t *testing.T) {
	var inputs, expected []string
	seen := map[string]bool{}
	add := func(s string) {
		if seen[s] {
			return
		}
		seen[s] = true
		answer := "malformed"
		if distinctJSON(s) {
			answer = "ok"
		}
		inputs = append(inputs, s)
		expected = append(expected, answer)
	}
	for _, seed := range []string{
		`[0,-0,12,34,56,78,90,1e2,1.25,-2.5e-2,null,false,true,0,1,2,3,4,5,6,7,8,9,10,11,12]`,
		`{"a":{"b":[],"c":[1,2,{}]},"d":[{},[],{"e":null,"f":-1.0e3}],"g":"[{}] ,:","h":true}`,
		`[{"x":0,"y":1},{"x":2,"y":3},[1,2,3,4,5,6],{"a":"b","b":"a"},[{},{"x":false}]]`,
	} {
		add(seed)
		for i := range seed {
			add(seed[:i] + seed[i+1:])
			for _, r := range `[]{}:,"01 t` {
				add(seed[:i] + string(r) + seed[i+1:])
				add(seed[:i] + string(r) + seed[i:])
			}
		}
	}
	for _, body := range []string{`{"a":1,"a":2}`, `{"b":0,"\u0062":1}`, `{"λ":true,"λ":false}`,
		`{"":1,"0":[{"0":true},{}]}`, `{"a":1}{"b":2}`, `{}{}`, `"a""b"`, `[{},]`, `["a",,1]`, `[1e,0]`, `[]`, `0`, `{}`} {
		for _, width := range []int{20, 23, 24, 25, 32, 63, 64, 127} {
			add("[" + strings.Repeat("0,", width) + body + "]")
			add(`{"a":[` + strings.Repeat("0,", width) + body + `],"b":[1,2]}`)
		}
	}
	for i := 1; i <= 33; i++ {
		add("[{" + fmt.Sprintf(`"v":%d,"a":[]`, i) + "}" + strings.Repeat(`,{"v":1234,"a":["é","",1]}`, i) + "]")
	}
	jsonLines(t, `Evaluate line ←
    reply ← std.formats.json.Parse std.text.Utf8 line
    ("parsed" ⍙ reply).exists : "ok"
    reply ≡ ⟨malformed: ⟨⟩⟩ : "malformed"
    std.text.Show reply
`, inputs, expected)
}
