package app

import (
	"bytes"
	"crypto/tls"
	"encoding/hex"
	"io"
	"net"
	"os/exec"
	"path/filepath"
	"testing"
	"time"
)

// A fixed peer checks LDAP encoding independently of the Hapanta decoder.
func TestLDAPOverTLS(t *testing.T) {
	i := installed(t)
	config, root := protocolTLS(t, i.work)
	ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	src := filepath.Join(i.root, "library", "tests", "fixtures", "directory", "client.hap")
	for _, mode := range []struct {
		name  string
		flags []string
	}{{"optimized", bothModes[0]}, {"reference", bothModes[1]}} {
		flags := append([]string{"--grant", "secure=connect:" + ln.Addr().String() + ";trust=" + root + ";ms=7000"}, mode.flags...)
		exe := i.build(t, src, "ldap-"+mode.name, flags...)
		for _, tc := range []struct {
			name       string
			exit, stop int
			response   string
		}{
			{"success", 0, 1, ""},
			{"rejected", 5, 0, "300c02010161070a013104000400"},
			// Complete the first search entry. Send only the header of
			// the next response. The client must close without a body.
			{"budget", 6, 1, "30090201026404040030003083fffff1"},
			{"mismatched-id", 7, 1, "300c02010365070a010004000400"},
			{"indefinite", 7, 1, "3080"},
		} {
			t.Run(mode.name+"/"+tc.name, func(t *testing.T) {
				if err := ln.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
					t.Fatal(err)
				}
				cmd := exec.Command(exe)
				var log bytes.Buffer
				cmd.Stderr = &log
				if err := cmd.Start(); err != nil {
					t.Fatal(err)
				}
				defer func() {
					err := cmd.Wait()
					if cmd.ProcessState != nil && cmd.ProcessState.ExitCode() == tc.exit {
						return
					}
					if err != nil || tc.exit != 0 {
						t.Errorf("LDAP client: %v %s", err, &log)
					}
				}()
				c, err := ln.Accept()
				if err != nil {
					t.Fatal(err)
				}
				defer c.Close()
				if err := c.SetDeadline(time.Now().Add(8 * time.Second)); err != nil {
					t.Fatal(err)
				}
				peer := tls.Server(c, config)
				for index, pair := range [][2]string{
					{"3014020101600f0201030404636e3d41800474657374", "300c02010161070a010004000400"},
					{"3025020102632004000a01000a0100020100020100010100870b6f626a656374436c6173733000", "3009020102640404003000300c02010265070a010004000400"},
				} {
					want, err := hex.DecodeString(pair[0])
					if err != nil {
						t.Fatal(err)
					}
					got := make([]byte, len(want))
					if _, err := io.ReadFull(peer, got); err != nil || !bytes.Equal(got, want) {
						t.Fatalf("request %x, want %x, error %v", got, want, err)
					}
					if index == tc.stop && tc.response != "" {
						pair[1] = tc.response
					}
					reply, err := hex.DecodeString(pair[1])
					if err != nil {
						t.Fatal(err)
					}
					for _, part := range [][]byte{reply[:1], reply[1:]} {
						if _, err := peer.Write(part); err != nil {
							t.Fatal(err)
						}
					}
					if index == tc.stop && tc.exit != 0 {
						var next [1]byte
						if n, err := peer.Read(next[:]); n != 0 || (err != io.EOF && err != io.ErrUnexpectedEOF) {
							t.Fatalf("expected close after final reply, read %d bytes: %v", n, err)
						}
						break
					}
				}
			})
		}
	}
}
