package app

import (
	"fmt"
	"strings"
	"testing"
)

func testShapeQueries(t *testing.T) {
	const helpers = `Rank x ← ≢ ⍴ x
Labels x ← ≢ @ x
First x ← (⍴ x)[0]
Last x ← (⍴ x)[¯1]
i SizeAt x ← (⍴ x)[i]
i LabelAt x ← (@ x)[i]
Shared x ←
    dims ← ⍴ x
    ⟨all: dims, n: ≢ dims, first: dims[0]⟩
⎕ Saved item ←
    x ← item.data
    _ ← ⎕ std.io.console.Print "entered"
    (⍴ x)[item.key]
`
	var tests strings.Builder
	n := 0
	check := func(want, expr string) {
		fmt.Fprintf(&tests, "⎕ std.io.console.Print (%s) ≡ (%s)\n", want, expr)
		n++
	}
	for _, pair := range [][2]string{
		{"0", "Rank 17"}, {"0", "Rank \"text\""}, {"0", "Rank ⟨x: 4⟩"},
		{"1", "Rank b\"\""}, {"1", "Rank true‿false"}, {"1", "Rank ℤ[·]"},
		{"2", "Rank ℤ[row:·,col:3]"}, {"2", "Labels ℤ[row:·,col:3]"},
		{"0", "Labels 1‿2"}, {"0", "Labels b\"abc\""},
		{"0", "First b\"\""}, {"3", "Last 9‿8‿7"},
		{"3", "Last 2‿3 ⍴ b\"abcdef\""}, {"2", "First 2‿3 ⍴ b\"abcdef\""},
		{"3", "¯1i64 SizeAt 2‿3 ⍴ b\"abcdef\""}, {"2", "0u8 SizeAt 2‿3 ⍴ b\"abcdef\""},
		{"ℤ", "1 SizeAt ℤ[row:·,col:3]"}, {"ℤ", "First ℤ[row:2,col:·]"}, {"ℤ", "Last ℤ[row:·,col:3]"},
		{"2", "0u32 SizeAt [1‿2 ⋄ 3‿4]"}, {"3", "1u64 SizeAt ℤ[row:2,col:3]"},
		{"\"row\"", "0 LabelAt ℤ[row:·,col:3]"}, {"\"col\"", "¯1 LabelAt [1‿2 ⋄ 3‿4]@[row,col]"},
		{"⟨all: 2‿3, n: 2, first: 2⟩", "Shared 2‿3 ⍴ b\"abcdef\""},
		{"2‿3", "true‿true SizeAt [1‿2‿3 ⋄ 4‿5‿6]"},
		{"\"row\"‿\"col\"", "true‿true LabelAt [1‿2 ⋄ 3‿4]@[row,col]"},
	} {
		check(pair[0], pair[1])
	}
	for rank := 1; rank <= 6; rank++ {
		var dims, labels []string
		size := 1
		for i := 1; i <= rank; i++ {
			size *= i
			dims = append(dims, fmt.Sprint(i))
			labels = append(labels, fmt.Sprintf("d%d", i))
		}
		value := fmt.Sprintf("(%s ⍴ ⍳ %d)@[%s]", strings.Join(dims, "‿"), size, strings.Join(labels, ","))
		check(fmt.Sprint(rank), "Rank "+value)
		check(fmt.Sprint(rank), "Labels "+value)
		for i, axis := range labels {
			for _, key := range []string{fmt.Sprint(i), fmt.Sprintf("¯%d", rank-i)} {
				check(dims[i], key+" SizeAt "+value)
				check(fmt.Sprintf("%q", axis), key+" LabelAt "+value)
			}
		}
	}
	tests.WriteString(`result ← ⎕ Saved ⟨key: ¯1, data: [1‿2‿3 ⋄ 4‿5‿6]⟩
⎕ std.io.console.Print 3 ≡ result
`)
	app := source(t, helpers+tests.String())
	plan := run(t, "explain", app, "--ir")
	for _, name := range []string{"Rank", "Labels", "First", "Last", "SizeAt", "LabelAt", "Saved"} {
		requireText(t, plan, name+"  direct shape queries=1")
	}
	excludeText(t, plan, "Shared  direct shape queries=")
	want := strings.Fields(strings.Repeat("true ", n) + "entered true")
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
	compareFaults(t, helpers+`Bad n ←
    n ≡ "0" : First 17
    n ≡ "1" : 2 SizeAt [1‿2 ⋄ 3‿4]
    n ≡ "2" : ¯3 SizeAt [1‿2 ⋄ 3‿4]
    n ≡ "3" : 0 LabelAt b"abc"
    n ≡ "4" : 2 LabelAt [1‿2 ⋄ 3‿4]@[row,col]
    18446744073709551615u64 SizeAt 1‿2
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    ⎕ std.io.console.Print Bad env.argv[0]
`, 6, "program.hap")
}
