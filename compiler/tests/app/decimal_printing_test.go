package app

import (
	"fmt"
	"math/big"
	"math/rand"
	"strings"
	"testing"
)

func TestDecimalPrinting(t *testing.T) {
	env := installed(t)
	var numbers, want []string
	appendCase := func(n *big.Int) {
		numbers = append(numbers, strings.Replace(n.String(), "-", "¯", 1))
		delta := new(big.Int).Sub(big.NewInt(17), n)
		want = append(want, fmt.Sprintf("μ%s→%s/17#%s", n, delta, n))
	}
	for _, base := range []int64{2, 10} {
		power := big.NewInt(1)
		for power.BitLen() <= 65 {
			for _, off := range []int64{-1, 0, 1} {
				x := new(big.Int).Add(power, big.NewInt(off))
				appendCase(x)
				appendCase(x.Neg(x))
			}
			power.Mul(power, big.NewInt(base))
		}
	}
	rng := rand.New(rand.NewSource(351094))
	for range 64 {
		appendCase(big.NewInt(int64(rng.Uint64())))
	}

	src := env.write(t, `
Label fields ← ⊤ "μ" , (⍕ fields.x) , "→" , (⍕ fields.y - fields.x) , "/" , ⍕ fields.y
Bare n ← ⊤ ⍕ n
Row n ←
    ⟨decoded: msg⟩ ↞ std.text.FromUtf8 Label ⟨x: n, y: 17⟩
    ⟨decoded: number⟩ ↞ std.text.FromUtf8 Bare n
    msg , "#" , number

values ← `+strings.Join(numbers, "‿")+`
⎕ std.io.console.Print "|" std.text.Join Row¨ values
⎕ std.io.console.Print (Bare 1‿2) ≡ ⊤ ⍕ 1‿2
⎕ std.io.console.Print (Bare 3.5) ≡ ⊤ ⍕ 3.5
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Label  decimal fields to UTF-8, fields=3", "Bare  decimal fields to UTF-8, fields=1")
	for j, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		exe := env.build(t, src, fmt.Sprintf("print-%d", j), flags...)
		env.success(t, exe, "", strings.Join(want, "|")+"\ntrue\ntrue")
	}
}
