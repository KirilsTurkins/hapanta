package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"io"
	"math"
	"net"
	"path/filepath"
	"testing"
	"time"
)

func industrialModbus(c net.Conn) error {
	for _, pair := range []struct{ request, reply []byte }{
		{[]byte{0, 25, 0, 0, 0, 6, 1, 1, 0, 3, 0, 9}, []byte{0, 25, 0, 0, 0, 5, 1, 1, 2, 1, 1}},
		{[]byte{0, 26, 0, 0, 0, 11, 1, 16, 0, 12, 0, 2, 4, 1, 244, 2, 188}, []byte{0, 26, 0, 0, 0, 6, 1, 16, 0, 12, 0, 2}},
	} {
		data := make([]byte, len(pair.request))
		if _, err := io.ReadFull(c, data); err != nil {
			return err
		}
		if !bytes.Equal(pair.request, data) {
			return fmt.Errorf("Modbus request %x", data)
		}
		if _, err := c.Write(pair.reply); err != nil {
			return err
		}
	}
	return nil
}

func industrialBACnet(c *net.UDPConn) error {
	c.SetDeadline(time.Now().Add(20 * time.Second))
	for _, id := range []byte{4, 5} {
		var data [100]byte
		n, addr, err := c.ReadFromUDP(data[:])
		if err != nil {
			return err
		}
		if !bytes.Equal(data[:n], []byte{129, 10, 0, 17, 1, 4, 0, 5, id, 12, 12, 0, 0, 0, 1, 25, 85}) {
			return fmt.Errorf("ReadProperty %x", data[:n])
		}
		// Deliberately replay the first reply for the second invoke ID.
		reply := []byte{129, 10, 0, 23, 1, 0, 48, 4, 12, 12, 0, 0, 0, 1, 25, 85, 62, 68, 65, 180, 0, 0, 63}
		if _, err = c.WriteToUDP(reply, addr); err != nil {
			return err
		}
	}
	var packet [100]byte
	n, from, err := c.ReadFromUDP(packet[:])
	if err != nil {
		return err
	}
	query := []byte{129, 10, 0, 23, 1, 4, 0, 5, 6, 14, 12, 0, 0, 0, 1, 30, 9, 85, 9, 87, 25, 3, 31}
	if !bytes.Equal(packet[:n], query) {
		return fmt.Errorf("ReadPropertyMultiple %x", packet[:n])
	}
	// Present_Value is readable. Priority_Array[3] returns an access error.
	answer := []byte{129, 10, 0, 35, 1, 0, 48, 6, 14, 12, 0, 0, 0, 1, 30, 41, 85, 78, 68, 65, 180, 0, 0, 79, 41, 87, 57, 3, 94, 145, 2, 145, 32, 95, 31}
	if _, err = c.WriteToUDP(answer, from); err != nil {
		return err
	}
	for _, id := range []byte{7, 8} {
		n, peer, err := c.ReadFromUDP(packet[:])
		if err != nil {
			return err
		}
		want := bacnetFrame(4, 0, 5, id, 16, 12, 0, 0, 0, 1, 30, 9, 85, 46, 68, 65, 180, 0, 0, 47, 57, 7, 31)
		if !bytes.Equal(packet[:n], want) {
			return fmt.Errorf("WritePropertyMultiple %x", packet[:n])
		}
		reply := bacnetFrame(0, 32, id, 16)
		if id == 8 {
			reply = bacnetFrame(0, 80, id, 16, 14, 145, 2, 145, 32, 15, 30, 12, 0, 0, 0, 1, 25, 85, 31)
		}
		if _, err = c.WriteToUDP(reply, peer); err != nil {
			return err
		}
	}
	return nil
}

func bacnetFrame(control byte, apdu ...byte) []byte {
	p := []byte{129, 10, 0, 0, 1, control}
	binary.BigEndian.PutUint16(p[2:], uint16(len(apdu)+6))
	return append(p, apdu...)
}

