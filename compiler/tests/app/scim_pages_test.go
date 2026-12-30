package app

import (
	"encoding/json"
	"fmt"
	"sort"
	"strconv"
	"strings"
	"testing"
)

// Compute the pages independently. Each user's secondary email sorts in
// the opposite direction from the primary one. Ties retain input order.
// Include a password under a noncanonical spelling on alternating rows.
func TestSCIMPages(t *testing.T) {
	type object = map[string]any
	encode := func(x any) string {
		b, err := json.Marshal(x)
		if err != nil {
			t.Fatal(err)
		}
		return string(b)
	}
	const user = "urn:ietf:params:scim:schemas:core:2.0:User"
	const list = "urn:ietf:params:scim:api:messages:2.0:ListResponse"
	var all []object
	var rank []string
	for i := 0; i < 27; i++ {
		id := strconv.Itoa(i)
		name := fmt.Sprintf("User-%02d", (i*19)%27)
		item := object{"id": id, "schemas": []string{user}, "userName": name, "active": i%3 != 1}
		if i%2 == 0 {
			item["paSSword"] = "hidden-" + id
		}
		key := ""
		if i%5 != 0 {
			k := (i * 17) % 7
			a := fmt.Sprintf("work-%d", k)
			if i%2 == 0 {
				a = strings.ToUpper(a)
			}
			item["emails"] = []object{{"value": fmt.Sprintf("other-%d", 6-k)}, {"primary": true, "value": a}}
			key = strings.ToLower(a)
		}
		rank = append(rank, key)
		all = append(all, item)
	}
	code := `Json s ← (std.formats.json.Parse std.text.Utf8 s).parsed
rows ← (std.formats.json.Elements Json ` + strconv.Quote(encode(all)) + `).elements
Render bytes ← text ⊥ (std.formats.json.Canonicalize (std.formats.json.Parse bytes).parsed).bytes
Evaluate line ←
    q ← Json line
    options ← ⟨query: q, scope: "tenant:1", endpoint: "/Users", now: 1, nextCursor: "one"⟩
    response ← options std.scim.Search rows
    failure ← "error" ⍙ response
    failure.exists : failure.value
    first ← response.page
    next ← q std.scim.Next first.bytes
    ("done" ⍙ next).exists : Render first.bytes
    second ← options ∪ ⟨query: next.query, prior: first.continuation, nextCursor: "two", now: 2⟩
    ⟨page: page⟩ ↞ second std.scim.Search rows
    (Render first.bytes) , "|" , Render page.bytes
`
	var cases, want []string
	for _, desc := range []bool{false, true} {
		for _, fields := range []string{"all", "include", "exclude", "nested"} {
			var ids []int
			for i := range all {
				if i%3 != 1 {
					ids = append(ids, i)
				}
			}
			sort.SliceStable(ids, func(a, b int) bool {
				x, y := rank[ids[a]], rank[ids[b]]
				if x == "" {
					x = "~"
				}
				if y == "" {
					y = "~"
				}
				if desc {
					return x > y
				}
				return x < y
			})
			render := func(i int) object {
				src := all[i]
				out := object{"schemas": src["schemas"], "id": src["id"]}
				switch fields {
				case "all", "exclude":
					for k, v := range src {
						if strings.EqualFold(k, "password") || (fields == "exclude" && k == "active") {
							continue
						}
						out[k] = v
					}
				case "include":
					out["userName"] = src["userName"]
				case "nested":
					if m, ok := src["emails"].([]object); ok {
						out["emails"] = []object{{"value": m[0]["value"]}, {"value": m[1]["value"]}}
					}
				}
				return out
			}
			for _, p := range [][2]int{{-4, -3}, {0, 1}, {1, 0}, {5, 3}, {17, 4}, {19, 6}, {999, 1000}, {-1, 4}, {-1, 9}, {-1, 26}} {
				start, count := p[0], p[1]
				cursor := start == -1
				q := object{"filter": "active eq true", "sortBy": "emails.value", "count": count}
				if cursor {
					q["cursor"] = ""
				} else {
					q["startIndex"] = start
				}
				if desc {
					q["sortOrder"] = "descending"
				}
				switch fields {
				case "include":
					q["attributes"] = []string{"UserName", "password"}
				case "exclude":
					q["excludedAttributes"] = []string{"id", "active", "schemas"}
				case "nested":
					q["attributes"] = []string{"emails.value"}
				}
				makePage := func(offset int, token string) string {
					page := object{"schemas": []string{list}, "totalResults": len(ids)}
					if count <= 0 {
						return encode(page)
					}
					last := min(len(ids), offset+count)
					items := []object{}
					for j := offset; j < last; j++ {
						items = append(items, render(ids[j]))
					}
					page["Resources"] = items
					page["itemsPerPage"] = len(items)
					if !cursor {
						page["startIndex"] = offset + 1
					} else if last < len(ids) {
						page["nextCursor"] = token
					}
					return encode(page)
				}
				out := makePage(max(0, start-1), "one")
				if cursor && count < len(ids) {
					out += "|" + makePage(count, "two")
				}
				cases = append(cases, encode(q))
				want = append(want, out)
			}
		}
	}
	for _, c := range [][2]string{
		{`{"cursor":"","count":-1}`, "invalidCount"},
		{`{"cursor":"","startIndex":1}`, "invalidCursor"},
		{`{"count":1001}`, "invalidCount"},
		{`{"cursor":"unissued"}`, "invalidCursor"},
		{`{"startIndex":1.5}`, "invalidValue"},
		{`{"count":1,"COUNT":2}`, "invalidValue"},
		{`{"attributes":["userName..value"]}`, "invalidPath"},
		{`{"filter":"password pr"}`, "sensitive"},
		{`{"sortBy":"PaSsWoRd","count":0}`, "sensitive"},
	} {
		cases = append(cases, c[0])
		want = append(want, c[1])
	}
	t.Logf("checking %d SCIM queries in each execution mode", len(cases))
	checkLineApplication(t, code, cases, want)
}
