package app

import (
	"fmt"
	"path/filepath"
	"strings"
	"testing"
)

// Companion to the file listings in chapters 18 and 19. These cases need
// multiple compilation roots or changes to the input of an existing binary.
func TestCallContracts(t *testing.T) {
	const heading = "Totals a∷ℤ[row:m,col:n] ⇐ +/@col a\n"
	const law = "Totals ℤ[row:m,col:n] ⊨ ℤ[row:m]\n"
	const missing = "missing axis col"
	const report = `Safe _ ⇐ 7
Report flagged ⇐
    flagged : here.stats.Totals [1‿2 ⋄ 3‿4]@[row,item]
    0‿0
`
	t.Run("selection", func(t *testing.T) {
		i := installed(t)
		// The argument check is present even without a result law.
		save(t, filepath.Join(i.work, "stats.hap"), heading)
		file := filepath.Join(i.work, "report.hap")
		caller := i.write(t, "⎕ std.io.console.Print here.report.Report false\n")
		safe := save(t, filepath.Join(i.work, "safe.hap"), "⎕ std.io.console.Print here.report.Safe ⟨⟩\n")
		for _, body := range []string{report, "F ← here.stats.Totals\n" + strings.Replace(report, "here.stats.Totals", "F", 1)} {
			save(t, file, body)
			for _, mode := range bothModes {
				for _, root := range []string{file, caller} {
					requireText(t, reject(t, append([]string{"check", root}, mode...)...), missing, "report.hap:", "stats.hap:")
				}
				args := []string{"build", caller, "-o", filepath.Join(i.work, "rejected.exe")}
				requireText(t, reject(t, append(args, mode...)...), missing)
				// Compiling another member alone does not check Report's body.
				run(t, append([]string{"check", safe}, mode...)...)
			}
		}
	})
	t.Run("dependency", func(t *testing.T) {
		i := installed(t)
		library := directory(t, i.work, "math")
		client := directory(t, i.work, "client")
		save(t, filepath.Join(i.work, "workspace.hap"), "⟨members: \"math\"‿\"client\"⟩\n")
		save(t, filepath.Join(library, "package.hap"), `⟨name: "data/metrics",
    needs: ⟨⟩, exposes: ["stats"]⟩
`)
		save(t, filepath.Join(client, "package.hap"), `⟨name: "data/reports",
    needs: ⟨kit: "data/metrics"⟩, exposes: []⟩
`)
		save(t, filepath.Join(library, "stats.hap"), law+heading)
		file := filepath.Join(client, "report.hap")
		body := strings.Replace(report, "here.stats", "kit.stats", 1)
		for _, mode := range bothModes {
			save(t, file, body)
			requireText(t, reject(t, append([]string{"check", file}, mode...)...), missing, "report.hap:", "stats.hap:")
			// Correcting one label makes both paths legal. The result law
			// belongs to Totals, so Report's fallback can remain positional.
			correct := strings.Replace(body, "row,item", "row,col", 1)
			save(t, file, correct+`"Both paths" ⊨
    (Report false) ≡ 0‿0
    (Report true) ≡ (3‿7)@[row]
`)
			requireText(t, run(t, append([]string{"test", file}, mode...)...), "PASS  ")
		}
	})
	t.Run("literal cells", func(t *testing.T) {
		i := installed(t)
		stats := filepath.Join(i.work, "stats.hap")
		const wide = "[1‿2‿3 ⋄ 4‿5‿6]@[row,col]"
		for _, tc := range []struct{ form, data, diagnostic string }{
			{"ℤ[row:m,col:n]", "(1‿2)@[row]", "insufficient rank"},
			{"ℤ[row:m,col:2]", wide, "axis col has lengths 2 and 3"},
			{"ℤ[row:m,col:m]", wide, "axis col for m has lengths 2 and 3"},
		} {
			save(t, stats, "Totals a∷"+tc.form+" ⇐ ≢ a\n")
			root := i.write(t, strings.Replace(report, "[1‿2 ⋄ 3‿4]@[row,item]", tc.data, 1))
			for _, mode := range bothModes {
				requireText(t, reject(t, append([]string{"check", root}, mode...)...), tc.diagnostic)
			}
		}
	})
	t.Run("known labels", func(t *testing.T) {
		i := installed(t)
		save(t, filepath.Join(i.work, "stats.hap"), law+heading)
		file := i.write(t, `⎕ Main env ⇐
    line ← ⎕ std.io.console.ReadLine ⟨⟩
    n ← ≢ std.text.Scalars line
    a ← (2‿n ⍴ ⍳ 2 × n)@[row,item]
    _ ← ⎕ std.io.console.Print here.stats.Totals a
    0
`)
		for _, mode := range bothModes {
			requireText(t, reject(t, append([]string{"check", file}, mode...)...), missing, "[row,item]")
		}
	})
	// The labels and both rows arrive in one bounded stream reply.
	// The same executable must accept, reject or skip the call as appropriate.
	const reader = `Row line ← ({ℤ std.math.number.Parse ⍵}¨ "," std.text.Split line.text).number
⎕ Read source ← ⎕ source std.task.stream.Collect 3
Report spec ←
    spec.enabled : here.stats.Totals spec.table
    0‿0
⎕ Main env ⇐
    ⟨collected: lines⟩ ↞ ⎕ env.files std.io.WithLines ⟨path: "table", run: Read⟩
    labels ← "," std.text.Split lines[0].text
    a ← labels @ [Row lines[1] ⋄ Row lines[2]]
    result ← Report ⟨enabled: env.argv[0] ≡ "yes", table: a⟩
    _ ← ⎕ std.io.console.Print result
    0
`
	const square = "row,col\n1,2\n3,4\n"
	const wide = "row,col\n1,2,3\n4,5,6\n"
	const wrong = "row,item\n1,2\n3,4\n"
	type trial struct{ input, branch, output, fault string }
	cases := []struct {
		name, stats string
		inputs      []trial
	}{
		{"independent", law + heading, []trial{
			{wrong, "no", "[0 0]", ""},
			{wrong, "yes", "", missing},
			{square, "yes", "[row:2] [3 7]", ""},
			{wide, "yes", "[row:2] [6 15]", ""},
			{"col,row\n1,2\n3,4\n", "yes", "[row:2] [4 6]", ""},
		}},
		{"fixed", strings.ReplaceAll(law+heading, "col:n", "col:2"), []trial{
			{square, "yes", "[row:2] [3 7]", ""},
			{wide, "yes", "", "axis col has lengths 2 and 3"},
		}},
		{"repeated", strings.ReplaceAll(law+heading, "col:n", "col:m"), []trial{
			{square, "yes", "[row:2] [3 7]", ""},
			{wide, "yes", "", "axis col for m has lengths 2 and 3"},
		}},
		// Keep the heading but remove the only operation needing col.
		// The bad table must still fail before entering the body.
		{"heading only", "Totals a∷ℤ[row:m,col:n] ⇐ ≢ a\n", []trial{
			{wrong, "yes", "", missing},
			{square, "yes", "2", ""},
		}},
		{"body only", "Totals a ⇐ +/@col a\n", []trial{
			{wrong, "yes", "", missing},
			{"region,col\n1,2\n3,4\n", "yes", "[region:2] [3 7]", ""},
		}},
		{"no label requirement", "Totals a ⇐ ≢ a\n", []trial{
			{wrong, "yes", "2", ""},
		}},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			i := installed(t)
			save(t, filepath.Join(i.work, "stats.hap"), tc.stats)
			root := i.write(t, reader)
			for n, mode := range bothModes {
				opts := []string{"--grant", "argv", "--grant", "files=read:" + i.work}
				binary := i.build(t, root, fmt.Sprintf("reader%d", n), append(opts, mode...)...)
				for _, input := range tc.inputs {
					save(t, filepath.Join(i.work, "table"), input.input)
					if input.fault != "" {
						out, err := i.invoke(t, binary, "", 1, input.branch)
						if out != "" {
							t.Fatalf("fault published output %q", out)
						}
						requireText(t, err, input.fault)
						continue
					}
					out, err := i.invoke(t, binary, "", 0, input.branch)
					if got := strings.TrimSpace(out); got != input.output || err != "" {
						t.Fatalf("input %q, got %q with stderr %q, want %q", input.input, got, err, input.output)
					}
				}
			}
		})
	}
}
