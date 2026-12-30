package app

import (
	"encoding/hex"
	"math/rand"
	"strings"
	"testing"
)

// Construct the packet independently of the presentation escaping. Round
// trips alone can miss an encoder and decoder agreeing on a wrong length.
func TestDNSLabels(t *testing.T) {
	const source = `Evaluate word ←
    query ← (std.net.dns.Query ⟨name: word, type: 28, id: 501⟩).bytes
    decoded ← (std.net.dns.Decode query).message
    name ← (⊃ decoded.questions[0]).name
    (std.bytes.Hex query) , "|" , name
`
	var lines, want []string
	escape := strings.NewReplacer(".", `\.`, `\`, `\\`)
	add := func(labels []string, root bool) {
		packet := []byte{1, 245, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0}
		var name []string
		for _, label := range labels {
			packet = append(packet, byte(len(label)))
			packet = append(packet, label...)
			name = append(name, escape.Replace(label))
		}
		packet = append(packet, 0, 0, 28, 0, 1)
		display := strings.Join(name, ".")
		if len(labels) == 0 {
			display = "."
		}
		want = append(want, hex.EncodeToString(packet)+"|"+display)
		if root && len(labels) > 0 {
			display += "."
		}
		lines = append(lines, display)
	}
	rng := rand.New(rand.NewSource(1035))
	add(nil, true)
	add([]string{strings.Repeat("a", 63), strings.Repeat("ä", 31), "x", strings.Repeat("b", 60)}, true)
	for count := 1; count <= 127; count++ {
		labels := make([]string, count)
		alphabet := "abc.X\\"
		budget := 254 - count
		for i := range labels {
			width := 1 + rng.Intn(min(63, budget-(count-1-i)))
			var buf strings.Builder
			for range width {
				buf.WriteByte(alphabet[rng.Intn(len(alphabet))])
			}
			labels[i] = buf.String()
			budget -= width
		}
		add(labels, count%2 == 0)
	}
	checkLineApplication(t, source, lines, want)
	t.Logf("verified %d DNS wire names", len(lines))
}

// Fragment at every boundary around one and two complete 255-byte parts.
func TestDHCPFragments(t *testing.T) {
	const source = `Evaluate word ←
    payload ← (std.bytes.Unhex word).bytes
    options ← [⊂ ⟨code: 60, data: payload⟩]
    msg ← ⟨kind: 2, op: 2, xid: 4294967295, mac: b"123456", options: options⟩
    packet ← (std.net.dhcpv4.Encode msg).bytes
    options ≢ (std.net.dhcpv4.Decode packet).message.options : "bad order"
    std.bytes.Hex 240 ↓ packet
`
	var input, want []string
	rng := rand.New(rand.NewSource(3396))
	for _, n := range []int{0, 1, 2, 53, 54, 55, 254, 255, 256, 509, 510, 511, 765, 766, 1021, 16384, 32768} {
		payload := make([]byte, n)
		rng.Read(payload)
		input = append(input, hex.EncodeToString(payload))
		data := []byte{53, 1, 2}
		for {
			n := min(255, len(payload))
			data = append(data, 60, byte(n))
			data = append(data, payload[:n]...)
			payload = payload[n:]
			if len(payload) == 0 {
				break
			}
		}
		data = append(data, 255)
		for len(data) < 60 {
			data = append(data, 0)
		}
		want = append(want, hex.EncodeToString(data))
	}
	checkLineApplication(t, source, input, want)
	t.Logf("verified %d fragmented DHCP options", len(input))
}
