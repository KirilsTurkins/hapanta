package app

import (
	"fmt"
	"testing"
)

// A listener must reject bad routes or policies before supervision starts
// an earlier component. The earlier component prints if it ever runs.
func TestServiceAdmission(t *testing.T) {
	i := installed(t)
	input := i.write(t, `⎕ Check request ←
    first ← ⟨name: "first", work: std.io.console.Print "unexpected start"⟩
    server ← ⟨name: "listener", work: request⟩
    ⎕ std.app.Supervise ⟨parts: first‿server, drain: ⟨nanoseconds: 1000000000⟩⟩

⎕ Main env ⇐
    route ← "/status" std.web.api.Get ⟨access: std.auth.public, respond: {200 std.web.api.Json "ok"}⟩
    rule ← std.web.server.Cors ["https://service.example"]
    invalid ← ⟨routes: [route], policies: rule‿rule⟩
    expected ← ⟨failed: ⟨cause: "listener", stage: "preflight"⟩⟩
    a ← ⎕ Check env.server std.http.Serve []
    b ← ⎕ Check env.gateway std.web.server.Run invalid
    c ← ⎕ Check env.gateway std.web.server.Run route‿route
    a ≢ expected : 1
    b ≢ expected : 2
    c ≢ expected : 3
    0
`)
	for k, mode := range bothModes {
		options := []string{"--grant", "server=http://127.0.0.1:0", "--grant", "gateway=http://127.0.0.1:0"}
		exe := i.build(t, input, fmt.Sprintf("service%d", k), append(options, mode...)...)
		i.success(t, exe, "", "")
	}
}
