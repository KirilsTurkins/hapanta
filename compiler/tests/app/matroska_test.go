package app

import (
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Use marker-bit shifts and raw big-endian output independent of the
// library's size thresholds. The all-ones value is reserved for sizes.
func ebmlWord(n uint64, width int) []byte {
	n |= 1 << (7 * width)
	data := make([]byte, width)
	for i := width - 1; i >= 0; i-- {
		data[i] = byte(n)
		n >>= 8
	}
	return data
}

func ebmlSize(n uint64) []byte {
	width := 1
	for n+1 >= 1<<(7*width) {
		width++
	}
	return ebmlWord(n, width)
}

func TestEBMLSizes(t *testing.T) {
	const runner = `Evaluate line ←
    src ← (std.bytes.Unhex line).bytes
    v ← (std.media.ebml.ReadVint src).vint
    v.unknown : "unknown"
    (std.text.Show v.value) , "/" , std.bytes.Hex (std.media.ebml.Vint v.value).bytes
`
	var inputs, want []string
	for width := 1; width <= 8; width++ {
		maxValue := uint64(1)<<(7*width) - 1
		for _, n := range []uint64{0, 1, maxValue / 2, maxValue - 2, maxValue - 1, maxValue} {
			inputs = append(inputs, hex.EncodeToString(ebmlWord(n, width)))
			if n == maxValue {
				want = append(want, "unknown")
				continue
			}
			want = append(want, fmt.Sprintf("%d/%x", n, ebmlSize(n)))
		}
	}
	checkLineApplication(t, runner, inputs, want)
}

func TestBlockLacing(t *testing.T) {
	const runner = `Evaluate line ←
    src ← (std.bytes.Unhex line).bytes
    block ← (std.media.matroska.ReadBlock src).block
    src ≢ (std.media.matroska.Block block).bytes : "re-encode mismatch"
    Describe box ← (std.bytes.Hex ⊃ box) , "."
    "" std.text.Join Describe¨ block.frames
`
	var inputs, want []string
	for _, sizes := range [][]int{{1, 1}, {319, 256, 320, 1}, {255, 510, 0, 254}, {1, 66, 2, 7}, {128, 3, 259, 257, 17}, {4, 4, 4, 4}, make([]int, 256)} {
		for _, mode := range []int{1, 2, 3} {
			if mode == 2 && !allSameSizes(sizes) {
				continue
			}
			head := []byte{0x81, 0x80, 0, byte(0x80 + 2*mode), byte(len(sizes) - 1)}
			var desc strings.Builder
			var body []byte
			for i, n := range sizes {
				raw := make([]byte, n)
				for j := range raw {
					raw[j] = byte(i*191 + j*23)
				}
				body = append(body, raw...)
				fmt.Fprintf(&desc, "%x.", raw)
				if i+1 == len(sizes) {
					continue
				}
				if mode == 1 {
					for n >= 255 {
						head = append(head, 255)
						n -= 255
					}
					head = append(head, byte(n))
				}
				if mode == 3 {
					if i == 0 {
						head = append(head, ebmlSize(uint64(n))...)
						continue
					}
					delta := n - sizes[i-1]
					for w := 1; w <= 8; w++ {
						bias := (1 << (7*w - 1)) - 1
						if delta < -bias || delta > bias+1 {
							continue
						}
						head = append(head, ebmlWord(uint64(bias+delta), w)...)
						break
					}
				}
			}
			inputs = append(inputs, hex.EncodeToString(append(head, body...)))
			want = append(want, desc.String())
		}
	}
	checkLineApplication(t, runner, inputs, want)
}

func allSameSizes(sizes []int) bool {
	for _, s := range sizes[1:] {
		if s != sizes[0] {
			return false
		}
	}
	return true
}
