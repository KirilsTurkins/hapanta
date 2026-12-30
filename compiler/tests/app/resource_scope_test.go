package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

func TestResourceScope(t *testing.T) {
	t.Run("lifetime", testResourceLifetime)
	t.Run("lines", testLineSource)
}

func testResourceLifetime(t *testing.T) {
	program := source(t, `⎕ Open n ←
    log ← ⎕ std.io.console.Print "open"
    ⟨opened: n⟩
⎕ Refuse _ ← ⟨refused: "closed"⟩
⎕ n Add x ←
    log ← ⎕ std.io.console.Print "use"
    n + x
⎕ Close n ←
    log ← ⎕ std.io.console.Print "release"
    ⟨closed: ⟨⟩⟩
⎕ n Finish result ←
    log ← ⎕ std.io.console.Print "finish"
    n + result
⎕ n FinishFault result ←
    log ← ⎕ std.io.console.Print "finish"
    1 ÷ result - 42
⎕ n Reuse result ← ⎕ result.saved
⎕ CloseFault n ←
    log ← ⎕ std.io.console.Print "release"
    1 ÷ n - 40
⎕ Normal port ←
    Use ← port.use
    ⎕ Use 2
⎕ Fail port ←
    Use ← port.use
    n ← ⎕ Use 2
    values ← [1]
    values[n]
⎕ Save port ←
    Use ← port.use
    ⟨saved: Use 2⟩
⎕ Wait left ←
    0 = left : 0
    ⎕ Wait left - 1
⎕ Block _ ← ⎕ Wait 100000000
⎕ Check env ←
    code ← env.argv[0]
    opening ← Open 40
    code ≡ "finish" : ⎕ opening std.task.Using ⟨use: Add, run: Normal, finish: Finish, release: Close⟩
    code ≡ "revoke" : ⎕ opening std.task.Using ⟨use: Add, run: Save, finish: Reuse, release: Close⟩
    code ≡ "malformed" : ⎕ opening std.task.Using ⟨use: Add, run: Normal, finish: Normal, release: Close⟩
    code ≡ "commitFailure" : ⎕ opening std.task.Using ⟨use: Add, run: Normal, finish: FinishFault, release: CloseFault⟩
    code ≡ "fault" : ⎕ opening std.task.Using ⟨use: Add, run: Fail, finish: Finish, release: Close⟩
    code ≡ "double" : ⎕ opening std.task.Using ⟨use: Add, run: Fail, release: CloseFault⟩
    code ≡ "denied" : ⎕ (Refuse 0) std.task.Using ⟨use: Add, run: Normal, release: Close⟩
    code ≡ "invalid" : ⎕ opening std.task.Using ⟨use: 0, run: Normal, release: Close⟩
    work ← opening std.task.Using ⟨use: Add, run: Block, finish: Finish, release: Close⟩
    code ≡ "deadline" : ⎕ env.timer std.task.Within ⟨duration: ⟨nanoseconds: 30000000⟩, work: work⟩
    code ≡ "ok" : ⎕ opening std.task.Using ⟨use: Add, run: Normal, release: Close⟩
    leaked ← ⎕ opening std.task.Using ⟨use: Add, run: Save, release: Close⟩
    ⎕ leaked.saved
⎕ Main env ⇐
    reply ← ⎕ Check env
    log ← ⎕ std.io.console.Print reply
    0
`)
	for _, flag := range [][]string{nil, {"--no-opt"}} {
		exe := filepath.Join(filepath.Dir(program), fmt.Sprintf("resource%d.exe", len(flag)))
		args := []string{"build", program, "-o", exe, "--grant", "argv", "--grant", "timer"}
		run(t, append(args, flag...)...)
		for _, tc := range []struct{ mode, out, err string }{
			{"ok", "open\nuse\nrelease\n42", ""},
			{"finish", "open\nuse\nfinish\nrelease\n82", ""},
			{"revoke", "open\nrelease", "outside its scope"},
			{"malformed", "", "wrong resource method valence"},
			{"commitFailure", "open\nuse\nfinish\nrelease", "zero"},
			{"denied", "⟨refused: closed⟩", ""},
			{"fault", "open\nuse\nrelease", "index 42"},
			{"double", "open\nuse\nrelease", "index 42"},
			{"invalid", "", "must be a verb"},
			{"escape", "open\nrelease", "outside its scope"},
			{"deadline", "open\nrelease\n⟨expired: ⟨⟩⟩", ""},
		} {
			reply := command{failure: tc.err != ""}.execute(t, exe, tc.mode)
			got := strings.TrimSpace(strings.ReplaceAll(string(reply.stdout), "\r\n", "\n"))
			if got != tc.out || !strings.Contains(string(reply.stderr), tc.err) {
				t.Errorf("%s %v returned %q and %q", tc.mode, flag, got, reply.stderr)
			}
		}
	}
}

