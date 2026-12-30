package app

import (
	"fmt"
	"testing"
)

// Compiling a pipeline can fail without opening its source. Use a pull
// with an observable effect to catch validation deferred to the worker.
func TestPipelineAdmission(t *testing.T) {
	i := installed(t)
	input := i.write(t, `⎕ Read _ ←
    seen ← ⎕ std.io.console.Print "unexpected pull"
    ⟨end: ⟨⟩⟩
source ← ⟨next: Read⟩
keep ← std.data.pipeline.Stage ⟨name: "keep", apply: {⍵}⟩
Csv names ← std.data.pipeline.Csv ⟨columns: names, batch: 2, limits: ⟨⟩⟩
csv ← Csv ["name"]
normal ← ⟨source: source, stages: [keep], limit: 1, consume: {⟨commit: true⟩}⟩
Config mode ←
    mode ≡ "repeat" : {keep‿keep}⌾_.stages normal
    mode ≡ "late" : {keep‿csv}⌾_.stages normal
    mode ≡ "two" : normal ∪ ⟨decoder: csv, stages: [csv]⟩
    mode ≡ "column" : {[Csv ["bad name"]]}⌾_.stages normal
    mode ≡ "duplicate" : {[Csv "x"‿"x"]}⌾_.stages normal
    mode ≡ "long" : {[Csv [{⍵ , ⍵}⍣6 "x"]]}⌾_.stages normal
    mode ≡ "type" : {[std.data.pipeline.Stage ⟨name: "bad", apply: {⍵}, input: 0⟩]}⌾_.stages normal
    mode ≡ "call" : {[std.data.pipeline.Stage ⟨name: "bad", apply: 1⟩]}⌾_.stages normal
    mode ≡ "consume" : normal ∪ ⟨consume: 1⟩
    mode ≡ "low" : normal ∪ ⟨bytes: 4095⟩
    mode ≡ "high" : normal ∪ ⟨bytes: 1073741825⟩
    mode ≡ "none" : normal ∪ ⟨limit: 0⟩
    normal ∪ ⟨limit: 65⟩
⎕ Main env ⇐
    result ← ⎕ std.data.pipeline.Run Config env.argv[0]
    0
`)
	for k, mode := range bothModes {
		exe := i.build(t, input, fmt.Sprintf("admit%d", k), append([]string{"--grant", "argv"}, mode...)...)
		for _, tc := range []struct{ name, why string }{
			{"repeat", "duplicate pipeline stage"},
			{"late", "decoder must be the first stage"},
			{"two", "decoder must be the first stage"},
			{"column", "invalid or duplicate CSV column"},
			{"duplicate", "invalid or duplicate CSV column"},
			{"long", "invalid or duplicate CSV column"},
			{"type", "stage types must be forms"},
			{"call", "invalid pipeline stage"},
			{"consume", "expected a source and consumer"},
			{"low", "invalid pipeline budget"},
			{"high", "invalid pipeline budget"},
			{"none", "invalid pipeline budget"},
			{"wide", "invalid pipeline budget"},
		} {
			t.Run(fmt.Sprintf("%d/%s", k, tc.name), func(t *testing.T) {
				out, err := i.invoke(t, exe, "", 1, tc.name)
				if out != "" {
					t.Fatalf("pipeline read before admission: %q", out)
				}
				requireText(t, err, tc.why)
			})
		}
	}
}
