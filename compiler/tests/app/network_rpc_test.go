package app

import (
	"bytes"
	"crypto/tls"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// Generate the segment table and little-endian words independently from
// the two-party schema. Pointers use explicit offsets in each test message.
func capnpFixture(c net.Conn) error {
	le := binary.LittleEndian
	msg := func(words ...uint64) []byte {
		data := le.AppendUint32(make([]byte, 4), uint32(len(words)))
		for _, word := range words {
			data = le.AppendUint64(data, word)
		}
		return data
	}
	ptr := func(words, pointers, offset uint64) uint64 { return offset<<2 | words<<32 | pointers<<48 }
	want := func(data []byte) error {
		read := make([]byte, len(data))
		if _, e := io.ReadFull(c, read); e != nil {
			return e
		}
		if !bytes.Equal(data, read) {
			return fmt.Errorf("RPC packet %x, expected %x", read, data)
		}
		return nil
	}
	head := ptr(1, 1, 0)
	if e := want(msg(head, 8, head, 0, 0)); e != nil {
		return e
	}
	// Bootstrap's payload is a capability pointer and one senderHosted descriptor.
	reply := msg(head, 3, ptr(2, 1, 0), 0, 0, ptr(0, 2, 0), 3, 23<<32|1, head|4, 7<<32|1, 0)
	if _, e := c.Write(reply); e != nil {
		return e
	}
	if e := want(msg(head, 4, ptr(1, 0, 0), 1<<32)); e != nil {
		return e
	}
	for _, q := range []uint64{1, 2} {
		call := msg(head, 2, ptr(3, 3, 0), q|5<<32, 11, 2, ptr(1, 1, 2), ptr(0, 2, 3), 0, 7, 0, ptr(1, 0, 1), 0, le.Uint64([]byte("abcdefgh")))
		if e := want(call); e != nil {
			return e
		}
		if q == 1 {
			reply = msg(head, 3, ptr(2, 1, 0), q, 0, ptr(0, 2, 0), ptr(1, 0, 1), 0, le.Uint64([]byte("ABCDEFGH")))
		} else {
			reply = msg(head, 3, ptr(2, 1, 0), q|1<<48, 0, ptr(1, 2, 0), 2<<32, 42<<32|5, 0, le.Uint64([]byte("lost\x00\x00\x00\x00")))
		}
		if _, e := c.Write(reply[:5]); e != nil {
			return e
		}
		if _, e := c.Write(reply[5:]); e != nil {
			return e
		}
		if e := want(msg(head, 4, ptr(1, 0, 0), q)); e != nil {
			return e
		}
	}
	return want(msg(head, 6, ptr(1, 0, 0), 7|1<<32))
}

func thriftFixture(c net.Conn, step int) error {
	frame := func(s string) []byte {
		p, e := hex.DecodeString(s)
		if e != nil {
			panic(e)
		}
		return append(binary.BigEndian.AppendUint32(nil, uint32(len(p))), p...)
	}
	binaryCall := "8001000100000003616464000000070800010000002a00"
	compactCall := "82210703616464155400"
	pair := [][2]string{
		{binaryCall, "8001000200000003616464000000070800000000002b00"},
		{compactCall, "8241070361646405005600"},
		{compactCall, "8241080361646405005600"},
		{binaryCall, "8001000300000003616464000000070b0001000000076d697373696e670800020000000100"},
		{"8001000400000003616464000000070800010000002a00", ""},
	}[step]
	want := frame(pair[0])
	data := make([]byte, len(want))
	if _, e := io.ReadFull(c, data); e != nil {
		return e
	}
	if !bytes.Equal(want, data) {
		return fmt.Errorf("Thrift call %x, want %x", data, want)
	}
	if pair[1] == "" {
		return nil
	}
	_, err := c.Write(frame(pair[1]))
	return err
}

func TestWireRPC(t *testing.T) {
	for index, mode := range bothModes {
		for _, transport := range []string{"tcp", "tls"} {
			t.Run(fmt.Sprintf("%s%d", transport, index), func(t *testing.T) {
				i := installed(t)
				ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
				if err != nil {
					t.Fatal(err)
				}
				defer ln.Close()
				config, root := protocolTLS(t, i.work)
				grant := "network=connect:" + ln.Addr().String()
				if transport == "tls" {
					grant = "secure=connect:" + ln.Addr().String() + ";trust=" + root
				}
				flags := append([]string{"--grant", "argv", "--grant", grant + ";ms=15000"}, mode...)
				src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "wire-rpc.hap")
				exe := i.build(t, src, "wire-rpc", flags...)
				serve := func() error {
					for step := 0; step < 6; step++ {
						deadline := time.Now().Add(25 * time.Second)
						ln.SetDeadline(deadline)
						c, e := ln.Accept()
						if e != nil {
							return e
						}
						c.SetDeadline(deadline)
						if transport == "tls" {
							c = tls.Server(c, config)
						}
						if step == 5 {
							e = capnpFixture(c)
						} else {
							e = thriftFixture(c, step)
						}
						c.Close()
						if e != nil {
							return fmt.Errorf("exchange %d: %w", step, e)
						}
					}
					return nil
				}
				done := make(chan error, 1)
				go func() { done <- serve() }()
				defer func() {
					ln.Close()
					if e := <-done; e != nil {
						t.Error(e)
					}
				}()
				if out, err := i.invoke(t, exe, "", 0, transport); out != "" || err != "" {
					t.Fatalf("out %q, err %q", out, err)
				}
			})
		}
	}
}
