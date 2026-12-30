package app

import "testing"

const scalarLawExamples = `Total ℤ ⊨ ℤ
Total n∷ℤ ←
    n ≤ 0 : 0
    n + Total n - 1
f32 Test f32 ⊨ flag
x∷f32 Test y∷f32 ←
    x ≠ x : false
    x ≤ y
Magnitude f32 ⊨ f32
Magnitude x∷f32 ←
    x < 0f32 : - x
    x
Magnitude f64 ⊨ f64
Magnitude x∷f64 ←
    x < 0f64 : - x
    x
Length v∷ℤ[items:n] ← n
`

// A scalar law predicts a successful cell without choosing a value for
// a missing argument. Overload and frame checks still precede prediction.
func TestScalarLaws(t *testing.T) {
	env := installed(t)
	path := env.write(t, scalarLawExamples+`"Predict, agree and allocate" ⊨
    (Total ℤ) ≡ ℤ
    (Total ℤ[day:·]) ≡ ℤ[day:·]
    (Total 2‿0 ⍴ ⍳ 0) ≡ 2‿0 ⍴ ⍳ 0
    (Total 0‿4‿8) ≡ 0‿10‿36
    (Length ℤ[items:7]) ≡ 7
    (Magnitude f32) ≡ f32
    (Magnitude f64[item:3]) ≡ f64[item:3]
    empty ← (2‿0‿3 ⍴ ([] ∷ f32[0]))@[a,b,c]
    (Magnitude empty) ≡ empty
    (Magnitude ¯2f64‿3f64) ≡ 2f64‿3f64
    (1f32 Test f32[n:4]) ≡ flag[n:4]
    (f32[x:2,y:3] Test f32[y:3]) ≡ flag[x:2,y:3]
    (∷ empty Test 0f32) ≡ flag[a:2,b:0,c:3]
    (1f32 Test 0f32‿1f32) ≡ false‿true
    (std.math.Expm1 empty) ≡ empty
    (std.math.Log1p empty) ≡ empty
    (empty std.math.Hypot 1f32) ≡ empty
    (std.math.Log1p f64[row:·]) ≡ f64[row:·]
    (std.math.Expm1 f64) ≡ f64
    (f64 std.math.Hypot f64[row:7]) ≡ f64[row:7]
`)
	for _, mode := range cpuModes {
		env.test(t, path, 1, mode...)
	}
	compareFaults(t, scalarLawExamples+`Echo x ← x
Check ℤ ⊨ ℤ
Check x∷ℤ ← Echo "bad"
Choose i ←
    i ≡ "0" : f32[n:0,m:4] Test f32[n:0,m:3]
    i ≡ "1" : Magnitude i32[0]
    i ≡ "2" : f32[x:2] Test f32[y:3]
    Check 1
⎕ Main env ⇐
    log ← ⎕ std.io.console.Print Choose env.argv[0]
    0
`, 4, "")
}
