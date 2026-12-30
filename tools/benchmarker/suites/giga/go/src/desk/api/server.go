package api

import (
	"errors"
	"fmt"
	"io"
	"net"
	"net/http"
	"sync/atomic"

	"hapanta.local/checks/tools/benchmarker/suites/giga/go/src/desk/controller"
)

// Serve two persistent clients on one listener. The SQL pipe owns stdin and stdout.
func Serve(ready io.Writer, c controller.TicketController, watchLimit int) error {
	listener, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		return err
	}
	defer listener.Close()
	var closed atomic.Int32
	server := http.Server{
		Handler:        c.Routes(),
		ConnContext:    controller.WatchContext(c.Sessions.Tokens, watchLimit),
		MaxHeaderBytes: 8192,
		ConnState: func(_ net.Conn, state http.ConnState) {
			if state == http.StateClosed && closed.Add(1) == 2 {
				listener.Close()
			}
		},
	}
	fmt.Fprintln(ready, "READY", listener.Addr().(*net.TCPAddr).Port)
	err = server.Serve(listener)
	if errors.Is(err, net.ErrClosed) {
		return nil
	}
	return err
}
