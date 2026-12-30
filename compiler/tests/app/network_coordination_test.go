package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// Build complete datagrams directly from the documented envelope layouts.
func coordinationPeer(conn *net.UDPConn) error {
	conn.SetDeadline(time.Now().Add(25 * time.Second))
	u := func(i uint32) []byte { return binary.BigEndian.AppendUint32(nil, i) }
	join := func(b ...[]byte) []byte { return bytes.Join(b, nil) }
	raft := func(kind byte, from, to uint32) []byte {
		return join([]byte{'H', 'R', '1', kind}, u(from), u(to), u(1))
	}
	appendLog := func(to, prev, commit uint32, entries ...[]byte) []byte {
		term := uint32(0)
		if prev > 0 {
			term = 1
		}
		return join(raft(2, 1, to), u(prev), u(term), u(commit), []byte{0, byte(len(entries))}, join(entries...))
	}
	confirm := func(index uint32) []byte {
		return join(raft(3, 2, 1), []byte{1}, u(index-1), u(index))
	}
	swim := func(kind byte, from, to, seq, inc uint32) []byte {
		return join([]byte{'H', 'M', '1', kind}, u(from), u(to), u(1), u(3), u(seq),
			u(1), u(7), []byte{0}, u(2), u(0), []byte{0}, u(3), u(inc), []byte{0})
	}
	nextPeer := func(kind byte, from, to uint32) []byte {
		data := swim(kind, from, to, 2, 11)
		binary.BigEndian.PutUint32(data[16:], 2)
		return data
	}
	noop := join(u(1), []byte{1}, u(0))
	command := join(u(1), []byte{0}, u(5), []byte("put:1"))
	// Configuration entries count both voter lists separately. A zero
	// first count marks the final list. Records carry big-endian IDs.
	group := func(old ...uint32) []byte {
		data := []byte{byte(len(old)), 2}
		for _, id := range append(old, 2, 3) {
			data = append(data, u(id)...)
		}
		return join(u(1), []byte{2}, u(uint32(len(data))), data)
	}
	joint, final := group(1, 2, 3), group()
	read := join(raft(7, 1, 2), u(0x10203), appendLog(2, 2, 2)[16:])
	for index, pair := range []struct{ request, reply []byte }{
		{join(raft(0, 1, 2), u(0), u(0)), join(raft(1, 2, 1), []byte{1})},
		{appendLog(2, 0, 0, noop), confirm(1)},
		{appendLog(2, 1, 1, command), confirm(2)},
		{appendLog(2, 2, 2), confirm(1)},
		{appendLog(3, 0, 2, noop, command), raft(3, 3, 1)},
		{read, join(raft(8, 2, 1), u(0x10202), []byte{1}, u(2), u(2))},
		{read, join(raft(8, 2, 1), u(0x10203), []byte{1}, u(2), u(2))},
		{appendLog(2, 2, 2, joint), confirm(3)},
		{appendLog(3, 0, 2, noop, command, joint), join(raft(3, 3, 1), []byte{1}, u(0), u(3))},
		{appendLog(2, 3, 3, final), confirm(4)},
		{appendLog(3, 3, 3, final), join(raft(3, 3, 1), []byte{1}, u(3), u(4))},
		{swim(0, 1, 3, 1, 0), swim(1, 3, 1, 2, 0)},
		{swim(2, 1, 2, 1, 0), swim(3, 2, 1, 1, 11)},
		{nextPeer(0, 1, 2), nextPeer(1, 2, 1)},
	} {
		var buf [1024]byte
		n, peer, err := conn.ReadFromUDP(buf[:])
		if err != nil {
			return err
		}
		if !bytes.Equal(pair.request, buf[:n]) {
			return fmt.Errorf("datagram %d: got %x want %x", index, buf[:n], pair.request)
		}
		if _, err = conn.WriteToUDP(pair.reply, peer); err != nil {
			return err
		}
	}
	return nil
}

func TestCoordination(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			conn, e := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if e != nil {
				t.Fatal(e)
			}
			defer conn.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "coordination.hap")
			flags := append([]string{"--grant", "network=udp:" + conn.LocalAddr().String() + ";ms=18000"}, mode...)
			exe := i.build(t, src, "coordination", flags...)
			done := make(chan error, 1)
			go func() { done <- coordinationPeer(conn) }()
			defer func() {
				conn.Close()
				if e := <-done; e != nil {
					t.Error(e)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}

// Build each field independently, including mixed gossip statuses and
// the full 256-entry append count, which does not fit in one byte.
func TestCoordinationEnvelopes(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    Gossip _ ←
        m ← std.net.membership.Decode raw
        ("invalid" ⍙ m).exists : "invalid"
        std.bytes.Hex (std.net.membership.Encode m.message).bytes
    raw[1] = 77u8 : Gossip 0
    decoded ← std.net.raft.Decode raw
    ("invalid" ⍙ decoded).exists : "invalid"
    std.bytes.Hex (std.net.raft.Encode decoded.rpc).bytes
`
	var rows, want []string
	check := func(b []byte, valid bool) {
		value := hex.EncodeToString(b)
		rows = append(rows, value)
		if !valid {
			value = "invalid"
		}
		want = append(want, value)
	}
	put := binary.BigEndian.AppendUint32
	for n := 1; n <= 65; n++ {
		buf := []byte{'H', 'M', '1', 0}
		for _, v := range []uint32{1, 2, 1, 2, 0xffffffff} {
			buf = put(buf, v)
		}
		for j := 0; j < n; j++ {
			buf = put(buf, 0xffffffff-uint32(j))
			buf = put(buf, uint32(j)*0x1020304)
			buf = append(buf, byte((j+n)%4))
		}
		check(buf, n <= 64)
		buf[len(buf)-1] = 4
		check(buf, false)
	}
	for _, n := range []int{0, 1, 2, 3, 7, 8, 63, 64, 127, 128, 255, 256, 257} {
		buf := []byte{'H', 'R', '1', 7}
		for _, v := range []uint32{1, 2, 259, 0xfffffffe, 0, 0, uint32(n / 2)} {
			buf = put(buf, v)
		}
		buf = binary.BigEndian.AppendUint16(buf, uint16(n))
		for j := 0; j < n; j++ {
			buf = put(buf, uint32(j+1))
			if j%5 == 1 {
				buf = put(append(buf, 1), 0)
				continue
			}
			buf = put(append(buf, 0), 3)
			buf = append(buf, byte(j>>8), byte(j), 255)
		}
		check(buf, n <= 256)
		check(buf[:len(buf)-1], false)
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d generated coordination frames", len(rows))
}
