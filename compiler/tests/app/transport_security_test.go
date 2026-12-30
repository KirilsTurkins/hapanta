package app

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"crypto/tls"
	"encoding/binary"
	"io"
	"net"
	"os/exec"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestTransportSecurity(t *testing.T) {
	t.Run("TLS", testTLSVersion)
	t.Run("listener", testTLSListener)
	t.Run("DTLS", testDTLS)
}

func testTLSVersion(t *testing.T) {
	i := installed(t)
	config, root := protocolTLS(t, i.work)
	ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	src := i.write(t, `⎕ Send peer ← ⎕ peer.sink std.io.Write b"ok"
⎕ Main env ⇐
    result ← ⎕ env.secure std.net.tls.WithClient ⟨run: Send⟩
    ("written" ⍙ result).exists : 0
    ("peerRejected" ⍙ result).exists : 2
    1
`)
	exe := i.build(t, src, "secure", "--grant", "secure=connect:"+ln.Addr().String()+";trust="+root+";ms=7000")
	for _, version := range []uint16{tls.VersionTLS13, tls.VersionTLS12} {
		config.MaxVersion = version
		var offered []uint16
		config.GetConfigForClient = func(hello *tls.ClientHelloInfo) (*tls.Config, error) {
			offered = hello.SupportedVersions
			return nil, nil
		}
		if err := ln.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
			t.Fatal(err)
		}
		cmd := exec.Command(exe)
		var logs bytes.Buffer
		cmd.Stderr = &logs
		if err := cmd.Start(); err != nil {
			t.Fatal(err)
		}
		conn, err := ln.Accept()
		if err != nil {
			cmd.Wait()
			t.Fatal(err, logs.String())
		}
		conn.SetDeadline(time.Now().Add(8 * time.Second))
		s := tls.Server(conn, config)
		err = s.Handshake()
		data := make([]byte, 2)
		if err == nil {
			_, err = io.ReadFull(s, data)
		}
		conn.Close()
		processErr := cmd.Wait()
		if len(offered) != 1 || offered[0] != tls.VersionTLS13 {
			t.Fatalf("offered versions %x", offered)
		}
		if version == tls.VersionTLS12 {
			if err == nil || cmd.ProcessState.ExitCode() != 2 {
				t.Fatalf("legacy peer: handshake %v, client %v %s", err, processErr, &logs)
			}
		} else if err != nil || processErr != nil || string(data) != "ok" || s.ConnectionState().Version != tls.VersionTLS13 {
			t.Fatalf("TLS 1.3: handshake %v, client %v %s", err, processErr, &logs)
		}
	}
}

// The development certificate is unique to this loopback listener. It
// never enters a trust store. Check its hostname and self-signature here.
func testTLSListener(t *testing.T) {
	i := installed(t)
	src := i.write(t, `⎕ Send peer ← ⎕ peer.sink std.io.Write b"ok"
⎕ Serve listener ←
    Accept ← listener.accept
    ⎕ Accept {Send ⍵}
⎕ Main env ⇐
    result ← ⎕ env.secure std.net.tls.WithServer ⟨run: Serve⟩
    ("written" ⍙ result).exists : 0
    ("tlsFailed" ⍙ result).exists : 2
    1
`)
	ln, err := net.Listen("tcp4", "127.0.0.1:0")
	if err != nil {
		t.Fatal(err)
	}
	addr := ln.Addr().String()
	grant := "secure=listen:localhost:" + strings.Split(addr, ":")[1] + ";cert=development;ms=10000"
	exe := i.build(t, src, "secure-server", "--grant", grant)
	ln.Close()
	for _, version := range []uint16{tls.VersionTLS13, tls.VersionTLS12} {
		cmd := exec.Command(exe)
		var logs bytes.Buffer
		cmd.Stderr = &logs
		if err := cmd.Start(); err != nil {
			t.Fatal(err)
		}
		deadline := time.Now().Add(8 * time.Second)
		var conn net.Conn
		for time.Now().Before(deadline) {
			conn, err = net.DialTimeout("tcp4", addr, 250*time.Millisecond)
			if err == nil {
				break
			}
		}
		if err != nil {
			cmd.Wait()
			t.Fatal(err, logs.String())
		}
		conn.SetDeadline(time.Now().Add(8 * time.Second))
		client := tls.Client(conn, &tls.Config{ServerName: "localhost", MinVersion: version, MaxVersion: version,
			InsecureSkipVerify: true, VerifyConnection: func(cs tls.ConnectionState) error {
				cert := cs.PeerCertificates[0]
				if err := cert.VerifyHostname("localhost"); err != nil {
					return err
				}
				return cert.CheckSignature(cert.SignatureAlgorithm, cert.RawTBSCertificate, cert.Signature)
			}})
		data := make([]byte, 2)
		_, err = io.ReadFull(client, data)
		conn.Close()
		processErr := cmd.Wait()
		if version == tls.VersionTLS12 {
			if err == nil || cmd.ProcessState.ExitCode() != 2 {
				t.Fatalf("legacy client: %v, listener %v %s", err, processErr, &logs)
			}
		} else if err != nil || processErr != nil || string(data) != "ok" {
			t.Fatalf("TLS 1.3 client: %v, listener %v %s", err, processErr, &logs)
		}
	}
}

