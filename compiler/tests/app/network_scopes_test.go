package app

import (
	"bufio"
	"bytes"
	"context"
	"fmt"
	"io"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Read a readiness value from the actual callback so no probe consumes
// a datagram or wins an accept race. Each child has its own hard stop.
func scopedProtocolServer(t *testing.T, exe, arg string) (int, func()) {
	t.Helper()
	ctx, cancel := context.WithTimeout(context.Background(), 20*time.Second)
	t.Cleanup(cancel)
	cmd := exec.CommandContext(ctx, exe, arg)
	var diagnostics bytes.Buffer
	cmd.Stderr = &diagnostics
	pipe, err := cmd.StdoutPipe()
	if err != nil {
		t.Fatal(err)
	}
	if err = cmd.Start(); err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() {
		if cmd.ProcessState == nil {
			cancel()
			cmd.Wait()
		}
	})
	lines := bufio.NewReader(pipe)
	first, err := lines.ReadString('\n')
	n, conv := strconv.Atoi(strings.TrimSpace(first))
	if err != nil || conv != nil || n < 1 || n > 65535 {
		cancel()
		cmd.Wait()
		t.Fatalf("listener readiness %q %v %v %s", first, err, conv, diagnostics.String())
	}
	return n, func() {
		body, err := io.ReadAll(lines)
		if exit := cmd.Wait(); exit != nil || err != nil || !bytes.Contains(body, []byte("ok")) || diagnostics.Len() != 0 {
			t.Fatalf("listener %s %v %v %s %s", arg, exit, err, body, diagnostics.String())
		}
	}
}

