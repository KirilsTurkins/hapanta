package app

import (
	"debug/pe"
	"path/filepath"
	"strings"
	"testing"
)

func TestCountedBody(t *testing.T) {
	t.Run("state", testCycleState)
	t.Run("effects", testCycleRequests)
	t.Run("faults", testCycleFaults)
	t.Run("captures", testCaptureLayouts)
	t.Run("machine", testCaptureObject)
}

// Distinct values with similar names catch ordinal mixups, and handlers
// outliving their construction scopes catch accidental moves of aliases.
func testCaptureLayouts(t *testing.T) {
	program := source(t, `Make config ←
    prefix ← config.prefix
    a ← config.data
    alpha ← 99
    z ← config.z
    unused ← "unused"
    Read x ←
        Nested y ← ⟨first: a[x], last: z, value: (alpha + y), text: prefix⟩
        Nested
    Read
Base unused ←
    Inner ← Make ⟨prefix: "base", data: 4‿8‿15, z: 16⟩
    Inner 1
Outer ← Make ⟨prefix: "outer", data: 20‿30‿40, z: 42⟩
First ← Outer 2
Second ← Base ⟨⟩
"Nested captures keep their construction scope" ⊨
    (First 1) ≡ ⟨first: 40, last: 42, value: 100, text: "outer"⟩
    (Second 9) ≡ ⟨first: 8, last: 16, value: 108, text: "base"⟩
    (First 1) ≡ ⟨first: 40, last: 42, value: 100, text: "outer"⟩

Keep data ←
    Iter state ←
        (≢ state) = 0 : data
        Iter 1 ↓ state
    Iter 4‿5‿6
Flip x ← ⌽ x
Return x ← x
"Fresh and borrowed results keep separate owners" ⊨
    old ← 10‿11‿12
    a ← Return Keep old
    b ← Flip old
    c ← {⍵ + 1}⌾_[1] b
    a ≡ old
    b ≡ 12‿11‿10
    c ≡ 12‿12‿10
    (u32 ⊥ ⊤ Return 0f32) ≡ 0u32

Series values ←
    start ← values[0]
    offset ← values[1]
    weight ← values[2]
    Step i ←
        Next n ← (i + offset) × n
        i = 0 : start
        (Next weight) + Step i - 1
    Step 4
"Nested definitions are rebound on every call" ⊨
    (Series 1‿3‿2) = 45
    (Series 2‿4‿3) = 80
`)
	ir := run(t, "explain", program, "--tests", "--ir")
	requireText(t, ir, "hp_slot ", "hp_capture ", "closure environments")
	excludeText(t, run(t, "explain", program, "--tests", "--ir", "--no-opt"), "hp_slot ")
	for _, opts := range bothModes {
		requireText(t, run(t, append([]string{"test", program}, opts...)...), "3 passed")
	}
}

// The generated body must address captured handles directly, even
// when the closure escapes the scope where it was constructed.
func testCaptureObject(t *testing.T) {
	dir := t.TempDir()
	app := source(t, `Make input ←
    a ← input[0]
    b ← input[1]
    c ← input[2]
    Step x ← c + b × a + x
    Step
F ← Make 2‿3‿5
⎕ std.io.console.Print F 7
`)
	exe, obj := filepath.Join(dir, "main.exe"), filepath.Join(dir, "main.obj")
	run(t, "build", app, "-o", exe, "--object", obj)
	checkLines(t, execute(t, false, exe), []string{"32"})
	f, err := pe.Open(obj)
	if err != nil {
		t.Fatal(err)
	}
	defer f.Close()
	var prepared bool
	for _, s := range f.Symbols {
		if s.Name == "hp_capture" {
			t.Fatal("ordinal capture still calls hp_capture")
		}
		prepared = prepared || s.Name == "hp_slot"
	}
	if !prepared {
		t.Fatal("missing packed environment")
	}
}

