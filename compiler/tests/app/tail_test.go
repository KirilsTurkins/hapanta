package app

import (
	"strings"
	"testing"
)

func TestTailCalls(t *testing.T) {
	t.Run("equations", testReentry)
	t.Run("requests", testTailRequests)
	t.Run("faults", testTailErrors)
}

func testReentry(t *testing.T) {
	app := source(t, `s∷i32 Walk n∷i32 ←
    n = 0i32 : s
    n < 128i32 : (s + 1i32) Walk n - 1i32
    (s + 128i32) Walk n - 128i32

Down 0 ← 9
Down …n ← Down n - 1

x∷ℤ Euclid y∷ℤ ←
    y = 0 : x
    y Euclid y ∣ x

Local start ←
    limit ← start + 3000
    Move n ←
        n = limit : n
        Move n + 1
    Move start

Swap state ←
    0 = state.left : state.x
    Swap ⟨left: state.left - 1, x: state.y, y: state.x⟩

Switch n∷i32 ←
    n = 0i32 : 100i32
    n = 1i32 : Switch 0i32‿0i32
    Switch n - 1i32

NonTail n ←
    0 = n : 0
    1 + NonTail n - 1

⎕ std.io.console.Print 0i32 Walk 3000000i32
⎕ std.io.console.Print 2i32 Walk 1i32‿130i32‿100000i32
⎕ std.io.console.Print Down 25000
⎕ std.io.console.Print 252 Euclid 105
⎕ std.io.console.Print Local 12
⎕ std.io.console.Print Swap ⟨left: 10001, x: "first", y: "second"⟩
⎕ std.io.console.Print Switch 3200i32
⎕ std.io.console.Print NonTail 10
`)
	expected := []string{"3000000", "[3 132 100002]", "9", "21", "3012", "second", "[100 100]", "10"}
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		ir := run(t, append([]string{"explain", app, "--ir"}, flags...)...)
		if strings.Count(ir, "hp_recur") != 8 || strings.Contains(ir, "NonTail  stack-safe") {
			t.Fatalf("unexpected tail calls\n%s", ir)
		}
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testTailRequests(t *testing.T) {
	app := source(t, `⎕ Countdown n ←
    n = 0 : ⟨done: n⟩
    ⎕ Countdown n - 1
⎕ Pending n ←
    n = 0 : 17
    Pending n - 1
⎕ Busy n ←
    n = 0 : 0
    ⎕ Busy n - 1
⎕ Main env ⇐
    reply ← ⎕ Countdown 20000
    delayed ← ⎕ Pending 1
    value ← ⎕ delayed
    expired ← ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 3000000⟩, work: Busy 100000000⟩
    log ← ⎕ std.io.console.Print ⟨reply: reply, value: value, expired: expired⟩
    0
`)
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		args := append([]string{app, "--grant", "timer"}, flags...)
		ir := run(t, append([]string{"explain", app, "--ir"}, args[1:]...)...)
		if strings.Contains(ir, "Pending  stack-safe") || !strings.Contains(ir, "Countdown  stack-safe") {
			t.Fatalf("incorrect request restart\n%s", ir)
		}
		checkLines(t, run(t, append([]string{"run"}, args...)...),
			[]string{"⟨expired: ⟨expired: ⟨⟩⟩, reply: ⟨done: 0⟩, value: 17⟩"})
	}
}

func testTailErrors(t *testing.T) {
	app := source(t, `Last n∷ℤ ←
    n = 1 : Last "miss"
    Last n - 1
⎕ std.io.console.Print Last 2000
`)
	a := reject(t, "run", app)
	b := reject(t, "run", app, "--no-opt")
	if a != b || !strings.Contains(a, "no matching equation") || !strings.Contains(a, ":2:") {
		t.Fatalf("tail fault locations\ngenerated %s\nreference %s", a, b)
	}
	app = source(t, `Grow n ←
    n = 0 : 0
    1 + Grow n - 1
⎕ std.io.console.Print Grow 400
`)
	if err := reject(t, "run", app); !strings.Contains(err, "depth exceeds") {
		t.Fatalf("ordinary frames bypassed call limit\n%s", err)
	}
}
