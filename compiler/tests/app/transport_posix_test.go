//go:build darwin || linux

package app

import (
	"bytes"
	"context"
	"crypto/ecdsa"
	"crypto/tls"
	"crypto/x509"
	"encoding/pem"
	"io"
	"net"
	"os"
	"os/exec"
	"path/filepath"
	"strconv"
	"testing"
	"time"
)

// The private key is generated in a temporary directory after the build.
// The same image has to pick it up at launch and check its permissions.
func TestPosixTLSCredentials(t *testing.T) {
	for _, format := range []string{"PKCS8", "SEC1"} {
		t.Run(format, func(t *testing.T) {
			i := installed(t)
			file := filepath.Join(i.work, "service.pem")
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			grant := "secure=listen:localhost:" + strconv.Itoa(ln.Addr().(*net.TCPAddr).Port) + ";cert=" + file + ";ms=8000"
			src := i.write(t, `⎕ Send peer ← ⎕ peer.sink std.io.Write b"reply"
⎕ Serve listener ←
    Accept ← listener.accept
    ⎕ Accept {Send ⍵}
⎕ Main env ⇐
    reply ← ⎕ env.secure std.net.tls.WithServer ⟨run: Serve⟩
    ("written" ⍙ reply).exists : 0
    1
`)
			exe := i.build(t, src, "pem-server", "--grant", grant)
			config, _ := protocolTLS(t, i.work)
			cert := config.Certificates[0]
			ca, err := x509.ParseCertificate(cert.Certificate[1])
			if err != nil {
				t.Fatal(err)
			}
			roots := x509.NewCertPool()
			roots.AddCert(ca)
			keyType := "PRIVATE KEY"
			var key []byte
			if format == "PKCS8" {
				key, err = x509.MarshalPKCS8PrivateKey(cert.PrivateKey)
			} else {
				keyType = "EC PRIVATE KEY"
				key, err = x509.MarshalECPrivateKey(cert.PrivateKey.(*ecdsa.PrivateKey))
			}
			if err != nil {
				t.Fatal(err)
			}
			var material bytes.Buffer
			for _, data := range cert.Certificate {
				if err := pem.Encode(&material, &pem.Block{Type: "CERTIFICATE", Bytes: data}); err != nil {
					t.Fatal(err)
				}
			}
			if err := pem.Encode(&material, &pem.Block{Type: keyType, Bytes: key}); err != nil {
				t.Fatal(err)
			}
			if err := os.WriteFile(file, material.Bytes(), 0600); err != nil {
				t.Fatal(err)
			}
			address := ln.Addr().String()
			if err := ln.Close(); err != nil {
				t.Fatal(err)
			}

			ctx, cancel := context.WithTimeout(context.Background(), 15*time.Second)
			defer cancel()
			cmd := exec.CommandContext(ctx, exe)
			var stderr bytes.Buffer
			cmd.Stderr = &stderr
			if err := cmd.Start(); err != nil {
				t.Fatal(err)
			}
			defer func() {
				cancel()
				if cmd.ProcessState == nil {
					_ = cmd.Wait()
				}
			}()
			var conn net.Conn
			for deadline := time.Now().Add(6 * time.Second); time.Now().Before(deadline); {
				conn, err = net.DialTimeout("tcp4", address, 200*time.Millisecond)
				if err == nil {
					break
				}
				time.Sleep(10 * time.Millisecond)
			}
			if err != nil {
				cancel()
				cmd.Wait()
				t.Fatalf("no listener: %v %s", err, &stderr)
			}
			defer conn.Close()
			if err := conn.SetDeadline(time.Now().Add(6 * time.Second)); err != nil {
				t.Fatal(err)
			}
			peer := tls.Client(conn, &tls.Config{RootCAs: roots, ServerName: "localhost", MinVersion: tls.VersionTLS13, CurvePreferences: []tls.CurveID{tls.CurveP256}})
			reply, readErr := io.ReadAll(io.LimitReader(peer, 6))
			err = cmd.Wait()
			if readErr != nil || err != nil || string(reply) != "reply" {
				t.Fatalf("credential %s: TLS %v process %v %s", format, readErr, err, &stderr)
			}
			if err := os.Chmod(file, 0644); err != nil {
				t.Fatal(err)
			}
			deny, stop := context.WithTimeout(context.Background(), 4*time.Second)
			defer stop()
			// If permissions are ignored this would instead bind and wait for a client.
			if err := exec.CommandContext(deny, exe).Run(); err == nil || deny.Err() != nil {
				t.Fatal("listener did not reject a publicly readable private key at launch")
			}
		})
	}
}

// Neither the last DER object in a peer's message nor the system store
// may override a trust anchor explicitly chosen for this single port.
func TestPosixTLSAuthority(t *testing.T) {
	i := installed(t)
	_, anchor := protocolTLS(t, i.work)
	other, _ := protocolTLS(t, t.TempDir())
	ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	src := i.write(t, `⎕ Send peer ← ⎕ peer.sink std.io.Write b"unexpected"
⎕ Main env ⇐
    reply ← ⎕ env.secure std.net.tls.WithClient ⟨run: Send⟩
    ("certificateRejected" ⍙ reply).exists : 0
    1
`)
	exe := i.build(t, src, "exclusive", "--grant", "secure=connect:"+ln.Addr().String()+";trust="+anchor+";ms=6000")
	ctx, cancel := context.WithTimeout(context.Background(), 9*time.Second)
	defer cancel()
	cmd := exec.CommandContext(ctx, exe)
	var stderr bytes.Buffer
	cmd.Stderr = &stderr
	deadline := time.Now().Add(7 * time.Second)
	if err := ln.SetDeadline(deadline); err != nil {
		t.Fatal(err)
	}
	if err := cmd.Start(); err != nil {
		t.Fatal(err)
	}
	conn, err := ln.Accept()
	if err != nil {
		cancel()
		cmd.Wait()
		t.Fatal(err, stderr.String())
	}
	defer conn.Close()
	conn.SetDeadline(deadline)
	peer := tls.Server(conn, other)
	rejected := peer.Handshake()
	if err := cmd.Wait(); err != nil || rejected == nil {
		t.Fatalf("untrusted issuer: process %v handshake %v %s", err, rejected, &stderr)
	}
}
