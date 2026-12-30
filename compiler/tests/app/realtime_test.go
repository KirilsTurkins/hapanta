package app

import (
	"bytes"
	"crypto/hmac"
	"crypto/sha1"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"hash"
	"hash/crc32"
	"net"
	"path/filepath"
	"sort"
	"strings"
	"testing"
	"time"
)

// A separate peer implements only the expected test transactions. Every
// response is built from network-order fields independently of the library.
func realtimePeer(conn *net.UDPConn) error {
	be := binary.BigEndian
	tlv := func(id uint16, b []byte) []byte {
		data := make([]byte, 4+(len(b)+3)&^3)
		be.PutUint16(data, id)
		be.PutUint16(data[2:], uint16(len(b)))
		copy(data[4:], b)
		return data
	}
	u32 := func(n uint32) []byte { return be.AppendUint32(nil, n) }
	sign := func(input []byte, key []byte, alg func() hash.Hash, kind uint16) []byte {
		mac := hmac.New(alg, key)
		be.PutUint16(input[2:], uint16(len(input)-20+4+mac.Size()))
		mac.Write(input)
		return append(input, tlv(kind, mac.Sum(nil))...)
	}
	fingerprint := func(input []byte) []byte {
		be.PutUint16(input[2:], uint16(len(input)-20+8))
		return append(input, tlv(0x8028, u32(crc32.ChecksumIEEE(input)^0x5354554e))...)
	}
	xor := func(ip net.IP, port int) []byte {
		a := be.AppendUint16([]byte{0, 1}, uint16(port)^0x2112)
		return be.AppendUint32(a, be.Uint32(ip.To4())^0x2112a442)
	}
	seen := map[string]bool{}
	var addr string
	buf := make([]byte, 65536)
	key := sha256.Sum256([]byte("test:test.example:example"))
	secret := []byte("1234567890123456789012")
	for step, kind := range []uint16{1, 3, 3, 9, 0x4000} {
		if err := conn.SetReadDeadline(time.Now().Add(10 * time.Second)); err != nil {
			return err
		}
		n, peer, err := conn.ReadFromUDP(buf)
		if err != nil {
			return err
		}
		if addr != "" && peer.String() != addr {
			return fmt.Errorf("changed UDP endpoint")
		}
		addr = peer.String()
		if step == 0 {
			// Drop the first check. The retry must retain the transaction and socket.
			first := bytes.Clone(buf[:n])
			size, retry, err := conn.ReadFromUDP(buf)
			if err != nil || retry.String() != addr || !bytes.Equal(first, buf[:size]) {
				return fmt.Errorf("lost ICE check was not retransmitted intact")
			}
		}
		data := buf[:n]
		if kind == 0x4000 {
			if !bytes.Equal(data, []byte{0x40, 0, 0, 4, 'p', 'i', 'n', 'g'}) {
				return fmt.Errorf("wrong channel data")
			}
			_, err = conn.WriteToUDP([]byte{0x40, 0, 0, 4, 'p', 'o', 'n', 'g'}, peer)
			return err
		}
		if n < 20 || be.Uint16(data) != kind || int(be.Uint16(data[2:])) != n-20 || be.Uint32(data[4:]) != 0x2112a442 || seen[string(data[8:20])] {
			return fmt.Errorf("wrong transaction at step %d", step)
		}
		seen[string(data[8:20])] = true
		attrs := map[uint16][]byte{}
		for i := 20; i < n; {
			if i+4 > n {
				return fmt.Errorf("short TLV")
			}
			end := i + 4 + int(be.Uint16(data[i+2:]))
			if end > n {
				return fmt.Errorf("short value")
			}
			attrs[be.Uint16(data[i:])] = data[i+4 : end]
			i = (end + 3) &^ 3
		}
		response := append([]byte(nil), data[:20]...)
		be.PutUint16(response, kind|0x100)
		mapped := xor(peer.IP, peer.Port)
		switch step {
		case 0:
			if n < 52 || !bytes.HasPrefix(attrs[6], []byte("peer:")) || len(attrs[0x802a]) != 8 || !bytes.Equal(attrs[36], u32(1853824767)) {
				return fmt.Errorf("wrong ICE attributes")
			}
			expected := fingerprint(sign(append([]byte(nil), data[:n-32]...), secret, sha1.New, 8))
			if !bytes.Equal(expected, data) {
				return fmt.Errorf("wrong ICE integrity")
			}
			response = append(response, tlv(32, mapped)...)
			response = fingerprint(sign(response, secret, sha1.New, 8))
			// A stale transaction on the same socket must be ignored.
			stale := bytes.Clone(response)
			stale[8] ^= 1
			if _, err := conn.WriteToUDP(stale, peer); err != nil {
				return err
			}
		case 1:
			be.PutUint16(response, 0x113)
			response = append(response, tlv(9, []byte{0, 0, 4, 1})...)
			response = append(response, tlv(20, []byte("test.example"))...)
			response = append(response, tlv(21, []byte("testnonce"))...)
			response = append(response, tlv(0x8002, u32(0x20000))...)
			be.PutUint16(response[2:], uint16(len(response)-20))
		case 2, 3:
			if n < 56 || string(attrs[6]) != "test" || string(attrs[21]) != "testnonce" || !bytes.Equal(attrs[29], u32(0x20000)) || !bytes.Equal(sign(append([]byte(nil), data[:n-36]...), key[:], sha256.New, 28), data) {
				return fmt.Errorf("wrong TURN authentication")
			}
			if step == 2 {
				if !bytes.Equal(attrs[25], u32(17<<24)) {
					return fmt.Errorf("wrong requested transport")
				}
				response = append(response, tlv(22, xor(net.IPv4(192, 0, 2, 1), 50000))...)
				response = append(response, tlv(32, mapped)...)
				response = append(response, tlv(13, u32(600))...)
			} else if !bytes.Equal(attrs[18], mapped) || !bytes.Equal(attrs[12], u32(0x40000000)) {
				return fmt.Errorf("wrong binding")
			}
			response = sign(response, key[:], sha256.New, 28)
		}
		if _, err = conn.WriteToUDP(response, peer); err != nil {
			return err
		}
	}
	return nil
}

