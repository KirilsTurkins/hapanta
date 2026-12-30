package app

import (
	"bytes"
	"encoding/hex"
	"testing"
)

// RFC 7541 Appendix B. Concatenate the published bit strings for
// octets 0..255 and then SP. This ends exactly at bit 4664, so the
// sample repeats without any intermediate padding.
func TestHeaderCodes(t *testing.T) {
	const alphabet = "ffc7fffd8fffffe2fffffe3fffffe4fffffe5fffffe6fffffe7fffffe8ffffeafffffff3fffffa7fffffabffffffdfffffeb" +
		"fffffecfffffedfffffeefffffefffffff0ffffff1ffffff2fffffffbfffffcffffffd3fffffd7fffffdbfffffdffffffe3f" +
		"ffffe7fffffebfffffed4fe3f9ffaffcabf1febfafefe7fdfd2cbb00089969b71d79fb9f7fff20ffbff3ff50ddbd7f061c58" +
		"f265cd9f469d5af66dddbf871e5f9cff7ff7fffc3ff9ffe45fff4719242cb34e6e9d68a6a3d7dac426defe3cfaf7fffbfe7f" +
		"fbffdffffffcfffe6ffff4bfff9ffffa3fffd3ffff53fffd5ffffb3fffeb7fffdaffffb7ffff73fffeeffffdeffffebffffb" +
		"fffffd9ffffdbfffebffffe0ffffeeffffc3ffff8bffff1ffffe4fffee7fffb1ffff97fffd9ffffcdffff9fffffbffffdaff" +
		"feeffff4ffffb7fffee7fffe8ffffd3fffdeffffd5fffeeffffbdffffe1fffdfffff7fffff5ffffecffff07fff87fffe0fff" +
		"f17fffedffff87ffff77fffeffffeaffff8bfffe3ffff93ffff87fffcbffff37ffff1fffff83ffffe1fffebfffe3ffff3fff" +
		"ff2ffffa3ffffd9fffff17ffffc7fffff27ffffdefffffbffffff2fffff8fffffb7fff97fff8fffffe6fffffc1fffff87fff" +
		"fe7fffffc5ffffe5fffe4ffff2fffffd1fffff4ffffffefffffe3fffffc9fffff97fffb3ffffcffffb7fffcdffff4ffff9ff" +
		"ffd1ffffcffffeaffffafffffddffffeffffff4fffff5fffffabffffa7ffffd7fffff9bffffecfffffb7fffff3fffffe8fff" +
		"ffd3fffffabfffff5fffffff7ffffecfffffdbfffffbbfffff7ffffff0fffffb94"
	pattern := make([]byte, 257)
	for i := range pattern {
		pattern[i] = byte(i)
	}
	pattern[256] = ' '
	packed, err := hex.DecodeString(alphabet)
	if err != nil || len(packed) != 583 {
		t.Fatal("invalid alphabet fixture", err)
	}
	var lines, want []string
	check := func(input, output string) {
		lines = append(lines, input)
		want = append(want, output)
	}
	pair := func(data, wire []byte) {
		raw, coded := hex.EncodeToString(data), hex.EncodeToString(wire)
		check("+"+raw, coded)
		check("-"+coded, raw)
	}
	pair(nil, nil)
	for _, n := range []int{1, 2, 7, 8, 15, 16, 17, 32} {
		pair(bytes.Repeat(pattern, n), bytes.Repeat(packed, n))
	}
	// A zero digit consumes five zero bits. Exercise each number
	// of trailing ones, including no padding at all.
	for n := 1; n <= 16; n++ {
		data := bytes.Repeat([]byte{'0'}, n)
		wire := make([]byte, (5*n+7)/8)
		padding := 8*len(wire) - 5*n
		wire[len(wire)-1] = (1 << padding) - 1
		pair(data, wire)
		for i := 0; i < padding; i++ {
			changed := bytes.Clone(wire)
			changed[len(wire)-1] &^= 1 << i
			// Some changes encode an additional complete symbol instead
			// of producing invalid padding, again from Appendix B.
			expected := "!"
			if padding == 6 && i == 5 {
				expected = hex.EncodeToString(append(bytes.Clone(data), '9'))
			}
			if padding == 7 && i >= 2 {
				expected = hex.EncodeToString(append(bytes.Clone(data), "zvTD9"[i-2]))
			}
			check("-"+hex.EncodeToString(changed), expected)
		}
	}
	for n := 1; n <= 7; n++ {
		check("-"+hex.EncodeToString(bytes.Repeat([]byte{0xff}, n)), "!")
	}
	// Force a terminal EOS on and across the decoder's range boundary.
	for n := 4091; n <= 4097; n++ {
		wire := append(bytes.Repeat([]byte{0}, n), 0xff, 0xff, 0xff, 0xff, 0xff)
		check("-"+hex.EncodeToString(wire), "!")
	}
	ir := checkLineApplication(t, `Evaluate line ←
    raw ← std.text.Utf8 line
    ⟨bytes: data⟩ ↞ std.bytes.Unhex text ⊥ 1 ↓ raw
    raw[0] = 43u8 : std.bytes.Hex std.http.hpack.Huffman data
    result ← std.http.hpack.Unhuffman data
    result ≡ ⟨compressionError: ⟨⟩⟩ : "!"
    std.bytes.Hex result.bytes
`, lines, want)
	requireText(t, ir, "ordered scan with Push", "ordered scan with Skip")
	t.Logf("verified %d Huffman messages with the RFC alphabet and padding controls", len(lines))
}
