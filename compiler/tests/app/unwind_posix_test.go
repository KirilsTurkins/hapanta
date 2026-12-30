//go:build linux || darwin

package app

import (
	"fmt"
	"strings"
	"testing"
)

// Keep more than one 4 KiB page of handles live across a nested call.
// Neither the caller nor the ordinary fault path may lose the return PC.
func largeFaultFrame() string {
	var body strings.Builder
	body.WriteString("Pick a ⇐ a[99]\nWide seed ⇐\n")
	names := make([]string, 640)
	for i := range names {
		names[i] = fmt.Sprintf("v%d", i)
		fmt.Fprintf(&body, "    %s ← seed + %d\n", names[i], i)
	}
	fmt.Fprintf(&body, "    item ← Pick 1‿2\n    item , %s\n", strings.Join(names, "‿"))
	body.WriteString("⎕ std.io.console.Print Wide 5\n")
	return body.String()
}

func TestPosixFaults(t *testing.T) {
	for _, c := range []struct{ name, body string }{
		{"selection", "Pick a ⇐ a[99]\n⎕ std.io.console.Print Pick 1‿2\n"},
		{"overflow", "⎕ std.io.console.Print 2147483647i32 + 1i32\n"},
		{"large", largeFaultFrame()},
	} {
		t.Run(c.name, func(t *testing.T) {
			env := installed(t)
			src := env.write(t, c.body)
			fast := env.build(t, src, "native")
			slow := env.build(t, src, "plain", "--no-opt")
			_, normal := env.invoke(t, fast, "", 1)
			_, plain := env.invoke(t, slow, "", 1)
			if normal == "" || normal != plain {
				t.Fatalf("different faults %q and %q", normal, plain)
			}
			requireText(t, normal, "case.hap")
			excludeText(t, normal, "link failed", "Abort trap", "terminating", "unknown symbol")
		})
	}
}
