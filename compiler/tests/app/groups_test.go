package app

import (
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

// Four independent columns. Two sums share an input, some rows
// contribute to neither, and the last column maps a second grouping.
const groupedRows = `
events ← ⟨area: i32[·], channel: i32[·], op: i32[·], value: i64[·]⟩
summary ← ⟨credits: ℤ, balance: i64[3], plus: i64, minus: i64⟩

Parse raw∷u8[·] ←
    p ← 6 × ⍳ ⌊ (≢ raw) ÷ 6
    Digit k ← (i32 ⍕ raw[p + k] - 48u8).packed
    Cost k ← (10i32 × Digit k) + Digit k + 1
    v ← (i64 ⍕ Cost 3).packed
    ⟨op: Digit 2, area: Digit 0, channel: Digit 1, value: v⟩
e∷events Split area ←
    keep ← (e.area = area) ∧ e.op ≠ 2i32
    amounts ← e.value[keep]
    out ← e.op[keep] = 1i32
    income ← amounts[e.op[keep] = 0i32]
    loss ← amounts[out]
    signed ← {0i64 - ⍵}⌾_[⍸ out] amounts
    bins ← (i32 ⍕ ⍳ 3).packed , e.channel[keep]
    balance ← bins (+/)⌸ ([3] ▽ [0i64]) , signed
    ⟨credits: ≢ income, plus: 0i64 +/ income, minus: 0i64 +/ loss, balance: balance⟩
x∷summary Add y∷summary ←
    scalar ← ⟨credits: x.credits + y.credits, plus: x.plus + y.plus, minus: x.minus + y.minus⟩
    scalar ∪ ⟨balance: x.balance + y.balance⟩
i Show s∷summary ←
    (+/ s.balance) ≠ s.plus - s.minus : ↯ "bad summary"
    best ← (⍒ s.balance)[0]
    low ← (⍋ s.balance)[0]
    row ← i‿best‿low‿s.credits‿(⊥ s.plus)‿(⊥ s.minus)
    ";" std.text.Join ⍕¨ row
Write groups ←
    both ← groups , [Add/ groups]
    lines ← (⍳ 6) Show¨ both
    ⊤ "report " , ("|" std.text.Join lines) , "."
Report x∷events ← Write x Split¨ (i32 ⍕ ⍳ 5).packed
Batch bytes ← Report Parse bytes
`

func TestGroupedRows(t *testing.T) {
	env := installed(t)
	src := env.write(t, groupedRows+`
raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⟨decoded: first⟩ ↞ std.text.FromUtf8 Batch raw
⟨decoded: second⟩ ↞ std.text.FromUtf8 Report Parse raw
⎕ std.io.console.Print first
⎕ std.io.console.Print second
`)
	requireText(t, env.compiler(t, "explain", src, "--ir"), "Batch  grouped column reductions", "Report  grouped column reductions")
	exes := []string{env.build(t, src, "report"), env.build(t, src, "unfused", "--no-opt")}
	rng := rand.New(rand.NewSource(9809))
	type group struct {
		credits, plus, minus int
		buckets              [3]int
	}
	for _, n := range []int{1, 2, 7, 128, 513, 1536} {
		var rows [6]group
		var input strings.Builder
		for i := 0; i < n; i++ {
			k, ch, op, x := rng.Intn(7), rng.Intn(3), rng.Intn(3), rng.Intn(100)
			if i < 2 {
				k, ch, op, x = 0, 2-i, 0, 9
			}
			fmt.Fprintf(&input, "%d %d %d %d %d 10 ", k+48, ch+48, op+48, x/10+48, x%10+48)
			if k >= 5 || op == 2 {
				continue
			}
			for _, p := range []int{k, 5} {
				r := &rows[p]
				if op == 0 {
					r.credits++
					r.plus += x
					r.buckets[ch] += x
				} else {
					r.minus += x
					r.buckets[ch] -= x
				}
			}
		}
		// A trailing partial record is outside the index expression.
		input.WriteString("1 2 3\n")
		var parts []string
		for i, r := range rows {
			best, low := 0, 0
			for j, x := range r.buckets {
				if x > r.buckets[best] {
					best = j
				}
				if x < r.buckets[low] {
					low = j
				}
			}
			parts = append(parts, fmt.Sprintf("%d;%d;%d;%d;%d;%d", i, best, low, r.credits, r.plus, r.minus))
		}
		want := "report " + strings.Join(parts, "|") + "."
		for _, exe := range exes {
			env.success(t, exe, input.String(), want+"\n"+want)
		}
	}
	compareFaults(t, groupedRows+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Batch b"00342\n"
`, 1, "bad summary")
	compareFaults(t, groupedRows+`
⎕ Main env ⇐
    n ← ≢ env.argv
    ⎕ std.io.console.Print Batch b"00/42\n"
`, 1, "expected a nonnegative machine integer")
}