// An independent change-of-value peer. The first notification precedes
// the subscription acknowledgement. Later, only the correlated event
// should be acknowledged, on the very socket used for the subscription.
func industrialCOV(c *net.UDPConn) error {
	c.SetDeadline(time.Now().Add(20 * time.Second))
	var source *net.UDPAddr
	receive := func(want []byte) error {
		var raw [1500]byte
		n, from, err := c.ReadFromUDP(raw[:])
		if err != nil {
			return err
		}
		if source == nil {
			source = from
		}
		if from.String() != source.String() || !bytes.Equal(raw[:n], want) {
			return fmt.Errorf("COV from %s: %x, expected %s: %x", from, raw[:n], source, want)
		}
		return nil
	}
	send := func(frames ...[]byte) error {
		for _, data := range frames {
			if _, err := c.WriteToUDP(data, source); err != nil {
				return err
			}
		}
		return nil
	}
	sub := bacnetFrame(4, 0, 5, 255, 28, 9, 7, 28, 0, 0, 0, 1, 41, 1, 57, 60, 78, 9, 85, 79, 92, 63, 0, 0, 0)
	stop := bacnetFrame(4, 0, 5, 0, 28, 9, 7, 28, 0, 0, 0, 1, 78, 9, 85, 79)
	if err := receive(sub); err != nil {
		return err
	}
	notice := func(id, owner, key, value byte) []byte {
		return bacnetFrame(4, 0, 5, id, 1, 9, owner, 28, 2, 0, 0, 9, 44, 0, 0, 0, 1, 57, 42,
			78, 9, key, 46, 33, value, 47, 9, 111, 46, 130, 4, 128, 47, 79)
	}
	if err := send(notice(8, 7, 85, 11)); err != nil {
		return err
	}
	if err := receive(bacnetFrame(0, 32, 8, 1)); err != nil {
		return err
	}
	unrelated := notice(12, 7, 85, 8)
	unrelated[len(unrelated)-7] = 87
	malformed := notice(13, 7, 85, 9)
	malformed[len(malformed)-4] = 3
	if err := send(bacnetFrame(0, 32, 255, 28), notice(9, 6, 85, 1), notice(10, 7, 87, 2), unrelated, malformed, notice(11, 7, 85, 22)); err != nil {
		return err
	}
	if err := receive(bacnetFrame(0, 32, 11, 1)); err != nil {
		return err
	}
	if err := receive(stop); err != nil {
		return err
	}
	if err := send(bacnetFrame(0, 32, 0, 28)); err != nil {
		return err
	}
	// A refused subscription must not be followed by cancellation. The
	// third attempt succeeds, but its cleanup error must reach the caller.
	source = nil
	if err := receive(sub); err != nil {
		return err
	}
	if err := send(bacnetFrame(0, 80, 255, 28, 145, 2, 145, 32)); err != nil {
		return err
	}
	source = nil
	if err := receive(sub); err != nil {
		return err
	}
	if err := send(bacnetFrame(0, 32, 255, 28)); err != nil {
		return err
	}
	if err := receive(stop); err != nil {
		return err
	}
	return send(bacnetFrame(0, 96, 0, 3))
}