func testLineSource(t *testing.T) {
	app := source(t, `Count pair ←
    s ← pair.state
    line ← pair.item
    line.number ≠ 1 + s.count : ⟨stop: ⟨number: line.number⟩⟩
    n ← ≢ std.text.Utf8 line.text
    ⟨continue: ⟨count: line.number, total: s.total + n, weight: s.weight + n × line.number⟩⟩
⎕ Read source ←
    initial ← ⟨count: 0, total: 0, weight: 0⟩
    ⎕ source std.task.stream.FoldUntil ⟨initial: initial, step: Count⟩
⎕ Save source ←
    first ← ⎕ source std.task.stream.Next ⟨⟩
    ⟨saved: source std.task.stream.Next ⟨⟩⟩
⎕ Escape files ←
    delayed ← ⎕ files std.io.WithLines ⟨path: "names", run: Save⟩
    ⎕ delayed.saved
⎕ First source ← ⎕ source std.task.stream.Next ⟨⟩
⎕ files Lines mode ←
    mode ≡ "zero" : ⎕ files std.io.WithLines ⟨path: "names", lineBytes: 0, run: Read⟩
    mode ≡ "small" : ⎕ files std.io.WithLines ⟨path: "names", lineBytes: 3, run: Read⟩
    mode ≡ "first" : ⎕ files std.io.WithLines ⟨path: "names", lineBytes: 3, run: First⟩
    mode ≡ "negative" : ⎕ files std.io.WithLines ⟨path: "missing", lineBytes: ¯1, run: Read⟩
    mode ≡ "large" : ⎕ files std.io.WithLines ⟨path: "missing", lineBytes: 1048577, run: Read⟩
    ⎕ files std.io.WithLines ⟨path: "names", run: Read⟩
⎕ Main env ⇐
    env.argv[0] ≡ "escape" : ⎕ Escape env.files
    reply ← ⎕ env.files Lines env.argv[0]
    log ← ⎕ std.io.console.Print reply
    0
`)
	root := directory(t, filepath.Dir(app), "inputs λ")
	const block = 16384
	const limit = 1 << 20
	for _, flags := range [][]string{nil, {"--no-opt"}} {
		exe := filepath.Join(filepath.Dir(app), fmt.Sprintf("lines%d.exe", len(flags)))
		args := []string{"build", app, "-o", exe, "--grant", "argv", "--grant", "files=read:" + root}
		run(t, append(args, flags...)...)
		for _, tc := range []struct{ mode, raw, expected string }{
			{"zero", "\n\n", "⟨finished: ⟨count: 2, total: 0, weight: 0⟩⟩"},
			{"zero", "\r\n", "⟨readFailed: ⟨position: 0, reason: line limit⟩⟩"},
			{"small", "é\r\n猫", "⟨finished: ⟨count: 2, total: 5, weight: 8⟩⟩"},
			{"small", "猫\r\n", "⟨readFailed: ⟨position: 0, reason: line limit⟩⟩"},
			{"small", "abc\n1234", "⟨readFailed: ⟨position: 1, reason: line limit⟩⟩"},
			{"first", "ok\n1234\n", "⟨item: ⟨number: 1, text: ok⟩⟩"},
		} {
			save(t, filepath.Join(root, "names"), tc.raw)
			checkLines(t, execute(t, false, exe, tc.mode), []string{tc.expected})
		}
		for _, mode := range []string{"negative", "large"} {
			requireText(t, execute(t, true, exe, mode), "lineBytes must be between 0 and 1048576")
		}
		for _, raw := range []string{
			"", "\n", "\r", "\r\n", "\n\n\n", "a\n\nb\r\nend", "hello\rworld\r",
			strings.Repeat("x", block-1) + "\r\n\nα",
			strings.Repeat("a", block-1) + "🚀\nα\r\nb",
			strings.Repeat("b", block-2) + "🚀\nc\n",
			strings.Repeat("b", block-3) + "🚀\n\n",
			strings.Repeat("x", block*5+13) + "\n\nlast",
			strings.Repeat("x", limit) + "\n",
			strings.Repeat("α", limit/2),
		} {
			save(t, filepath.Join(root, "names"), raw)
			count, total, weight := 0, 0, 0
			for raw != "" {
				line, rest, found := strings.Cut(raw, "\n")
				if found {
					line = strings.TrimSuffix(line, "\r")
				}
				count++
				total += len(line)
				weight += count * len(line)
				raw = rest
			}
			expected := fmt.Sprintf("⟨finished: ⟨count: %d, total: %d, weight: %d⟩⟩", count, total, weight)
			checkLines(t, execute(t, false, exe, "read"), []string{expected})
		}
		for _, tc := range []struct {
			raw    string
			index  int
			reason string
		}{
			{"\x80", 0, "invalid UTF-8"},
			{"first\nsecond\n\xc3", 2, "invalid UTF-8"},
			{strings.Repeat("a", block-1) + "\xf0\n", 0, "invalid UTF-8"},
			{"ok\n" + strings.Repeat("z", limit+1), 1, "line limit"},
			{strings.Repeat("z", limit) + "\r\n", 0, "line limit"},
		} {
			save(t, filepath.Join(root, "names"), tc.raw)
			expected := fmt.Sprintf("⟨readFailed: ⟨position: %d, reason: %s⟩⟩", tc.index, tc.reason)
			checkLines(t, execute(t, false, exe, "read"), []string{expected})
		}
		save(t, filepath.Join(root, "names"), "first\ncached\n")
		if msg := execute(t, true, exe, "escape"); !strings.Contains(msg, "outside its scope") {
			t.Fatalf("cached line escaped\n%s", msg)
		}
	}
}
