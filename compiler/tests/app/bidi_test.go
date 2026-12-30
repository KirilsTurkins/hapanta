package app

import (
	"bufio"
	"encoding/binary"
	"fmt"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

// Feed the official BidiCharacterTest data to the installed library in
// bounded batches. This API resolves one implicit line. The vectors using
// explicit formatting or boundary controls exercise the rejection policy.
func TestBidiCharacters(t *testing.T) {
	if *unicodeData == "" {
		t.Skip("requires Unicode data")
	}
	fn := filepath.Join(*unicodeData, "BidiCharacterTest.txt")
	file, err := os.Open(fn)
	if os.IsNotExist(err) {
		t.Skip("requires BidiCharacterTest.txt")
	}
	if err != nil {
		t.Fatal(err)
	}
	defer file.Close()
	dir := t.TempDir()
	var raw []byte
	push := func(x int) { raw = binary.BigEndian.AppendUint32(raw, uint32(x)) }
	files := []string{}
	flush := func() {
		name := fmt.Sprintf("%d.raw", len(files))
		if err := os.WriteFile(filepath.Join(dir, name), raw, 0600); err != nil {
			t.Fatal(err)
		}
		raw = raw[:0]
		files = append(files, name)
	}
	number := func(s string, radix int) int {
		n, err := strconv.ParseUint(strings.TrimSpace(s), radix, 32)
		if err != nil {
			t.Fatal(err)
		}
		return int(n)
	}
	row, valid, rejected, limits := 0, 0, 0, 0
	sc := bufio.NewScanner(file)
	for sc.Scan() {
		row++
		s, _, _ := strings.Cut(sc.Text(), "#")
		if strings.TrimSpace(s) == "" {
			continue
		}
		fields := strings.Split(s, ";")
		if len(fields) != 5 {
			t.Fatalf("bad BidiCharacterTest row %d", row)
		}
		var chars []int
		kind, at, depth := 0, 0, 0
		for _, h := range strings.Fields(fields[0]) {
			c := number(h, 16)
			// Unsupported classes present in this data set. Limit cases
			// are nested ASCII parentheses with no other bracket type.
			switch {
			case c >= 0x202a && c <= 0x202e || c >= 0x2066 && c <= 0x2069 ||
				c == 0x200b || c == 0x200d || c == 0x2060 || c == 9 || c == 0xad:
				if kind != 1 {
					kind, at = 1, len(chars)
				}
			case c == '(':
				depth++
				if depth == 64 && kind == 0 {
					kind, at = 2, len(chars)
				}
			case c == ')' && depth > 0:
				depth--
			}
			chars = append(chars, c)
		}
		push(row)
		push(len(chars))
		push(number(fields[1], 10))
		push(kind)
		push(at)
		push(number(fields[2], 10))
		for _, c := range chars {
			push(c)
		}
		switch kind {
		case 0:
			valid++
			for _, s := range fields[3:] {
				columns := strings.Fields(s)
				if len(columns) != len(chars) {
					t.Fatalf("missing positions at line %d", row)
				}
				for _, d := range columns {
					push(number(d, 10))
				}
			}
		case 1:
			rejected++
		case 2:
			limits++
		}
		if len(raw) >= 256*1024 {
			flush()
		}
	}
	if err := sc.Err(); err != nil {
		t.Fatal(err)
	}
	if len(raw) > 0 {
		flush()
	}
	if valid == 0 || rejected == 0 || limits == 0 {
		t.Fatal("missing bidi cases")
	}
	t.Logf("%d resolved, %d unsupported and %d bracket limits", valid, rejected, limits)
	env := installed(t)
	source := env.write(t, bidiApp)
	for i, mode := range bothModes {
		exe := env.build(t, source, fmt.Sprintf("bidi%d", i), append(mode, "--grant", "argv", "--grant", "files=read:"+dir)...)
		for _, name := range files {
			out, stderr := env.invoke(t, exe, "", 0, name)
			if strings.TrimSpace(out) != "0" || stderr != "" {
				t.Fatalf("BidiCharacterTest mode %d first mismatch at line %s (%s)", i, strings.TrimSpace(out), stderr)
			}
		}
	}
}

const bidiApp = loadOctetFiles + `
modes ← "ltr"‿"rtl"‿"auto"
rows Check i ←
    i = ≢ rows : 0
    line ← ⊥ rows[i]
    n ← ⊥ rows[i + 1]
    mode ← modes[⊥ rows[i + 2]]
    kind ← ⊥ rows[i + 3]
    at ← ⊥ rows[i + 4]
    first ← i + 6
    end ← first + n
    result ← mode std.text.bidi.Reorder text ⊥ rows[first…end]
    (kind = 1) ∧ result ≢ ⟨unsupported: at⟩ : line
    (kind = 2) ∧ result ≢ ⟨limit: at⟩ : line
    kind ≠ 0 : rows Check end
    ¬ ("visual" ⍙ result).exists : line
    result.visual.base ≠ ⊥ rows[i + 5] : line
    result.visual.levels ≢ ⊥ rows[end…(end + n)] : line
    result.visual.indices ≢ ⊥ rows[(end + n)…(end + 2 × n)] : line
    rows Check end + 2 × n

⎕ Main env ⇐
    data ← ⎕ env.files Contents env.argv[0]
    rows ← (u32 std.bytes.UnpackBig data).read
    ⎕ std.io.console.Print rows Check 0
`
