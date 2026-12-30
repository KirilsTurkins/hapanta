package app

import (
	"bytes"
	"crypto/tls"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// This peer controls the exact byte credit and interleaving. The RPC
// tests also run against the Go standard library's HTTP/2 server.
func streamFrame(kind, flags byte, id uint32, payload []byte) []byte {
	h := binary.BigEndian.AppendUint32(nil, uint32(len(payload)))
	h = append(h[1:], kind, flags)
	return append(binary.BigEndian.AppendUint32(h, id), payload...)
}

func streamPeer(c *tls.Conn, scenario string) error {
	if err := c.Handshake(); err != nil {
		return err
	}
	if scenario == "no-protocol" {
		var first [1]byte
		if n, e := c.Read(first[:]); n != 0 || e == nil {
			return fmt.Errorf("sent a preface without ALPN")
		}
		return nil
	}
	if c.ConnectionState().NegotiatedProtocol != "h2" {
		return fmt.Errorf("no h2")
	}
	preface := make([]byte, 24)
	if _, err := io.ReadFull(c, preface); err != nil {
		return err
	}
	if string(preface) != "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n" {
		return fmt.Errorf("bad preface")
	}
	expect := func(kind, flags byte, id uint32, payload []byte) error {
		var h [9]byte
		if _, err := io.ReadFull(c, h[:]); err != nil {
			return fmt.Errorf("frame type %d: %w", kind, err)
		}
		n := binary.BigEndian.Uint32(h[:]) >> 8
		if n > 16384 || kind != h[3] || flags != h[4] || id != binary.BigEndian.Uint32(h[5:]) {
			return fmt.Errorf("wanted %d/%d/%d, got %x", kind, flags, id, h)
		}
		block := make([]byte, n)
		if _, err := io.ReadFull(c, block); err != nil {
			return err
		}
		if kind == 1 {
			if len(block) == 0 {
				return fmt.Errorf("empty HPACK block")
			}
		} else if !bytes.Equal(block, payload) {
			return fmt.Errorf("frame %d: %x, expected %x", kind, block, payload)
		}
		return nil
	}
	if err := expect(4, 0, 0, []byte{0, 2, 0, 0, 0, 0}); err != nil {
		return err
	}
	var flags byte = 5
	if scenario == "flow" {
		flags = 4
	}
	if err := expect(1, flags, 1, nil); err != nil {
		return err
	}
	send := func(kind, flags byte, id uint32, payload []byte) error {
		_, err := c.Write(streamFrame(kind, flags, id, payload))
		return err
	}
	// Both window updates take effect in order. A peer using only the
	// first value will send too much data before the next credit.
	if err := send(4, 0, 0, []byte{0, 4, 0, 0, 0, 9, 0, 4, 0, 0, 0, 2}); err != nil {
		return err
	}
	if err := expect(4, 1, 0, nil); err != nil {
		return err
	}
	if err := send(4, 1, 0, nil); err != nil {
		return err
	}
	// HPACK static :status=200 and a literal Content-Length of four.
	headers := []byte{0x88, 0x0f, 13, 1, '4'}
	switch scenario {
	case "reset":
		return send(3, 0, 1, []byte{0, 0, 0, 7})
	case "goaway":
		return send(7, 0, 0, []byte{0, 0, 0, 0, 0, 0, 0, 11})
	case "short":
		if err := send(1, 4, 1, headers); err != nil {
			return err
		}
		return send(0, 1, 1, []byte("x"))
	}
	if err := expect(0, 0, 1, []byte("he")); err != nil {
		return err
	}
	if err := send(1, 0, 1, headers[:3]); err != nil {
		return err
	}
	if err := send(9, 4, 1, headers[3:]); err != nil {
		return err
	}
	ping := []byte("12345678")
	if err := send(6, 0, 0, ping); err != nil {
		return err
	}
	if err := expect(6, 1, 0, ping); err != nil {
		return err
	}
	credit := func(n byte) error {
		for _, id := range []uint32{0, 1} {
			if err := expect(8, 0, id, []byte{0, 0, 0, n}); err != nil {
				return err
			}
		}
		return nil
	}
	if err := send(0, 8, 1, []byte{2, 'p', 'o', 0, 0}); err != nil {
		return err
	}
	if err := credit(5); err != nil {
		return err
	}
	if err := send(8, 0, 1, []byte{0, 0, 0, 3}); err != nil {
		return err
	}
	if err := expect(0, 0, 1, []byte("llo")); err != nil {
		return err
	}
	if err := expect(0, 1, 1, nil); err != nil {
		return err
	}
	if err := send(0, 0, 1, []byte("ng")); err != nil {
		return err
	}
	if err := credit(2); err != nil {
		return err
	}
	return send(1, 5, 1, []byte{0, 4, 'x', '-', 'o', 'k', 1, '1'})
}

func TestProtocolHTTP2Streams(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			cfg, root := protocolTLS(t, i.work)
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			grant := "secure=connect:" + ln.Addr().String() + ";trust=" + root + ";ms=20000;bytes=131072"
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "http-stream.hap")
			exe := i.build(t, src, "http-stream", append([]string{"--grant", grant}, mode...)...)
			serve := func() error {
				for _, scenario := range []string{"flow", "short", "reset", "goaway", "no-protocol"} {
					deadline := time.Now().Add(25 * time.Second)
					ln.SetDeadline(deadline)
					c, err := ln.Accept()
					if err != nil {
						return fmt.Errorf("%s accept: %w", scenario, err)
					}
					c.SetDeadline(deadline)
					config := cfg.Clone()
					if scenario != "no-protocol" {
						config.NextProtos = []string{"h2"}
					}
					stream := tls.Server(c, config)
					err = streamPeer(stream, scenario)
					stream.Close()
					if err != nil {
						return fmt.Errorf("%s: %w", scenario, err)
					}
				}
				return nil
			}
			done := make(chan error, 1)
			go func() { done <- serve() }()
			defer func() {
				ln.Close()
				if err := <-done; err != nil {
					t.Error(err)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}
