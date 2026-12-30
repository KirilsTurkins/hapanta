//go:build go1.26

package app

import (
	"bufio"
	"bytes"
	"context"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/hkdf"
	"crypto/hpke"
	"crypto/rand"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"os/exec"
	"strings"
	"testing"
	"time"
)

// Use Go's HPKE recipient to authenticate the exact RFC 9458 request bytes.
// The binary response is fixed independently of Hapanta's binary HTTP codec.
func TestStandardOHTTPInterop(t *testing.T) {
	exe := ohttpClient(t)
	key, err := hpke.DHKEM(ecdh.P256()).GenerateKey()
	if err != nil {
		t.Fatal(err)
	}
	config := append([]byte{7, 0, 16}, key.PublicKey().Bytes()...)
	config = append(config, 0, 4, 0, 1, 0, 1)
	ctx, cancel := context.WithTimeout(context.Background(), 25*time.Second)
	defer cancel()
	cmd := exec.CommandContext(ctx, exe, hex.EncodeToString(config))
	var diagnostic bytes.Buffer
	cmd.Stderr = &diagnostic
	stdin, err := cmd.StdinPipe()
	if err != nil {
		t.Fatal(err)
	}
	stdout, err := cmd.StdoutPipe()
	if err != nil {
		t.Fatal(err)
	}
	if err = cmd.Start(); err != nil {
		t.Fatal(err)
	}
	defer func() {
		stdin.Close()
		cancel()
		if cmd.ProcessState == nil {
			cmd.Wait()
		}
	}()
	lines := bufio.NewScanner(stdout)
	if !lines.Scan() {
		t.Fatalf("missing client request: %v, %v", lines.Err(), ctx.Err())
	}
	request, err := hex.DecodeString(lines.Text())
	header := []byte{7, 0, 16, 0, 1, 0, 1}
	if err != nil || len(request) < 88 || !bytes.Equal(request[:7], header) {
		t.Fatalf("invalid request header, len=%d", len(request))
	}
	enc := request[7:72]
	info := append([]byte("message/bhttp request\x00"), header...)
	recipient, err := hpke.NewRecipient(enc, key, hpke.HKDFSHA256(), hpke.AES128GCM(), info)
	if err != nil {
		t.Fatal(err)
	}
	data, err := recipient.Open(nil, request[72:])
	if err != nil {
		t.Fatal(err)
	}
	if string(data) != "\x00\x03GET\x05https\x0bexample.com\x01/\x00\x00\x00" {
		t.Fatalf("unexpected binary request %x", data)
	}
	secret, err := recipient.Export("message/bhttp response", 16)
	if err != nil {
		t.Fatal(err)
	}
	nonce := make([]byte, 16)
	rand.Read(nonce)
	salt := append(bytes.Clone(enc), nonce...)
	prk, err := hkdf.Extract(sha256.New, secret, salt)
	if err != nil {
		t.Fatal(err)
	}
	derive := func(label string, n int) []byte {
		b, err := hkdf.Expand(sha256.New, prk, label, n)
		if err != nil {
			t.Fatal(err)
		}
		return b
	}
	block, err := aes.NewCipher(derive("key", 16))
	if err != nil {
		t.Fatal(err)
	}
	aead, err := cipher.NewGCM(block)
	if err != nil {
		t.Fatal(err)
	}
	reply := aead.Seal(nonce, derive("nonce", 12), []byte("\x01\x40\xc8\x00\x02ok\x00"), nil)
	if _, err = fmt.Fprintln(stdin, hex.EncodeToString(reply)); err != nil {
		t.Fatal(err)
	}
	stdin.Close()
	if !lines.Scan() || strings.TrimSpace(lines.Text()) != "6f6b" {
		t.Fatal("client could not authenticate response")
	}
	if err = cmd.Wait(); err != nil || diagnostic.Len() != 0 {
		t.Fatalf("client: %v, stderr %s", err, diagnostic.String())
	}
}
