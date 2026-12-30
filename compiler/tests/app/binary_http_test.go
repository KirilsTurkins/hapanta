package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"math/rand"
	"testing"
)

// Write the QUIC integer in the requested width. A width of zero picks
// the shortest encoding. Larger encodings are legal even for terminators.
func httpInteger(out []byte, n, width int) []byte {
	switch {
	case width == 8 || n >= 1<<30:
		return binary.BigEndian.AppendUint64(out, 3<<62|uint64(n))
	case width == 4 || n >= 1<<14:
		return binary.BigEndian.AppendUint32(out, 2<<30|uint32(n))
	case width == 2 || n >= 1<<6:
		return binary.BigEndian.AppendUint16(out, 1<<14|uint16(n))
	default:
		return append(out, byte(n))
	}
}

func httpPart(out, data []byte, width int) []byte {
	return append(httpInteger(out, len(data), width), data...)
}

func binaryFieldSection(out []byte, stream bool, width int, fields ...string) []byte {
	var payload []byte
	for _, field := range fields {
		payload = httpPart(payload, []byte(field), width)
	}
	if stream {
		return httpInteger(append(out, payload...), 0, width)
	}
	return httpPart(out, payload, width)
}

// Produce a complete wire message without calling the Hapanta codec.
// A response includes an informational field section. Empty values
// and zero-valued content bytes must survive both length conventions.
func binaryMessage(request, stream bool, width, chunk int, data []byte, padding int) []byte {
	kind := 0
	if !request {
		kind++
	}
	if stream {
		kind += 2
	}
	out := httpInteger(nil, kind, width)
	if request {
		for _, value := range []string{"POST", "https", "example.org:8443", "/x?word=one%20two"} {
			out = httpPart(out, []byte(value), width)
		}
	} else {
		out = httpInteger(out, 103, width)
		out = binaryFieldSection(out, stream, width, "link", "</x>; rel=preload")
		out = httpInteger(out, 200, width)
	}
	out = binaryFieldSection(out, stream, width, "x-empty", "", "x-dupe", "one", "x-dupe", "two", "x-unicode", "Héllo", "content-length", fmt.Sprint(len(data)))
	if stream {
		for len(data) > 0 {
			size := min(len(data), chunk)
			out = httpPart(out, data[:size], width)
			data = data[size:]
		}
		out = httpInteger(out, 0, width)
	} else {
		out = httpPart(out, data, width)
	}
	out = binaryFieldSection(out, stream, width, "x-end", "yes")
	return append(out, make([]byte, padding)...)
}

func TestBinaryHTTP(t *testing.T) {
	var cases, want []string
	check := func(input, output []byte) {
		cases = append(cases, hex.EncodeToString(input))
		if output == nil {
			want = append(want, "invalid")
		} else {
			want = append(want, hex.EncodeToString(output))
		}
	}
	rng := rand.New(rand.NewSource(9292))
	for _, request := range []bool{false, true} {
		for _, stream := range []bool{false, true} {
			for i, n := range []int{0, 1, 2, 3, 7, 31, 32, 63, 64, 127, 128, 255, 256, 1024, 16383, 16384, 16385, 32917} {
				data := make([]byte, n)
				rng.Read(data)
				width := []int{0, 2, 4, 8}[i%4]
				chunk := []int{1, 2, 16, 63, 64, 1024, 18000}[i%7]
				if n > 4096 {
					chunk = 8191
				}
				check(binaryMessage(request, stream, width, chunk, data, i%7), binaryMessage(request, stream, 0, 16384, data, i%7))
			}
		}
	}
	// Cover a short chunk split across a 64 KiB scan window.
	for _, size := range []int{1, 2, 31, 63} {
		data := make([]byte, 65543)
		rng.Read(data)
		check(binaryMessage(false, true, 0, size, data, 0), binaryMessage(false, true, 0, 16384, data, 0))
	}
	// Short field sections can use a single prefix scan. A single wider
	// encoded length must take the general path for the whole section.
	for _, count := range []int{1, 15, 16, 17, 18, 31, 32, 63, 64, 96, 128, 256, 1024, 1025} {
		var fields []string
		for i := 0; i < count; i++ {
			fields = append(fields, "x", fmt.Sprintf("%03d", i))
		}
		base := []byte{1, 0x40, 200}
		canonical := binaryFieldSection(base, false, 0, fields...)
		var target []byte
		if count <= 1024 {
			target = append(bytes.Clone(canonical), 0, 0)
		}
		check(canonical, target)
		if count <= 128 {
			check(binaryFieldSection(base, false, 2, fields...), target)
			for _, bad := range []string{"\u0000", "\x80", "\xc0\x80", "\xef\xbf", "\xed\xa0\x80", " \t", "trailing ", "X\nY"} {
				values := append([]string(nil), fields...)
				values[len(values)-1] = bad
				check(binaryFieldSection(base, false, 0, values...), nil)
			}
			for _, bad := range []string{"", "Ü", "K", "a:b", ":status", "x bad"} {
				values := append([]string(nil), fields...)
				values[len(values)-2] = bad
				check(binaryFieldSection(base, false, 0, values...), nil)
			}
			check(binaryFieldSection(base, false, 0, fields[:len(fields)-1]...), nil)
			long := append(fields, "x", "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx")
			check(binaryFieldSection(base, false, 0, long...), append(binaryFieldSection(base, false, 0, long...), 0, 0))
		}
	}
	// With no fields or body, the three final zeroes can be trimmed.
	for _, kind := range []byte{1, 3} {
		complete := []byte{kind, 0x40, 200, 0, 0, 0}
		for n := 3; n <= len(complete); n++ {
			check(complete[:n], complete)
		}
		for _, tail := range [][]byte{{0x40}, {0, 0x40}, {0, 1}, {0, 0, 0x40}, {0, 0, 0, 0, 1}} {
			check(append(bytes.Clone(complete[:3]), tail...), nil)
		}
	}
	for _, data := range [][]byte{
		{}, {4}, {0x40}, {1, 0}, {1, 0x40, 101}, {1, 0x40, 103, 0}, {1, 0x42, 88}, {1, 0x40, 204, 0, 1, 'x'},
		{3, 0x40, 200, 1, 'x', 0}, {3, 0x40, 200, 0, 1, 'a'}, {3, 0x40, 200, 0, 0, 1, 'a', 1, 'x'},
		{3, 0x40, 200, 1, 0xff, 0, 0}, {3, 0x40, 200, 1, 'x', 1, 0xff, 0}, {1, 0x40, 200, 2, 0, 0},
	} {
		check(data, nil)
	}
	for _, stream := range []bool{false, true} {
		kind := byte(1)
		if stream {
			kind = 3
		}
		for _, fields := range [][]string{
			{"Upper", "v"}, {"connection", "foo"}, {"upgrade", "h2"}, {"te", "trailers"}, {"x", " x"}, {"x", "x\t"},
			{"x", "a\rb"}, {"x", "a\x00b"}, {":status", "201"}, {"content-length", "1"}, {"content-length", "0", "content-length", "0"},
		} {
			check(binaryFieldSection([]byte{kind, 0x40, 200}, stream, 0, fields...), nil)
		}
	}
	ir := checkLineApplication(t, `Encode msg ←
    msg.request : std.http.bhttp.Request msg
    std.http.bhttp.Response msg
Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    result ← std.http.bhttp.Parse data
    result ≡ ⟨invalid: ⟨⟩⟩ : "invalid"
    ⟨message: msg⟩ ↞ result
    ⟨bytes: normalized⟩ ↞ Encode msg
    std.bytes.Hex normalized
`, cases, want)
	requireText(t, ir, "Short  ordered scan with Skip", "Run  ordered scan with ChunkMark")
	t.Logf("verified %d Binary HTTP messages, including canonical rewrites", len(cases))
}

