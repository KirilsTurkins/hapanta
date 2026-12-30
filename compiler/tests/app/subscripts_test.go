package app

import (
	"encoding/binary"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

const decodeRows = `Decode raw ←
    bytes ← ⊥ 5 ↓ raw
    n ← ⌊ (≢ bytes) ÷ 8
    s Step i ←
        p ← 8 × i
        j ← bytes[p] + 256 × bytes[p + 1]
        j ≥ n : s + 7
        q ← 8 × j
        a ← bytes[q + 4] + 256 × bytes[q + 5]
        b ← bytes[q + 6] + 256 × bytes[q + 7]
        s + a + 65536 × b
    0 Step/ ⍳ n

`

func TestSubscripts(t *testing.T) {
	env := installed(t)
	src := env.write(t, decodeRows+`raw ← (u8 ⍕ ⎕ std.io.console.ReadI32 ⟨⟩).packed
⎕ std.io.console.Print Decode raw
`)
	ir := env.compiler(t, "explain", src, "--ir")
	requireText(t, ir, "Decode  checked native loop", "little-endian reads=2")
	fast := env.build(t, src, "native")
	plain := env.build(t, src, "plain", "--no-opt")
	rng := rand.New(rand.NewSource(542))
	for _, n := range []int{1, 2, 9, 47, 318, 2049} {
		for _, suffix := range []int{0, 7} {
			b := make([]byte, 5+8*n+suffix)
			_, _ = rng.Read(b)
			var want uint64
			for i := range n {
				at := 5 + 8*i
				j := rng.Intn(n + 1)
				if i == 0 {
					j = n - 1
				}
				if i == 1 {
					j = 65535
				}
				if i == n-1 {
					binary.LittleEndian.PutUint32(b[at+4:], 0xffffffff)
				}
				binary.LittleEndian.PutUint16(b[at:], uint16(j))
			}
			for i := range n {
				j := int(binary.LittleEndian.Uint16(b[5+8*i:]))
				if j >= n {
					want += 7
				} else {
					want += uint64(binary.LittleEndian.Uint32(b[9+8*j:]))
				}
			}
			var input strings.Builder
			for _, value := range b {
				fmt.Fprintf(&input, "%d ", value)
			}
			input.WriteByte('\n')
			for _, exe := range []string{fast, plain} {
				env.success(t, exe, input.String(), fmt.Sprint(want))
			}
		}
	}

	// Only the low pair is known to fit without the guard. On an
	// incomplete referenced row, preserve the precise failing index.
	unguarded := strings.Replace(decodeRows, "        j ≥ n : s + 7\n", "", 1)
	compareFaults(t, unguarded+`
Bad "0" ← b"abcde" , 1u8‿0u8 , b"abcdef"
Bad "1" ← b"abcde" , 1u8‿0u8 , b"abcdef1234567"
Bad "2" ← b"abcde" , 255u8‿255u8 , b"abcdef"
⎕ Main env ⇐
    ⎕ std.io.console.Print Decode Bad env.argv[0]
`, 3, "outside axis")
}
