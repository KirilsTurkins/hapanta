package app

import (
	"fmt"
	"io"
	"net"
	"testing"
	"time"
)

// Verify both directions at a real loopback socket. An exact integer larger
// than the machine word cannot enlarge the grant or fail during narrowing.
func TestTransportBounds(t *testing.T) {
	t.Run("receive", testTransportReceive)
	i := installed(t)
	input := i.write(t, `⎕ Read source ←
    next ← ⎕ source std.task.stream.Next ⟨⟩
    ("item" ⍙ next).exists : ⎕ Read source
    next

⎕ Exchange peer ←
    ⟨written: n⟩ ↞ ⎕ peer.sink std.io.Write b"abc"
    more ← ⎕ peer.sink std.io.Write b"de"
    extra ← ⎕ peer.sink std.io.Write b"f"
    ⟨readFailed: error⟩ ↞ ⎕ Read peer.source
    ⟨written: n, second: more, extra: extra, reason: error.reason⟩

⎕ Main env ⇐
    name ← env.argv[0]
    options ← ⟨run: Exchange, listen: true, secure: true⟩
    name ≡ "negative" : ⎕ env.network std.net.WithConnection options ∪ ⟨bytes: ¯1⟩
    name ≡ "callback" : ⎕ env.network std.net.WithConnection ⟨run: 1⟩
    ⟨denied: _⟩ ↞ ⎕ env.network std.net.WithListener options
    ⟨denied: _⟩ ↞ ⎕ env.network std.net.tls.WithClient options
    ⟨denied: _⟩ ↞ ⎕ env.network std.net.tls.WithServer options
    ⟨timeout: _⟩ ↞ ⎕ env.network std.net.WithConnection options ∪ ⟨ms: 0⟩
    Bound mode ←
        mode ≡ "application" : 3
        2 ⋆ 128
    spec ← options ∪ ⟨bytes: Bound name, ms: (2 ⋆ 128)⟩
    result ← ⎕ env.network std.net.WithConnection spec
    failed ← ⟨writeFailed: ⟨accepted: 0, reason: "limit"⟩⟩
    result.extra ≢ failed : 1
    result.reason ≢ "limit" : 2
    (name ≡ "application") ∧ result.second ≢ failed : 3
    (name ≡ "grant") ∧ result.second ≢ ⟨written: 2⟩ : 4
    0
`)
	socket, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer socket.Close()
	for k, mode := range bothModes {
		options := []string{"--grant", "argv", "--grant", "network=connect:" + socket.Addr().String() + ";bytes=5;ms=10000"}
		exe := i.build(t, input, fmt.Sprintf("transport%d", k), append(options, mode...)...)
		for _, tc := range []struct{ name, why string }{{"negative", "negative connection bound"}, {"callback", "expected a connection callback"}} {
			_, message := i.invoke(t, exe, "", 1, tc.name)
			requireText(t, message, tc.why)
		}
		for _, tc := range []struct{ name, want string }{{"application", "abc"}, {"grant", "abcde"}} {
			t.Run(fmt.Sprintf("%d/%s", k, tc.name), func(t *testing.T) {
				stop := time.Now().Add(20 * time.Second)
				if err := socket.SetDeadline(stop); err != nil {
					t.Fatal(err)
				}
				reply := make(chan error, 1)
				go func() { reply <- checkTransportPeer(socket, stop, tc.want) }()
				out, err := i.invoke(t, exe, "", 0, tc.name)
				if out != "" || err != "" {
					t.Fatalf("unexpected output %q, %q", out, err)
				}
				if err := <-reply; err != nil {
					t.Fatal(err)
				}
			})
		}
	}
}

// A peer that withholds the next byte must not strand the receiver
// past the deadline. The second connection checks a fresh lease and
// exercises successive pending reads with a delimiter split in four.
func testTransportReceive(t *testing.T) {
	env := installed(t)
	src := env.write(t, `⎕ Wait peer ←
    _ ← ⎕ peer.sink std.io.Write b"?"
    ⎕ peer.source std.task.stream.Next ⟨⟩
⎕ peer Packet reader ←
    ⟨bytes: data⟩ ↞ ⎕ reader std.io.ReadUntil ⟨bytes: b"\r\n\r\n", limit: 3⟩
    ⟨bytes: tail⟩ ↞ ⎕ reader std.io.ReadExactly 3
    ⟨end: _⟩ ↞ ⎕ reader std.io.ReadExactly 1
    ⎕ peer.sink std.io.Write data , tail
⎕ Exchange peer ←
    Receive reader ← peer Packet reader
    ⎕ peer.source std.io.WithReader ⟨run: Receive⟩
⎕ Main env ⇐
    first ← ⎕ env.network std.net.WithConnection ⟨run: Wait, ms: 175⟩
    ¬ ("timeout" ⍙ first).exists : 1
    second ← ⎕ env.network std.net.WithConnection ⟨run: Exchange⟩
    second ≢ ⟨written: 6⟩ : 2
    0
`)
	listener, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer listener.Close()
	for k, mode := range bothModes {
		app := env.build(t, src, fmt.Sprintf("receive%d", k), append(mode, "--grant", "network=connect:"+listener.Addr().String()+";bytes=8192;ms=10000")...)
		due := time.Now().Add(15 * time.Second)
		if err := listener.SetDeadline(due); err != nil {
			t.Fatal(err)
		}
		done := make(chan error, 1)
		go func() { done <- checkReceiveDeadline(listener, due) }()
		out, diagnostic := env.invoke(t, app, "", 0)
		if out != "" || diagnostic != "" {
			t.Fatalf("unexpected output %q, %q", out, diagnostic)
		}
		if err := <-done; err != nil {
			t.Fatal(err)
		}
	}
}

func checkReceiveDeadline(socket *net.TCPListener, deadline time.Time) error {
	for i, want := range []string{"?", "abcdef"} {
		c, err := socket.AcceptTCP()
		if err != nil {
			return err
		}
		defer c.Close()
		if err := c.SetDeadline(deadline); err != nil {
			return err
		}
		if i > 0 {
			for _, fragment := range []string{"abc\r", "\n", "\r", "\ndef"} {
				if _, err := io.WriteString(c, fragment); err != nil {
					return err
				}
				time.Sleep(8 * time.Millisecond)
			}
			if err := c.CloseWrite(); err != nil {
				return err
			}
		}
		got, err := io.ReadAll(io.LimitReader(c, 9))
		if err != nil {
			return err
		}
		if string(got) != want {
			return fmt.Errorf("reply %d got %q want %q", i, got, want)
		}
	}
	return nil
}

func checkTransportPeer(socket *net.TCPListener, deadline time.Time, want string) error {
	c, err := socket.AcceptTCP()
	if err != nil {
		return err
	}
	defer c.Close()
	if err = c.SetDeadline(deadline); err != nil {
		return err
	}
	// Send exactly one byte over the active bound. The peer reads that
	// byte to detect the limit. Extra unread bytes could reset the socket
	// during CloseWrite and hide whether the outgoing bytes were correct.
	if _, err = io.WriteString(c, want+"!"); err != nil {
		return err
	}
	if err = c.CloseWrite(); err != nil {
		return err
	}
	data, err := io.ReadAll(io.LimitReader(c, 7))
	if err != nil {
		return err
	}
	if string(data) != want {
		return fmt.Errorf("wire received %q, want %q", data, want)
	}
	return nil
}
