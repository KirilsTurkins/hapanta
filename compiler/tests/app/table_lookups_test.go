package app

import (
	"fmt"
	"math/rand"
	"slices"
	"strings"
	"testing"
)

func TestTableLookups(t *testing.T) {
	t.Run("intervals", testIntervalVectors)
	t.Run("mappings", testSparseExpansion)
	t.Run("fallback", testTableFallback)
	t.Run("faults", testTableFaults)
}

func testIntervalVectors(t *testing.T) {
	rng := rand.New(rand.NewSource(711))
	var code strings.Builder
	code.WriteString(`"interval lookups" ⊨
    labels ← ["name"] @ 7u8‿9u8‿22u8
    keys ← 1i32‿3i32
    labels[keys ⍋ 2i32] ≡ 9u8
    labels[keys ⍋ (["request"] @ 1i32‿9i32)] ≡ ["name"] @ 7u8‿22u8
    (labels[keys ⍋ 0 ↑ keys]) ≡ 0 ↑ labels
    (labels[(0 ↑ keys) ⍋ keys]) ≡ ["name"] @ 7u8‿7u8
    flags ← false‿true‿false
    floats ← 2f64‿¯0f64‿7f64
    flags[keys ⍋ 0i32‿1i32‿2i32] ≡ false‿false‿true
    floats[keys ⍋ 1i32‿3i32‿4i32] ≡ floats
    words ← "low"‿"middle"‿"high"
    words[keys ⍋ 3i32‿0i32] ≡ "middle"‿"low"
    (⍳ 3)[keys ⍋ 9i32] ≡ 2
`)
	for index, f := range integerForms() {
		low, high := f.bounds()
		keys := []uint64{low, low, 1, 1, high}
		for range 64 {
			keys = append(keys, rng.Uint64()&f.mask())
		}
		probes := append(slices.Clone(keys), low, high)
		for range 128 {
			probes = append(probes, rng.Uint64()&f.mask())
		}
		out := integerForms()[(index+3)%8]
		table := make([]uint64, len(keys)+1)
		for j := range table {
			table[j] = rng.Uint64() & out.mask()
		}
		for _, down := range []bool{false, true} {
			glyph := "⍋"
			if down {
				glyph = "⍒"
			}
			less := func(a, b uint64) bool {
				if down {
					return f.less(b, a)
				}
				return f.less(a, b)
			}
			slices.SortFunc(keys, func(a, b uint64) int {
				if less(a, b) {
					return -1
				}
				if less(b, a) {
					return 1
				}
				return 0
			})
			expected := make([]uint64, len(probes))
			for j, q := range probes {
				n := 0
				for _, k := range keys {
					if less(k, q) {
						n++
					}
				}
				expected[j] = table[n]
			}
			fmt.Fprintf(&code, "\"%s to %s %s\" ⊨\n    ticks ← %s\n    prices ← %s\n    probes ← %s\n    prices[ticks %s probes] ≡ %s\n", f.name, out.name, glyph, f.strand(keys), out.strand(table), f.strand(probes), glyph, out.strand(expected))
		}
	}
	app := source(t, code.String())
	requireText(t, run(t, "explain", app, "--tests", "--ir"), "hp_interval_up", "hp_interval_down")
	for _, mode := range bothModes {
		run(t, append([]string{"test", app}, mode...)...)
	}
}

const sparseMap = `a Merge b ← ⊂ (⊃ a) , ⊃ b
mapping Map data ←
    values ← mapping.values
    offsets ← mapping.edges
    ticks ← mapping.keys
    Translate code∷u32 ←
        i ← ticks ⍋ code
        ticks[i] ≠ code : ⊂ [code]
        ⊂ values[offsets[i]…offsets[i + 1]]
    ⊃ Merge/₂ Translate data
`

