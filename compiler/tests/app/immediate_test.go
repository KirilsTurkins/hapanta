package app

import (
	"fmt"
	"slices"
	"strings"
	"testing"
)

func TestImmediate(t *testing.T) {
	t.Run("calls", testImmediateCalls)
	t.Run("console", testImmediateConsole)
	t.Run("lines", testConsoleLines)
	t.Run("byte-ports", testBytePorts)
	t.Run("retention", testFieldRetention)
	t.Run("diagnostics", testImmediateFaults)
	t.Run("records", testSmallRecords)
	t.Run("forward", testForwardedAlternative)
}

// Hold the first reply across a second read, and a delayed write
// across an immediate one. Exceed the compact integer range only after
// committing output. A replay, an alias of the device buffer or a
// missing suffix then changes the byte-for-byte result.
func testBytePorts(t *testing.T) {
	env := installed(t)
	const body = `Valid true ← ⟨⟩
⎕ Pump env ←
    first ← ⎕ env.source std.task.stream.Next ⟨⟩
    ("end" ⍙ first).exists : 0
    second ← ⎕ env.source std.task.stream.Next ⟨⟩
    sent ← ⎕ env.sink std.io.Write first.item
    wide ← 1152921504606846975 + sent.written
    _ ← Valid wide > 1152921504606846975
    ("end" ⍙ second).exists : 0
    saved ← env.sink std.io.Write second.item
    empty ← ⎕ env.sink std.io.Write b""
    _ ← Valid empty.written = 0
    reply ← ⎕ saved
    _ ← Valid reply.written = ≢ second.item
    ⎕ Pump env
⎕ Main env ⇐
    status ← ⎕ Pump env
    again ← ⎕ env.source std.task.stream.Next ⟨⟩
    _ ← Valid ("end" ⍙ again).exists
    ⟨flushed: _⟩ ↞ ⎕ env.sink std.io.Flush ⟨⟩
    status
`
	code := env.write(t, body)
	grants := []string{"--grant", "source", "--grant", "sink"}
	plan := run(t, append([]string{"explain", code, "--ir"}, grants...)...)
	requireText(t, plan, "Pump  native temporary values", "Pump  request continuations=")
	data := make([]byte, 289003)
	for i := range data {
		data[i] = byte(i*37 + i/251)
	}
	for i, flags := range bothModes {
		exe := env.build(t, code, fmt.Sprintf("ports%d", i), append(grants, flags...)...)
		for _, n := range []int{0, 1, 4095, 16384, 16385, len(data)} {
			input := data[:n]
			out := command{stdin: input}.execute(t, exe)
			if !slices.Equal(out.stdout, input) {
				t.Fatalf("%v read/write mismatch, got %d bytes for %d", flags, len(out.stdout), n)
			}
		}
	}
}

func testImmediateCalls(t *testing.T) {
	body := `⎕ Eval n∷ℤ ←
    seen ← ⎕ std.io.console.Print "integer"
    n + 4
⎕ Eval n∷text ←
    seen ← ⎕ std.io.console.Print "text"
    n , "!"
⎕ n Add x ← n + x
⎕ ∷target Read x ← target ⊥ x
⎕ Description n ← Eval n
Build n ← Eval n
⎕ op Apply x ←
    Run ← op
    ⎕ Run x
⎕ Run _ ←
    pending ← Eval 100
    a ← ⎕ Eval "ok"
    b ← ⎕ 2 Add 3
    c ← ⎕ Build 4
    dispatch ← ⟨direct: Eval, indirect: Build⟩
    d ← ⎕ dispatch.direct Apply 11
    e ← ⎕ dispatch.indirect Apply 12
    f ← ⎕ u16 Read 1u8‿2u8
    saved ← ⎕ Description 5
    g ← ⎕ saved
    h ← ⎕ pending
    i ← ⎕ pending
    j ← ⎕ std.io.console.Print a
    k ← ⎕ std.io.console.Print b‿c‿d‿e‿g‿h‿i
    ⎕ std.io.console.Print f
⎕ Run 0
`
	app := source(t, body)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_call_now", "hp_perform", "hp_call ")
	ref := run(t, "explain", app, "--ir", "--no-opt")
	excludeText(t, ref, "hp_call_now", "hp_read_field")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), []string{
			"text", "integer", "integer", "integer", "integer", "integer", "integer", "ok!", "[5 8 15 16 9 104 104]", "258",
		})
	}
}