// These are framing fixtures only. Agreement with a gateway must use
// a verified key from an authenticated configuration.
func TestObliviousKeys(t *testing.T) {
	var lines, want []string
	check := func(raw []byte, expected string) {
		lines = append(lines, hex.EncodeToString(raw))
		want = append(want, expected)
	}
	const invalid = "invalid"
	suite := []byte{0, 1, 0, 1}
	share := append([]byte{4}, bytes.Repeat([]byte{0xa5}, 64)...)
	entry := func(id byte, suites []byte) []byte {
		key := append([]byte{id, 0, 16}, share...)
		key = binary.BigEndian.AppendUint16(key, uint16(len(suites)))
		key = append(key, suites...)
		return append(binary.BigEndian.AppendUint16(nil, uint16(len(key))), key...)
	}
	key := entry(77, suite)
	for i := 0; i < len(key); i++ {
		check(key[:i], invalid)
		if i > 0 {
			check(append(bytes.Clone(key), key[:i]...), invalid)
		}
	}
	check(entry(1, nil), invalid)
	check(entry(1, []byte{0, 1, 0, 1, 0}), invalid)
	check(entry(1, []byte{0x7f, 0x7f, 0, 1, 0, 1, 0, 4}), "")
	for _, n := range []int{1, 2, 7, 8, 9, 16, 63, 128, 255} {
		var list, ids []byte
		for i := 0; i < n; i++ {
			id := byte(i * 41)
			list = append(list, entry(id, suite)...)
			ids = append(ids, id)
		}
		check(list, hex.EncodeToString(ids))
		for _, at := range []int{0, 1, 5, 70, 71} {
			changed := bytes.Clone(list)
			changed[len(list)-76+at] ^= 1
			check(changed, invalid)
		}
		other := bytes.Clone(list)
		other[len(other)-1] = 2
		check(other, hex.EncodeToString(ids[:len(ids)-1]))
		unknown := bytes.Clone(list)
		unknown[len(unknown)-72] = 0x20
		check(unknown, hex.EncodeToString(ids[:len(ids)-1]))
		pairList := bytes.Repeat([]byte{0, 3, 0, 2}, n)
		check(entry(255, append(pairList, suite...)), "ff")
		check(entry(1, pairList), "")
	}
	checkLineApplication(t, `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    reply ← std.http.ohttp.Keys data
    reply ≡ ⟨invalid: ⟨⟩⟩ : "invalid"
    ⟨configs: keys⟩ ↞ reply
    0 = ≢ keys : ""
    std.bytes.Hex (u8 ⍕ keys.id).packed
`, lines, want)
	t.Logf("verified %d OHTTP key collections and truncations", len(lines))
}
