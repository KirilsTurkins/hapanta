package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"flag"
	"fmt"
	"math/rand"
	"path/filepath"
	"strings"
	"testing"
	"unicode/utf8"
)

var utf8Baseline = flag.String("utf8-baseline", "", "optional previous compiler for library decoding")

func TestCheckedText(t *testing.T) {
	t.Run("bytes", testCheckedBytes)
	t.Run("prefixes", testUTF8Prefixes)
	t.Run("renaming", testTextRenaming)
	t.Run("errors", testCheckedTextErrors)
}

const renameText = `Read raw ←
    trial ← text ⍕ raw
    found ← "packed" ⍙ trial
    found.exists : ⟨message: found.value⟩
    ⟨offset: trial.mismatch⟩
`

func testCheckedBytes(t *testing.T) {
	var data, ends, bad []byte
	ends = binary.BigEndian.AppendUint32(ends, 0)
	count, valid := 0, 0
	add := func(b []byte) {
		data = append(data, b...)
		ends = binary.BigEndian.AppendUint32(ends, uint32(len(data)))
		offset := -1
		for i := 0; i < len(b); {
			r, n := utf8.DecodeRune(b[i:])
			if r == utf8.RuneError && n == 1 {
				offset = i
				break
			}
			i += n
		}
		if offset < 0 {
			valid++
		}
		bad = binary.BigEndian.AppendUint32(bad, uint32(offset))
		count++
	}
	add(nil)
	for a := range 256 {
		add([]byte{byte(a)})
		for b := range 256 {
			add([]byte{byte(a), byte(b)})
		}
	}
	for a := 0xe0; a <= 0xf5; a++ {
		for b := range 256 {
			full := []byte{byte(a), byte(b), 0x80}
			if a >= 0xf0 {
				full = append(full, 0xbf)
			}
			add(full)
			add(full[:len(full)-1])
			full[len(full)-1] = 0x7f
			add(full)
		}
	}
	rng := rand.New(rand.NewSource(7341))
	for _, n := range []int{0, 1, 7, 8, 15, 16, 31, 32, 63, 64, 127, 128, 255, 256, 1023, 16384, 65535, 65536} {
		for delta := -3; delta <= 3; delta++ {
			head := bytes.Repeat([]byte{'a'}, max(0, n+delta))
			for _, tail := range []string{"", "🌊λ", "�", "\x00", "\x80", "\xc0\x80", "\xc3", "\xed\xa0\x80", "\xf4\x90\x80\x80", "aΦ\xf0\x9f\x8c"} {
				add(append(head, tail...))
			}
		}
	}
	for range 1200 {
		b := make([]byte, rng.Intn(129))
		rng.Read(b)
		for i := range rng.Intn(len(b) + 1) {
			b[i] &= 127
		}
		add(b)
	}
	labels := t.TempDir()
	save(t, filepath.Join(labels, "bytes"), string(data))
	save(t, filepath.Join(labels, "ends"), string(ends))
	save(t, filepath.Join(labels, "bad"), string(bad))
	const scan = `
data Verify i ←
    i = ≢ data.bad : ¯1
    value ← data.input[data.ends[i]…data.ends[i + 1]]
    offset ← data.bad[i]
    reply ← std.text.FromUtf8 value
    ok ← offset = 4294967295u32
    ok ≠ ("decoded" ⍙ reply).exists : i
    ¬ ok ∨ reply ≡ ⟨invalid: ⊥ offset⟩ : i
    NOTCHECKED
    ¬ ok : data Verify i + 1
    value ≢ ⊤ reply.decoded : i
    data Verify i + 1

⎕ Main env ⇐
    raw ← ⎕ env.files Contents "bytes"
    edges ← ⎕ env.files Contents "ends"
    positions ← ⎕ env.files Contents "bad"
    index ← u32 ⊥ %d‿4 ⍴ edges
    bad ← u32 ⊥ %d‿4 ⍴ positions
    ⎕ std.io.console.Print ⟨bad: bad, ends: index, input: raw⟩ Verify 0
`
	const compare = `⟨decoded: word⟩ Check pair ← (pair.first ≡ ⟨packed: word⟩) ∧ pair.second ≡ ⟨message: word⟩
⟨invalid: i⟩ Check pair ← (pair.first ≡ ⟨mismatch: i⟩) ∧ pair.second ≡ ⟨offset: i⟩
`
	for _, compiler := range []string{tool(t), *utf8Baseline} {
		if compiler == "" {
			continue
		}
		modes := bothModes
		prefix, validate := "", ""
		if compiler == tool(t) {
			prefix = renameText + compare
			validate = `packed ← text ⍕ value
    renamed ← Read value
    ¬ reply Check ⟨first: packed, second: renamed⟩ : i`
		} else {
			modes = modes[:1]
		}
		script := loadOctetFiles + prefix + fmt.Sprintf(strings.Replace(scan, "NOTCHECKED", validate, 1), count+1, count)
		app := source(t, script)
		for _, mode := range modes {
			result := execute(t, false, compiler, append([]string{"run", app, "--grant", "files=read:" + labels}, mode...)...)
			if strings.TrimSpace(result) != "-1" {
				t.Fatalf("first mismatched UTF-8 sample %s", result)
			}
		}
	}
	t.Logf("%d samples including %d valid sequences", count, valid)
}

