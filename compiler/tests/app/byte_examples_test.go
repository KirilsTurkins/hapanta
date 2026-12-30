package app

import (
	"bytes"
	"encoding/base64"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"math/rand"
	"strconv"
	"strings"
)

// Generate the source and expected answers together. The checked object
// links only the native caller, so no library routine can supply an answer.
type objectExamples struct {
	strings.Builder
	data  []byte
	calls uint32
}

func (e *objectExamples) example(entry, count int, seed, status uint64, input, output []byte) {
	// Match Example in compiler/tests/native/byte_caller.cpp.
	for _, n := range []int{entry, count, len(input), len(output)} {
		e.data = binary.LittleEndian.AppendUint32(e.data, uint32(n))
	}
	e.data = binary.LittleEndian.AppendUint64(e.data, seed)
	e.data = binary.LittleEndian.AppendUint64(e.data, status)
	e.data = append(e.data, input...)
	e.data = append(e.data, output...)
	e.calls++
}

func byteObjectExamples() (string, []byte, uint32) {
	e := objectExamples{data: make([]byte, 4)}
	e.WriteString(`HexDigits x∷u8[1] ⇐
    digits ← b"0123456789abcdef"
    digits[16‿16 ⊤ 256 ⊥ x]
Sextets x∷u8[3] ⇐
    digits ← b"ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"
    digits[64‿64‿64‿64 ⊤ 256 ⊥ x]
HexValue x∷u8 ⇐
    (x ≥ 48u8) ∧ x ≤ 57u8 : x - 48u8
    (x ≥ 97u8) ∧ x ≤ 102u8 : x - 87u8
    (x ≥ 65u8) ∧ x ≤ 70u8 : x - 55u8
    255u8
`)
	sizes := []int{}
	for n := 0; n <= 68; n++ {
		sizes = append(sizes, n)
	}
	sizes = append(sizes, 127, 128, 129, 255, 256, 257, 511, 1021)
	rng := rand.New(rand.NewSource(731))
	input := make([]byte, 1021*3)
	rng.Read(input)
	for i := range 256 {
		input[i] = byte(i)
	}
	for _, n := range sizes {
		e.example(0, n, 0, 0, input[:n], []byte(hex.EncodeToString(input[:n])))
		e.example(1, n, 0, 0, input[:n*3], []byte(base64.StdEncoding.EncodeToString(input[:n*3])))
		out := bytes.Repeat([]byte{255}, n)
		for i, b := range input[:n] {
			if digit, err := strconv.ParseUint(string(b), 16, 8); err == nil {
				out[i] = byte(digit)
			}
		}
		e.example(2, n, 0, 0, input[:n], out)
	}
	e.packs(rng, sizes)
	e.counts(input, sizes)
	e.transitions(input, sizes)
	binary.LittleEndian.PutUint32(e.data, e.calls)
	return e.String(), e.data, e.calls
}

func (e *objectExamples) packs(rng *rand.Rand, sizes []int) {
	for j, pair := range [][2]int{{4, 1}, {4, 2}, {4, 8}, {6, 3}, {6, 6}, {1, 8}, {2, 1}, {3, 3}, {5, 5}, {7, 7}, {8, 8}} {
		bits, width := pair[0], pair[1]
		digits := 8 * width / bits
		bases := "[256]"
		if width > 1 {
			bases = strings.Repeat("256‿", width-1) + "256"
		}
		fmt.Fprintf(&e.Builder, `Pack%c x∷u8[%d] ⇐
    result ← %s ⊤ %d ⊥ x
    (u8 std.math.number.Convert result).converted
`, 'A'+j, digits, bases, 1<<bits)
		for _, n := range sizes {
			// Use a stream of bits in display order, independent of the
			// compiler's lane shuffles, horizontal products and tail code.
			input := make([]byte, digits*n)
			rng.Read(input)
			output := make([]byte, width*n)
			for k, b := range input {
				input[k] &= byte((1 << bits) - 1)
				for u := 0; u < bits; u++ {
					p := k*bits + u
					output[p/8] |= ((b >> (bits - 1 - u)) & 1) << (7 - p%8)
				}
			}
			e.example(3+j, n, 0, 0, input, output)
			if n == 0 || bits == 8 {
				continue
			}
			for _, bad := range []int{0, len(input) / 2, len(input) - 1} {
				original := input[bad]
				input[bad] = byte(1 << bits)
				want := bytes.Repeat([]byte{0xd7}, len(output))
				copy(want, output[:bad/digits*width])
				e.example(3+j, n, 0, uint64(bad+1), input, want)
				input[bad] = original
			}
		}
	}
}

