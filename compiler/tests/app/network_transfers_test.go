package app

import (
	"bufio"
	"bytes"
	"crypto/tls"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// All data peers are real loopback sockets. A fixed grant allows just
// the advertised port. Neither the control nor the data socket escapes.
func TestFileTransfers(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			loop := net.IPv4(127, 0, 0, 1)
			tcp := func() *net.TCPListener {
				l, e := net.ListenTCP("tcp4", &net.TCPAddr{IP: loop})
				if e != nil {
					t.Fatal(e)
				}
				t.Cleanup(func() { l.Close() })
				return l
			}
			udp := func() *net.UDPConn {
				s, e := net.ListenUDP("udp4", &net.UDPAddr{IP: loop})
				if e != nil {
					t.Fatal(e)
				}
				t.Cleanup(func() { s.Close() })
				return s
			}
			control, data := tcp(), tcp()
			port := data.Addr().(*net.TCPAddr).Port
			wellKnown, allocated := udp(), udp()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "transfers.hap")
			grant := fmt.Sprintf("connect:%s;passive=%d;ms=9000", control.Addr(), port)
			build := func(name, network, extra string) string {
				return i.build(t, src, name, append([]string{"--grant", "argv", "--grant", "network=" + network, "--grant", "secure=" + grant + ";trust=" + root + extra}, mode...)...)
			}
			ftp := build("ftp", grant, "")
			tftp := build("tftp", "tftp:"+wellKnown.LocalAddr().String()+";ms=7000", ";upgrade=1")
			run := func(exe, mode string, serve func() error) {
				t.Helper()
				done := make(chan error, 1)
				go func() { done <- serve() }()
				defer func() {
					if err := <-done; err != nil {
						t.Error(mode, err)
					}
				}()
				stdout, stderr := i.invoke(t, exe, "", 0, mode)
				if stdout != "" || stderr != "" {
					t.Fatal(mode, stdout, stderr)
				}
			}
			for _, name := range []string{"plain", "store", "denied", "implicit", "explicit", "session", "sessionTls", "aborted"} {
				exe := ftp
				if name == "explicit" || name == "sessionTls" {
					exe = tftp
				}
				run(exe, name, func() error {
					deadline := time.Now().Add(12 * time.Second)
					control.SetDeadline(deadline)
					raw, e := control.Accept()
					if e != nil {
						return e
					}
					raw.SetDeadline(deadline)
					defer raw.Close()
					var c net.Conn = raw
					secure := name == "implicit" || name == "explicit" || name == "sessionTls"
					if name == "implicit" {
						c = tls.Server(c, config.Clone())
					}
					reader := bufio.NewReader(c)
					send := func(line string) error { _, e := io.WriteString(c, line+"\r\n"); return e }
					expect := func(cmd string) error {
						line, e := reader.ReadString('\n')
						if e != nil || line != cmd+"\r\n" {
							return fmt.Errorf("control read %q expected %q (%v)", line, cmd, e)
						}
						return nil
					}
					if e = send("220-test server\r\n220 ready"); e != nil {
						return e
					}
					if name == "explicit" || name == "sessionTls" {
						if e = expect("AUTH TLS"); e != nil {
							return e
						}
						if e = send("234 Ready"); e != nil {
							return e
						}
						c = tls.Server(c, config.Clone())
						reader = bufio.NewReader(c)
					}
					if secure {
						defer c.Close()
						for _, cmd := range []string{"PBSZ 0", "PROT P"} {
							if e = expect(cmd); e != nil {
								return e
							}
							if e = send("200 protected"); e != nil {
								return e
							}
						}
					}
					for _, step := range [][2]string{{"USER anonymous", "331 password"}, {"PASS anonymous@", "230 ok"}, {"TYPE I", "200 ok"}} {
						if e = expect(step[0]); e != nil {
							return e
						}
						if e = send(step[1]); e != nil {
							return e
						}
					}
					session := name == "session" || name == "sessionTls"
					steps := func(commands ...[2]string) error {
						for _, step := range commands {
							if err := expect(step[0]); err != nil {
								return err
							}
							if err := send(step[1]); err != nil {
								return err
							}
						}
						return nil
					}
					copyFile := func(cmd, payload string, write, resume bool) error {
						if e = expect("EPSV"); e != nil {
							return e
						}
						advertised := port
						if name == "denied" {
							advertised = control.Addr().(*net.TCPAddr).Port
						}
						if e = send(fmt.Sprintf("229 Entering Extended Passive Mode (|||%d|)", advertised)); e != nil {
							return e
						}
						if name == "denied" {
							return nil
						}
						data.SetDeadline(deadline)
						link, e := data.Accept()
						if e != nil {
							return e
						}
						link.SetDeadline(deadline)
						defer link.Close()
						if resume {
							if e = expect("REST 3"); e != nil {
								return e
							}
							if e = send("350 start"); e != nil {
								return e
							}
						}
						if e = expect(cmd); e != nil {
							return e
						}
						if e = send("150 Ready"); e != nil {
							return e
						}
						if secure {
							link = tls.Server(link, config.Clone())
						}
						if write {
							body, err := io.ReadAll(link)
							if err != nil || string(body) != payload {
								return fmt.Errorf("store data %q %v", body, err)
							}
						} else if _, e = io.WriteString(link, payload); e != nil {
							return e
						}
						link.Close()
						if name == "aborted" {
							return send("426 interrupted\r\n226 aborted")
						}
						return send("226 Complete")
					}
					switch {
					case session:
						if e = steps(
							[2]string{"FEAT", "211-extensions\r\n REST STREAM\r\n MLST Type*;Size*;\r\n211 End"},
							[2]string{"DELE missing", "550 missing"},
							[2]string{"CWD files", "250 changed"},
							[2]string{"SIZE one file", "213 10"},
							[2]string{"MLST one file", "250-Listing\r\n Type=file;Size=10; one file\r\n250 End"},
						); e != nil {
							return e
						}
						if e = copyFile("RETR one file", "defghij", false, true); e != nil {
							return e
						}
						if e = copyFile("STOR tmp", "defghij", true, false); e != nil {
							return e
						}
						if e = steps([2]string{"RNFR tmp", "350 go"}, [2]string{"RNTO new", "250 renamed"}); e != nil {
							return e
						}
					case name == "store":
						if e = copyFile("STOR file", "abcdefgh", true, false); e != nil {
							return e
						}
					default:
						if e = copyFile("RETR one file", "abcdefghij", false, false); e != nil {
							return e
						}
						if name == "denied" {
							return nil
						}
						if name == "aborted" {
							if b, err := reader.ReadByte(); err != io.EOF {
								return fmt.Errorf("FTP reused after abort, got %x %v", b, err)
							}
							return nil
						}
					}
					if e = expect("QUIT"); e != nil {
						return e
					}
					return send("221 Bye")
				})
			}
			for _, name := range []string{"download", "upload", "error", "fallback", "retry", "stale"} {
				run(tftp, name, func() error {
					deadline := time.Now().Add(7 * time.Second)
					wellKnown.SetDeadline(deadline)
					allocated.SetDeadline(deadline)
					var buf [1024]byte
					n, client, e := wellKnown.ReadFromUDP(buf[:])
					if e != nil {
						return e
					}
					op := byte(1)
					if name == "upload" || name == "stale" {
						op = 2
					}
					want := append([]byte{0, op}, []byte("file\x00octet\x00blksize\x0016\x00windowsize\x002\x00")...)
					if !bytes.Equal(buf[:n], want) {
						return fmt.Errorf("request %x expected %x", buf[:n], want)
					}
					send := func(value string) error { _, e := allocated.WriteToUDP([]byte(value), client); return e }
					check := func(expected string) error {
						n, from, e := allocated.ReadFromUDP(buf[:])
						if e != nil || from.String() != client.String() || string(buf[:n]) != expected {
							return fmt.Errorf("TFTP packet %x want %x (%v)", buf[:n], expected, e)
						}
						return nil
					}
					if name == "error" {
						return send("\x00\x05\x00\x01missing\x00")
					}
					if name == "retry" {
						n, from, err := wellKnown.ReadFromUDP(buf[:])
						if err != nil || from.String() != client.String() || !bytes.Equal(buf[:n], want) {
							return fmt.Errorf("lost request retransmission %x from %v (%v)", buf[:n], from, err)
						}
					}
					if name == "fallback" || name == "retry" {
						if e = send("\x00\x03\x00\x01abcdefghij"); e != nil {
							return e
						}
						return check("\x00\x04\x00\x01")
					}
					if name == "stale" {
						// No OACK selects stop-and-wait. A duplicate ACK 0 must
						// not trigger another DATA 1 before the retransmit timer.
						if e = send("\x00\x04\x00\x00"); e != nil {
							return e
						}
						if e = check("\x00\x03\x00\x01abcdefgh"); e != nil {
							return e
						}
						if e = send("\x00\x04\x00\x00"); e != nil {
							return e
						}
						allocated.SetReadDeadline(time.Now().Add(80 * time.Millisecond))
						n, _, err := allocated.ReadFromUDP(buf[:])
						if netErr, ok := err.(net.Error); !ok || !netErr.Timeout() {
							return fmt.Errorf("duplicate ACK caused immediate retransmission %x (%v)", buf[:n], err)
						}
						return send("\x00\x04\x00\x01")
					}
					if e = send("\x00\x06blksize\x008\x00windowsize\x002\x00"); e != nil {
						return e
					}
					if name == "upload" {
						if e = check("\x00\x03\x00\x01abcdefgh"); e != nil {
							return e
						}
						if e = check("\x00\x03\x00\x02"); e != nil {
							return e
						}
						return send("\x00\x04\x00\x02")
					}
					if e = check("\x00\x04\x00\x00"); e != nil {
						return e
					}
					if e = send("\x00\x03\x00\x01abcdefgh"); e != nil {
						return e
					}
					if e = send("\x00\x03\x00\x02ij"); e != nil {
						return e
					}
					return check("\x00\x04\x00\x02")
				})
			}
		})
	}
}

