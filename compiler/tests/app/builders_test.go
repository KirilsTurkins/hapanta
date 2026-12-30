package app

import (
	"strings"
	"testing"
)

func TestBuilders(t *testing.T) {
	t.Run("aliases", testJoinAliases)
	t.Run("retained", testRetainedBuilders)
	t.Run("growth", testGrowth)
	t.Run("fault", testBuilderFailure)
}

func testJoinAliases(t *testing.T) {
	app := source(t, `Echo data ←
    prefix ← ¯1 ↓ data
    left ← prefix ⊣ 7
    right ← 8 ⊢ prefix
    changed ← prefix , [42]
    ⟨left: left, right: right, result: changed⟩
Keep data ←
    original ← 20 ↑ data
    snapshot ← original ⊣ 5
    shortened ← 3 ↑ original
    ⟨kept: ≢ snapshot, used: ≢ shortened⟩
⎕ std.io.console.Print Echo 10‿11‿12
⎕ std.io.console.Print Keep ⍳ 200
`)
	expected := []string{"⟨left: [10 11], result: [10 11 42], right: [10 11]⟩", "⟨kept: 20, used: 3⟩"}
	if ir := run(t, "explain", app, "--ir"); strings.Contains(ir, "hp_consume_join") || strings.Contains(ir, "hp_consume_take") {
		t.Fatalf("transferred a still live buffer\n%s", ir)
	}
	for _, flags := range [][]string{{"--no-opt"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

const buildLoop = `xs Build n ←
    n = 0 : xs
    (xs , [n]) Build n - 1
n Grow value ←
    n = 0 : value
    (n - 1) Grow value , "β"
`

func testRetainedBuilders(t *testing.T) {
	app := source(t, buildLoop+`xs Keep n ←
    saved ← ⟨prior: xs⟩
    next ← xs , [n]
    n = 1 : ⟨prior: saved.prior, value: next⟩
    next Keep n - 1
xs Capture n ←
    Prev arg ← xs
    next ← xs , [n]
    n = 1 : ⟨prior: Prev 0, value: next⟩
    next Capture n - 1
xs Matrix n ←
    n = 0 : xs
    (xs , 1‿2 ⍴ n‿n) Matrix n - 1
xs Objects n ←
    n = 0 : xs
    (xs , [⟨field: n⟩]) Objects n - 1
xs Boxes n ←
    n = 0 : xs
    (xs , [⊂ n]) Boxes n - 1
xs Double n ←
    n = 0 : xs
    (xs , xs) Double n - 1
initial ← [99]
⎕ std.io.console.Print initial Build 4
⎕ std.io.console.Print initial Keep 4
⎕ std.io.console.Print initial Capture 4
⎕ std.io.console.Print initial
⎕ std.io.console.Print 3 Grow "α"
⎕ std.io.console.Print , (1‿2 ⍴ 3‿4) Matrix 3
items ← [⟨field: 10⟩] Objects 4
⎕ std.io.console.Print items.field
boxed ← [⊂ "abc"] Boxes 4
⎕ std.io.console.Print ⊃ boxed[0]
⎕ std.io.console.Print ⊃ boxed[4]
⎕ std.io.console.Print ≢ initial Double 8
`)
	expected := []string{"[99 4 3 2 1]", "⟨prior: [99 4 3 2], value: [99 4 3 2 1]⟩", "⟨prior: [99 4 3 2], value: [99 4 3 2 1]⟩", "[99]", "αβββ", "[3 4 3 3 2 2 1 1]", "[10 4 3 2 1]", "abc", "1", "256"}
	ir := run(t, "explain", app, "--ir")
	// Counted builders have both a general body and a specialized loop.
	// Each owns one transfer. Aliasing the input on both sides forbids both.
	bodies := strings.Split(ir, "\nfunction ")[1:]
	for _, name := range []string{"Build", "Grow", "Keep", "Capture", "Matrix", "Objects", "Boxes", "Double",
		"Build iteration", "Matrix iteration", "Objects iteration", "Boxes iteration", "Double iteration"} {
		found := false
		for _, body := range bodies {
			line, _, _ := strings.Cut(body, "\n")
			if !strings.Contains(line, "\""+name+"\"") {
				continue
			}
			found = true
			want := 1
			if strings.HasPrefix(name, "Double") {
				want = 0
			}
			if got := strings.Count(body, "hp_tail_join "); got != want {
				t.Fatalf("%s has %d transfers, want %d\n%s", name, got, want, body)
			}
		}
		if !found {
			t.Fatalf("missing builder %s", name)
		}
	}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testGrowth(t *testing.T) {
	app := source(t, buildLoop+`values ← [0] Build 100000
⎕ std.io.console.Print ≢ values
⎕ std.io.console.Print +/ values
⎕ std.io.console.Print values[0‿1‿¯1]
⎕ std.io.console.Print ≢ std.text.Utf8 100000 Grow "x"
`)
	ir := run(t, "explain", app, "--ir")
	if !strings.Contains(ir, "hp_tail_join %2") || !strings.Contains(ir, "hp_tail_join %3") {
		t.Fatalf("both arguments should be eligible\n%s", ir)
	}
	checkLines(t, run(t, "run", app), []string{"100001", "5000050000", "[0 100000 1]", "200001"})
}

func testBuilderFailure(t *testing.T) {
	app := source(t, `xs Append n ←
    n = 0 : xs , ["x"]
    (xs , [n]) Append n - 1
⎕ std.io.console.Print [0] Append 132
`)
	actual := reject(t, "run", app)
	if ref := reject(t, "run", app, "--no-opt"); ref != actual || !strings.Contains(actual, "concatenation requires compatible arrays") {
		t.Fatalf("join diagnostic changed\n%s\n%s", actual, ref)
	}
}