// Independently construct a DTLS 1.3 server flight with Go's standard
// primitives. This checks the actual wire transcript, PSK binder, ECDH
// byte order, HKDF labels, header protection, both Finished MACs and data.
func testDTLS(t *testing.T) {
	i := installed(t)
	sock, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer sock.Close()
	src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "dtls.hap")
	build := func(name, port string) string {
		return i.build(t, src, name, "--grant", "argv", "--grant", "entropy", "--grant", "network="+port+";ms=10000;bytes=8192")
	}
	exe := build("client", "udp:"+sock.LocalAddr().String())
	out, stderr := i.invoke(t, exe, "", 0, "check")
	if strings.TrimSpace(out) != "ok" || stderr != "" {
		t.Fatal(out, stderr)
	}
	cmd := exec.Command(exe, "client")
	var logs bytes.Buffer
	cmd.Stdout = &logs
	cmd.Stderr = &logs
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if cmd.ProcessState == nil {
			cmd.Wait()
			t.Log(logs.String())
		}
	}()
	if err := sock.SetDeadline(time.Now().Add(12 * time.Second)); err != nil {
		t.Fatal(err)
	}
	var peer *net.UDPAddr
	read := func() []byte {
		buf := make([]byte, 2048)
		n, addr, err := sock.ReadFromUDP(buf)
		if err != nil {
			t.Fatal(err)
		}
		if peer != nil && peer.String() != addr.String() {
			t.Fatal("UDP peer changed")
		}
		peer = addr
		return buf[:n]
	}
	send := func(data []byte) {
		if _, err := sock.WriteToUDP(data, peer); err != nil {
			t.Fatal(err)
		}
	}
	cat := func(parts ...[]byte) []byte { return bytes.Join(parts, nil) }
	hash := func(parts ...[]byte) []byte { h := sha256.Sum256(cat(parts...)); return h[:] }
	mac := func(k, data []byte) []byte { h := hmac.New(sha256.New, k); h.Write(data); return h.Sum(nil) }
	expand := func(key []byte, label string, ctx []byte, n byte) []byte {
		name := []byte("dtls13" + label)
		return mac(key, cat([]byte{0, n, byte(len(name))}, name, []byte{byte(len(ctx))}, ctx, []byte{1}))[:n]
	}
	derive := func(key []byte, label string, ctx []byte) []byte { return expand(key, label, ctx, 32) }
	finished := func(key, ctx []byte) []byte { return mac(derive(key, "finished", nil), ctx) }
	zeros := make([]byte, 32)
	early := mac(zeros, bytes.Repeat([]byte{7}, 32))
	wire := read()
	if len(wire) < 25+147+35 || wire[0] != 22 || wire[13] != 1 {
		t.Fatal("ClientHello header")
	}
	ch := cat(wire[13:17], wire[25:])
	binder := finished(derive(early, "ext binder", hash()), hash(ch[:len(ch)-35]))
	if !hmac.Equal(ch[len(ch)-32:], binder) {
		t.Fatal("external PSK binder")
	}
	point, err := ecdh.P256().NewPublicKey(wire[25+69 : 25+134])
	if err != nil {
		t.Fatal(err)
	}
	key, err := ecdh.P256().GenerateKey(rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	shared, err := key.ECDH(point)
	if err != nil {
		t.Fatal(err)
	}
	cid := wire[25+139 : 25+147]
	dest := []byte("server01")
	random := make([]byte, 32)
	if _, err := rand.Read(random); err != nil {
		t.Fatal(err)
	}
	sh := cat([]byte{2, 0, 0, 142, 254, 253}, random, []byte{0, 19, 1, 0, 0, 102,
		0, 43, 0, 2, 254, 252, 0, 51, 0, 69, 0, 23, 0, 65}, key.PublicKey().Bytes(),
		[]byte{0, 54, 0, 9, 8}, dest, []byte{0, 61, 0, 0, 0, 41, 0, 2, 0, 0})
	fragment := func(seq byte, message []byte) []byte {
		return cat(message[:4], []byte{0, seq, 0, 0, 0}, message[1:4], message[4:])
	}
	hs := mac(derive(early, "derived", hash()), shared)
	cKey := derive(hs, "c hs traffic", hash(ch, sh))
	sKey := derive(hs, "s hs traffic", hash(ch, sh))
	extensions := []byte{8, 0, 0, 2, 0, 0}
	sf := cat([]byte{20, 0, 0, 32}, finished(sKey, hash(ch, sh, extensions)))
	transcript := hash(ch, sh, extensions, sf)
	cf := cat([]byte{20, 0, 0, 32}, finished(cKey, transcript))
	record := func(secret, id []byte, epoch, seq, kind byte, data []byte) []byte {
		block, err := aes.NewCipher(expand(secret, "key", nil, 16))
		if err != nil {
			t.Fatal(err)
		}
		gcm, err := cipher.NewGCM(block)
		if err != nil {
			t.Fatal(err)
		}
		nonce := expand(secret, "iv", nil, 12)
		nonce[11] ^= seq
		header := binary.BigEndian.AppendUint16(cat([]byte{0x3c | epoch}, id, []byte{0, seq}), uint16(len(data)+17))
		body := gcm.Seal(nil, nonce, cat(data, []byte{kind}), header)
		sn, err := aes.NewCipher(expand(secret, "sn", nil, 16))
		if err != nil {
			t.Fatal(err)
		}
		mask := make([]byte, 16)
		sn.Encrypt(mask, body[:16])
		header[9] ^= mask[0]
		header[10] ^= mask[1]
		return cat(header, body)
	}
	hello := cat([]byte{22, 254, 253}, make([]byte, 8), []byte{0, 154}, fragment(0, sh))
	send(cat(hello, record(sKey, cid, 2, 0, 22, cat(fragment(1, extensions), fragment(2, sf)))))
	if !bytes.Equal(read(), record(cKey, dest, 2, 0, 22, fragment(1, cf))) {
		t.Fatal("client Finished")
	}
	master := mac(derive(hs, "derived", hash()), zeros)
	tx := derive(master, "s ap traffic", transcript)
	rx := derive(master, "c ap traffic", transcript)
	send(record(tx, cid, 3, 0, 26, cat([]byte{0, 16}, make([]byte, 7), []byte{2}, make([]byte, 8))))
	if !bytes.Equal(read(), record(rx, dest, 3, 0, 23, []byte("ping"))) {
		t.Fatal("client data")
	}
	send(record(tx, cid, 3, 1, 23, []byte("pong")))
	if err := cmd.Wait(); err != nil || strings.TrimSpace(logs.String()) != "ok" {
		t.Fatal(err, logs.String())
	}

	// Reuse the same address for the Hapanta listener. Wait for the
	// exclusive bind without consuming the first sender's datagram.
	address := sock.LocalAddr().(*net.UDPAddr)
	listener := build("listener", "udp-listen:"+address.String())
	sock.Close()
	server := exec.Command(listener, "listen")
	logs.Reset()
	server.Stdout = &logs
	server.Stderr = &logs
	if err := server.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		if server.ProcessState == nil {
			server.Wait()
			t.Log(logs.String())
		}
	}()
	deadline := time.Now().Add(6 * time.Second)
	for {
		time.Sleep(30 * time.Millisecond)
		test, err := net.ListenUDP("udp4", address)
		if err != nil {
			break
		}
		test.Close()
		if time.Now().After(deadline) {
			t.Fatal("UDP listener did not bind")
		}
	}
	out, stderr = i.invoke(t, exe, "", 0, "client")
	if err := server.Wait(); err != nil || strings.TrimSpace(logs.String()) != "ok" || strings.TrimSpace(out) != "ok" || stderr != "" {
		t.Fatal(err, logs.String(), out, stderr)
	}
}
