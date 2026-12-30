package app

import (
	"bufio"
	"fmt"
	"io"
	"net"
	"net/textproto"
	"slices"
	"strconv"
	"strings"
	"testing"
	"time"
)

// Read HTTP/1.1 at the wire so both original chunk boundaries and
// duplicate headers are tested. The peer never leaves loopback.
func exchangeWithClient(c net.Conn, want string) error {
	defer c.Close()
	if err := c.SetDeadline(time.Now().Add(20 * time.Second)); err != nil {
		return err
	}
	reader := bufio.NewReader(c)
	raw := textproto.NewReader(reader)
	line, err := raw.ReadLine()
	if err != nil {
		return err
	}
	if line != want+" HTTP/1.1" {
		return fmt.Errorf("received %q, want %q", line, want)
	}
	fields, err := raw.ReadMIMEHeader()
	if err != nil {
		return err
	}
	read := func(expect string) error {
		b := make([]byte, len(expect))
		if _, err := io.ReadFull(reader, b); err != nil {
			return err
		}
		if string(b) != expect {
			return fmt.Errorf("wire data %q, want %q", b, expect)
		}
		return nil
	}
	switch want {
	case "GET /redirect":
		_, err = io.WriteString(c, "HTTP/1.1 307 Temporary Redirect\r\nLocation: /never\r\nContent-Length: 4\r\nConnection: close\r\n\r\nstay")
		return err
	case "POST /disconnect":
		// Leave the client uncertain after the request was transferred.
		return read("edit")
	case "POST /upload":
		if !slices.Equal(fields.Values("X-Label"), []string{"A", "B"}) || !strings.EqualFold(fields.Get("Transfer-Encoding"), "chunked") {
			return fmt.Errorf("unexpected upload fields %v", fields)
		}
		for _, chunk := range []string{"first-", "last", ""} {
			size, err := raw.ReadLine()
			if err != nil {
				return err
			}
			n, err := strconv.ParseUint(size, 16, 64)
			if err != nil || n != uint64(len(chunk)) {
				return fmt.Errorf("chunk size %q, want %d", size, len(chunk))
			}
			if err := read(chunk + "\r\n"); err != nil {
				return err
			}
		}
		_, err = io.WriteString(c, "HTTP/1.1 409 Conflict\r\nTransfer-Encoding: chunked\r\nTrailer: x-progress\r\nx-label: first\r\nX-Label: second\r\nConnection: close\r\n\r\n4\r\nHapa\r\n3\r\nnta\r\n0\r\nx-progress: done\r\n\r\n")
		return err
	}
	return fmt.Errorf("unexpected operation %s", want)
}

func TestStandardClient(t *testing.T) {
	peer, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer peer.Close()
	if err := peer.SetDeadline(time.Now().Add(90 * time.Second)); err != nil {
		t.Fatal(err)
	}
	finished := make(chan error, 1)
	go func() {
		for _, request := range []string{"GET /redirect", "POST /upload", "POST /disconnect"} {
			c, err := peer.Accept()
			if err == nil {
				err = exchangeWithClient(c, request)
			}
			if err != nil {
				finished <- err
				peer.Close()
				return
			}
		}
		finished <- nil
	}()
	origin := "http://" + peer.Addr().String()
	defer func() {
		peer.Close()
		if err := <-finished; err != nil {
			t.Errorf("client peer: %v", err)
		}
	}()
	application(t, "fixtures/web/client", "client="+origin, "exchange="+origin)
	// Any redirect follow or replay after a disconnect is an extra request.
	if err := peer.SetDeadline(time.Now().Add(150 * time.Millisecond)); err != nil {
		t.Fatal(err)
	}
	if c, err := peer.Accept(); err == nil {
		c.Close()
		t.Fatal("unexpected extra request")
	}
}