func testImmediateConsole(t *testing.T) {
	env := installed(t)
	app := env.write(t, `⎕ Pair offset ←
    first ← ⎕ std.io.console.ReadLine ⟨⟩
    _ ← ⎕ std.io.console.Print first
    second ← ⎕ std.io.console.ReadLine ⟨⟩
    next ← offset + 1
    ⟨value: next, text: (first , "|" , second)⟩
⎕ Main env ⇐
    saved ← std.io.console.ReadLine ⟨⟩
    result ← ⎕ Pair 1152921504606846975
    _ ← ⎕ std.io.console.Print result.value
    _ ← ⎕ std.io.console.Print result.text
    a ← ⎕ saved
    b ← ⎕ saved
    _ ← ⎕ std.io.console.Print a , "|" , b
    0
`)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_io_now ", "hp_io ", "hp_perform ", "Pair  request continuations=3")
	excludeText(t, run(t, "explain", app, "--ir", "--no-opt"), "hp_io_now ")
	var fault string
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("console%d", i), opts...)
		out := command{stdin: []byte("α\r\nβ\nthird\nfourth\n")}.execute(t, exe)
		checkLines(t, strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), []string{"α", "1152921504606846976", "α|β", "third|fourth"})
		// A borrowed text crosses both the stream buffer and the compact
		// value limit. Preserve embedded NULs and a final line without LF.
		long := strings.Repeat("ζ\x00.", 12000)
		input := []byte(long + "\r\n\n\x00\nlast")
		extra := command{stdin: input}.execute(t, exe)
		want := long + "\n1152921504606846976\n" + long + "|\n\x00|last\n"
		if got := strings.ReplaceAll(string(extra.stdout), "\r\n", "\n"); got != want {
			t.Fatalf("console bytes changed, have %d bytes, want %d", len(got), len(want))
		}
		failed := command{failure: true, stdin: []byte("one\n")}.execute(t, exe)
		if strings.ReplaceAll(string(failed.stdout), "\r\n", "\n") != "one\n" {
			t.Fatalf("console output after failed second read = %q", failed.stdout)
		}
		requireText(t, string(failed.stderr), "end of input")
		if i > 0 && fault != string(failed.stderr) {
			t.Fatalf("console fault location changed\n%s\n%s", fault, failed.stderr)
		}
		fault = string(failed.stderr)
	}
}

func testConsoleLines(t *testing.T) {
	// Force several reads to remain live past the scratch limit. A
	// declined addition after the last read must not consume input twice.
	// Concurrent readers and writers may complete in any order.
	env := installed(t)
	app := env.write(t, `⎕ Hold n ←
    a ← ⎕ std.io.console.ReadLine ⟨⟩
    b ← ⎕ std.io.console.ReadLine ⟨⟩
    c ← ⎕ std.io.console.ReadLine ⟨⟩
    d ← ⎕ std.io.console.ReadLine ⟨⟩
    e ← ⎕ std.io.console.ReadLine ⟨⟩
    next ← n + 1
    _ ← ⎕ std.io.console.Print next
    _ ← ⎕ std.io.console.Print a
    _ ← ⎕ std.io.console.Print b
    _ ← ⎕ std.io.console.Print c
    _ ← ⎕ std.io.console.Print d
    ⎕ std.io.console.Print e
⎕ Echo _ ←
    line ← ⎕ std.io.console.ReadLine ⟨⟩
    _ ← ⎕ std.io.console.Print line
    true
⎕ Main _ ⇐
    _ ← ⎕ Hold 1152921504606846975
    _ ← ⎕ std.task.All [(Echo 0) ⋄ (Echo 1) ⋄ (Echo 2) ⋄ (Echo 3) ⋄ (Echo 4) ⋄ (Echo 5)]
    0
`)
	var lines []string
	for i, length := range []int{32768, 32768, 32768, 32768, 32769, 0, 4095, 4096, 4097, 16387, 65538} {
		lines = append(lines, strings.Repeat(string(byte('a'+i)), length))
	}
	input := []byte(strings.Join(lines, "\r\n"))
	want := append([]string{"1152921504606846976"}, lines...)
	slices.Sort(want[6:])
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("lines%d", i), opts...)
		output := command{stdin: input}.execute(t, exe)
		raw := strings.ReplaceAll(string(output.stdout), "\r\n", "\n")
		got := strings.Split(strings.TrimSuffix(raw, "\n"), "\n")
		if len(got) != len(want) || !strings.HasSuffix(raw, "\n") {
			t.Fatalf("got %d lines, want %d complete lines", len(got), len(want))
		}
		slices.Sort(got[6:])
		for k, line := range got {
			if line != want[k] {
				t.Fatalf("line %d changed, got %d bytes, want %d", k, len(line), len(want[k]))
			}
		}
	}
}

