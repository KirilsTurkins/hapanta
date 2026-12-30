package app

import (
	"encoding/json"
	"encoding/xml"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"strings"
	"sync/atomic"
	"testing"
)

func TestTestingFramework(t *testing.T) {
	for _, mode := range bothModes {
		label := "optimized"
		if len(mode) > 0 {
			label = "reference"
		}
		t.Run(label, func(t *testing.T) {
			env := installed(t)
			fixture := func(t *testing.T, name string, grants ...string) string {
				t.Helper()
				options := append([]string{"--force"}, mode...)
				for _, grant := range grants {
					options = append(options, "--grant", grant)
				}
				return env.build(t, "library/tests/fixtures/development/"+name+".hap", name, options...)
			}
			t.Run("property-streams", func(t *testing.T) {
				// Check every replay index against the version 1 recurrence. Derive
				// the block multiplier independently by advancing 65,536 samples.
				src := env.write(t, `⎕ Main env ⇐
    seed ← std.math.random.Seed ⟨version: 1, seed: 19⟩
    Stream i ← (seed std.math.random.Split i).state
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write std.formats.json.Encode Stream¨ ⍳ 32767
    0
`)
				flags := append([]string{"--force", "--grant", "stdout"}, mode...)
				out, diag := env.invoke(t, env.build(t, src, "streams", flags...), "", 0)
				var states []int64
				if err := json.Unmarshal([]byte(out), &states); err != nil || len(states) != 32767 || diag != "" {
					t.Fatalf("replay states: count %d, error %v, stderr %q", len(states), err, diag)
				}
				const modulus = 2147483647
				jump := int64(1)
				for range 65536 {
					jump = jump * 48271 % modulus
				}
				want := int64(19)
				for index, state := range states {
					if state != want {
						t.Fatalf("stream %d starts at %d, want %d", index, state, want)
					}
					want = want * jump % modulus
				}
			})
			t.Run("system", func(t *testing.T) {
				// Readiness may be retried. Submitting the order is a one-shot effect.
				var probes, orders atomic.Int32
				server := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
					switch r.Method + " " + r.URL.Path {
					case "GET /ready":
						if probes.Add(1) == 1 {
							w.WriteHeader(503)
						}
					case "POST /orders":
						data, err := io.ReadAll(r.Body)
						if err != nil || string(data) != "one" || probes.Load() != 3 {
							t.Errorf("unexpected submission %q after %d probes: %v", data, probes.Load(), err)
						}
						orders.Add(1)
						w.WriteHeader(201)
						_, _ = io.WriteString(w, "accepted")
					default:
						t.Errorf("unknown request %s %s", r.Method, r.URL)
						w.WriteHeader(404)
					}
				}))
				defer server.Close()
				dir := t.TempDir()
				peer := fixture(t, "peer", "stdin", "stdout", "sink=stderr", "argv", "env=TEST_MARKER")
				app := fixture(t, "system", "spawn="+peer, "client="+server.URL, "files=manage:"+dir, "stdout", "timer")
				out, errout := env.invoke(t, app, "", 0)
				if errout != "" {
					t.Fatal(errout)
				}
				type timing struct {
					Timed   bool
					Elapsed struct{ Nanoseconds int64 }
				}
				var result struct {
					timing
					OK             bool
					Passed, Checks int
					Results        []struct {
						timing
						Name, Status, Kind string
					}
				}
				if err := json.Unmarshal([]byte(out), &result); err != nil {
					t.Fatalf("%v: %s", err, out)
				}
				if !result.OK || !result.Timed || result.Elapsed.Nanoseconds <= 0 || result.Passed != 3 || result.Checks != 6 || len(result.Results) != 3 {
					t.Fatal(out)
				}
				for i, n := range []string{"pipes", "order", "scratch"} {
					row := result.Results[i]
					if row.Name != n || row.Status != "passed" || !row.Timed || row.Elapsed.Nanoseconds < 0 || row.Elapsed.Nanoseconds > result.Elapsed.Nanoseconds {
						t.Fatal(out)
					}
					if want := []string{"system", "system", "integration"}[i]; row.Kind != want {
						t.Fatalf("case %s has kind %q, want %q", n, row.Kind, want)
					}
				}
				if probes.Load() != 3 || orders.Load() != 1 {
					t.Fatal(probes.Load(), orders.Load())
				}
				if files, err := os.ReadDir(dir); err != nil || len(files) != 0 {
					t.Fatal("scratch cleanup", files, err)
				}
			})
			t.Run("command-limits", func(t *testing.T) {
				peer := env.write(t, `⎕ Main env ⇐
    ⎕ Wait _ ←
        ⟨slept: _⟩ ↞ ⎕ env.timer std.time.Sleep ⟨nanoseconds: 2000000000⟩
        0
    env.argv ≡ ["wait"] : ⎕ Wait ⟨⟩
    env.argv ≡ ["quiet"] : 0
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write b"hello"
    0
`)
				flags := append([]string{"--force", "--grant", "timer", "--grant", "argv", "--grant", "stdout"}, mode...)
				child := env.build(t, peer, "child bounds", flags...)
				parent := env.write(t, `⎕ Main env ⇐
    Settings args ←
        args ≡ ["wait"] : ⟨args: args, timeoutMs: 10⟩
        args ≡ ["quiet"] : ⟨args: args, limit: 0⟩
        args ≡ ["overflow"] : ⟨limit: 4⟩
        ⟨limit: 5, stdout: b"hello", environment: ⟨marker: "yes"⟩⟩
    check ← ⎕ env.spawn std.dev.test.Command Settings env.argv
    check.ok : 0
    (check.errors ≠ 1) ∨ check.checks ≠ 0 : 7
    _ ← ⎕ std.io.console.Print check.message
    0
`)
				flags = append([]string{"--force", "--grant", "argv", "--grant", "stdout", "--grant", "spawn=" + child}, mode...)
				app := env.build(t, parent, "check bounds", flags...)
				for _, arg := range []string{"exact", "quiet"} {
					out, diag := env.invoke(t, app, "", 0, arg)
					if out != "" || diag != "" {
						t.Fatalf("unexpected child output for %s: %q, %q", arg, out, diag)
					}
				}
				for arg, bound := range map[string]string{"wait": "timeout 10 ms", "overflow": "limit 4 bytes"} {
					out, diag := env.invoke(t, app, "", 0, arg)
					requireText(t, out, "childFailed", bound)
					if diag != "" {
						t.Fatal(diag)
					}
				}
			})
			t.Run("junit", func(t *testing.T) {
				out, errout := env.invoke(t, fixture(t, "report", "stdout", "sink=stderr"), "", 1)
				requireText(t, errout, "sale & discount", "1 failed", "1 error,", "1 xpassed")
				requireText(t, errout, "second detail \uFFFD")
				excludeText(t, errout, "\x01")
				type detail struct {
					Type    string `xml:"type,attr"`
					Message string `xml:"message,attr"`
					Body    string `xml:",chardata"`
				}
				var suite struct {
					XMLName  xml.Name `xml:"testsuite"`
					Name     string   `xml:"name,attr"`
					Tests    int      `xml:"tests,attr"`
					Failures int      `xml:"failures,attr"`
					Errors   int      `xml:"errors,attr"`
					Skipped  int      `xml:"skipped,attr"`
					Cases    []struct {
						Name    string  `xml:"name,attr"`
						Failure *detail `xml:"failure"`
						Error   *detail `xml:"error"`
						Skipped *detail `xml:"skipped"`
					} `xml:"testcase"`
				}
				if err := xml.Unmarshal([]byte(out), &suite); err != nil {
					t.Fatal(err, out)
				}
				if suite.Name != "price < λ" || suite.Tests != 6 || suite.Failures != 2 || suite.Errors != 1 || suite.Skipped != 2 || len(suite.Cases) != 6 {
					t.Fatal(out)
				}
				rows := suite.Cases
				if rows[0].Name != "sale & discount" || rows[0].Failure == nil || rows[0].Failure.Message != "subtotal < 1 & total" {
					t.Fatal(out)
				}
				requireText(t, rows[0].Failure.Body, "subtotal < 1 & total\nsecond detail \uFFFD")
				if rows[1].Skipped == nil || rows[2].Skipped == nil || rows[2].Skipped.Type != "xfailed" || rows[3].Failure == nil || rows[3].Failure.Type != "xpassed" || rows[4].Error == nil {
					t.Fatal(out)
				}
			})
			t.Run("diagnostics", func(t *testing.T) {
				src := env.write(t, `Total n ← 42 std.dev.expect.Equal n
"Totals suite" ⊨
    test ← ⟨name: "shipping", run: Total, rows: [⟨name: "invoice", input: 2⟩]⟩
    ⟨report: report⟩ ↞ ⎕ std.dev.test.Run ⟨tests: [test]⟩
    std.dev.test.Require report
`)
				args := append([]string{"test", src, "--force"}, mode...)
				_, msg := env.invoke(t, tool(t), "", 1, args...)
				requireText(t, msg, "FAIL  Totals suite", "shipping/invoice", "expected 42, got 2")
			})
			t.Run("scopes", func(t *testing.T) {
				t.Run("release-on-fault", func(t *testing.T) {
					src := env.write(t, `Open _ ← ⟨opened: 16⟩
state Step x ← ⟨next: state + x, reply: true⟩
⎕ Release n ←
    _ ← ⎕ std.io.console.Print ("released " , ⍕ n)
    ⟨closed: ⟨⟩⟩
⎕ Fail example ←
    Use ← example.use
    _ ← ⎕ Use 23
    ↯ "callback fault"
⎕ Main _ ⇐
    resource ← ⟨open: Open, step: Step, release: Release⟩
    _ ← ⎕ std.dev.test.Run ⟨tests: [⟨name: "failure", xfail: "known", run: Fail⟩], fixture: resource⟩
    0
`)
					flags := append([]string{"--force", "--grant", "stdout"}, mode...)
					out, diag := env.invoke(t, env.build(t, src, "cleanup", flags...), "", 1)
					if out != "released 39\n" {
						t.Fatalf("release did not see the final state exactly once: %q, %q", out, diag)
					}
					requireText(t, diag, "callback fault")
				})
				for _, tc := range []struct{ name, source, diagnostic string }{
					{"deadline", `"Expired poll" ⊨
    result ← ⎕ std.dev.test.Eventually ⟨attempts: 1, timeoutMs: 0, probe: {↯ "probe started"}⟩
    result.ok`, "request cancelled"},
					{"suite-deadline", `_ Block _ ← ⟨wait: ⟨⟩⟩
⎕ Park port ←
    Wait ← port.use
    ⎕ std.dev.test.Run ⟨tests: [⟨name: "waiting", run: Wait⟩], timeoutMs: 20⟩
"Bound the whole suite" ⊨
    _ ← ⎕ 0 std.task.WithMonitor ⟨step: Block, run: Park⟩
    false`, "request cancelled"},
					{"escaped", `⎕ Save port ← port
"Expired" ⊨
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithSpy ⟨respond: {true}, run: Save⟩
    Call ← session.reply.call
    ⎕ Call 1`, "outside its scope"},
					{"budget", `⎕ Invoke port ←
    Call ← port.call
    ⎕ Call 0
"Trace budget" ⊨
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithSpy ⟨respond: {true}, run: Invoke, traceLimit: 2⟩
    session.reply`, "test trace budget exceeded"},
					{"fault", `Broken _ ← ↯ "user fault"
"Unhandled" ⊨
    probe ← ⟨name: "failure", xfail: "known", run: Broken⟩
    ⟨report: report⟩ ↞ ⎕ std.dev.test.Run ⟨tests: [probe]⟩
    report.ok`, "user fault"},
				} {
					t.Run(tc.name, func(t *testing.T) {
						args := append([]string{"test", env.write(t, tc.source+"\n"), "--force"}, mode...)
						_, msg := env.invoke(t, tool(t), "", 1, args...)
						requireText(t, msg, tc.diagnostic)
					})
				}
			})
			t.Run("guide", func(t *testing.T) {
				listings := guideListings(t, env.libraryGuide("development/testing.md"))
				if len(listings) != 10 {
					t.Fatalf("expected 10 guide listings, got %d", len(listings))
				}
				system := len(listings) - 2
				env.test(t, env.write(t, listings[0]), 1, mode...)
				env.test(t, env.write(t, strings.Join(listings[1:system], "\n\n")), 6, mode...)
				build := func(src, name string, grants ...string) string {
					options := append([]string{"--force"}, mode...)
					for _, grant := range grants {
						options = append(options, "--grant", grant)
					}
					return env.build(t, env.write(t, src), name, options...)
				}
				prices := build(listings[1]+"\n\n"+listings[2], "prices", "argv", "stdout", "sink=stderr")
				out, diag := env.invoke(t, prices, "", 0, "--list", "--include=fast")
				if out != "price/regular\nprice/discount\n" || diag != "" {
					t.Fatal(out, diag)
				}
				out, diag = env.invoke(t, prices, "", 0, "--only=price/discount", "--format=json")
				if !json.Valid([]byte(out)) || diag != "" {
					t.Fatal(out, diag)
				}
				requireText(t, out, "price/discount")
				excludeText(t, out, "price/regular")
				out, diag = env.invoke(t, prices, "", 2, "--workers=0")
				if out != "" {
					t.Fatal(out)
				}
				requireText(t, diag, "workers")
				peer := build(listings[system], "echo", "stdin", "stdout")
				program := build(listings[system+1], "run system", "spawn="+peer, "argv", "stdout", "sink=stderr")
				out, diag = env.invoke(t, program, "", 0, "--format=junit")
				requireText(t, out, "<testsuite", "echo bytes", "failures=\"0\"")
				if diag != "" {
					t.Fatal(diag)
				}
			})
		})
	}
}