func testSparseExpansion(t *testing.T) {
	rng := rand.New(rand.NewSource(1403))
	var app strings.Builder
	for j, f := range integerForms() {
		shape := integerForms()[2*(j%4)]
		low, high := f.bounds()
		keys := []uint64{low, 1, 1, 2, 4, 5, 7, 8, 10, 15, high}
		edges := []uint64{0, 2, 2, 3, 6, 6, 9, 10, 10, 11, 13}
		points := make([]uint64, 13)
		for k := range points {
			points[k] = rng.Uint64() & f.mask()
		}
		probes := []uint64{low, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15}
		for range 120 {
			probes = append(probes, uint64(rng.Intn(35)))
		}
		var want []uint64
		for _, q := range probes {
			i := slices.Index(keys, q)
			if i < 0 {
				want = append(want, q)
			} else {
				want = append(want, points[edges[i]:edges[i+1]]...)
			}
		}
		code := strings.Replace(sparseMap, "∷u32", "∷"+f.name, 1)
		if j%2 == 1 {
			code = strings.Replace(code, "Merge/₂", "Merge/", 1)
		}
		code = strings.NewReplacer("Map", "Map"+f.name, "Merge", "Merge"+f.name).Replace(code)
		app.WriteString(code)
		fmt.Fprintf(&app, "m%s ← ⟨keys: %s, edges: %s, values: %s⟩\n", f.name, f.strand(keys), shape.strand(edges), f.strand(points))
		fmt.Fprintf(&app, "⎕ std.io.console.Print (m%s Map%s %s) ≡ %s\n", f.name, f.name, f.strand(probes), f.strand(want))
		fmt.Fprintf(&app, "⎕ std.io.console.Print (m%s Map%s [%s]) ≡ %s\n", f.name, f.name, f.literal(1), f.strand(nil))
	}
	ir := verifyCells(t, app.String(), 2*len(integerForms()))
	for _, marker := range []string{"hp_sparse_tree", "hp_sparse_fold"} {
		if got := strings.Count(ir, marker); got != 4 {
			t.Fatalf("expected 4 instances of %s, got %d", marker, got)
		}
	}
}

func testTableFallback(t *testing.T) {
	const checks = `
values ← 15u32‿16u32‿17u32
keys ← 1u32‿3u32‿99u32
m ← ⟨keys: keys, edges: 0‿2‿3, values: values⟩
n ← ⟨keys: keys, edges: 0u8‿2u8‿255u8, values: values⟩
q ← ⟨keys: keys, edges: ¯2i8‿¯1i8‿3i8, values: values⟩
⎕ std.io.console.Print (m Map 1u32‿3u32) ≡ values
⎕ std.io.console.Print (n Map 1u32‿2u32) ≡ 15u32‿16u32‿2u32
⎕ std.io.console.Print (q Map 1u32‿2u32) ≡ 16u32‿2u32
`
	requireText(t, verifyCells(t, sparseMap+checks, 3), "hp_sparse_tree")
	bad := strings.Replace(sparseMap, "i + 1", "i + 2", 1)
	app := source(t, bad+checks)
	excludeText(t, run(t, "explain", app, "--ir"), "hp_sparse_tree")
}
func testTableFaults(t *testing.T) {
	compareFaults(t, sparseMap+`
Test id ←
    values ← 1u32‿2u32‿3u32
    keys ← 1u32‿3u32‿99u32
    m ← ⟨keys: keys, edges: 0u8‿2u8‿4u8, values: values⟩
    n ← ⟨keys: keys, edges: 2u8‿1u8‿3u8, values: values⟩
    id ≡ "0" : m Map 1u32‿3u32
    id ≡ "1" : m Map 1u32‿2u32‿99u32
    id ≡ "2" : m Map 1u32‿2u32‿101u32
    id ≡ "3" : n Map 0u32‿1u32
    id ≡ "4" : values[keys ⍋ 0u32‿101u32]
    id ≡ "5" : values[keys ⍋ 1i32‿2i32]
    id ≡ "6" : values[keys ⍋ 2‿1 ⍴ 3u32‿1u32]
    id ≡ "7" : m Map 0 ↑ keys
    m Map 1u8‿2u8
⎕ Main env ⇐
    printed ← ⎕ std.io.console.Print Test env.argv[0]
    0
`, 9, "")
}
