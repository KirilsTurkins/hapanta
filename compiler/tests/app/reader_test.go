package app

import (
	"bytes"
	"encoding/hex"
	"math/rand"
	"os"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
)

func testWorkflowFiles(t *testing.T) {
	env := installed(t)
	src := fixture(t, "cases/system/readers")
	// The scalar straddles the native input provider's 16 KiB block boundary.
	payload := strings.Repeat("x", 16383) + "🪐" + strings.Repeat("λ", 8192)
	for _, opts := range bothModes {
		name := "framed" + strings.Join(opts, "")
		tree := directory(t, env.work, name)
		save(t, filepath.Join(tree, "source.dat"), payload)
		save(t, filepath.Join(tree, "bad"), "xx\xee")
		save(t, filepath.Join(tree, "zero"), "old")
		save(t, filepath.Join(tree, "answer"), "old")
		app := env.build(t, src, name, append(opts, "--grant", "argv", "--grant", "files=rw:"+tree)...)
		out, err := env.invoke(t, app, "", 0, "files")
		if out != "0\n" || err != "" {
			t.Fatalf("file application returned %q, stderr %q", out, err)
		}
		want := map[string]string{
			"source.dat": payload, "source.copy": payload, "answer": payload,
			"bad": "xx\xee", "zero": "", "binary": "\x00\xff\x80",
		}
		for file, data := range want {
			if actual := read(t, filepath.Join(tree, file)); string(actual) != data {
				t.Errorf("%s bytes differ, got %d bytes, want %d", file, len(actual), len(data))
			}
		}
		if items, err := os.ReadDir(tree); err != nil || len(items) != len(want) {
			t.Errorf("unexpected files after replacement %v (%v)", items, err)
		}
		if _, err := os.Stat(filepath.Join(env.work, "outside")); !os.IsNotExist(err) {
			t.Fatalf("unexpected outside file result %v", err)
		}
		// The complete chunk was already pulled. Even a buffered suffix
		// must be inaccessible once the callback's reader has expired.
		out, err = env.invoke(t, app, "", 1, "escape")
		if out != "" || !strings.Contains(err, "outside its scope") {
			t.Fatalf("delayed buffered read returned %q, stderr %q", out, err)
		}
	}
}

// The same logical packet crosses every possible split near the header,
// delimiter and end, followed by deterministic irregular chunking.
func testFrameBoundaries(t *testing.T) {
	const program = `Bytes data ← (std.bytes.Unhex data).bytes
⎕ Packet reader ←
    ⟨bytes: head⟩ ↞ ⎕ reader std.io.ReadExactly 3
    ⟨skipped: _⟩ ↞ ⎕ reader std.io.SkipExactly 2
    ⟨bytes: field⟩ ↞ ⎕ reader std.io.ReadUntil ⟨byte: 0u8, limit: 8192⟩
    ⟨bytes: rest⟩ ↞ ⎕ reader std.io.ReadAll 64
    (std.bytes.Hex head) , "|" , (std.bytes.Hex field) , "|" , std.bytes.Hex rest
⎕ Read lines ←
    ⟨item: line⟩ ↞ ⎕ lines std.task.stream.Next ⟨⟩
    chunks ← std.task.stream.From "," std.text.Split line.text
    data ← chunks std.task.stream.Map ⟨apply: Bytes⟩
    reply ← ⎕ data std.io.WithReader ⟨run: Packet⟩
    _ ← ⎕ std.io.console.Print reply
    ⎕ Read lines
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "frames", run: Read⟩
    reply ≡ ⟨end: ⟨⟩⟩ : 0
    1
`
	env := installed(t)
	src := env.write(t, program)
	rng := rand.New(rand.NewSource(160384))
	var inputs, expected []string
	add := func(body, rest string, size func() int) {
		const head = "\xff\x00\x02"
		var pieces []string
		for data := head + "\x00\x80" + body + "\x00" + rest; len(data) > 0; {
			n := min(len(data), size())
			pieces = append(pieces, hex.EncodeToString([]byte(data[:n])))
			data = data[n:]
		}
		inputs = append(inputs, strings.Join(pieces, ","))
		expected = append(expected, "ff0002|"+hex.EncodeToString([]byte(body))+"|"+hex.EncodeToString([]byte(rest)))
	}
	for split := 1; split <= 16; split++ {
		size := split
		add("λ🪐!", "\x00\xaa\xff", func() int { n := size; size = 16; return n })
	}
	for _, n := range []int{0, 1, 2, 3, 5, 15, 16, 29, 63, 64, 127, 128, 257, 1024, 8192} {
		body := make([]byte, n)
		for j := range body {
			body[j] = byte(1 + rng.Intn(255))
		}
		for _, k := range []int{0, 1, 64} {
			add(string(body), strings.Repeat("\x00", k), func() int { return 1 + rng.Intn(32) })
		}
	}
	add(strings.Repeat("x", 4096), "", func() int { return 1 })
	save(t, filepath.Join(env.work, "frames"), strings.Join(inputs, "\n")+"\n")
	for _, opts := range bothModes {
		app := env.build(t, src, "frames"+strings.Join(opts, ""), append(opts, "--grant", "files=read:"+env.work)...)
		out, err := env.invoke(t, app, "", 0)
		lines := strings.Split(strings.TrimSuffix(out, "\n"), "\n")
		if len(lines) != len(expected) || err != "" {
			t.Fatalf("got %d replies for %d frames, stderr %q", len(lines), len(expected), err)
		}
		for i, line := range lines {
			if line != expected[i] {
				t.Fatalf("frame %d in mode %v differs (got %d characters, want %d)", i, opts, len(line), len(expected[i]))
			}
		}
	}
	t.Logf("%d frame layouts", len(expected))
}

