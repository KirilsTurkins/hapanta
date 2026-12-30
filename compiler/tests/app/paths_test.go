package app

import (
	"fmt"
	"math/rand"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"unicode/utf8"
)

// An independently implemented, Unicode scalar based specification.
// The library recognizes these boundaries by scanning UTF-8 bytes.
func pathError(path string, single bool) int {
	first := 0
	for _, part := range strings.Split(path, "/") {
		if part == "" || part == "." || part == ".." {
			return first
		}
		offset := first
		for _, r := range part {
			if r == '\\' || r == ':' || r == 0 {
				return offset
			}
			offset++
		}
		if offset == utf8.RuneCountInString(path) {
			return -1
		}
		if single || offset+1 == utf8.RuneCountInString(path) {
			return offset
		}
		first = offset + 1
	}
	panic("unreachable path")
}

// Model reference resolution with a stack, preserving the first error
// even if a later ".." would have erased a malformed segment.
func resolveFromBase(reference string) string {
	if strings.HasPrefix(reference, "/") {
		return "invalid:0"
	}
	stack := []string{"base"}
	start := 0
	for _, part := range strings.Split(reference, "/") {
		switch part {
		case "", ".":
		case "..":
			if len(stack) == 0 {
				return fmt.Sprintf("outside:%d", start)
			}
			stack = stack[:len(stack)-1]
		default:
			offset := start
			for _, r := range part {
				if r == '\\' || r == ':' || r == 0 {
					return fmt.Sprintf("invalid:%d", offset)
				}
				offset++
			}
			stack = append(stack, part)
		}
		start += utf8.RuneCountInString(part) + 1
	}
	return strings.Join(stack, "/")
}

const pathCheck = `Reference ⟨relative: path⟩ ←
    path ≡ ⟨⟩ : ""
    std.io.path.Render path
Reference ⟨outside: offset⟩ ← "outside:" , std.text.Show offset
Reference ⟨invalid: offset⟩ ← "invalid:" , std.text.Show offset

Expected s ← ⟨relative: ⟨segments: "/" std.text.Split s⟩⟩
Check ⟨state: n, item: line⟩ ←
    fields ← "|" std.text.Split line.text
    s ← fields[0]
    ⟨number: pathError⟩ ↞ ℤ std.math.number.Parse fields[1]
    ⟨number: appendError⟩ ↞ ℤ std.math.number.Parse fields[2]
    base ← ⟨segments: ["base"]⟩
    fields[3] ≢ Reference base std.io.path.Resolve s : ⟨stop: ⟨reference: n⟩⟩
    path ← std.io.path.Relative s
    appended ← base std.io.path.Append s
    expected ← Expected s
    (pathError < 0) ∧ path ≢ expected : ⟨stop: ⟨relative: n⟩⟩
    (pathError ≥ 0) ∧ path ≢ ⟨invalid: pathError⟩ : ⟨stop: ⟨error: n⟩⟩
    (appendError < 0) ∧ appended ≢ ⟨relative: ⟨segments: "base"‿s⟩⟩ : ⟨stop: ⟨single: n⟩⟩
    (appendError ≥ 0) ∧ appended ≢ ⟨invalid: appendError⟩ : ⟨stop: ⟨append: n⟩⟩
    ⟨continue: n + 1⟩

⎕ Read lines ← ⎕ lines std.task.stream.FoldUntil ⟨initial: 0, step: Check⟩
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "names", run: Read⟩
    log ← ⎕ std.io.console.Print reply
    0
`

func TestPathStates(t *testing.T) {
	names := []string{"", "a/", "/a", "a//b", "α/🚀:z", "🧩/.hidden", "a/.../b",
		"中/..", "aa/./", "a/.//", "α/β\\γ", "a𝄞🧩/🪐/c", "\x00", "🧩/\x00", "x/y\x00z"}
	var extend func(string, int)
	extend = func(s string, remaining int) {
		if remaining == 0 {
			names = append(names, s)
			return
		}
		for _, r := range "α.:/\\" {
			extend(s+string(r), remaining-1)
		}
	}
	for n := 1; n <= 4; n++ {
		extend("", n)
	}

	rng := rand.New(rand.NewSource(2613))
	alphabet := []rune("ab0/./.x:👋Ω中\\ è")
	for i := 0; i < 1200; i++ {
		path := make([]rune, 1+rng.Intn(47))
		for j := range path {
			path[j] = alphabet[rng.Intn(len(alphabet))]
		}
		names = append(names, string(path))
	}
	for range 480 {
		var segments []string
		parts := []string{".", "..", "..", "a", "a", "β", "🚀", "", "...", "b", "中", "bad:input"}
		for n := rng.Intn(80); n > 0; n-- {
			segments = append(segments, parts[rng.Intn(len(parts))])
		}
		names = append(names, strings.Join(segments, "/"))
	}
	names = append(names, strings.Repeat("data/../", 1024)+"finish", strings.Repeat("λ/", 1024)+"x")
	var data strings.Builder
	for _, name := range names {
		fmt.Fprintf(&data, "%s|%d|%d|%s\n", name, pathError(name, false), pathError(name, true), resolveFromBase(name))
	}
	program := source(t, pathCheck)
	dir := filepath.Dir(program)
	save(t, filepath.Join(dir, "names"), data.String())
	ir := run(t, "explain", program, "--grant", "files=read:"+dir, "--ir")
	if !strings.Contains(ir, "transition rows=") {
		t.Fatalf("no compiled path scanner\n%s", ir)
	}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		args := append([]string{"run", program, "--grant", "files=read:" + dir}, flags...)
		result := strings.TrimSpace(run(t, args...))
		if result != fmt.Sprintf("⟨finished: %d⟩", len(names)) {
			start := strings.LastIndex(result, ": ")
			if start >= 0 {
				i, err := strconv.Atoi(strings.TrimRight(result[start+2:], "⟩"))
				if err == nil && i >= 0 && i < len(names) {
					t.Fatalf("%v returned %s for %q", flags, result, names[i])
				}
			}
			t.Fatalf("%v returned %s", flags, result)
		}
	}
	t.Logf("%d paths, appends and normalized references matched including Unicode error offsets", len(names))
}