// RFC 2428 permits every printable, non-space ASCII delimiter, even
// parentheses and digits that also appear in a port number.
func TestTransferForms(t *testing.T) {
	const code = `Evaluate line ←
    Read _ ←
        result ← std.net.ftp.Passive ⟨code: 229, lines: [line]⟩
        field ← "port" ⍙ result
        ¬ field.exists : "invalid"
        std.text.Show field.value
    (1 ↑ ⊤ line) ≡ b"2" : Read 0
    data ← (std.bytes.Unhex text ⊥ 1 ↓ ⊤ line).bytes
    wire ← std.net.tftp.Netascii data
    ⟨bytes: data⟩ ≢ std.net.tftp.Local wire : "netascii"
    std.bytes.Hex wire
`
	var rows, want []string
	for d := 33; d <= 126; d++ {
		for _, n := range []int{1, 123, 65535} {
			rows = append(rows, fmt.Sprintf("229 Extended Passive Mode (%s%d%c).", strings.Repeat(string(rune(d)), 3), n, d))
			want = append(want, fmt.Sprint(n))
		}
	}
	for _, value := range []string{"(   1 )", "(|||65536|)", "(|||0|)", "(|||1||)", "(|||1)", "(||1|)", "(|||x|)", "(|||1!)", "(|||1|"} {
		rows = append(rows, "229 "+value)
		want = append(want, "invalid")
	}
	for _, n := range []int{0, 1, 13, 256, 257, 511, 512, 1023, 4096, 16385} {
		data := make([]byte, n)
		var wire []byte
		for j := range data {
			v := byte(j*29 + 13)
			data[j] = v
			switch v {
			case 13:
				wire = append(wire, 13, 0)
			case 10:
				wire = append(wire, 13, 10)
			default:
				wire = append(wire, v)
			}
		}
		rows = append(rows, "x"+hex.EncodeToString(data))
		want = append(want, hex.EncodeToString(wire))
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d passive mode and netascii inputs", len(rows))
}