// Compare the stream with a search over the original unsplit bytes.
// The second read observes exactly the suffix or a sticky limit.
func testMultiByteFrames(t *testing.T) {
	const program = `Bytes data ← (std.bytes.Unhex data).bytes
Describe reply ←
    ("limit" ⍙ reply).exists : "limit"
    ("tail" ⍙ reply).exists : "tail." , std.bytes.Hex reply.tail
    "frame." , std.bytes.Hex reply.bytes
⎕ Read lines ←
    ⟨item: line⟩ ↞ ⎕ lines std.task.stream.Next ⟨⟩
    parts ← "," std.text.Split line.text
    delimiter ← Bytes parts[0]
    bound ← (ℤ std.math.number.Parse parts[1]).number
    chunks ← std.task.stream.From 2 ↓ parts
    source ← chunks std.task.stream.Map ⟨apply: Bytes⟩
    ⎕ Packet reader ←
        first ← ⎕ reader std.io.ReadUntil ⟨bytes: delimiter, limit: bound⟩
        rest ← ⎕ reader std.io.ReadAll 65536
        (Describe first) , "|" , Describe rest
    reply ← ⎕ source std.io.WithReader ⟨run: Packet⟩
    _ ← ⎕ std.io.console.Print reply
    ⎕ Read lines
⎕ Main env ⇐
    reply ← ⎕ env.files std.io.WithLines ⟨path: "frames", run: Read⟩
    reply ≡ ⟨end: ⟨⟩⟩ : 0
    1
`
	env := installed(t)
	src := env.write(t, program)
	var lines, expected []string
	add := func(marker, data string, limit int, width func() int) {
		input := []string{hex.EncodeToString([]byte(marker)), strconv.Itoa(limit)}
		raw := []byte(data)
		for rest := raw; len(rest) != 0; {
			n := min(len(rest), width())
			input = append(input, hex.EncodeToString(rest[:n]))
			rest = rest[n:]
		}
		lines = append(lines, strings.Join(input, ","))
		pos := bytes.Index(raw, []byte(marker))
		want := "limit|limit"
		if pos >= 0 && pos <= limit {
			want = "frame." + hex.EncodeToString(raw[:pos]) + "|frame." + hex.EncodeToString(raw[pos+len(marker):])
		} else if pos < 0 && len(raw) <= limit {
			want = "tail." + hex.EncodeToString(raw) + "|frame."
		}
		expected = append(expected, want)
	}
	rng := rand.New(rand.NewSource(216007))
	for _, marker := range []string{"\r\n\r\n", ">>", "aaab", "abab", "\x00\xff\x00", "🪐", "\x00", "12345678901234567", strings.Repeat("a", 39) + "b", strings.Repeat("0123", 17)} {
		whole := "head" + marker + "tail" + marker
		for split := 1; split <= len(whole); split++ {
			width := split
			add(marker, whole, 4, func() int { n := width; width = len(whole); return n })
		}
		for _, raw := range []string{marker, whole, marker[:len(marker)-1] + marker, "aaaaaaabaaa", "head" + marker[:len(marker)-1]} {
			for _, limit := range []int{0, 3, 4, len(raw)} {
				add(marker, raw, limit, func() int { return 1 })
			}
		}
		for range 8 {
			payload := bytes.Repeat([]byte{marker[0]}, rng.Intn(80))
			add(marker, string(payload)+marker+"\x00\xff", len(payload), func() int { return 1 + rng.Intn(17) })
		}
	}
	save(t, filepath.Join(env.work, "frames"), strings.Join(lines, "\n")+"\n")
	for _, opts := range bothModes {
		app := env.build(t, src, "delimiter"+strings.Join(opts, ""), append(opts, "--grant", "files=read:"+env.work)...)
		out, err := env.invoke(t, app, "", 0)
		if err != "" {
			t.Fatal(err)
		}
		actual := strings.Split(strings.TrimSuffix(out, "\n"), "\n")
		if len(actual) != len(expected) {
			t.Fatalf("got %d replies for %d frames", len(actual), len(expected))
		}
		for i, s := range actual {
			if s != expected[i] {
				t.Fatalf("frame %d %q in mode %v: got %q want %q", i, lines[i], opts, s, expected[i])
			}
		}
	}
	t.Logf("%d split delimiter layouts", len(lines))
}

