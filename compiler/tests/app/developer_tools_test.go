package app

import (
	"encoding/json"
	"strings"
	"testing"
)

func TestDeveloperTools(t *testing.T) {
	for _, mode := range bothModes {
		name := "optimized"
		if len(mode) > 0 {
			name = "reference"
		}
		t.Run(name, func(t *testing.T) {
			env := installed(t)
			examples := guideListings(t, env.libraryGuide("development/tools.md"))
			env.test(t, env.write(t, strings.Join(examples, "\n\n")), 2, mode...)
			src := "library/tests/fixtures/development/inventory.hap"
			flags := append([]string{"--force", "--grant", "stdout"}, mode...)
			out, diag := env.invoke(t, env.build(t, src, "inventory", flags...), "", 0)
			var doc struct {
				BomFormat, SpecVersion string
				Version                int
				Components             []struct {
					ID                  string `json:"bom-ref"`
					Name, Version, Type string
					Licenses            []struct{ Expression string }
				}
				Dependencies []struct {
					Ref       string
					DependsOn []string
				}
			}
			if err := json.Unmarshal([]byte(out), &doc); err != nil || diag != "" || doc.BomFormat != "CycloneDX" || doc.SpecVersion != "1.5" || doc.Version != 1 || len(doc.Components) != 2 || len(doc.Dependencies) != 2 {
				t.Fatalf("inventory %q, stderr %q, parse error %v", out, diag, err)
			}
			c, d := doc.Components[0], doc.Dependencies[1]
			if c.ID != "a" || c.Name != "雪\"\\" || c.Version != "1.0" || c.Type != "library" || len(c.Licenses) != 1 || c.Licenses[0].Expression != "MIT" || d.Ref != "b" || len(d.DependsOn) != 1 || d.DependsOn[0] != c.ID || doc.Dependencies[0].DependsOn == nil {
				t.Fatalf("wrong component or dependency: %s", out)
			}

			src = "library/tests/fixtures/development/profile.hap"
			flags = append([]string{"--force", "--grant", "system", "--grant", "stdout"}, mode...)
			env.success(t, env.build(t, src, "profile", flags...), "", "012")
		})
	}
}