func TestRealtime(t *testing.T) {
	i := installed(t)
	fixture := func(name string) string {
		return filepath.Join(i.root, "library", "tests", "fixtures", "network", name+".hap")
	}
	for j, mode := range bothModes {
		i.test(t, fixture("realtime"), 13, mode...)
		conn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
		if err != nil {
			t.Fatal(err)
		}
		defer conn.Close()
		flags := append([]string{"--grant", "entropy", "--grant", "network=udp:" + conn.LocalAddr().String() + ";ms=5000"}, mode...)
		exe := i.build(t, fixture("realtime-udp"), fmt.Sprintf("realtime%d", j), flags...)
		result := make(chan error, 1)
		go func() { result <- realtimePeer(conn) }()
		i.success(t, exe, "", "")
		if err := <-result; err != nil {
			t.Fatal(err)
		}
	}
}

// Build the cross product with scalar loops. Preserve encounter order for
// small checklists and for equal priorities at the 100-pair cutoff.
func TestICEChecklist(t *testing.T) {
	const code = `Evaluate line ←
    data ← ⊥ (std.bytes.Unhex line).bytes
    Candidate x ←
        family ← "ipv4"‿"ipv6"
        ⊂ ⟨component: 1 + 2 ∣ x, family: family[2 ∣ ⌊ x ÷ 2], priority: 2147483647 - 17 ∣ x, foundation: std.text.Show 5 ∣ x⟩
    a ← Candidate¨ data[2…(2 + data[1])]
    b ← Candidate¨ (2 + data[1]) ↓ data
    spec ← ⟨local: a, remote: b, nowMs: 0, controlling: data[0] = 1, components: 1‿2⟩
    state ← (std.realtime.ice.Start spec).state
    Text p ← ":" std.text.Join std.text.Show¨ p.local‿p.remote‿p.priority
    0 = ≢ state.pairs : "empty"
    "," std.text.Join Text¨ state.pairs
`
	type pair struct {
		a, b int
		rank uint64
	}
	var rows, want []string
	for k, n := range []int{1, 2, 3, 5, 8, 10, 11, 15, 16, 19, 21, 32, 63, 64} {
		for role := 0; role < 2; role++ {
			for _, same := range []bool{false, true} {
				ids := make([]byte, n*2)
				for i := range ids {
					ids[i] = byte(i*i + i*9 + k*31 + i/7)
					if same {
						ids[i] = byte(4 * (i % 13))
					}
				}
				rows = append(rows, hex.EncodeToString(append([]byte{byte(role), byte(n)}, ids...)))
				var pairs []pair
				for i, x := range ids[:n] {
					for j, y := range ids[n:] {
						if x%4 != y%4 {
							continue
						}
						g, d := uint64(2147483647)-uint64(x%17), uint64(2147483647)-uint64(y%17)
						if role == 0 {
							g, d = d, g
						}
						rank := min(g, d)<<32 + 2*max(g, d)
						if g > d {
							rank++
						}
						pairs = append(pairs, pair{i, j, rank})
					}
				}
				if len(pairs) > 100 {
					sort.SliceStable(pairs, func(i, j int) bool { return pairs[i].rank > pairs[j].rank })
					pairs = pairs[:100]
				}
				var words []string
				for _, v := range pairs {
					words = append(words, fmt.Sprintf("%d:%d:%d", v.a, v.b, v.rank))
				}
				if len(words) == 0 {
					words = []string{"empty"}
				}
				want = append(want, strings.Join(words, ","))
			}
		}
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d ICE checklists through 4,096 pairs", len(rows))
}

func TestSTUNAttributes(t *testing.T) {
	const code = `Evaluate line ←
    wire ← (std.bytes.Unhex line).bytes
    opts ← ⟨id: b"0123456789ab", method: 1, key: b"check", hash: "SHA256", fingerprint: true⟩
    decoded ← opts std.realtime.stun.Decode wire
    ("invalid" ⍙ decoded).exists : "invalid"
    msg ← decoded.message
    std.bytes.Hex (std.realtime.stun.Encode opts ∪ ⟨attributes: msg.attributes, class: msg.class⟩).bytes
`
	var rows, want []string
	be := binary.BigEndian
	for _, n := range []int{0, 1, 2, 11, 12, 13, 31, 64, 127, 255, 256, 257} {
		b := []byte("\x00\x01\x00\x00\x21\x12\xa4\x420123456789ab")
		for i := 0; i < n; i++ {
			b = be.AppendUint16(b, uint16(0x8001+i%19))
			b = be.AppendUint16(b, uint16(i%19))
			b = append(b, bytes.Repeat([]byte{byte(i)}, i%19)...)
			for len(b)%4 != 0 {
				b = append(b, 0)
			}
		}
		be.PutUint16(b[2:], uint16(len(b)-20+36))
		mac := hmac.New(sha256.New, []byte("check"))
		mac.Write(b)
		b = append(b, 0, 28, 0, 32)
		b = mac.Sum(b)
		be.PutUint16(b[2:], uint16(len(b)-20+8))
		checksum := crc32.ChecksumIEEE(b) ^ 0x5354554e
		b = be.AppendUint32(append(b, 128, 40, 0, 4), checksum)
		s := hex.EncodeToString(b)
		rows = append(rows, s)
		if n > 256 {
			s = "invalid"
		}
		want = append(want, s)
		for _, off := range []int{len(b) - 9, len(b) - 1} {
			broken := bytes.Clone(b)
			broken[off] ^= 1
			if off == len(b)-9 {
				be.PutUint32(broken[len(b)-4:], crc32.ChecksumIEEE(broken[:len(b)-8])^0x5354554e)
			}
			rows = append(rows, hex.EncodeToString(broken))
			want = append(want, "invalid")
		}
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d STUN messages with independent HMAC and fingerprint", len(rows))
}

// Compare generated dcmap quoting to a byte-oriented encoder and check
// that reading the label restores the original UTF-8 bytes.
func TestChannelMaps(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex ("x" std.text.RemovePrefix line)).bytes
    label ← (std.text.FromUtf8 raw).decoded
    channel ← ⟨stream: 65534, label: label, ordered: false, mode: "timed", limit: 4294967295, priority: 65535⟩
    map ← (std.realtime.datachannel.Map channel).value
    decoded ← (std.realtime.datachannel.ParseMap map).channel
    map , " " , std.bytes.Hex std.text.Utf8 decoded.label
`
	var inputs, expected []string
	for _, label := range []string{"", "%", "a;b=1", "\"", "; % \\\t\n", "Å雪🌞", strings.Repeat(";", 4096), strings.Repeat("\x00Aé%", 408)} {
		var q strings.Builder
		for _, v := range []byte(label) {
			if v < 32 || v > 126 || v == 34 || v == 37 {
				fmt.Fprintf(&q, "%%%02X", v)
			} else {
				q.WriteByte(v)
			}
		}
		raw := hex.EncodeToString([]byte(label))
		inputs = append(inputs, "x"+raw)
		expected = append(expected, `65534 label="`+q.String()+`";subprotocol="";ordered=false;priority=65535;max-time=4294967295 `+raw)
	}
	checkLineApplication(t, code, inputs, expected)
}
