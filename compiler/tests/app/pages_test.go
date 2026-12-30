package app

import (
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"slices"
	"strings"
	"sync"
	"testing"
)

// Independently enumerate affordable prefixes, including a zero delay and
// an unaffordable interval followed by another affordable one.
func testReadPolicy(t *testing.T) {
	env := installed(t)
	body, err := os.ReadFile(filepath.Join(env.root, "library", "tests", "cases", "web", "api-read-policy.hap"))
	if err != nil {
		t.Fatal(err)
	}
	var cases strings.Builder
	cases.Write(body)
	cases.WriteString("\nsteps ← ⟨nanoseconds: 0⟩‿⟨nanoseconds: 2⟩‿⟨nanoseconds: 7⟩‿⟨nanoseconds: 1⟩\n")
	for budget := 0; budget <= 11; budget++ {
		total, attempts := 0, 1
		for _, delay := range []int{0, 2, 7, 1} {
			if total+delay > budget {
				break
			}
			total += delay
			attempts++
		}
		fmt.Fprintf(&cases, "\n\"Wait budget %d\" ⊨\n    got ← ⎕ steps Schedule %d\n    got ≡ ⟨attempts: %d, time: %d, result: offline⟩\n", budget, budget, attempts, total)
	}
	src := env.write(t, cases.String())
	for _, mode := range bothModes {
		env.test(t, src, strings.Count(cases.String(), "⊨"), mode...)
	}
}

// Exercise the exact client from the guide over loopback. A response
// missing its final bytes must end the read without a second exchange.
func testPageClient(t *testing.T) {
	env := installed(t)
	page := filepath.Join(env.root, "docs", "guides", "pages.md")
	src := env.write(t, guideProgram(t, page, "shipment ←"))
	const start = "start"
	const next = "A+B/λ?"
	const failed = "Cannot read orders"
	const first = `{"units":[2,3],"next":"A+B/λ?"}`
	const final = `{"units":[4294967295],"next":""}`
	type reply struct {
		status int
		body   string
	}
	cases := []struct {
		name        string
		cursors     []string
		replies     []reply
		out, reason string
	}{
		{"complete", []string{start, next}, []reply{{200, first}, {200, final}}, "4294967300", ""},
		{"empty page", []string{start, "more"}, []reply{{200, `{"units":[],"next":"more"}`}, {200, final}}, "4294967295", ""},
		{"stuck", []string{start, next}, []reply{{200, first}, {200, first}}, "", failed},
		{"cycle", []string{start, next, start}, []reply{{200, first}, {200, `{"units":[],"next":"start"}`}, {200, first}}, "", "More than three pages"},
		{"finish at limit", []string{start, next, "third"}, []reply{{200, first}, {200, `{"units":[],"next":"third"}`}, {200, final}}, "4294967300", ""},
		{"rate limit", []string{start}, []reply{{429, "{}"}}, "", failed},
		{"unavailable status", []string{start, next}, []reply{{200, first}, {503, "{}"}}, "", failed},
		{"redirect", []string{start}, []reply{{307, ""}}, "", failed},
		{"invalid quantity", []string{start, next}, []reply{{200, first}, {200, `{"units":[-1],"next":""}`}}, "", failed},
		{"truncated", []string{start}, []reply{{0, first}}, "", failed},
	}
	var mu sync.Mutex
	var responses []reply
	var got []string
	peer := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		mu.Lock()
		defer mu.Unlock()
		index := len(got)
		q := r.URL.Query()
		got = append(got, q.Get("after"))
		if index >= len(responses) || r.Method != "GET" || r.URL.EscapedPath() != "/orders/A%20B" ||
			len(q) != 1 || len(q["after"]) != 1 || r.Header.Get("label") != "weekly" || r.ContentLength != 0 {
			t.Errorf("unexpected request %d %s %s header %q", index, r.Method, r.URL, r.Header.Get("label"))
			w.WriteHeader(400)
			return
		}
		entry := responses[index]
		w.Header().Set("Content-Type", "application/json")
		if entry.status == 429 || entry.status == 503 {
			w.Header().Set("Retry-After", "0")
		}
		if entry.status == 0 {
			w.Header().Set("Content-Length", fmt.Sprint(len(entry.body)+10))
			entry.status = 200
		}
		if entry.status == 307 {
			w.Header().Set("Location", "/elsewhere")
		}
		w.WriteHeader(entry.status)
		_, _ = io.WriteString(w, entry.body)
	}))
	defer peer.Close()
	for _, mode := range bothModes {
		env.test(t, src, 2, mode...)
		grant := "exchange=" + peer.URL + ";bytes=65536;ms=2000"
		app := env.build(t, src, "orders"+strings.Join(mode, ""), append(mode, "--grant", grant, "--grant", "timer")...)
		for _, c := range cases {
			mu.Lock()
			got, responses = nil, c.replies
			mu.Unlock()
			exit := 0
			if c.reason != "" {
				exit = 2
			}
			out, err := env.invoke(t, app, "", exit)
			mu.Lock()
			requests := slices.Clone(got)
			mu.Unlock()
			if strings.TrimSpace(out) != c.out || strings.TrimSpace(err) != c.reason || !slices.Equal(requests, c.cursors) {
				t.Fatalf("%s %v returned %q, %q and requested %q, want %q, %q, %q",
					c.name, mode, out, err, requests, c.out, c.reason, c.cursors)
			}
		}
	}
}
