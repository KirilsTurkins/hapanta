package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// Exercise both control replies and a relay running on a separate socket.
// All peers are local. Addresses inside SOCKS5 packets are opaque test data.
func TestProxySessions(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			listener, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer listener.Close()
			udp, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer udp.Close()
			port := uint16(udp.LocalAddr().(*net.UDPAddr).Port)
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "proxy.hap")
			build := func(name, extra string) string {
				control := "network=connect:" + listener.Addr().String() + ";ms=8000;bytes=2048" + extra
				return i.build(t, src, name, append([]string{"--grant", "argv", "--grant", control}, mode...)...)
			}
			bind := build("binding", "")
			relay := build("association", fmt.Sprintf(";relay=%d", port))
			run := func(t *testing.T, exe, scenario string) {
				t.Helper()
				out, stderr := i.invoke(t, exe, "", 0, scenario)
				if out != "" || stderr != "" {
					t.Fatalf("%s produced %q %q", scenario, out, stderr)
				}
			}
			run(t, bind, "missingGrant")
			run(t, relay, "wrongGrant")
			for _, name := range []string{"bind", "cancel", "refused", "redirect", "port", "relay"} {
				t.Run(name, func(t *testing.T) {
					exe := relay
					if name == "bind" || name == "cancel" || name == "refused" {
						exe = bind
					}
					done := make(chan error, 1)
					listener.SetDeadline(time.Now().Add(10 * time.Second))
					go func() {
						conn, err := listener.AcceptTCP()
						if err == nil {
							defer conn.Close()
							conn.SetDeadline(time.Now().Add(8 * time.Second))
							udp.SetDeadline(time.Now().Add(8 * time.Second))
							err = serveProxySession(conn, udp, name, port)
						}
						done <- err
					}()
					defer func() {
						if err := <-done; err != nil {
							t.Error(err)
						}
					}()
					run(t, exe, name)
				})
			}
		})
	}
}

func serveProxySession(conn *net.TCPConn, udp *net.UDPConn, name string, port uint16) error {
	check := func(want []byte) error {
		got := make([]byte, len(want))
		if _, err := io.ReadFull(conn, got); err != nil {
			return err
		}
		if !bytes.Equal(got, want) {
			return fmt.Errorf("control message %x, want %x", got, want)
		}
		return nil
	}
	if name == "bind" || name == "refused" || name == "cancel" {
		if err := check([]byte{5, 1, 0}); err != nil {
			return err
		}
		if _, err := conn.Write([]byte{5, 0}); err != nil {
			return err
		}
		if err := check([]byte{5, 2, 0, 1, 192, 0, 2, 7, 0, 20}); err != nil {
			return err
		}
		first := []byte{5, 0, 0, 1, 127, 0, 0, 1, 27, 89}
		if name == "cancel" {
			first[9]++
			_, err := conn.Write(first)
			return err
		}
		second := []byte{5, 0, 0, 1, 192, 0, 2, 7, 0, 20}
		if name == "refused" {
			second[1] = 5
			_, err := conn.Write(append(first, second...))
			return err
		}
		if _, err := conn.Write(append(append(first, second...), "file"...)); err != nil {
			return err
		}
		return check([]byte("ok"))
	}
	if err := check([]byte{5, 1, 2}); err != nil {
		return err
	}
	if _, err := conn.Write([]byte{5, 2}); err != nil {
		return err
	}
	if err := check([]byte{1, 1, 'u', 1, 'p'}); err != nil {
		return err
	}
	if _, err := conn.Write([]byte{1, 0}); err != nil {
		return err
	}
	if err := check([]byte{5, 3, 0, 1, 0, 0, 0, 0, 0, 0}); err != nil {
		return err
	}
	bound := []byte{5, 0, 0, 1, 127, 0, 0, 1}
	if name == "redirect" {
		bound[7] = 2
	}
	if name == "port" {
		port--
	}
	if _, err := conn.Write(binary.BigEndian.AppendUint16(bound, port)); err != nil {
		return err
	}
	if name != "relay" {
		// Keep the control stream open during the negative grant check.
		_, err := io.ReadFull(conn, make([]byte, 1))
		if err != io.EOF {
			return fmt.Errorf("expected a closed control connection, got %v", err)
		}
		return nil
	}
	buf := make([]byte, 256)
	n, source, err := udp.ReadFromUDP(buf)
	if err != nil {
		return err
	}
	want := append([]byte{0, 0, 0, 3, 11}, "example.com"...)
	want = append(want, 0, 53, 'p', 'i', 'n', 'g')
	if !bytes.Equal(buf[:n], want) {
		return fmt.Errorf("outgoing domain packet %x, want %x", buf[:n], want)
	}
	answer := append([]byte{0, 0, 1, 1, 192, 0, 2, 7, 0, 53}, "pong"...)
	if _, err := udp.WriteToUDP(answer, source); err != nil {
		return err
	}
	answer[2] = 0
	if _, err := udp.WriteToUDP(answer, source); err != nil {
		return err
	}
	n, next, err := udp.ReadFromUDP(buf)
	want = append([]byte{0, 0, 0, 4}, net.IPv6loopback...)
	want = binary.BigEndian.AppendUint16(want, 5353)
	if err != nil || next.String() != source.String() || !bytes.Equal(buf[:n], want) {
		return fmt.Errorf("IPv6 relay packet %x from %v, want %x from %v (%v)", buf[:n], next, want, source, err)
	}
	return conn.CloseWrite()
}
