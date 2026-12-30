package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"math"
	"math/rand"
	"strings"
	"testing"
)

// Compare the observable IEEE encoding, including the sign of zero.
// Rounding the product separately matters even for finite operands.
func TestDeviceFloat(t *testing.T) {
	var left, right []byte
	var expected [4][]byte
	order := binary.BigEndian
	pair := func(x, y uint32) {
		left = order.AppendUint32(left, x)
		right = order.AppendUint32(right, y)
		a, b := math.Float32frombits(x), math.Float32frombits(y)
		product := float32(a * b)
		for k, r := range []float32{a + b, a - b, product, product - 1} {
			expected[k] = order.AppendUint32(expected[k], math.Float32bits(r))
		}
	}
	for _, x := range []uint32{0, 1, 2, 7, 0x3fffff, 0x7fffff, 0x800000, 0x800001, 0x3f7fffff, 0x3f800000, 0x3f800001} {
		for _, y := range []uint32{0, 1, 3, 0x7fffff, 0x800000, 0x3f000000, 0x3f7fffff, 0x3f800000, 0x3f800001, 0x40000000} {
			for _, a := range []uint32{x, x | 1<<31} {
				for _, b := range []uint32{y, y | 1<<31} {
					pair(a, b)
				}
			}
		}
	}
	// Leave headroom for the largest product in binary32.
	random := rand.New(rand.NewSource(1408))
	next := func() uint32 { return random.Uint32()&0x807fffff | uint32(random.Intn(186))<<23 }
	for i := 0; i < 4099; i++ {
		pair(next(), next())
	}
	n := len(left) / 4
	src := source(t, fmt.Sprintf(`▦ x∷f32 Sum y∷f32 ⇐ x + y
▦ x∷f32 Difference y∷f32 ⇐ x - y
▦ x∷f32 Product y∷f32 ⇐ x × y
▦ x∷f32 Residual y∷f32 ⇐ (x × y) - 1f32

⎕ Main env ⇐
    ⟨bytes: data⟩ ↞ ⎕ env.stdin std.io.ReadAll %[1]d
    a ← f32 ⊥ %[2]d‿4 ⍴ %[3]d ↑ data
    b ← f32 ⊥ %[2]d‿4 ⍴ %[3]d ↓ data
    results ← (a Sum b) , (a Difference b) , (a Product b) , (a Residual b)
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write , ⊤ results
    0
`, len(left)*2, n, len(left)))
	in := append(left, right...)
	want := bytes.Join(expected[:], nil)
	args := []string{src, "--grant", "stdin", "--grant", "stdout"}
	name := deviceName(run(t, append([]string{"explain"}, args...)...))
	for _, mode := range []string{"--no-opt", "--gpu-trace", "--gpu-probe"} {
		cmd := command{stdin: in}
		if mode != "--gpu-probe" {
			cmd.env = []string{"HAPANTA_GPU=off"}
		}
		flags := append([]string{"run"}, args...)
		got := cmd.execute(t, tool(t), append(flags, mode)...)
		if len(got.stdout) != len(want) {
			t.Fatalf("%s emitted %d bytes, want %d", mode, len(got.stdout), len(want))
		}
		if !bytes.Equal(want, got.stdout) {
			for j := 0; j < len(want); j += 4 {
				if order.Uint32(want[j:]) != order.Uint32(got.stdout[j:]) {
					i := j % len(left)
					t.Fatalf("%s operation %d lane %d on %08x and %08x got %08x want %08x", mode, j/len(left), i/4, order.Uint32(left[i:]), order.Uint32(right[i:]), order.Uint32(got.stdout[j:]), order.Uint32(want[j:]))
				}
			}
		}
		if mode == "--gpu-probe" && name != "" {
			trace := string(got.stderr)
			if strings.Count(trace, fmt.Sprintf("%s executed lanes=%d arity=2", name, n)) != len(expected) {
				t.Fatalf("unverified float operations: %s", trace)
			}
		}
	}
}
