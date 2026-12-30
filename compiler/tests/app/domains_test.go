package app

import (
	"fmt"
	"math/rand"
	"strconv"
	"strings"
	"testing"
)

const narrowColumns = `
Narrow x ← (i32 ⍕ (i64 ⍕ x).packed).packed
Table d ←
    scores ← d.data ∷ i32[·]
    probes ← d.lookups ∷ i32[·]
    +/ scores[probes]
`

func TestColumnDomains(t *testing.T) {
	env := installed(t)
	src := env.write(t, narrowColumns+`
v ← ⎕ std.io.console.ReadI32 ⟨⟩
n ← ⊥ v[0]
values ← Narrow n ↑ 1 ↓ v
keys ← Narrow (n + 1) ↓ v
⎕ std.io.console.Print Table ⟨data: values, lookups: keys⟩
⎕ std.io.console.Print (+/ values) ≡ +/ n ↑ 1 ↓ v
⎕ std.io.console.Print (i32 ⍕ 0i64‿2147483647i64‿¯2147483648i64‿2147483648i64‿¯2147483649i64).mismatch
⎕ std.io.console.Print (i32 ⍕ 0i64‿¯9223372036854775808i64‿9223372036854775807i64).mismatch
⎕ std.io.console.Print (i32 ⍕ 65535u32‿2147483647u32‿4294967295u32).mismatch
⎕ std.io.console.Print (i32 ⍕ 0u64‿9223372036854775808u64‿18446744073709551615u64).mismatch
⎕ std.io.console.Print (i32 ⍕ 2u64‿42u64‿2147483647u64).packed ≡ 2i32‿42i32‿2147483647i32
⎕ std.io.console.Print (i32 ⍕ ¯2147483648i64‿0i64‿2147483647i64).packed ≡ ¯2147483648i32‿0i32‿2147483647i32
`)
	plan := env.compiler(t, "explain", src, "--ir")
	requireText(t, plan, "Table  checked indexed sum")
	var binaries []string
	for i, flags := range [][]string{nil, {"--max256"}, {"--scalar"}, {"--no-opt"}} {
		binaries = append(binaries, env.build(t, src, fmt.Sprintf("width%d", i), flags...))
	}
	rng := rand.New(rand.NewSource(16779))
	for _, n := range []int{1, 2, 15, 16, 17, 31, 32, 63, 64, 65, 127, 128, 129, 191, 192, 193, 255, 256, 257, 2048, 8191, 8209} {
		for _, signed := range []bool{false, true} {
			values := make([]int, n)
			var input strings.Builder
			fmt.Fprint(&input, n)
			for i := range values {
				v := rng.Intn(4096)
				if signed && i&1 == 0 {
					v = -v - 1
				}
				values[i] = v
				fmt.Fprint(&input, " ", v)
			}
			sum := 0
			for i := 0; i < n+7; i++ {
				at := rng.Intn(n)
				if i == 0 {
					at = n - 1
				}
				sum += values[at]
				fmt.Fprint(&input, " ", at)
			}
			input.WriteByte('\n')
			for _, exe := range binaries {
				env.success(t, exe, input.String(), strconv.Itoa(sum)+"\ntrue\n3\n1\n2\n1\ntrue\ntrue")
			}
		}
	}
	compareFaults(t, narrowColumns+`
Bad "0" ← (Narrow 0i32‿1i32) , [2i32]
Bad "1" ← {2i32}⌾_[1] Narrow 0i32‿1i32
Bad "2" ← Narrow 0i32‿1i32‿2i32
Bad "3" ← (Narrow ([64] ▽ [0i32])) , [¯3i32]
⎕ Main env ⇐
    ⎕ std.io.console.Print Table ⟨data: Narrow 3i32‿4i32, lookups: Bad env.argv[0]⟩
`, 4, "outside axis")
	compareFaults(t, narrowColumns+`
TooBig "0" ← Narrow 2147483647i32‿1i32‿¯1i32
TooBig "1" ← (Narrow 0i32‿1i32) , [2147483647i32]
TooBig "2" ← {2147483647i32}⌾_[0] Narrow 0i32‿1i32‿0i32
⎕ Main env ⇐
    data ← TooBig env.argv[0]
    ⎕ std.io.console.Print Table ⟨data: data, lookups: Narrow 0i32‿1i32‿2i32⟩
`, 3, "overflow")
}
