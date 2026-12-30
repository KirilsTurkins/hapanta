package app

import (
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"math/rand"
	"testing"
)

// Use a byte-at-a-time one's complement sum. The implementation uses
// packed 16-bit cells and one modulo reduction at the end.
func TestInternetChecksums(t *testing.T) {
	const verify = `Address ip ← (std.net.ParseAddress ip).address
four ← ⟨source: Address "192.0.2.1", destination: Address "198.51.100.2"⟩
six ← ⟨source: Address "2001:db8::1", destination: Address "2001:db8::2"⟩
pair Segment data ←
    spec ← ⟨from: 12345, to: 53, payload: data⟩
    udp ← (pair std.net.udp.Encode spec).bytes
    tcp ← spec ∪ ⟨sequence: 4294967295, ack: 0, flags: 2, window: 8192⟩
    header ← (pair std.net.tcp.Encode tcp).bytes
    echo ← (pair std.net.icmp.Echo ⟨id: 5, sequence: 1, reply: false, payload: data⟩).bytes
    data ≢ (pair std.net.udp.Decode udp).datagram.payload : "UDP mismatch"
    data ≢ (pair std.net.tcp.Decode header).segment.payload : "TCP mismatch"
    data ≢ (pair std.net.icmp.Decode echo).message.payload : "ICMP mismatch"
    std.bytes.Hex udp , header , echo
Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    (std.text.Show std.net.ip.Checksum data) , "/" , (four Segment data) , "/" , six Segment data
`
	sum := func(data []byte) uint16 {
		var v uint32
		for i, b := range data {
			if i&1 == 0 {
				v += uint32(b) << 8
			} else {
				v += uint32(b)
			}
			v = (v & 65535) + (v >> 16)
		}
		return ^uint16(v)
	}
	be := binary.BigEndian
	pseudo := func(v6 bool, protocol byte, size int) []byte {
		if v6 {
			ips, _ := hex.DecodeString("20010db800000000000000000000000120010db8000000000000000000000002")
			ips = be.AppendUint32(ips, uint32(size))
			return append(ips, 0, 0, 0, protocol)
		}
		if protocol == 1 {
			return nil
		}
		return be.AppendUint16([]byte{192, 0, 2, 1, 198, 51, 100, 2, 0, protocol}, uint16(size))
	}
	segment := func(v6 bool, payload []byte) string {
		datagram := be.AppendUint16([]byte{0x30, 0x39, 0, 53}, uint16(len(payload)+8))
		datagram = append(append(datagram, 0, 0), payload...)
		check := sum(append(pseudo(v6, 17, len(datagram)), datagram...))
		if check == 0 {
			check = 65535
		}
		be.PutUint16(datagram[6:], check)
		tcp := append([]byte{0x30, 0x39, 0, 53, 255, 255, 255, 255, 0, 0, 0, 0, 80, 2, 32, 0, 0, 0, 0, 0}, payload...)
		be.PutUint16(tcp[16:], sum(append(pseudo(v6, 6, len(tcp)), tcp...)))
		kind, protocol := byte(8), byte(1)
		if v6 {
			kind, protocol = 128, 58
		}
		echo := append([]byte{kind, 0, 0, 0, 0, 5, 0, 1}, payload...)
		be.PutUint16(echo[2:], sum(append(pseudo(v6, protocol, len(echo)), echo...)))
		return hex.EncodeToString(datagram) + hex.EncodeToString(tcp) + hex.EncodeToString(echo)
	}
	var inputs, want []string
	add := func(payload []byte) {
		inputs = append(inputs, hex.EncodeToString(payload))
		want = append(want, fmt.Sprintf("%d/%s/%s", sum(payload), segment(false, payload), segment(true, payload)))
	}
	rng := rand.New(rand.NewSource(1071))
	for n := range 129 {
		payload := make([]byte, n)
		rng.Read(payload)
		add(payload)
	}
	// Force the on-wire zero-sum special case in each IP family.
	for _, v6 := range []bool{false, true} {
		msg := append(pseudo(v6, 17, 10), 0x30, 0x39, 0, 53, 0, 10, 0, 0)
		add(be.AppendUint16(nil, sum(msg)))
	}
	checkLineApplication(t, verify, inputs, want)
	t.Logf("verified %d messages in both address families", len(inputs))
}
