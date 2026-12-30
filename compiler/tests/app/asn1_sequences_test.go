package app

import (
	"bytes"
	"encoding/asn1"
	"encoding/hex"
	"testing"
)

// Use encoding/asn1 for canonical lengths and TRUE, then vary the BER
// framing independently. A matching prefix cannot validate a later child.
func TestASNSequences(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    strict ← ("value" ⍙ "der" std.formats.asn1.Decode raw).exists
    parsed ← "value" ⍙ "ber" std.formats.asn1.Decode raw
    ¬ parsed.exists : "invalid"
    wire ← (std.formats.asn1.Encode parsed.value).bytes
    strict : "der " , std.bytes.Hex wire
    "ber " , std.bytes.Hex wire
`
	var rows, want []string
	check := func(wire, canonical []byte) {
		rows = append(rows, hex.EncodeToString(wire))
		answer := "invalid"
		if canonical != nil {
			mode := "ber "
			if bytes.Equal(wire, canonical) {
				mode = "der "
			}
			answer = mode + hex.EncodeToString(canonical)
		}
		want = append(want, answer)
	}
	encode := func(value any) []byte {
		encoded, err := asn1.Marshal(value)
		if err != nil {
			t.Fatal(err)
		}
		return encoded
	}
	sequence := func(body []byte) []byte {
		return encode(asn1.RawValue{Tag: asn1.TagSequence, IsCompound: true, Bytes: body})
	}
	indefinite := func(body []byte) []byte {
		return append(append([]byte{48, 128}, body...), 0, 0)
	}
	for _, n := range []int{0, 1, 2, 7, 8, 41, 42, 43, 127, 128, 255, 256, 511, 512, 513, 1024, 4096} {
		values := make([]int, n)
		for i := range values {
			values[i] = i%256 - 128
		}
		der := encode(values)
		check(der, der)
		var raw asn1.RawValue
		if _, err := asn1.Unmarshal(der, &raw); err != nil {
			t.Fatal(err)
		}
		check(indefinite(raw.Bytes), der)
		// Nonminimal definite lengths and noncanonical TRUE inside
		// an indefinite parent. Include zero bytes inside an OCTET STRING.
		left := append(bytes.Clone(raw.Bytes), 1, 129, 1, 42)
		right := append(bytes.Clone(raw.Bytes), encode(true)...)
		octets := encode([]byte{0, 0, 1, 2, 0, 0})
		check(indefinite(append(indefinite(left), octets...)), sequence(append(sequence(right), octets...)))
		for _, malformed := range [][]byte{{2, 0}, {2, 2, 0, 1}, {2, 1}, {4, 128, 0, 0}, {5, 1, 0}, {6, 1, 128}, {31, 0}, {159, 0}} {
			check(sequence(append(bytes.Clone(raw.Bytes), malformed...)), nil)
		}
	}
	nested := encode(3)
	for i := 1; i <= 49; i++ {
		nested = sequence(nested)
		if i <= 48 {
			check(nested, nested)
		} else {
			check(nested, nil)
		}
	}
	for _, size := range []int{0, 1, 2, 126, 127, 128, 255, 256, 4095} {
		field := encode(bytes.Repeat([]byte{0}, size))
		fields := bytes.Repeat(field, 4)
		check(sequence(fields), sequence(fields))
		check(sequence(fields[:len(fields)-1]), nil)
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d definite, indefinite and malformed ASN.1 sequences", len(rows))
}
