package app

import (
	"bytes"
	"crypto/ecdsa"
	"crypto/elliptic"
	"crypto/rand"
	"crypto/tls"
	"crypto/x509"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"math/big"
	"net"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// Make an isolated, short-lived chain. Only the test's explicit grants
// trust it. The private key never leaves this process.
func protocolTLS(t *testing.T, dir string) (*tls.Config, string) {
	t.Helper()
	rootKey, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	leafKey, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	root := &x509.Certificate{SerialNumber: big.NewInt(1), IsCA: true, BasicConstraintsValid: true, KeyUsage: x509.KeyUsageCertSign, NotBefore: time.Now().Add(-time.Hour), NotAfter: time.Now().Add(time.Hour)}
	root.Subject.CommonName = "Hapanta protocol test root"
	der, err := x509.CreateCertificate(rand.Reader, root, root, &rootKey.PublicKey, rootKey)
	if err != nil {
		t.Fatal(err)
	}
	path := filepath.Join(dir, "root.der")
	if err := os.WriteFile(path, der, 0600); err != nil {
		t.Fatal(err)
	}
	leaf := &x509.Certificate{SerialNumber: big.NewInt(2), DNSNames: []string{"localhost"}, IPAddresses: []net.IP{net.IPv4(127, 0, 0, 1)}, KeyUsage: x509.KeyUsageDigitalSignature, ExtKeyUsage: []x509.ExtKeyUsage{x509.ExtKeyUsageServerAuth}, NotBefore: root.NotBefore, NotAfter: root.NotAfter}
	leaf.Subject.CommonName = "localhost"
	cert, err := x509.CreateCertificate(rand.Reader, leaf, root, &leafKey.PublicKey, rootKey)
	if err != nil {
		t.Fatal(err)
	}
	return &tls.Config{Certificates: []tls.Certificate{{Certificate: [][]byte{cert, der}, PrivateKey: leafKey}}, MinVersion: tls.VersionTLS12}, path
}

func TestProtocolClients(t *testing.T) {
	i := installed(t)
	src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "packets.hap")
	question, _ := hex.DecodeString("123401000001000000000000076578616d706c6503636f6d0000010001")
	answer, _ := hex.DecodeString("123481800001000100000000076578616d706c6503636f6d0000010001c00c000100010000003c0004c0000201")
	config, trust := protocolTLS(t, i.work)
	endpoint := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		body, err := io.ReadAll(r.Body)
		if err != nil || r.Method != "POST" || r.URL.Path != "/dns-query" || r.Header.Get("Content-Type") != "application/dns-message" || r.Header.Get("Accept") != "application/dns-message" || !bytes.Equal(body, question) {
			t.Errorf("wrong DoH request %s %s %x %v", r.Method, r.URL, body, err)
			w.WriteHeader(400)
			return
		}
		w.Header().Set("Content-Type", "application/dns-message")
		_, _ = w.Write(answer)
	}))
	endpoint.TLS = config.Clone()
	endpoint.StartTLS()
	defer endpoint.Close()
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
	addr := listener.Addr().String()
	build := func(name, network, origin string) string {
		return i.build(t, src, name, "--grant", "argv", "--grant", "network="+network+";ms=5000", "--grant", "secure=connect:"+addr+";trust="+trust+";ms=5000", "--grant", "exchange="+origin)
	}
	run := func(t *testing.T, exe, mode, want string) {
		t.Helper()
		out, stderr := i.invoke(t, exe, "", 0, mode)
		if strings.TrimSpace(out) != want || stderr != "" {
			t.Fatalf("%s got %q %q, want %q", mode, out, stderr, want)
		}
	}
	client := build("streams", "connect:"+addr, endpoint.URL+";trust="+trust)
	check := func(conn net.Conn, expected []byte) error {
		data := make([]byte, len(expected))
		if _, err := io.ReadFull(conn, data); err != nil {
			return err
		}
		if !bytes.Equal(data, expected) {
			return fmt.Errorf("got %x want %x", data, expected)
		}
		return nil
	}
	serve := func(mode string) error {
		conn, err := listener.Accept()
		if err != nil {
			return err
		}
		defer conn.Close()
		if err := conn.SetDeadline(time.Now().Add(8 * time.Second)); err != nil {
			return err
		}
		if mode == "httpProxy" || mode == "refused" {
			request := "CONNECT example.com:443 HTTP/1.1\r\nHost: example.com:443\r\nProxy-Authorization: Basic dTpw\r\n\r\n"
			if err := check(conn, []byte(request)); err != nil {
				return err
			}
			if mode == "refused" {
				_, err = io.WriteString(conn, "HTTP/1.1 407 Proxy Authentication Required\r\n\r\n")
				return err
			}
			if _, err := io.WriteString(conn, "HTTP/1.1 100 Continue\r\n\r\nHTTP/1.1 200 OK\r\n\r"); err != nil {
				return err
			}
			if _, err := io.WriteString(conn, "\npong"); err != nil {
				return err
			}
			return check(conn, []byte("ping"))
		}
		if mode == "proxy" || mode == "login" || mode == "downgrade" {
			method := byte(0)
			if mode != "proxy" {
				method = 2
			}
			if err := check(conn, []byte{5, 1, method}); err != nil {
				return err
			}
			if mode == "downgrade" {
				_, err = conn.Write([]byte{5, 0})
				return err
			}
			if _, err := conn.Write([]byte{5, method}); err != nil {
				return err
			}
			if method == 2 {
				if err := check(conn, []byte{1, 1, 'u', 1, 'p'}); err != nil {
					return err
				}
				if _, err := conn.Write([]byte{1, 0}); err != nil {
					return err
				}
			}
			request, _ := hex.DecodeString("050100030b6578616d706c652e636f6d01bb")
			if err := check(conn, request); err != nil {
				return err
			}
			// Coalesce the first application bytes with the proxy reply.
			if _, err := conn.Write(append([]byte{5, 0, 0, 1, 127, 0, 0, 1, 0, 80}, []byte("pong")...)); err != nil {
				return err
			}
			return check(conn, []byte("ping"))
		}
		if mode == "tls" {
			conn = tls.Server(conn, config)
			defer conn.Close()
		}
		if err := check(conn, append(binary.BigEndian.AppendUint16(nil, uint16(len(question))), question...)); err != nil {
			return err
		}
		frame := append(binary.BigEndian.AppendUint16(nil, uint16(len(answer))), answer...)
		if _, err := conn.Write(frame[:1]); err != nil {
			return err
		}
		_, err = conn.Write(frame[1:])
		return err
	}
	for _, mode := range []string{"tcp", "tls", "proxy", "httpProxy", "refused", "login", "downgrade"} {
		t.Run(mode, func(t *testing.T) {
			if err := listener.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
				t.Fatal(err)
			}
			done := make(chan error, 1)
			go func() { done <- serve(mode) }()
			want := "192.0.2.1"
			switch mode {
			case "proxy", "httpProxy", "login":
				want = "706f6e67"
			case "refused":
				want = "407"
			case "downgrade":
				want = "methodRejected"
			}
			run(t, client, mode, want)
			if err := <-done; err != nil {
				t.Fatal(err)
			}
		})
	}
	t.Run("https", func(t *testing.T) { run(t, client, "https", "192.0.2.1") })
	for _, mode := range []string{"udp", "send", "mdns", "quic", "listen", "ping"} {
		run(t, client, mode, "denied")
	}
	for _, literal := range []string{"127.0.0.1", "[::1]"} {
		t.Run("echo"+literal, func(t *testing.T) {
			exe := build(fmt.Sprintf("echo%d", len(literal)), "echo:"+literal, endpoint.URL)
			run(t, exe, "ping", strings.Trim(literal, "[]"))
			run(t, exe, "tcp", "denied")
		})
	}
	packet := build("packets", "udp:"+udp.LocalAddr().String(), "http://127.0.0.1:80")
	for _, mode := range []string{"https", "tcp", "mdns", "quic"} {
		run(t, packet, mode, "denied")
	}
	for _, tc := range []struct {
		mode, want     string
		request, reply []byte
	}{
		{"udp", "192.0.2.1", question, answer},
		{"udp", "invalid", question, append([]byte{0, 0}, answer[2:]...)},
		{"empty", "", []byte{}, []byte{}},
		{"send", "5", []byte("hello"), nil},
	} {
		t.Run(tc.mode, func(t *testing.T) {
			if err := udp.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
				t.Fatal(err)
			}
			done := make(chan error, 1)
			go func() {
				data := make([]byte, 1024)
				n, sender, err := udp.ReadFromUDP(data)
				if err == nil && !bytes.Equal(data[:n], tc.request) {
					err = fmt.Errorf("UDP got %x want %x", data[:n], tc.request)
				}
				if err == nil && tc.reply != nil {
					_, err = udp.WriteToUDP(tc.reply, sender)
				}
				done <- err
			}()
			run(t, packet, tc.mode, tc.want)
			if err := <-done; err != nil {
				t.Fatal(err)
			}
		})
	}
}
