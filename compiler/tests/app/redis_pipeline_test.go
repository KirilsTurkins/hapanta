package app

import (
	"fmt"
	"io"
	"net"
	"testing"
	"time"
)

// Verify both command ordering and binary-safe reply framing on a single socket.
func TestRedisPipeline(t *testing.T) {
	env := installed(t)
	for index, flags := range bothModes {
		listener, err := net.Listen("tcp", "127.0.0.1:0")
		if err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { listener.Close() })
		grant := "network=connect:" + listener.Addr().String() + ";ms=10000;bytes=4096"
		exe := env.build(t, "library/tests/fixtures/network/redis.hap", fmt.Sprintf("redis%d", index), append(flags, "--grant", grant)...)
		for _, status := range []int{0, 2, 3, 7, 8} {
			done := make(chan error, 1)
			go func() { done <- redisPeer(listener, status) }()
			command{dir: env.work, isolated: true, exit: status, silentExit: true}.execute(t, exe)
			if err := <-done; err != nil {
				t.Fatal(err)
			}
		}
		listener.Close()
	}
}

func redisPeer(listener net.Listener, status int) error {
	if err := listener.(*net.TCPListener).SetDeadline(time.Now().Add(15 * time.Second)); err != nil {
		return err
	}
	conn, err := listener.Accept()
	if err != nil {
		return err
	}
	defer conn.Close()
	if err = conn.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
		return err
	}
	expect := func(want string) error {
		got := make([]byte, len(want))
		if _, err := io.ReadFull(conn, got); err != nil {
			return err
		}
		if string(got) != want {
			return fmt.Errorf("unexpected Redis request %q", got)
		}
		return nil
	}
	if err = expect("*2\r\n$5\r\nHELLO\r\n$1\r\n3\r\n"); err != nil {
		return err
	}
	if _, err = io.WriteString(conn, "%1\r\n+proto\r\n:3\r\n"); err != nil {
		return err
	}
	if err = expect("*1\r\n$5\r\nMULTI\r\n*1\r\n$4\r\nPING\r\n*2\r\n$3\r\nGET\r\n$1\r\nx\r\n*1\r\n$4\r\nEXEC\r\n"); err != nil {
		return err
	}
	// Fragment both a line and a binary value. The peer may coalesce
	// adjacent writes. Each wire image has exactly one terminal result.
	parts := []string{"+OK\r\n+QUE", "UED\r\n>1\r\n+notice\r\n"}
	switch status {
	case 3:
		parts = append(parts, "+OK\r\n_\r\n")
	case 7:
		parts = append(parts, "+QUEUED\r\n_\r\n")
	case 8:
		parts = append(parts, "-ERR argument\r\n-EXECABORT queue error\r\n")
	default:
		parts = append(parts, "+QUEUED\r\n*2\r\n+PONG\r\n$3\r\nx")
		if status != 2 {
			parts = append(parts, "\x00y\r\n")
		}
	}
	for _, part := range parts {
		if _, err = io.WriteString(conn, part); err != nil {
			return err
		}
	}
	return nil
}