func testFieldRetention(t *testing.T) {
	// The local loop state may be edited in place. The borrowed parent
	// of an old field must stay intact until the last use of that field.
	app := source(t, `state Step n ←
    n = 0 : state
    original ← state.header.version
    next ← {⍵ + 1}⌾_.header.version state
    original = next.header.version : ↯ "lost old version"
    next Step n - 1
Unwrap r ← r.child.payload
Hold r ←
    part ← r.child
    Read _ ← part.payload
    Read
Next r ← ⟨header: ⟨version: r.header.version + 1⟩⟩
⎕ Apply r ←
    prior ← r.header.version
    revised ← Next r
    old ← revised.header
    future ← {⍵ + 7}⌾_.header.version revised
    ⟨before: prior, old: old.version, next: future.header.version⟩
⎕ Check _ ←
    item ← ⟨child: ⟨payload: ⍳ 1000⟩⟩
    Read ← Hold item
    pair ← {⌽ ⍵}⌾_.child.payload item
    first ← Unwrap pair
    stamp ← ⟨header: ⟨version: 0⟩⟩
    after ← stamp Step 4096
    reply ← ⎕ Apply after
    a ← ⎕ std.io.console.Print first ≡ ⌽ ⍳ 1000
    b ← ⎕ std.io.console.Print (Read 0) ≡ ⍳ 1000
    c ← ⎕ std.io.console.Print reply ≡ ⟨before: 4096, old: 4097, next: 4104⟩
    d ← ⎕ std.io.console.Print (∷ Unwrap ∷ item) ≡ ℤ[1000]
    ⎕ std.io.console.Print (Unwrap item‿pair) ≡ [⍳ 1000 ⋄ ⌽ ⍳ 1000]
⎕ Check 0
`)
	requireText(t, run(t, "explain", app, "--ir"), "hp_tail_update", "hp_read_field")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), strings.Fields("true true true true true"))
	}
}

func testSmallRecords(t *testing.T) {
	app := source(t, `shape ← ⟨z: text, a: ℤ, λ: flag, child: ⟨b: u8[·], a: i32⟩⟩
Make n ← ⟨z: "last", a: n, λ: true, child: ⟨b: b"Hi", a: 2i32⟩⟩
Reply arg ←
    arg.ok : ⟨read: arg.value⟩
    ⟨error: "missing"⟩
Map arg ←
    ⟨read: item⟩ ↞ Reply arg
    ⟨ok: item.z, a: item.a, lower: item.child.a⟩
Member row ←
    row.a = 1 : row.child.a
    row.a = 2 : row.child.b
    row.a + row.a
Key name ← ⟨foo: 3, (name): 4⟩
Big x ← ⟨q: x, r: 2, t: 3, s: 7, a: 1⟩
Change row ←
    child ← row.child
    changed ← {3i32}⌾_.child.a row
    child.a ≢ changed.child.a
x ← Make 1
⎕ std.io.console.Print x ⍰ shape
⎕ std.io.console.Print (Map ⟨ok: true, value: x⟩) ≡ ⟨a: 1, lower: 2i32, ok: "last"⟩
⎕ std.io.console.Print (Map ⟨ok: false, value: x⟩) ≡ ⟨error: "missing"⟩
⎕ std.io.console.Print (Member x) ≡ 2i32
⎕ std.io.console.Print (Member Make 2) ≡ b"Hi"
⎕ std.io.console.Print (Member Make 3) ≡ 6
⎕ std.io.console.Print (Key "other") ≡ ⟨other: 4, foo: 3⟩
⎕ std.io.console.Print (Big 41).q = 41
⎕ std.io.console.Print Change x
⎕ std.io.console.Print (⍙ x) ≡ "a"‿"child"‿"z"‿"λ"
⎕ std.io.console.Print (∷ x).child.b ≡ u8[2]
mixed ← ⟨a: i32, b: 4⟩
⎕ std.io.console.Print mixed.a ≡ i32
`)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "hp_fields_1", "hp_fields_2", "hp_fields_3", "hp_fields_4", "hp_read_tag", "hp_read_field", "hp_named_field")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), strings.Fields(strings.Repeat("true ", 12)))
	}
	compareFaults(t, `Fail x ← ↯ x
Record mode ←
    mode ≡ "0" : ⟨z: Fail "first", a: Fail "second"⟩
    mode ≡ "1" : ⟨z: 4, b: Fail "first", a: Fail "second"⟩
    mode ≡ "2" : ⟨z: 4, q: Fail "first", a: Fail "second", x: 7⟩
    ⟨ok: Fail "first"⟩
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Record env.argv[0]
    0
`, 4, "first")
}