// An independent OPC UA Binary peer. It sends a one-reference BrowseResult
// and checks that the next Read and Write address the returned target node.
func industrialUA(c net.Conn, mode string) error {
	le := binary.LittleEndian
	join := func(b ...[]byte) []byte { return bytes.Join(b, nil) }
	d := func(n int) []byte { return le.AppendUint32(nil, uint32(n)) }
	q := func(n uint64) []byte { return le.AppendUint64(nil, n) }
	s := func(v string) []byte { return join(d(len(v)), []byte(v)) }
	node := func(n int) []byte { return []byte{1, 0, byte(n), byte(n >> 8)} }
	null := d(-1)
	empty := d(0)
	read := func(kind string) ([]byte, error) {
		var header [8]byte
		if _, e := io.ReadFull(c, header[:]); e != nil {
			return nil, e
		}
		size := le.Uint32(header[4:])
		if string(header[:4]) != kind || size < 12 || size > 16384 {
			return nil, fmt.Errorf("expected %s, got %x", kind, header)
		}
		body := make([]byte, size-8)
		_, e := io.ReadFull(c, body)
		return body, e
	}
	write := func(kind string, body []byte) error {
		packet := join([]byte(kind), d(len(body)+8), body)
		if _, e := c.Write(packet[:6]); e != nil {
			return e
		}
		_, e := c.Write(packet[6:])
		return e
	}
	url := s("opc.tcp://localhost:4840")
	hello, e := read("HELF")
	if e != nil {
		return e
	}
	if !bytes.Equal(hello, join(empty, d(1048576), d(65536), d(1048576), d(256), url)) {
		return fmt.Errorf("HEL %x", hello)
	}
	if e = write("ACKF", join(empty, d(16384), d(16384), empty, d(2))); e != nil {
		return e
	}
	policy := s("http://opcfoundation.org/UA/SecurityPolicy#None")
	open := join(policy, null, null)
	ch, tk := d(43), d(45)
	anon := s("anonymous")
	auth := []byte{1, 1, 27, 0}
	application := join(s("urn:server"), s("urn:product"), []byte{2}, s("Fixture"), empty, null, null, empty)
	endpoint := join(d(1), url, application, null, d(1), policy, d(1), anon, empty, null, null, null, s("http://opcfoundation.org/UA-Profile/Transport/uatcp-uasc-uabinary"), []byte{0})
	seq, incoming, outgoing := 0, 0, 100
	service := func(code int, body, suffix []byte) error {
		seq++
		kind := "MSG"
		reqHeader, respHeader := join(ch, tk), join(ch, tk)
		if code == 446 {
			kind = "OPN"
			reqHeader = join(empty, open)
			respHeader = join(ch, open)
		}
		if code == 452 {
			kind = "CLO"
		}
		// Sequence numbers increment per chunk. The request id stays fixed.
		var data []byte
		if code == 712 {
			first, err := read(kind + "C")
			incoming++
			prefix := join(reqHeader, d(incoming), d(seq))
			if err != nil || len(first) != 16384-8 || !bytes.HasPrefix(first, prefix) {
				return fmt.Errorf("method continuation of size %d: %v", len(first), err)
			}
			data = append(data, first[len(prefix):]...)
		}
		last, err := read(kind + "F")
		incoming++
		finalPrefix := join(reqHeader, d(incoming), d(seq))
		if err != nil || !bytes.HasPrefix(last, finalPrefix) {
			return fmt.Errorf("service %d sequence %d: %v", code, incoming, err)
		}
		data = append(data, last[len(finalPrefix):]...)
		token := []byte{0, 0}
		if code >= 467 {
			token = auth
		}
		prefix := join(node(code), token, q(133000000000000000), d(seq), empty, null, d(10000), []byte{0, 0, 0})
		if !bytes.HasPrefix(data, prefix) || !bytes.HasSuffix(data, suffix) {
			return fmt.Errorf("service %d request size %d prefix %.80x", code, len(data), data)
		}
		if code >= 751 && len(data) != len(prefix)+len(suffix) {
			return fmt.Errorf("service %d contains unexpected bytes", code)
		}
		if code == 452 {
			return nil
		}
		replyID := seq
		if mode == "wrong" && seq == 2 {
			replyID++
		}
		header := join(q(0), d(seq), empty, []byte{0}, empty, []byte{0, 0, 0})
		reply := join(node(code+3), header, body)
		if mode == "closeError" && code == 473 {
			binary.LittleEndian.PutUint32(header[12:], 0x80250000)
			reply = join(node(397), header)
		}
		chunk := func(marker string, payload []byte) error {
			outgoing++
			return write(kind+marker, join(respHeader, d(outgoing), d(replyID), payload))
		}
		switch {
		case mode == "oversize" && seq == 2:
			// A header alone suffices to detect a negotiated buffer overrun.
			_, e := c.Write(join([]byte("MSGF"), d(16385)))
			return e
		case mode == "session" && seq == 7:
			if e := chunk("C", reply[:7]); e != nil {
				return e
			}
			return chunk("A", join(d(0x80b90000), s("too large")))
		case mode == "splice" && seq == 2:
			if e := chunk("C", reply[:7]); e != nil {
				return e
			}
			outgoing--
			return chunk("F", reply[7:])
		case code == 554 || code == 712 || code == 826:
			if e := chunk("C", reply[:len(reply)/2]); e != nil {
				return e
			}
			return chunk("F", reply[len(reply)/2:])
		}
		return chunk("F", reply)
	}
	if e = service(446, join(empty, ch, tk, q(0), d(60000), null), join(empty, empty, d(1), null, d(60000))); e != nil {
		return e
	}
	if mode != "session" && mode != "closeError" {
		if e = service(428, endpoint, join(url, empty, empty)); e != nil {
			return e
		}
		if mode == "wrong" || mode == "splice" || mode == "oversize" {
			return nil
		}
		return service(452, nil, nil)
	}
	session := join([]byte{0, 99}, auth, q(math.Float64bits(60000)), null, null, endpoint, empty, null, null, d(65536))
	if e = service(461, session, d(1048576)); e != nil {
		return e
	}
	if e = service(467, join(null, empty, empty), join(anon, null, null)); e != nil {
		return e
	}
	if mode == "closeError" {
		return service(473, nil, []byte{1})
	}
	target := []byte{1, 1, 10, 0}
	reference := join([]byte{0, 35, 1}, target, []byte{1, 0}, s("Speed"), []byte{2}, s("Speed"), d(2), []byte{0, 0})
	if e = service(527, join(d(1), empty, null, d(1), reference, empty), d(63)); e != nil {
		return e
	}
	attr := join(target, d(13), null)
	if e = service(631, join(d(1), []byte{1, 7}, d(42), empty), join(attr, []byte{0, 0}, null)); e != nil {
		return e
	}
	if e = service(673, join(d(1), empty, empty), join(attr, []byte{1, 7}, d(43))); e != nil {
		return e
	}
	if e = service(631, nil, join(attr, []byte{0, 0}, null)); e != nil {
		return e
	}
	starting := []byte{1, 1, 100, 0}
	path := join(d(1), starting, d(1), []byte{0, 0, 0, 1, 1, 0}, s("Speed"))
	if e = service(554, join(d(1), empty, d(1), target, null, empty), path); e != nil {
		return e
	}
	method := join(d(1), starting, target, d(1), []byte{15}, d(17000), bytes.Repeat([]byte{42}, 17000))
	result := join(d(1), empty, empty, empty, d(1), []byte{15}, d(17444), bytes.Repeat([]byte{99}, 17444), empty)
	if e = service(712, result, method); e != nil {
		return e
	}
	if e = industrialSubscriptions(service); e != nil {
		return e
	}
	if e = service(473, nil, []byte{1}); e != nil {
		return e
	}
	return service(452, nil, nil)
}

