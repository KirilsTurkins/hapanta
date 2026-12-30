package app

import (
	"fmt"
	"testing"
	"time"
)

// Vary precedence independently of field order. The exact range always
// controls HTML, the type wildcard controls plain text and */* controls JSON.
func TestHTTPNegotiation(t *testing.T) {
	const program = `Evaluate line ←
    offers ← "text/html"‿"text/plain"‿"application/json"
    result ← offers std.http.Negotiate line
    ("selected" ⍙ result).exists : result.selected
    "none"
`
	var inputs, expected []string
	weights := []string{"0", "0.001", "0.990", "1.000"}
	for i, a := range weights {
		for j, b := range weights {
			for k, c := range weights {
				chosen, best := "none", 0
				for pos, q := range []int{i, j, k} {
					if q > best {
						best = q
						chosen = []string{"text/html", "text/plain", "application/json"}[pos]
					}
				}
				inputs = append(inputs,
					fmt.Sprintf("TEXT/html;q=%s, text/*;q=%s, */*;q=%s", a, b, c),
					fmt.Sprintf("*/*;q=%s,text/*;q=%s,text/html;q=%s", c, b, a))
				expected = append(expected, chosen, chosen)
			}
		}
	}
	checkLineApplication(t, program, inputs, expected)
}

// Use arithmetic over small lengths as an independent oracle for suffix,
// open-ended and closed byte ranges. Stops in Hapanta are exclusive.
func TestHTTPRangeEdges(t *testing.T) {
	const program = `Evaluate line ←
    answer ← 8 std.http.Range line
    ("unsatisfied" ⍙ answer).exists : "unsatisfied"
    ¬ ("ranges" ⍙ answer).exists : "invalid"
    r ← answer.ranges[0]
    (std.text.Show r.start) , "-" , std.text.Show r.stop
`
	var inputs, expected []string
	add := func(s, want string) {
		inputs = append(inputs, "bytes="+s)
		expected = append(expected, want)
	}
	for i := 0; i <= 10; i++ {
		suffix := fmt.Sprintf("%d-8", max(0, 8-i))
		if i == 0 {
			suffix = "unsatisfied"
		}
		add(fmt.Sprintf("-%d", i), suffix)
		for last := -1; last <= 10; last++ {
			s := fmt.Sprintf("%d-", i)
			end := 8
			if last >= 0 {
				s += fmt.Sprint(last)
				end = min(end, last+1)
			}
			switch {
			case last >= 0 && last < i:
				add(s, "invalid")
			case i >= 8:
				add(s, "unsatisfied")
			default:
				add(s, fmt.Sprintf("%d-%d", i, end))
			}
		}
	}
	checkLineApplication(t, program, inputs, expected)
}

// Vary network delay, the origin's timestamp, Age and residence separately.
// Compare both the selected action and the Age value sent downstream.
func TestHTTPCache(t *testing.T) {
	const program = `Number word ← (ℤ std.math.number.Parse word).number
name Field value ← ⟨name: name, value: value⟩
Evaluate line ←
    parts ← "|" std.text.Split line
    request ← ⟨method: "GET", uri: "https://example.test/t", shared: true, sent: 100, fields: ["X-Flavor" Field "red"]⟩
    fields ← ["Cache-Control" Field "max-age=300, s-maxage=20" ⋄ "Date" Field parts[0] ⋄ "AGE" Field parts[1] ⋄ "ETag" Field "\"r1\"" ⋄ "VaRy" Field "x-flavor"]
    received ← 100 + Number parts[2]
    ⟨entry: entry⟩ ↞ request std.http.cache.Store ⟨status: 200, fields: fields, received: received, body: b"ok"⟩
    ask ← ["x-FLAVOR" Field parts[4] ⋄ "Cache-Control" Field parts[5]]
    got ← entry std.http.cache.Lookup request ∪ ⟨sent: received + Number parts[3], fields: ask⟩
    ("hit" ⍙ got).exists : "hit " , "," std.text.Join got.hit.fields std.http.Values "Age"
    ("validate" ⍙ got).exists : got.validate[0].name , " " , got.validate[0].value
    ("gatewayTimeout" ⍙ got).exists : "504"
    "miss"
`
	var inputs, expected []string
	for _, date := range []int{90, 100, 110} {
		stamp := time.Unix(int64(date), 0).UTC().Format("Mon, 02 Jan 2006 15:04:05 GMT")
		for _, advice := range []int{0, 7, 18} {
			for _, delay := range []int{0, 1, 3} {
				for _, stay := range []int{0, 1, 9, 10, 19, 20} {
					age := max(100+delay-date, advice+delay) + stay
					for _, request := range []struct{ flavor, policy string }{
						{"red", "max-age=100"}, {"red", "only-if-cached"},
						{"red", "max-stale"}, {"blue", "max-age=30"},
					} {
						want := fmt.Sprintf("hit %d", age)
						if request.flavor != "red" {
							want = "miss"
						} else if age >= 20 {
							want = `if-none-match "r1"`
							if request.policy == "only-if-cached" {
								want = "504"
							}
						}
						inputs = append(inputs, fmt.Sprintf("%s|%d|%d|%d|%s|%s", stamp, advice, delay, stay, request.flavor, request.policy))
						expected = append(expected, want)
					}
				}
			}
		}
	}
	checkLineApplication(t, program, inputs, expected)
}

func TestHTTPPreconditions(t *testing.T) {
	const program = `name Field value ← ⟨name: name, value: value⟩
Evaluate line ←
    parts ← "|" std.text.Split line
    fields ← ["If-Match" Field parts[2] ⋄ "If-None-Match" Field parts[3]]
    entity ← ⟨exists: true, etag: parts[1], modified: 8⟩
    std.text.Show entity std.http.Preconditions ⟨method: parts[0], fields: fields⟩
`
	var inputs, expected []string
	for _, method := range []string{"GET", "HEAD", "PUT", "DELETE"} {
		for _, stored := range []string{`"a,b"`, `W/"a,b"`} {
			for _, strong := range []string{"*", `"a,b"`, `W/"a,b"`, `"a,b","x"`, `"old"`} {
				good := strong == "*" || stored == `"a,b"` && (strong == stored || strong == `"a,b","x"`)
				for _, weak := range []string{"*", `"a,b"`, `W/"a,b"`, `"x", "a,b"`, `"other"`} {
					want := "0"
					if !good {
						want = "412"
					} else if weak != `"other"` {
						want = "412"
						if method == "GET" || method == "HEAD" {
							want = "304"
						}
					}
					inputs = append(inputs, fmt.Sprintf("%s|%s|%s|%s", method, stored, strong, weak))
					expected = append(expected, want)
				}
			}
		}
	}
	checkLineApplication(t, program, inputs, expected)
}