func testDelimiterErrors(t *testing.T) {
	env := installed(t)
	src := env.write(t, `failure ← ⟨readFailed: ⟨position: 4, reason: "interrupted"⟩⟩
⎕ count Pull _ ←
    _ ← ⎕ std.io.console.Print count
    count = 0 : ⟨next: 1, reply: ⟨item: b"x\r\n\r"⟩⟩
    count = 1 : ⟨next: 2, reply: failure⟩
    ↯ "pulled after terminal failure"
⎕ mode Packet reader ←
    mode ≡ "empty" : ⎕ reader std.io.ReadUntil ⟨bytes: b"", limit: 1⟩
    mode ≡ "both" : ⎕ reader std.io.ReadUntil ⟨byte: 10u8, bytes: b"\n", limit: 1⟩
    mode ≡ "axis" : ⎕ reader std.io.ReadUntil ⟨bytes: (b"\r\n")@[column], limit: 1⟩
    mode ≡ "negative" : ⎕ reader std.io.ReadUntil ⟨bytes: b"\r\n", limit: ¯1⟩
    first ← ⎕ reader std.io.ReadUntil ⟨bytes: b"\r\n\r\n", limit: 1⟩
    second ← ⎕ reader std.io.ReadExactly 0
    (first ≡ failure) ∧ second ≡ failure
⎕ Main env ⇐
    Use reader ← env.argv[0] Packet reader
    answer ← ⎕ ⟨next: 0 ⍠ Pull⟩ std.io.WithReader ⟨run: Use⟩
    _ ← ⎕ std.io.console.Print answer
    0
`)
	faults := make(map[string]string)
	for _, opts := range bothModes {
		app := env.build(t, src, "delimiter-errors"+strings.Join(opts, ""), append(opts, "--grant", "argv")...)
		out, err := env.invoke(t, app, "", 0, "partial")
		if out != "0\n1\ntrue\n" || err != "" {
			t.Fatalf("read failure during a partial delimiter gave %q, stderr %q", out, err)
		}
		for _, mode := range []string{"empty", "both", "axis", "negative"} {
			out, err := env.invoke(t, app, "", 1, mode)
			if out != "" || err == "" {
				t.Fatalf("%s reached source or missed fault, output %q, stderr %q", mode, out, err)
			}
			if prior, ok := faults[mode]; ok && prior != err {
				t.Fatalf("%s fault changed from %q to %q", mode, prior, err)
			}
			faults[mode] = err
		}
	}
}
