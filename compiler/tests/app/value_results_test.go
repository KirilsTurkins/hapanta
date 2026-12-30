package app

import (
	"fmt"
	"strings"
	"testing"
)

// Use more arms than the leaf expansion budget so the caller really
// receives a value back through the compiled calling convention.
func testResultFacts(t *testing.T) {
	var methods strings.Builder
	for _, equation := range []struct{ name, arm, last string }{
		{"Score", "7", "17"},
		{"SameFlag", "true", "false"},
		{"Bit", "19u8", "255u8"},
		{"Vary", "7", `"missing"`},
		{"Lookup", "3", "x"},
		{"LookupMask", "true", "x = 0"},
		{"Working", "3", "≢ x , x"},
		{"Cut", "3", "≢ 1 ↓ x"},
		{"Grade", "7", "17"},
		{"Decide", "true", "false"},
	} {
		parameter := "x"
		if equation.name == "Grade" || equation.name == "Decide" {
			parameter = "x∷ℤ"
		}
		fmt.Fprintf(&methods, "%s %s ←\n", equation.name, parameter)
		for i := 0; i < 8; i++ {
			fmt.Fprintf(&methods, "    x ≡ %d : %s\n", i, equation.arm)
		}
		fmt.Fprintf(&methods, "    %s\n", equation.last)
	}
	code := source(t, methods.String()+`Add x ← 1 + Score x
Invert x ← ¬ SameFlag x
Shift x ← 1u8 + Bit x
Present x ← (Vary x) ≡ 7
Project x ← (Lookup x) ≡ x
Toggle x ← ¬ LookupMask x
Double x ← 2 × Working x
Shorter x ← (Cut x) + 1
Pass x ← 1 + Grade x
Deny x ← ¬ Decide x
Few x ←
    x ≡ 0 : 7
    x ≡ 1 : 9
    11
Join x ← (Few x) + Few x
Maybe x ←
    x ≡ 0 : 7
    x
Dynamic x ← (Maybe x) ≡ "new"
Chosen x ←
    x ≡ 0 : true
    x = 1
Mask x ← ¬ Chosen x
⎕ Save x ←
    n ← Add x
    _ ← ⎕ std.io.console.Print n ≡ 18
    n + x
⎕ Check x ←
    result ← ⎕ Save x
    ⎕ std.io.console.Print result ≡ 1152921504606846993
⎕ std.io.console.Print (Add 3) ≡ 8
⎕ std.io.console.Print (Add 8) ≡ 18
⎕ std.io.console.Print ¬ Invert 4
⎕ std.io.console.Print Invert 9
⎕ std.io.console.Print (Shift 3) ≡ 20u8
⎕ std.io.console.Print Present 0
⎕ std.io.console.Print ¬ Present 9
⎕ std.io.console.Print Project "string"
⎕ std.io.console.Print Project ⟨key: "x"⟩
⎕ std.io.console.Print (Toggle 0‿2) ≡ false‿true
⎕ std.io.console.Print (Double b"example") ≡ 28
⎕ std.io.console.Print (Join 1) ≡ 18
⎕ std.io.console.Print (Join 31) ≡ 22
⎕ std.io.console.Print Dynamic "new"
⎕ std.io.console.Print (Mask 1‿3) ≡ false‿true
⎕ std.io.console.Print (Shorter b"abc") ≡ 3
⎕ std.io.console.Print (Pass 3) ≡ 8
⎕ std.io.console.Print (Pass 3‿8) ≡ 8‿18
⎕ std.io.console.Print (Pass (8‿2)@[key]) ≡ (18‿8)@[key]
⎕ std.io.console.Print (Deny 8) ≡ true
⎕ std.io.console.Print (Deny 1‿9) ≡ false‿true
⎕ Lift x ←
    _ ← ⎕ std.io.console.Print "entered" ≡ "entered"
    Pass x
⎕ LiftCheck x ←
    result ← ⎕ Lift x
    ⎕ std.io.console.Print result ≡ 8‿18
⎕ LiftCheck 1‿9
⎕ Check 1152921504606846975
`)
	plan := run(t, "explain", code, "--ir")
	requireText(t, plan, "Add  known scalar results=1", "Invert  known scalar results=1",
		"Shift  known scalar results=1", "Add  calls without scratch saves=1",
		"Add  inline scalar operations=1", "Join  merged scalar results=2", "Double  known scalar results=1",
		"Double  calls without scratch saves=1", "Shorter  known scalar results=1",
		"Pass  checked scalar results=1", "Deny  checked scalar results=1")
	excludeText(t, plan, "Shorter  calls without scratch saves=", "Present  known scalar results=",
		"Project  known scalar results=", "Toggle  known scalar results=", "Dynamic  merged scalar results=", "Mask  merged scalar results=")
	answers := make([]string, 25)
	for i := range answers {
		answers[i] = "true"
	}
	for _, mode := range cpuModes {
		checkLines(t, run(t, append([]string{"run", code}, mode...)...), answers)
	}
	compareFaults(t, methods.String()+`⎕ Fail x ←
    _ ← ⎕ std.io.console.Print "entered"
    x ≡ "0" : 1u8 + Bit 8
    x ≡ "1" : (Vary 9) + 1
    (b"abc")[Score 8]
⎕ Main env ⇐
    reply ← ⎕ Fail env.argv[0]
    ⎕ std.io.console.Print reply
`, 3, "program.hap")
}
