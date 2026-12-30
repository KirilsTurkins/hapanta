package app

import (
	"crypto/sha256"
	"fmt"
	"strings"
	"testing"
)

// Use separate clocks on either side of the largest machine integer.
// Keep the original snapshot to check that rotation and revocation are
// explicit changes to the store.
func TestWebSessions(t *testing.T) {
	const program = `Number s ← (ℤ std.math.number.Parse s).number
Key s ← (std.bytes.Unhex s).bytes
Tag result ← (⍙ result)[0]
Evaluate line ←
    p ← "|" std.text.Split line
    token ← Key p[0]
    fresh ← Key p[1]
    now ← Number p[2]
    idle ← Number p[3]
    life ← Number p[4]
    step ← Number p[5]
    start ← (std.web.session.Create ⟨principal: "me", token: token, now: now, idle: idle, lifetime: life⟩).session
    at ← now + step
    touch ← start std.web.session.Touch ⟨token: token, now: at⟩
    stale ← start std.web.session.Touch ⟨token: fresh, now: at⟩
    changed ← start std.web.session.Rotate ⟨token: token, fresh: fresh, now: at⟩
    first ← (std.bytes.Hex start.digest) , "|" , (Tag touch) , "|" , (Tag stale) , "|" , Tag changed
    ¬ ("session" ⍙ changed).exists : first
    next ← changed.session
    denied ← next std.web.session.Touch ⟨token: token, now: at⟩
    live ← next std.web.session.Touch ⟨token: fresh, now: at + 1⟩
    removed ← std.web.session.Revoke next
    revoked ← removed std.web.session.Touch ⟨token: fresh, now: at⟩
    first , "|" , (std.bytes.Hex next.digest) , "|" , (Tag denied) , "|" , (Tag live) , "|" , (Tag revoked) , "|" , std.text.Show next.seen - start.seen
`
	var cases, expected []string
	for i := 1; i <= 16; i++ {
		token := sha256.Sum256([]byte(fmt.Sprint(2 * i)))
		fresh := sha256.Sum256([]byte(fmt.Sprint(2*i + 1)))
		idle, life := 17-i, i
		for _, now := range []string{"0", "18446744073709551615"} {
			for _, step := range []int{0, min(idle, life) - 1, min(idle, life), max(idle, life), 21} {
				cases = append(cases, fmt.Sprintf("%x|%x|%s|%d|%d|%d", token, fresh, now, idle, life, step))
				result := fmt.Sprintf("%x", sha256.Sum256(token[:]))
				if step >= idle || step >= life {
					result += "|expired|expired|expired"
				} else {
					next := "session"
					if idle == 1 || step+1 >= life {
						next = "expired"
					}
					result += fmt.Sprintf("|session|denied|session|%x|denied|%s|expired|%d", sha256.Sum256(fresh[:]), next, step)
				}
				expected = append(expected, result)
			}
		}
	}
	checkLineApplication(t, program, cases, expected)
}

func TestWebMiddleware(t *testing.T) {
	const program = `Number s ← (ℤ std.math.number.Parse s).number
Before req ←
    req.locals.n = req.stop : ⟨reply: "stop"⟩
    ⟨next: ⟨n: req.locals.n + 1⟩⟩
Exit step ← step.response , "/" , std.text.Show step.request.locals.n
End req ← "end"
⎕ Run req ← End req
⎕ Evaluate line ←
    p ← Number¨ "|" std.text.Split line
    chain ← [p[0]] ▽ [⟨before: Before, after: Exit⟩]
    input ← ⟨stop: p[1], locals: ⟨n: 0⟩⟩
    pure ← chain std.web.middleware.Compose ⟨respond: End⟩
    effect ← chain std.web.middleware.Compose ⟨run: Run⟩
    ("invalid" ⍙ pure).exists : (⍙ effect)[0]
    Respond ← pure.handler.respond
    Work ← effect.handler.run
    answer ← ⎕ Work input
    (Respond input) ≢ answer : "different"
    answer
`
	var cases, expected []string
	for _, n := range []int{0, 1, 2, 7, 32, 63, 64, 65} {
		for stop := 0; stop <= n; stop++ {
			cases = append(cases, fmt.Sprintf("%d|%d", n, stop))
			if n > 64 {
				expected = append(expected, "invalid")
				continue
			}
			var trace strings.Builder
			if stop == n {
				trace.WriteString("end")
			} else {
				fmt.Fprintf(&trace, "stop/%d", stop)
			}
			for i := stop; i > 0; i-- {
				fmt.Fprintf(&trace, "/%d", i)
			}
			expected = append(expected, trace.String())
		}
	}
	checkRequestLines(t, program, cases, expected)
}