// Cross the two shuffle lanes and the end of the last readable block.
// Go's decoder supplies the first invalid sequence offset independently.
func testUTF8Prefixes(t *testing.T) {
	const program = `ParseUtf8 raw ←
    trial ← text ⍕ raw
    found ← "packed" ⍙ trial
    found.exists : ⟨message: found.value⟩
    ⟨offset: trial.mismatch⟩
Good raw ← ("message" ⍙ ParseUtf8 raw).exists
Decode raw ← text ⊥ raw
Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    reply ← ParseUtf8 raw
    ok ← ("message" ⍙ reply).exists
    ok ≠ Good raw : "tag"
    ¬ ok : ⍕ reply.offset
    (⊤ reply.message) ≢ raw : "bytes"
    (Decode raw) ≢ reply.message : "decode"
    "ok"
`
	var inputs, want []string
	add := func(s []byte) {
		expected := "ok"
		for i := 0; i < len(s); {
			r, n := utf8.DecodeRune(s[i:])
			if r == utf8.RuneError && n == 1 {
				expected = fmt.Sprint(i)
				break
			}
			i += n
		}
		inputs = append(inputs, hex.EncodeToString(s))
		want = append(want, expected)
	}
	for _, n := range []int{1, 15, 16, 30, 31, 32, 33, 34, 62, 63, 64, 65, 66, 95, 96, 97, 128, 255, 513, 2048} {
		add(bytes.Repeat([]byte{'a'}, n))
		mixed := bytes.Repeat([]byte("λÄ𐐒🌊€Z"), n/10+1)
		add(mixed[:n])
		add(mixed)
	}
	for lane := range 32 {
		prefix := strings.Repeat("a", lane+32)
		for _, seq := range []string{"\x00", "\x7f", "\x80", "\xbf", "\xc0\x80", "\xc1\xbf", "\xc2\x80", "\xdf\xbf",
			"\xe0\x9f\xbf", "\xe0\xa0\x80", "\xed\x9f\xbf", "\xed\xa0\x80", "\xef\xbf\xbd",
			"\xf0\x8f\xbf\xbf", "\xf0\x90\x80\x80", "\xf4\x8f\xbf\xbf", "\xf4\x90\x80\x80", "\xf5\x80\x80\x80",
			"\xff", "\xc2A", "\xe1\x80A", "\xf1\x80\x80A", "\xc2\xc2\x80", "\xf0\x90\xc2\x80",
			"xλ🌊€", "\xc2", "\xe0\xa0", "\xf0\x90\x80"} {
			add([]byte(prefix + seq))
			add([]byte(prefix + seq + strings.Repeat("ωǨ𐐷d", 7) + "\x80"))
		}
	}
	rng := rand.New(rand.NewSource(44145))
	for range 256 {
		raw := make([]byte, 0, 320)
		for len(raw) < 220 {
			raw = utf8.AppendRune(raw, rune(rng.Intn(0x110000)))
		}
		add(raw)
		raw[rng.Intn(len(raw))] = byte(rng.Intn(256))
		add(raw)
	}
	plan := checkLineModes(t, tool(t), program, inputs, want, cpuModes)
	if strings.Contains(run(t, "host"), "AVX2=1") {
		// The wrapper can be inlined into Evaluate. Test the final
		// validation sites as well as all three lowered operations.
		requireText(t, plan, "hp_utf8 ", "hp_decode ", "hp_utf8_test ", "Good  AVX2 UTF-8 prefixes=1", "Evaluate  AVX2 UTF-8 prefixes=")
	}
	t.Logf("verified offsets and decoded bytes for %d inputs", len(inputs))
}

