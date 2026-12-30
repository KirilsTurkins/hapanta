package app

import (
	"fmt"
	"path/filepath"
	"runtime"
	"strings"
	"testing"
)

// The numeric reader first commits a line read. Its generated integer
// decoder can allocate token columns and then decline to ordinary code.
// The retry must keep the original line and any earlier caller results.
func TestTemporaryOwnership(t *testing.T) {
	env := installed(t)
	// Grade is large enough to keep the direct call in Pass. It leaves
	// the scratch cursor unchanged. Calling it on a vector needs lifting.
	var grade strings.Builder
	grade.WriteString("Grade x∷ℤ ←\n")
	for i := 0; i < 8; i++ {
		fmt.Fprintf(&grade, "    x ≡ %d : 7\n", i)
	}
	src := env.write(t, grade.String()+`    17
Pass x ← 1 + Grade x
first ← ⎕ std.io.console.ReadI32 ⟨⟩
second ← ⎕ std.io.console.ReadI32 ⟨⟩
⎕ std.io.console.Print ((+/ first) × 3i32) + +/ second
⎕ std.io.console.Print Pass 0‿9
`)
	for i, flags := range bothModes {
		exe, obj := nativeOutputNames(filepath.Join(env.work, fmt.Sprintf("retry%d", i)))
		plan := env.compiler(t, append([]string{"build", src, "-o", exe, "--object", obj, "--verbose"}, flags...)...)
		if i == 0 && runtime.GOARCH == "amd64" {
			requireText(t, plan, "Pass  calls without scratch saves=1")
			_, calls := nativeReferences(t, obj)
			// A direct child may use an owned primitive without touching the
			// scratch cursor. Every ordinary retry must release its handles.
			n, m := calls["hp_local_rewind"], calls["hp_local_complete"]
			if n == 0 || n != m {
				t.Fatalf("found %d handle rewinds for %d direct retries", n, m)
			}
		}

		line := strings.Repeat("1 ", 65536)
		for _, test := range []struct{ input, want string }{
			{"\n2 5\n", "7\n"},
			{"2 5\n\n", "21\n"},
			{line + "\n2 5\n", "196615\n"},
			{"2 5\n" + line + "\n", "65557\n"},
		} {
			out, err := env.invoke(t, exe, test.input, 0)
			if want := test.want + "[8 18]\n"; out != want || err != "" {
				t.Fatalf("mode %d got %q with %q, want %q", i, out, err, want)
			}
		}
		out, err := env.invoke(t, exe, line+"\n4 bad 7\n8 9\n", 1)
		if out != "" {
			t.Fatalf("unexpected output after invalid input %q", out)
		}
		requireText(t, err, "invalid numeric input bad")
	}
}