func TestScopedSockets(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "scoped-sockets.hap")
			build := func(name, grant string) string {
				return i.build(t, src, name, append([]string{"--grant", "argv", "--grant", "network=" + grant + ";ms=15000;bytes=64"}, mode...)...)
			}
			expect := func(exe, mode, reason string) {
				t.Helper()
				out, err := i.invoke(t, exe, "", 0, mode)
				if !strings.Contains(out, reason) || err != "" {
					t.Fatal(mode, out, err)
				}
			}
			udp := build("datagrams", "udp-listen:127.0.0.1:0")
			expect(udp, "tcp", "denied")
			expect(udp, "dial", "denied")
			expect(udp, "send", "denied")
			port, finish := scopedProtocolServer(t, udp, "udp")
			address := &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: port}
			sender := func() *net.UDPConn {
				s, err := net.DialUDP("udp4", nil, address)
				if err != nil {
					t.Fatal(err)
				}
				t.Cleanup(func() { s.Close() })
				s.SetDeadline(time.Now().Add(8 * time.Second))
				return s
			}
			a, b := sender(), sender()
			write := func(s *net.UDPConn, payload string) {
				t.Helper()
				if n, err := s.Write([]byte(payload)); err != nil || n != len(payload) {
					t.Fatal(n, err)
				}
			}
			check := func(s *net.UDPConn, want string) {
				t.Helper()
				var buf [32]byte
				n, err := s.Read(buf[:])
				if err != nil || string(buf[:n]) != want {
					t.Fatal(n, err, buf)
				}
			}
			write(a, "one")
			write(b, "two")
			write(a, "")
			check(b, "two")
			check(a, "one")
			write(b, "long")
			write(b, "!")
			finish()
			if logs := execute(t, true, udp, "escape"); !strings.Contains(logs, "outside its scope") {
				t.Fatalf("unrevoked UDP listener: %q", logs)
			}
			v6, e := net.ListenUDP("udp6", &net.UDPAddr{IP: net.IPv6loopback})
			if e != nil {
				t.Fatal(e)
			}
			defer v6.Close()
			query := build("query", "udp-listen:[::1]:0;send="+v6.LocalAddr().String())
			p6, end6 := scopedProtocolServer(t, query, "bound")
			v6.SetDeadline(time.Now().Add(8 * time.Second))
			buf := make([]byte, 32)
			size, from, e := v6.ReadFromUDP(buf)
			if e != nil || string(buf[:size]) != "query" || from.Port != p6 || !from.IP.Equal(net.IPv6loopback) {
				t.Fatalf("bound datagram %q %v %v", buf[:size], from, e)
			}
			if _, e = v6.WriteToUDP([]byte("answer"), from); e != nil {
				t.Fatal(e)
			}
			check(v6, "ok")
			end6()
			mixed := build("mixed", "udp-listen:127.0.0.1:0;send="+v6.LocalAddr().String())
			expect(mixed, "bound", "invalidAddress")
			// Explicit broadcast permission on a loopback destination exercises the
			// socket option without emitting a broadcast onto the host's network.
			sink, err := net.ListenUDP("udp4", &net.UDPAddr{IP: address.IP})
			if err != nil {
				t.Fatal(err)
			}
			defer sink.Close()
			broadcast := build("broadcast", "udp:"+sink.LocalAddr().String()+";broadcast=1")
			expect(broadcast, "udp", "denied")
			i.invoke(t, broadcast, "", 0, "send")
			sink.SetReadDeadline(time.Now().Add(4 * time.Second))
			check(sink, "hello")
			invalid := build("invalid", "udp-listen:0.0.0.0:0;group=127.0.0.1")
			expect(invalid, "group", "invalidAddress")
			// Use the same multicast-capable loopback interface in both directions.
			interfaces, err := net.Interfaces()
			if err != nil {
				t.Fatal(err)
			}
			var loop int
			for _, iface := range interfaces {
				if iface.Flags&net.FlagLoopback != 0 && iface.Flags&net.FlagUp != 0 {
					loop = iface.Index
					break
				}
			}
			if loop == 0 {
				t.Fatal("missing loopback adapter")
			}
			group := "239.255.42.113"
			join := func(port int) string {
				return fmt.Sprintf("udp-listen:0.0.0.0:%d;group=%s;interface=%d;share=1", port, group, loop)
			}
			// Reserve the port during compilation. Neither listener's grant
			// deadline should include a compiler invocation on a busy machine.
			slot, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4zero})
			if err != nil {
				t.Fatal(err)
			}
			t.Cleanup(func() { slot.Close() })
			port = slot.LocalAddr().(*net.UDPAddr).Port
			member := build("membership", join(port))
			publisher := build("publish", fmt.Sprintf("udp:%s:%d;interface=%d;hops=3", group, port, loop))
			if err = slot.Close(); err != nil {
				t.Fatal(err)
			}
			first, finish := scopedProtocolServer(t, member, "group")
			other, done := scopedProtocolServer(t, member, "group")
			if port != first || port != other {
				t.Fatal(port, first, other)
			}
			i.invoke(t, publisher, "", 0, "send")
			finish()
			done()
			member6 := build("membership6", fmt.Sprintf("udp-listen:[::]:0;group=ff02::114;interface=%d", loop))
			expect(member6, "group6", "ok")
			wrongHops := build("unicast", "udp:"+sink.LocalAddr().String()+";hops=4")
			expect(wrongHops, "send", "invalidAddress")
			dir, err := os.MkdirTemp("", "hnet-")
			if err != nil {
				t.Fatal(err)
			}
			defer os.Remove(dir)
			path := filepath.Join(dir, "local.sock")
			local := build("local", "unix-listen:"+path)
			client := build("client", "unix-connect:"+path)
			expect(local, "udp", "denied")
			expect(client, "tcp", "denied")
			expect(client, "unix", "denied")
			if err = os.WriteFile(path, []byte("occupied"), 0600); err != nil {
				t.Fatal(err)
			}
			expect(local, "unix", "bindFailed")
			if data, err := os.ReadFile(path); err != nil || string(data) != "occupied" {
				t.Fatal("socket replaced an existing file", err)
			}
			if err = os.Remove(path); err != nil {
				t.Fatal(err)
			}
			exchange := func(c net.Conn) {
				t.Helper()
				defer c.Close()
				c.SetDeadline(time.Now().Add(4 * time.Second))
				if _, err := io.WriteString(c, "hello"); err != nil {
					t.Fatal(err)
				}
				var buf [5]byte
				if _, err := io.ReadFull(c, buf[:]); err != nil || string(buf[:]) != "reply" {
					t.Fatal(err, buf)
				}
			}
			_, finish = scopedProtocolServer(t, local, "unix")
			c, err := net.DialTimeout("unix", path, 4*time.Second)
			if err != nil {
				t.Fatal(err)
			}
			exchange(c)
			finish()
			if _, err := os.Lstat(path); !os.IsNotExist(err) {
				t.Fatal("socket path remains", err)
			}
			ln, err := net.ListenUnix("unix", &net.UnixAddr{Name: path, Net: "unix"})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			cmd := exec.Command(client, "dial")
			var logs bytes.Buffer
			cmd.Stdout = &logs
			cmd.Stderr = &logs
			if err = cmd.Start(); err != nil {
				t.Fatal(err)
			}
			defer func() {
				if cmd.ProcessState == nil {
					cmd.Process.Kill()
					cmd.Wait()
				}
			}()
			ln.SetDeadline(time.Now().Add(6 * time.Second))
			c, err = ln.Accept()
			if err != nil {
				cmd.Wait()
				t.Fatal(err, logs.String())
			}
			exchange(c)
			if err = cmd.Wait(); err != nil {
				t.Fatal(err, logs.String())
			}
		})
	}
}