func testTextRenaming(t *testing.T) {
	app := source(t, renameText+formatRows+variableBits+`
Second bytes ←
    result ← Read bytes
    old ← "message" ⍙ result
    old.exists : ⟨datum: old.value⟩
    ⟨fault: result.offset⟩
Shift bytes ←
    result ← text ⍕ bytes
    old ← "packed" ⍙ result
    old.exists : ⟨message: old.value⟩
    ⟨offset: result.mismatch + 1⟩
Changed bytes ←
    result ← text ⍕ bytes
    old ← "packed" ⍙ result
    old.exists : ⟨message: (old.value , "!")⟩
    ⟨offset: result.mismatch⟩
samples ← 3‿1 ⍴ 0u8‿15u8‿255u8
Append tail ← Second (, Pack⍤1 samples) , tail
RenderChecked bytes ← (Second , Pack⍤1 ((≢ bytes)‿1 ⍴ bytes)).datum
Escaped data ← Read ⊃ Glue/ Only data
PieceWord entry ← (Second ⊃ entry).datum
Good bytes ← ("datum" ⍙ Second bytes).exists
Bad bytes ← ("offset" ⍙ Read bytes).exists
Other bytes ← ("other" ⍙ Read bytes).exists

⎕ std.io.console.Print Read b""
⎕ std.io.console.Print Append 195u8‿169u8
⎕ std.io.console.Print Append 0u8‿255u8
⎕ std.io.console.Print Append 195u8‿169u8‿226u8
⎕ std.io.console.Print RenderChecked 0u8‿15u8‿255u8
⎕ std.io.console.Print Escaped 65u8‿255u8‿66u8
⎕ std.io.console.Print "|" std.text.Join PieceWord¨ b"/" ⊆ b"/a/b//"
⎕ std.io.console.Print Good 0u8‿195u8‿169u8
⎕ std.io.console.Print Bad 0u8‿195u8
⎕ std.io.console.Print Other b"a"
⎕ std.io.console.Print Shift 0u8‿195u8
⎕ std.io.console.Print Changed b"a"
⎕ std.io.console.Print (text ⍕ ⊤ "🚁").packed
`)
	ir := run(t, "explain", app, "--ir")
	requireText(t, ir, "hp_block_text ", "hp_ascii_rank ", "hp_expand_fold_text ", "hp_segment_text ", "hp_utf8_test ")
	excludeText(t, ir, "hp_std_text_FromUtf8")
	for _, mode := range []string{"--sse2", "--scalar", "--no-opt"} {
		excludeText(t, run(t, "explain", app, "--ir", mode), "AVX2 UTF-8 prefixes=")
	}
	want := []string{"⟨message: ⟩", "⟨datum: aaapppé⟩", "⟨fault: 7⟩", "⟨fault: 8⟩",
		"aaappp", "⟨message: A??B⟩", "|a|b||", "true", "true", "false", "⟨offset: 2⟩", "⟨message: a!⟩", "🚁"}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", app}, mode...)...), want)
	}
}

func testCheckedTextErrors(t *testing.T) {
	compareFaults(t, renameText+`
Try i ←
    i ≡ "0" : text ⍕ 0u8
    i ≡ "1" : text ⍕ (b"abc")@[axis]
    i ≡ "2" : Read 1‿2
    i ≡ "3" : Read 2‿2 ⍴ b"abcd"
    i ≡ "4" : ("message" ⍙ Read 1).exists
    i ≡ "5" : (Read 0u8‿255u8).message
    i ≡ "6" : text ⍕ "abcdef"
    i ≡ "7" : Read u8[·]
    i ≡ "8" : std.text.FromUtf8 0u8
    i ≡ "9" : (std.text.FromUtf8 0u8‿255u8).decoded
    0
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 10, "")
}