func testCycleState(t *testing.T) {
	app := source(t, `Sum values ←
    total Add n ←
        n = 0 : total
        next ← total + values[n - 1]
        next Add n - 1
    0 Add ≢ values

state Save n ←
    0 = n : state
    Read _ ← n
    next ← ⟨prior: state, read: Read⟩
    next Save n - 1
Snapshot count ←
    data ← ⟨⟩ Save count
    A ← data.read
    B ← data.prior.read
    C ← data.prior.prior.read
    (A ⟨⟩)‿(B ⟨⟩)‿(C ⟨⟩)

index Count n∷ℤ ←
    n = 0 : index
    next ← index + 1
    next Count n - 1

Early n ←
    n = 0 : 0
    n ≡ 2 : 91
    n < 0 : 89
    n > 18446744073709551615 : 90
    n = 18446744073709551615 : 92
    Early n - 1
Mix n∷ℤ ←
    n = 0 : 0
    Mix n - 1
Mix word∷text ← word
Seed _ ←
    state Build n ←
        n = 0 : state
        next ← state , [n]
        next Build n - 1
    (0 ↑ [0]) Build 8
⎕ std.io.console.Print Sum 4‿5‿17‿21
⎕ std.io.console.Print Snapshot 6
⎕ std.io.console.Print 3 Count 5000
⎕ std.io.console.Print Early 200
⎕ std.io.console.Print Early 1
⎕ std.io.console.Print Early ¯1
⎕ std.io.console.Print Early 18446744073709551616
⎕ std.io.console.Print Early 18446744073709551615
⎕ std.io.console.Print Mix 25
⎕ std.io.console.Print Mix "separate"
⎕ std.io.console.Print Seed ⟨⟩
`)
	ir := run(t, "explain", app, "--ir")
	for _, op := range []string{"hp_cycle ", "hp_indexed_cycle ", "hp_same_guard ", "hp_capture ", "hp_tail_join ", "Add iteration", "Save iteration"} {
		if !strings.Contains(ir, op) {
			t.Fatalf("missing %s", op)
		}
	}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), []string{
			"47", "[1 2 3]", "5003", "91", "0", "89", "90", "92", "0", "separate", "[8 7 6 5 4 3 2 1]",
		})
	}
}

func testCycleRequests(t *testing.T) {
	app := source(t, `⎕ Visit n ←
    n = 0 : ⟨end: n⟩
    1 = n : ⟨stopped: n⟩
    log ← ⎕ std.io.console.Print n
    ⎕ Visit n - 1
⎕ Spin n ←
    n = 0 : 0
    ⎕ Spin n - 1
⎕ Main env ⇐
    reply ← ⎕ Visit 5
    log ← ⎕ std.io.console.Print reply
    end ← ⎕ Visit 0
    shown ← ⎕ std.io.console.Print end
    expired ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 3000000⟩, work: Spin 18446744073709551615⟩
    expired ≡ ⟨expired: ⟨⟩⟩ : 0
    3
`)
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app, "--grant", "timer"}, flags...)...), []string{
			"5", "4", "3", "2", "⟨stopped: 1⟩", "⟨end: 0⟩",
		})
	}
}

func testCycleFaults(t *testing.T) {
	compareFaults(t, `Bad n ←
    0 = n : 0
    data ← [1]
    result ← data[12 - n]
    Bad n - 1
Base n ←
    n = 0 : 1 ÷ n
    Base n - 1
Guard n ←
    n = 0 : n
    a ← ⟨first: Guard⟩
    b ← ⟨first: Guard⟩
    a ≢ b : n
    Guard n - 1
Wrong n ←
    n = 0 : 0
    1 Wrong n - 1
Try i ←
    i ≡ "0" : Bad 12
    i ≡ "1" : Base 35
    i ≡ "2" : Guard 5
    Wrong 4
⎕ Main env ⇐
    shown ← ⎕ std.io.console.Print Try env.argv[0]
    0
`, 4, "")
}
