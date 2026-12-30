package app

import (
	"bytes"
	"crypto/rand"
	"crypto/rsa"
	"crypto/tls"
	"crypto/x509"
	"encoding/binary"
	"fmt"
	"io"
	"math/big"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"testing"
	"time"
)

func TestTelemetry(t *testing.T) {
	i := installed(t)
	for _, mode := range bothModes {
		i.test(t, filepath.Join(i.root, "library", "tests", "fixtures", "network", "telemetry.hap"), 6, mode...)
	}
	t.Run("collector-wire", testIPFIXCollector)
	t.Run("syslog", testSyslogTransport)
	t.Run("listener", testSyslogCollector)
}

func syslogCertificate(t *testing.T, dir string) (tls.Certificate, string) {
	t.Helper()
	now := time.Now()
	root := &x509.Certificate{SerialNumber: big.NewInt(1), IsCA: true, BasicConstraintsValid: true, KeyUsage: x509.KeyUsageCertSign, NotBefore: now.Add(-time.Hour), NotAfter: now.Add(time.Hour)}
	root.Subject.CommonName = "Syslog test authority"
	key, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		t.Fatal(err)
	}
	der, err := x509.CreateCertificate(rand.Reader, root, root, &key.PublicKey, key)
	if err != nil {
		t.Fatal(err)
	}
	trust := filepath.Join(dir, "syslog.der")
	if err := os.WriteFile(trust, der, 0600); err != nil {
		t.Fatal(err)
	}
	leaf := &x509.Certificate{SerialNumber: big.NewInt(2), IPAddresses: []net.IP{net.IPv4(127, 0, 0, 1)}, KeyUsage: x509.KeyUsageDigitalSignature, ExtKeyUsage: []x509.ExtKeyUsage{x509.ExtKeyUsageServerAuth}, NotBefore: root.NotBefore, NotAfter: root.NotAfter}
	leaf.Subject.CommonName = "localhost"
	signing, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		t.Fatal(err)
	}
	cert, err := x509.CreateCertificate(rand.Reader, leaf, root, &signing.PublicKey, key)
	if err != nil {
		t.Fatal(err)
	}
	return tls.Certificate{Certificate: [][]byte{cert, der}, PrivateKey: signing}, trust
}

func testSyslogTransport(t *testing.T) {
	i := installed(t)
	cert, trust := syslogCertificate(t, i.work)
	tcp, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer tcp.Close()
	udp, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer udp.Close()
	exe := i.build(t, "library/tests/fixtures/network/syslog-transport.hap", "syslog", "--grant", "secure=connect:"+tcp.Addr().String()+";trust="+trust+";profile=syslog;ms=8000", "--grant", "network=udp:"+udp.LocalAddr().String()+";ms=8000")
	const event = "<34>1 - host app - - - one\nline"
	frame := fmt.Sprintf("%d %s", len(event), event)
	const second = "<13>1 - host app - - - two"
	for _, test := range []struct {
		version, suite uint16
		reject         bool
	}{
		{tls.VersionTLS13, tls.TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, false},
		{tls.VersionTLS12, tls.TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256, false},
		{tls.VersionTLS12, tls.TLS_ECDHE_RSA_WITH_AES_128_CBC_SHA, true},
	} {
		version := test.version
		config := &tls.Config{Certificates: []tls.Certificate{cert}, MinVersion: tls.VersionTLS12, MaxVersion: version, CipherSuites: []uint16{test.suite}}
		cmd := exec.Command(exe)
		var log bytes.Buffer
		cmd.Stderr = &log
		if err := cmd.Start(); err != nil {
			t.Fatal(err)
		}
		deadline := time.Now().Add(10 * time.Second)
		udp.SetReadDeadline(deadline)
		buf := make([]byte, 2048)
		n, _, err := udp.ReadFromUDP(buf)
		if err != nil || string(buf[:n]) != event {
			cmd.Wait()
			t.Fatalf("Syslog UDP framing: %v %s", err, log.String())
		}
		n, _, err = udp.ReadFromUDP(buf)
		if err != nil || string(buf[:n]) != `<132>1 - host app - retry [event@32473 reason="a\]b"]` {
			cmd.Wait()
			t.Fatalf("structured event: %q, %v %s", buf[:n], err, log.String())
		}
		tcp.SetDeadline(deadline)
		conn, err := tcp.Accept()
		if err != nil {
			cmd.Wait()
			t.Fatal(err, log.String())
		}
		conn.SetDeadline(deadline)
		peer := tls.Server(conn, config)
		got := make([]byte, len(frame))
		read, err := io.ReadFull(peer, got)
		if err == nil {
			_, err = peer.Write([]byte(frame[:1]))
			if err == nil {
				_, err = fmt.Fprintf(peer, "%s%d %s", frame[1:], len(second), second)
			}
		}
		state := peer.ConnectionState()
		peer.Close()
		processErr := cmd.Wait()
		if test.reject {
			if read != 0 || err == nil || cmd.ProcessState.ExitCode() != 3 {
				t.Fatalf("unapproved Syslog suite received %d bytes, client %v %s", read, processErr, log.String())
			}
			continue
		}
		if err != nil || processErr != nil || string(got) != frame || state.Version != version || (version == tls.VersionTLS12 && state.CipherSuite != tls.TLS_ECDHE_RSA_WITH_AES_128_GCM_SHA256) {
			t.Fatalf("Syslog TLS %x: handshake or framing %v, client %v %s", version, err, processErr, log.String())
		}
	}
}