func testImmediateFaults(t *testing.T) {
	env := installed(t)
	app := env.write(t, `⎕ Read x∷ℤ ← 5 ÷ x
⎕ Descend n ←
    n = 0 : 1
    child ← ⎕ Descend n - 1
    child + 1
⎕ Saved n ←
    n = 0 : 1
    work ← Saved n - 1
    value ← ⎕ work
    value + 1
Bad _ ← 1
Input x ← x
⎕ arg Call x ←
    Invoke ← arg
    ⎕ Invoke x
Access p ← p.child.count
⎕ Check mode ←
    mode ≡ "call" : ⎕ Read Input "bad"
    mode ≡ "run" : ⎕ Read 0
    mode ≡ "data" : ⎕ Bad 0
    mode ≡ "depth" : ⎕ Descend 4096
    mode ≡ "saved" : ⎕ Saved 4096
    mode ≡ "arg" : ⎕ 1 Call 0
    Access ⟨child: ⟨id: 1⟩⟩
⎕ Main env ⇐ ⎕ Check env.argv[0]
`)
	first := make(map[string]string)
	for i, opts := range bothModes {
		exe := env.build(t, app, fmt.Sprintf("call%d", i), append([]string{"--grant", "argv"}, opts...)...)
		for mode, part := range map[string]string{
			"call": "no matching equation", "run": "division by zero", "data": "requires one request", "arg": "expected a verb",
			"depth": "depth exceeds 192", "saved": "depth exceeds 192", "field": "missing field count",
		} {
			_, msg := env.invoke(t, exe, "", 1, mode)
			requireText(t, msg, part)
			if a, ok := first[mode]; ok && msg != a {
				t.Fatalf("%s\n%s\n%s", mode, a, msg)
			}
			first[mode] = msg
		}
	}
}

// Forward the unmodified failure without re-evaluating the producer.
// The compiler report guards the lowering before the deep input runs.
// A present false value must follow the success edge.
func testForwardedAlternative(t *testing.T) {
	app := source(t, `via Descend n ←
    n = 0 : via
    ⟨ok: answer⟩ ↞ via Descend n - 1
    ⟨ok: ¬ answer⟩
Direct n ←
    n = 0 : ⟨error: "missing"⟩
    ⟨ok: value⟩ ↞ Direct n - 1
    ⟨ok: 1 + value⟩
a ← ⟨other: false, code: 400⟩
⎕ std.io.console.Print (Direct 64) ≡ ⟨error: "missing"⟩
⎕ std.io.console.Print (a Descend 64) ≡ a
⎕ std.io.console.Print (⟨ok: false⟩ Descend 63) ≡ ⟨ok: true⟩
⎕ std.io.console.Print (⟨ok: false⟩ Descend 64) ≡ ⟨ok: false⟩
`)
	plan := run(t, "explain", app, "--ir")
	requireText(t, plan, "Direct  direct tag exits=1", "Descend  direct tag exits=1")
	for _, opts := range bothModes {
		checkLines(t, run(t, append([]string{"run", app}, opts...)...), strings.Fields("true true true true"))
	}
}