func littleWord(x uint64, bytes int) []byte {
	return binary.LittleEndian.AppendUint64(nil, x)[:bytes]
}

func (e *objectExamples) counts(input []byte, sizes []int) {
	kinds := integerForms()[4:]
	for j := range 12 {
		kind := kinds[j%4]
		size := int(kind.width / 8)
		test := j % 6
		value := byte(127 + j%3)
		sign, dir := "+", uint64(1)
		if j >= 6 {
			sign, dir = "-", ^uint64(0)
		}
		a, b := "x", fmt.Sprintf("%du8", value)
		if j%4 >= 2 {
			a, b = b, a
		}
		op := []string{"=", "≠", "<", "≤", ">", "≥"}[test]
		fmt.Fprintf(&e.Builder, `s∷%[2]s Tick%[1]c x∷u8 ←
    %[3]s %[4]s %[5]s : s %[6]s 1%[2]s
    s
s∷%[2]s Count%[1]c x∷u8[·] ⇐ s Tick%[1]c/ x
`, 'A'+j, kind.name, a, op, b, sign)
		for _, n := range sizes {
			first, second, matched := -1, -1, 0
			for i, x := range input[:n] {
				a, b := x, value
				if j%4 >= 2 {
					a, b = b, a
				}
				if ![6]bool{a == b, a != b, a < b, a <= b, a > b, a >= b}[test] {
					continue
				}
				if matched == 0 {
					first = i
				} else if matched == 1 {
					second = i
				}
				matched++
			}
			const seed = 8000
			e.example(14+j, n, seed, 0, input[:n], littleWord(seed+uint64(matched)*dir, size))
			low, high := kind.bounds()
			limit := high
			if j >= 6 {
				limit = low
			}
			for k, at := range []int{first, second} {
				initial := (limit - uint64(k)*dir) & kind.mask()
				var status uint64
				if at >= 0 {
					status = (uint64(at) << 16) | 7
				}
				e.example(14+j, n, initial, status, input[:n], littleWord(initial+uint64(matched)*dir, size))
			}
		}
	}
}

func (e *objectExamples) transitions(input []byte, sizes []int) {
	e.WriteString(`s∷u8 Visit x∷u8 ←
    s > 2u8 : s
    x = 0u8 : 0u8
    x > 127u8 : 2u8
    1u8
s∷u8 FinalState x∷u8[·] ⇐ s Visit/ x
s∷u8 States x∷u8[·] ⇐ s Visit\ x
s∷u32 Add x∷u8 ← s + (u32 std.math.number.Convert x).converted
s∷u32 Sums x∷u8[·] ⇐ s Add\ x
`)
	for _, n := range sizes {
		for _, seed := range []byte{0, 1, 2, 3, 255} {
			v := seed
			states := make([]byte, n)
			for i, x := range input[:n] {
				if v <= 2 {
					v = 1
					if x == 0 {
						v = 0
					} else if x > 127 {
						v = 2
					}
				}
				states[i] = v
			}
			e.example(26, n, uint64(seed), 0, input[:n], []byte{v})
			e.example(27, n, uint64(seed), 0, input[:n], states)
		}
		var sums []byte
		s := uint32(73)
		for _, x := range input[:n] {
			s += uint32(x)
			sums = binary.LittleEndian.AppendUint32(sums, s)
		}
		e.example(28, n, 73, 0, input[:n], sums)
	}
}