// Build Part 4 requests and replies independently, including a keep-alive,
// a later delivery, a retransmission and an acknowledgement for that delivery.
func industrialSubscriptions(service func(int, []byte, []byte) error) error {
	join := func(parts ...[]byte) []byte { return bytes.Join(parts, nil) }
	u := func(value uint32) []byte { return binary.LittleEndian.AppendUint32(nil, value) }
	f := func(value float64) []byte { return binary.LittleEndian.AppendUint64(nil, math.Float64bits(value)) }
	nilObject := []byte{0, 0, 0}
	object := func(id uint16, data []byte) []byte {
		return join([]byte{1, 0, byte(id), byte(id >> 8), 1}, u(uint32(len(data))), data)
	}
	single := func(value []byte) []byte { return join(u(1), value, u(0)) }
	sid, item, client := u(41), u(91), u(12)
	timing := join(u(30), u(10))
	settings := join(f(250), timing, u(0))
	revised := join(f(200), timing)
	adjusted := join(f(50), u(4), nilObject)
	filter := object(724, join(u(1), u(1), f(2.5)))
	attribute := join([]byte{1, 1, 10, 0}, u(13), u(0xffffffff), []byte{0, 0}, u(0xffffffff))
	params := join(client, f(40), filter, u(4), []byte{1})
	modify := join(client, f(50), nilObject, u(4), []byte{0})
	ids := join(u(1), item)
	subs := join(u(1), sid)
	ok := single(u(0))
	stamp := binary.LittleEndian.AppendUint64(nil, 133000000000000000)
	keep := join(u(7), stamp, u(0))
	change := object(811, single(join(client, []byte{5, 7}, u(44), stamp)))
	message := join(u(7), stamp, u(1), change)
	for _, test := range []struct {
		code           int
		request, reply []byte
	}{
		{787, join(settings, []byte{1, 2}), join(sid, revised)},
		{793, join(sid, settings, []byte{0}), revised},
		{799, join([]byte{0}, subs), ok},
		{751, join(sid, u(2), u(1), attribute, u(2), params), single(join(u(0), item, adjusted))},
		{763, join(sid, u(2), u(1), item, modify), single(join(u(0), adjusted))},
		{769, join(sid, u(2), ids), ok},
		{775, join(sid, item, u(1), u(92), u(0)), join(single(u(0x80420000)), u(0), u(0))},
		{799, join([]byte{1}, subs), ok},
		{826, u(0), join(sid, u(0), []byte{0}, keep, u(0), u(0))},
		{826, u(0), join(sid, u(1), u(7), []byte{1}, message, u(0), u(0))},
		{832, join(sid, u(7)), message},
		{826, join(u(1), sid, u(7)), join(sid, u(0), []byte{0}, u(8), stamp, u(0), ok)},
		{841, join(u(1), u(42), []byte{0}), single(join(u(0x80280000), u(0xffffffff)))},
		{781, join(sid, ids), ok},
		{847, subs, ok},
	} {
		if err := service(test.code, test.reply, test.request); err != nil {
			return fmt.Errorf("subscription service %d: %w", test.code, err)
		}
	}
	return nil
}