// Send one datagram, then a framed stream message to the Hapanta collector.
func testSyslogCollector(t *testing.T) {
	i := installed(t)
	tcp, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer tcp.Close()
	udp, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer udp.Close()
	destination := udp.LocalAddr().(*net.UDPAddr)
	addr := tcp.Addr().String()
	grant := fmt.Sprintf("secure=listen:localhost:%d;cert=development;profile=syslog;ms=8000", tcp.Addr().(*net.TCPAddr).Port)
	exe := i.build(t, "library/tests/fixtures/network/syslog-listener.hap", "collector", "--grant", grant, "--grant", "network=udp-listen:"+destination.String()+";ms=8000")
	tcp.Close()
	udp.Close()
	cmd := exec.Command(exe)
	var log bytes.Buffer
	cmd.Stderr = &log
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if cmd.ProcessState == nil {
			cmd.Wait()
			t.Log(log.String())
		}
	}()
	deadline := time.Now().Add(10 * time.Second)
	for {
		time.Sleep(30 * time.Millisecond)
		probe, err := net.ListenUDP("udp4", destination)
		if err != nil {
			break
		}
		probe.Close()
		if time.Now().After(deadline) {
			t.Fatal("collector did not bind")
		}
	}
	sender, err := net.DialUDP("udp4", nil, destination)
	if err != nil {
		t.Fatal(err)
	}
	defer sender.Close()
	if _, err := io.WriteString(sender, "<13>1 - test app - - - via UDP"); err != nil {
		t.Fatal(err)
	}
	var conn net.Conn
	for time.Now().Before(deadline) {
		conn, err = net.DialTimeout("tcp4", addr, 250*time.Millisecond)
		if err == nil {
			break
		}
	}
	if conn == nil {
		t.Fatal("TLS listener did not bind", err)
	}
	defer conn.Close()
	conn.SetDeadline(deadline)
	// Check the ephemeral development certificate without installing it.
	peer := tls.Client(conn, &tls.Config{ServerName: "localhost", MinVersion: tls.VersionTLS13, InsecureSkipVerify: true, VerifyConnection: func(cs tls.ConnectionState) error {
		leaf := cs.PeerCertificates[0]
		if err := leaf.VerifyHostname("localhost"); err != nil {
			return err
		}
		return leaf.CheckSignature(leaf.SignatureAlgorithm, leaf.RawTBSCertificate, leaf.Signature)
	}})
	const event = "<13>1 - test app - - - via TLS"
	if _, err := fmt.Fprintf(peer, "%d %s", len(event), event); err != nil {
		t.Fatal(err)
	}
	peer.Close()
	if err := cmd.Wait(); err != nil {
		t.Fatal(err, log.String())
	}
}

// Keep template and data in separate frames and construct both without the exporter.
func testIPFIXCollector(t *testing.T) {
	i := installed(t)
	frame := func(set ...uint16) []byte {
		b := make([]byte, 16, 16+len(set)*2)
		binary.BigEndian.PutUint16(b, 10)
		binary.BigEndian.PutUint16(b[2:], uint16(cap(b)))
		binary.BigEndian.PutUint32(b[4:], 100)
		binary.BigEndian.PutUint32(b[12:], 42)
		for _, word := range set {
			b = binary.BigEndian.AppendUint16(b, word)
		}
		return b
	}
	layout := frame(2, 28, 256, 5, 8, 4, 150, 4, 151, 4, 1, 2, 2, 2)
	data := frame(256, 20, 0xc000, 0x0201, 0, 10, 0, 12, 513, 7)
	bad := bytes.Clone(data)
	binary.BigEndian.PutUint16(bad[18:], 21)
	file := i.write(t, fmt.Sprintf(`
"Collect split and coalesced template and data frames" ⊨
    s ← (std.net.ipfix.Session ⟨domain: 42⟩).session
    layout ← (std.bytes.Unhex "%x").bytes
    data ← (std.bytes.Unhex "%x").bytes
    bad ← (std.bytes.Unhex "%x").bytes
    2 = (std.net.ipfix.Unframe b"").need
    1 = (std.net.ipfix.Unframe 3 ↑ layout).need
    1 = (std.net.ipfix.Unframe ¯1 ↓ layout).need
    first ← (std.net.ipfix.Unframe layout , data).frame
    first.rest ≡ data
    next ← (s std.net.ipfix.Decode first.bytes).message.session
    ("invalid" ⍙ next std.net.ipfix.Decode bad).exists
    msg ← (next std.net.ipfix.Decode first.rest).message
    flows ← ([8] std.net.ipfix.Flows ⊃ msg.sets[0]).flows
    bins ← (⟨interval: 1000⟩ std.net.ipfix.Aggregate flows).flows
    bins.start ≡ 10000‿11000
    513 = +/ bins.octets
    7 = +/ bins.packets
    msg.session.sequence = 1
`, layout, data, bad))
	for _, mode := range bothModes {
		i.test(t, file, 1, mode...)
	}
}
