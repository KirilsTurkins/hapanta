package app

import (
	"encoding/json"
	"fmt"
	"strings"
	"testing"
)

// Inspect imports as an editor would. One binding makes all of a module's
// shared names visible. Check every public name against its resolved symbol
// so a qualified alias cannot hide a missing comment or a broken signature.
func TestStandardEditorHelp(t *testing.T) {
	i := installed(t)
	type module struct {
		members  []string
		constant bool
	}
	byName := make(map[string]*module)
	var modules []*module
	for _, line := range strings.Split(i.compiler(t, "standard"), "\n") {
		fields := strings.Fields(line)
		if len(fields) == 0 {
			continue
		}
		if len(fields) < 4 || !strings.HasPrefix(fields[0], "std.") {
			t.Fatalf("unrecognized standard entry %q", line)
		}
		path := fields[0]
		family := path[:strings.LastIndexByte(path, '.')]
		m := byName[family]
		if m == nil {
			m = &module{constant: fields[3] == "value"}
			byName[family] = m
			modules = append(modules, m)
		}
		m.members = append(m.members, path)
	}
	if len(modules) == 0 {
		t.Fatal("empty standard edition")
	}
	checked := 0
	// Limit peak memory even for editions with many dependencies.
	for start := 0; start < len(modules); start += 64 {
		batch := modules[start:min(start+64, len(modules))]
		var src strings.Builder
		for n, m := range batch {
			label := "Probe"
			if m.constant {
				label = "probe"
			}
			fmt.Fprintf(&src, "%s%d ← %s\n", label, n, m.members[0])
		}
		type symbol struct{ Key, Name, Signature, Documentation string }
		var report struct {
			Diagnostics []struct{ File, Message string }
			Symbols     []symbol
			Aliases     []struct{ Name, Key string }
		}
		if err := json.Unmarshal([]byte(i.compiler(t, "inspect", i.write(t, src.String()))), &report); err != nil {
			t.Fatal(err)
		}
		for _, d := range report.Diagnostics {
			t.Errorf("%s %s", d.File, d.Message)
		}
		targets := make(map[string]symbol)
		for _, s := range report.Symbols {
			if s.Key != "" {
				targets[s.Key] = s
			}
		}
		aliases := make(map[string]string)
		for _, a := range report.Aliases {
			aliases[a.Name] = a.Key
		}
		for _, m := range batch {
			for _, name := range m.members {
				s, ok := targets[aliases[name]]
				if !ok || s.Name != name[strings.LastIndexByte(name, '.')+1:] || strings.TrimSpace(s.Documentation) == "" || !strings.Contains(s.Signature, s.Name) {
					t.Errorf("%s has incomplete editor information for %q", name, aliases[name])
				}
				checked++
			}
		}
	}
	t.Logf("verified signatures and help for %d names in %d modules", checked, len(modules))
}