func TestIndustrialProtocols(t *testing.T) {
	for index, mode := range bothModes {
		for _, transport := range []string{"tcp", "udp", "cov"} {
			t.Run(fmt.Sprintf("%s%d", transport, index), func(t *testing.T) {
				i := installed(t)
				var closePeer func()
				var serve func() error
				var grant string
				args := []string{transport}
				if transport != "tcp" {
					c, e := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
					if e != nil {
						t.Fatal(e)
					}
					closePeer = func() { c.Close() }
					serve = func() error { return industrialBACnet(c) }
					grant = "udp:" + c.LocalAddr().String()
					if transport == "cov" {
						serve = func() error { return industrialCOV(c) }
						grant = "udp-listen:127.0.0.1:0;send=" + c.LocalAddr().String()
						args = append(args, fmt.Sprint(c.LocalAddr().(*net.UDPAddr).Port))
					}
				} else {
					ln, e := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
					if e != nil {
						t.Fatal(e)
					}
					closePeer = func() { ln.Close() }
					grant = "connect:" + ln.Addr().String()
					serve = func() error {
						for _, scenario := range []string{"modbus", "discovery", "session", "closeError", "wrong", "splice", "oversize"} {
							deadline := time.Now().Add(20 * time.Second)
							ln.SetDeadline(deadline)
							c, e := ln.Accept()
							if e != nil {
								return e
							}
							c.SetDeadline(deadline)
							if scenario == "modbus" {
								e = industrialModbus(c)
							} else {
								e = industrialUA(c, scenario)
							}
							c.Close()
							if e != nil {
								return fmt.Errorf("%s: %w", scenario, e)
							}
						}
						return nil
					}
				}
				defer closePeer()
				src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "industrial.hap")
				flags := append([]string{"--grant", "argv", "--grant", "network=" + grant + ";ms=15000"}, mode...)
				exe := i.build(t, src, "industrial", flags...)
				done := make(chan error, 1)
				go func() { done <- serve() }()
				defer func() {
					closePeer()
					if e := <-done; e != nil {
						t.Error(e)
					}
				}()
				if out, err := i.invoke(t, exe, "", 0, args...); out != "" || err != "" {
					t.Fatalf("out %q, err %q", out, err)
				}
			})
		}
	}
}
