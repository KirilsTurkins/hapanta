package app

import (
	"crypto/aes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"strings"
	"testing"
)

// Build the expected packet bytes directly from the RFC 3550 fixed
// fields and RFC 6184 / RFC 7798 fragmentation units. A round trip alone
// would miss an encoder and decoder agreeing on a misplaced flag.
func TestRTPStreams(t *testing.T) {
	const runner = `spec ← ⟨codec: text, mtu: ℤ, unit: text⟩
Evaluate line ←
    p ← (spec std.formats.json.Decode std.text.Utf8 line).decoded
    input ← [⊂ (std.bytes.Unhex p.unit).bytes]
    config ← ⟨codec: p.codec, sequence: 65534, payloadType: 115, ssrc: 305419896, timestamp: 4294967294, mtu: p.mtu⟩
    stream ← (config std.media.rtp.Packetize input).stream
    stream.sequence ≠ 65536 ∣ 65534 + ≢ stream.packets : "sequence mismatch"
    input ≢ (p.codec std.media.rtp.Reassemble stream.packets).units : "unit mismatch"
    Describe box ← (std.bytes.Hex ⊃ box) , "."
    "" std.text.Join Describe¨ stream.packets
`
	var inputs, want []string
	for _, codec := range []string{"H264", "H265"} {
		head, fu, kind := []byte{0x65}, []byte{0x7c}, byte(5)
		if codec == "H265" {
			head, fu, kind = []byte{0x27, 0x0a}, []byte{0x63, 0x0a}, 19
		}
		for _, mtu := range []int{16, 17, 26, 64, 128, 1200} {
			room := mtu - 12 - len(head) - 1
			for _, n := range []int{1, room, room + 1, room + 2, 2 * room, 2*room + 1, 3*room + 1, 259} {
				payload := make([]byte, n)
				for i := range payload {
					payload[i] = byte(11 + i*37)
				}
				unit := append(append([]byte{}, head...), payload...)
				var result strings.Builder
				seq := uint16(65534)
				emit := func(piece []byte, final bool) {
					hdr := []byte{0x80, 115}
					if final {
						hdr[1] |= 0x80
					}
					hdr = binary.BigEndian.AppendUint16(hdr, seq)
					hdr = binary.BigEndian.AppendUint32(hdr, 0xfffffffe)
					hdr = binary.BigEndian.AppendUint32(hdr, 0x12345678)
					fmt.Fprintf(&result, "%x%x.", hdr, piece)
					seq++
				}
				if len(unit) <= mtu-12 {
					emit(unit, true)
				} else {
					for i := 0; i < n; i += room {
						end := min(i+room, n)
						flags := kind
						if i == 0 {
							flags |= 128
						}
						if end == n {
							flags |= 64
						}
						part := append(append([]byte{}, fu...), flags)
						emit(append(part, payload[i:end]...), end == n)
					}
				}
				inputs = append(inputs, workflowJSON(t, map[string]any{"codec": codec, "mtu": mtu, "unit": hex.EncodeToString(unit)}))
				want = append(want, result.String())
			}
		}
	}
	checkLineApplication(t, runner, inputs, want)
}

// Compare the standard KDR-zero layout with one independent AES operation
// per public test block. Include the two-block AES-256 and HMAC keys.
func TestSRTPSessions(t *testing.T) {
	const runner = `spec ← ⟨key: text, salt: text, legacy: flag⟩
Evaluate line ←
    p ← (spec std.formats.json.Decode std.text.Utf8 line).decoded
    master ← ⟨key: (std.bytes.Unhex p.key).bytes, salt: (std.bytes.Unhex p.salt).bytes⟩
    Profile _ ←
        p.legacy : master ∪ ⟨profile: "AES_CM_128_HMAC_SHA1_80"⟩
        master
    keys ← (std.media.srtp.Derive Profile 0).keys
    Material s ←
        p.legacy : s.key , s.salt , s.authKey
        s.key , s.salt
    std.bytes.Hex (Material keys.rtp) , Material keys.rtcp
`
	var inputs, want []string
	for _, sizes := range [][2]int{{16, 12}, {32, 12}, {16, 14}} {
		for j := 0; j < 12; j++ {
			key, salt := make([]byte, sizes[0]), make([]byte, sizes[1])
			for i := range key {
				key[i] = byte(i*47 + j*11)
			}
			for i := range salt {
				salt[i] = byte(i*51 + j*33)
			}
			cipher, err := aes.NewCipher(key)
			if err != nil {
				t.Fatal(err)
			}
			expand := func(label byte, n int) []byte {
				var out []byte
				for counter := 0; len(out) < n; counter++ {
					var block [aes.BlockSize]byte
					copy(block[:], salt)
					block[7] ^= label
					binary.BigEndian.PutUint16(block[14:], uint16(counter))
					cipher.Encrypt(block[:], block[:])
					out = append(out, block[:]...)
				}
				return out[:n]
			}
			var expected []byte
			for _, label := range []byte{0, 3} {
				expected = append(expected, expand(label, len(key))...)
				expected = append(expected, expand(label+2, len(salt))...)
				if len(salt) == 14 {
					expected = append(expected, expand(label+1, 20)...)
				}
			}
			inputs = append(inputs, workflowJSON(t, map[string]any{"key": hex.EncodeToString(key), "salt": hex.EncodeToString(salt), "legacy": len(salt) == 14}))
			want = append(want, hex.EncodeToString(expected))
		}
	}
	checkLineApplication(t, runner, inputs, want)
}
