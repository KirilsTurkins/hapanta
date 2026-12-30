package qualification

import (
	"bytes"
	"debug/pe"
	"path/filepath"
	"regexp"
	"slices"
	"sort"
	"strconv"
	"testing"
)

// The previous compiler may allocate different offsets and have different
// symbol sets. Attribute differences to individual functions by name, keeping
// each instruction, its addend and its symbolic branch or helper target.
// The stricter current source/release comparison still checks raw offsets.
type codeBody struct {
	start      uint32
	text       []byte
	references []fixup
}

func functionMap(t *testing.T, path string) map[string]codeBody {
	t.Helper()
	code, refs := loadSection(t, path, ".text")
	f, err := pe.Open(path)
	requireMeasurement(t, err)
	defer f.Close()
	var symbols []*pe.Symbol
	for _, s := range f.Symbols {
		if s.Type == 0x20 && s.SectionNumber == 1 {
			symbols = append(symbols, s)
		}
	}
	sort.Slice(symbols, func(i, j int) bool { return symbols[i].Value < symbols[j].Value })
	if len(symbols) == 0 || symbols[0].Value != 0 {
		t.Fatal("unaccounted code prefix", path)
	}
	sort.Slice(refs, func(i, j int) bool { return refs[i].Offset < refs[j].Offset })
	bodies := map[string]codeBody{}
	for i, s := range symbols {
		begin, end := s.Value, uint32(len(code))
		if i+1 < len(symbols) {
			end = symbols[i+1].Value
		}
		if _, ok := bodies[s.Name]; ok || end <= begin || int(end) > len(code) {
			t.Fatal("invalid code boundary", s.Name)
		}
		body := codeBody{start: begin, text: code[begin:end]}
		for len(refs) > 0 && refs[0].Offset < end {
			r := refs[0]
			if r.Offset < begin {
				t.Fatal("orphaned relocation")
			}
			r.Offset -= begin
			if r.Section == 1 {
				r.Target = 0
			}
			body.references = append(body.references, r)
			refs = refs[1:]
		}
		bodies[s.Name] = body
	}
	if len(refs) > 0 {
		t.Fatal("unaccounted relocations")
	}
	return bodies
}

type objectDifference struct {
	Renumbered, NumberShift           int
	Unchanged, Moved                  int
	Added, Removed, Bytes, References []string
}

func objectChanges(a, b map[string]codeBody) objectDifference {
	var d objectDifference
	for k, x := range a {
		y, ok := b[k]
		if !ok {
			d.Removed = append(d.Removed, k)
			continue
		}
		if x.start != y.start {
			d.Moved++
		}
		same := bytes.Equal(x.text, y.text)
		if !same {
			d.Bytes = append(d.Bytes, k)
		}
		if !slices.Equal(x.references, y.references) {
			d.References = append(d.References, k)
		} else if same {
			d.Unchanged++
		}
	}
	for k := range b {
		if _, ok := a[k]; !ok {
			d.Added = append(d.Added, k)
		}
	}
	for _, s := range [][]string{d.Added, d.Removed, d.Bytes, d.References} {
		sort.Strings(s)
	}
	return d
}

// Pruning more source-only declarations can shift all following generated
// numbers. Require equal body counts, the same emission order, identical
// prefixes/suffixes and one constant shift. Keep checking each relocation
// destination, including calls between two anonymous bodies. This only
// affects diagnostics against the old compiler, never the parity gate.
var generatedNumber = regexp.MustCompile(`^(\$[a-zA-Z_]+_)([0-9]+)(\$.*)?$`)

func alignedChanges(before, now map[string]codeBody) objectDifference {
	if len(before) != len(now) {
		return objectChanges(before, now)
	}
	names := func(m map[string]codeBody) []string {
		var keys []string
		for k := range m {
			keys = append(keys, k)
		}
		sort.Slice(keys, func(i, j int) bool { return m[keys[i]].start < m[keys[j]].start })
		return keys
	}
	x, y := names(before), names(now)
	rename := map[string]string{}
	shift := 0
	for i, k := range x {
		if k == y[i] {
			continue
		}
		a, b := generatedNumber.FindStringSubmatch(k), generatedNumber.FindStringSubmatch(y[i])
		if a == nil || b == nil || a[1] != b[1] || a[3] != b[3] {
			return objectChanges(before, now)
		}
		u, ea := strconv.Atoi(a[2])
		v, eb := strconv.Atoi(b[2])
		if ea != nil || eb != nil || v == u || (shift != 0 && v-u != shift) {
			return objectChanges(before, now)
		}
		shift = v - u
		rename[y[i]] = k
	}
	if len(rename) < 2 {
		return objectChanges(before, now)
	}
	aligned := make(map[string]codeBody, len(x))
	for i, k := range x {
		body := now[y[i]]
		body.references = slices.Clone(body.references)
		for j := range body.references {
			r := &body.references[j]
			if name, ok := rename[r.Name]; ok && r.Section == 1 {
				r.Name = name
			}
		}
		aligned[k] = body
	}
	d := objectChanges(before, aligned)
	d.Renumbered, d.NumberShift = len(rename), shift
	return d
}

func compareSnapshot(t *testing.T, dir string) objectDifference {
	t.Helper()
	before := functionMap(t, filepath.Join(dir, "snapshot.obj"))
	now := functionMap(t, filepath.Join(dir, "source-host.obj"))
	diff := alignedChanges(before, now)
	if diff.Renumbered != 0 {
		t.Logf("%s: aligned %d generated names, uniform shift %+d", filepath.Base(dir), diff.Renumbered, diff.NumberShift)
	}
	t.Logf("%s snapshot to current: %d unchanged bodies, %d changed byte sequences, %d changed symbolic fixup lists, %d added, %d removed",
		filepath.Base(dir), diff.Unchanged, len(diff.Bytes), len(diff.References), len(diff.Added), len(diff.Removed))
	return diff
}

func TestReleaseBodyAlignment(t *testing.T) {
	program := func(a, b, callee string) map[string]codeBody {
		return map[string]codeBody{
			a: {start: 0, text: []byte{0xc3}},
			b: {start: 1, text: []byte{0xe8, 0, 0, 0, 0}, references: []fixup{{Offset: 1, Section: 1, Name: callee}}},
		}
	}
	x := program("$body_20", "$body_24$values", "$body_20")
	y := program("$body_11", "$body_15$values", "$body_11")
	if d := alignedChanges(x, y); d.Renumbered != 2 || d.NumberShift != -9 || d.Unchanged != 2 {
		t.Fatal("missed uniform shift", d)
	}
	if d := alignedChanges(x, program("$body_11", "$body_15$values", "$body_15$values")); d.Unchanged != 1 || !slices.Equal(d.References, []string{"$body_24$values"}) {
		t.Fatal("ignored changed call", d)
	}
	if d := alignedChanges(x, program("$body_11", "$body_17$values", "$body_11")); d.Renumbered != 0 || len(d.Removed) != 2 {
		t.Fatal("matched inconsistent numbering", d)
	}
}

func TestReleaseObjectChanges(t *testing.T) {
	f := codeBody{start: 10, text: []byte{0xe8, 0, 0, 0, 0}, references: []fixup{{Offset: 1, Name: "operation"}}}
	x := map[string]codeBody{"entry": f, "kernel": f}
	if d := objectChanges(x, x); d.Unchanged != 2 || d.Moved != 0 {
		t.Fatal("self comparison", d)
	}
	y := map[string]codeBody{"entry": {start: 0, text: f.text, references: []fixup{{Offset: 1, Name: "other"}}}}
	d := objectChanges(x, y)
	if d.Unchanged != 0 || d.Moved != 1 || !slices.Equal(d.References, []string{"entry"}) || !slices.Equal(d.Removed, []string{"kernel"}) || len(d.Bytes) != 0 {
		t.Fatal("missed loss of kernel or changed callee", d)
	}
}
