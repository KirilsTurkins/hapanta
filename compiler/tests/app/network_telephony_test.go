package app

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/hmac"
	"crypto/sha1"
	"crypto/sha256"
	"crypto/tls"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// Derive the SRTP key and salt directly from the RFC 3711 label and
// block counter. Compare complete protected packets, including the tag.
func telephonyMedia(t *testing.T, width int) string {
	t.Helper()
	master := make([]byte, width)
	for j := range master {
		master[j] = byte(j)
	}
	block, e := aes.NewCipher(master)
	if e != nil {
		t.Fatal(e)
	}
	derive := func(label byte, n int) []byte {
		var v, part [16]byte
		for j := 0; j < 12; j++ {
			v[j] = byte(j + 1)
		}
		v[7] ^= label
		var result []byte
		for i := 0; len(result) < n; i++ {
			binary.BigEndian.PutUint16(v[14:], uint16(i))
			block.Encrypt(part[:], v[:])
			result = append(result, part[:]...)
		}
		return result[:n]
	}
	session, e := aes.NewCipher(derive(0, width))
	if e != nil {
		t.Fatal(e)
	}
	gcm, e := cipher.NewGCM(session)
	if e != nil {
		t.Fatal(e)
	}
	header := []byte{0x80, 0x60, 0x11, 0x22, 0, 0, 0, 35, 0, 1, 0, 1}
	nonce := derive(2, 12)
	for j, b := range []byte{0, 0, 0, 1, 0, 1, 0, 0, 0, 2, 0x11, 0x22} {
		nonce[j] ^= b
	}
	return hex.EncodeToString(append(header, gcm.Seal(nil, nonce, []byte("abc"), header)...))
}

// Check AES-CM derivation, counter placement and both forms of the
// authenticated packet trailer against Go's standard crypto package.
func telephonyCounter(t *testing.T, control bool) string {
	t.Helper()
	decode := func(s string) []byte {
		data, err := hex.DecodeString(s)
		if err != nil {
			t.Fatal(err)
		}
		return data
	}
	master, err := aes.NewCipher(decode("e1f97a0d3e018be0d64fa32c06de4139"))
	if err != nil {
		t.Fatal(err)
	}
	derive := func(label byte, size int) []byte {
		if control {
			label += 3
		}
		iv := decode("0ec675ad498afeebb6960b3aabe60000")
		iv[7] ^= label
		out := make([]byte, size)
		cipher.NewCTR(master, iv).XORKeyStream(out, out)
		return out
	}
	block, err := aes.NewCipher(derive(0, 16))
	if err != nil {
		t.Fatal(err)
	}
	iv := derive(2, 16)
	iv[14], iv[15] = 0, 0
	plain := decode("806011220000002300010001000102030405060708090a0b0c0d0e0f10")
	start, number := 12, uint64(0x000000021122)
	var tail [4]byte
	binary.BigEndian.PutUint32(tail[:], uint32(number>>16))
	if control {
		plain = decode("80c80006000100010102030405060708090a0b0c0d0e0f1011121314")
		start, number = 8, 0x1122
		binary.BigEndian.PutUint32(tail[:], uint32(number)|0x80000000)
	}
	for i, b := range plain[start-4 : start] {
		iv[4+i] ^= b
	}
	for i := 0; i < 6; i++ {
		iv[13-i] ^= byte(number >> (8 * i))
	}
	cipher.NewCTR(block, iv).XORKeyStream(plain[start:], plain[start:])
	mac := hmac.New(sha1.New, derive(1, 20))
	mac.Write(plain)
	mac.Write(tail[:])
	if control {
		plain = append(plain, tail[:]...)
	}
	return hex.EncodeToString(append(plain, mac.Sum(nil)[:10]...))
}

func telephonyDialog(transport string, mismatch bool) ([]byte, []byte) {
	path := "Via: SIP/2.0/" + strings.ToUpper(transport) + " caller.local;branch=z9hG4bK-abc;rport\r\n"
	from := "From: <sip:a@caller.local>;tag=client\r\n"
	to := "To: <sip:user@example.org>"
	ids := "\r\nCall-ID: 123@caller.local\r\nCSeq: 7 OPTIONS\r\n"
	req := "OPTIONS sip:user@example.org SIP/2.0\r\n" + path + "Max-Forwards: 70\r\n" + from + to + ids + "Content-Length: 0\r\n\r\n"
	if mismatch {
		ids = strings.Replace(ids, "7 OPTIONS", "8 OPTIONS", 1)
	}
	answer := "SIP/2.0 200 OK\r\n" + path + from + to + ";tag=remote" + ids + "c: text/plain\r\nl: 2\r\n\r\nok"
	if transport != "udp" && !mismatch {
		answer = "SIP/2.0 100 Trying\r\n" + path + from + to + ids + "l: 0\r\n\r\n" + answer
	}
	return []byte(req), []byte(answer)
}

// Check the complete REGISTER exchange independently, including the
// Digest over the exact request URI and the new Via branch and CSeq.
func telephonyRegistration(retry bool) ([]byte, []byte) {
	hash := func(s string) string { return fmt.Sprintf("%x", sha256.Sum256([]byte(s))) }
	seq, branch := "20", "first"
	auth := ""
	status := "401 Unauthorized"
	result := "WWW-Authenticate: Digest realm=\"example.org\", nonce=\"old\", algorithm=MD5, qop=\"auth\"\r\n" +
		"WWW-Authenticate: Digest realm=\"example.org\", nonce=\"n1\", algorithm=SHA-256, qop=\"auth,auth-int\"\r\n"
	if retry {
		seq, branch = "21", "second"
		first, second := hash("alice:example.org:sample"), hash("REGISTER:sips:example.org")
		proof := hash(first + ":n1:00000001:test-nonce:auth:" + second)
		auth = "Authorization: Digest username=\"alice\", realm=\"example.org\", nonce=\"n1\", uri=\"sips:example.org\", " +
			"algorithm=SHA-256, qop=auth, nc=00000001, cnonce=\"test-nonce\", response=\"" + proof + "\"\r\n"
		status, result = "200 OK", "Contact: <sips:alice@caller.local>;expires=300\r\n"
	}
	via := "Via: SIP/2.0/TLS caller.local;branch=z9hG4bK-" + branch + "\r\n"
	id := "From: <sips:alice@example.org>;tag=client\r\nTo: <sips:alice@example.org>"
	ids := "\r\nCall-ID: 123@caller.local\r\nCSeq: " + seq + " REGISTER\r\n"
	req := "REGISTER sips:example.org SIP/2.0\r\n" + via + "Max-Forwards: 70\r\n" + id + ids +
		"Contact: <sips:alice@caller.local>\r\nExpires: 3600\r\n" + auth + "Content-Length: 0\r\n\r\n"
	resp := "SIP/2.0 " + status + "\r\n" + via + id + ";tag=registrar" + ids + result + "Content-Length: 0\r\n\r\n"
	return []byte(req), []byte(resp)
}

func TestTelephony(t *testing.T) {
	short, long := telephonyMedia(t, 16), telephonyMedia(t, 32)
	media, control := telephonyCounter(t, false), telephonyCounter(t, true)
	for index, mode := range bothModes {
		for _, transport := range []string{"udp", "tcp", "tls", "server", "register"} {
			t.Run(fmt.Sprintf("%s%d", transport, index), func(t *testing.T) {
				i := installed(t)
				var closePeer func()
				var serve func() error
				var grant string
				if transport == "udp" || transport == "server" {
					c, e := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
					if e != nil {
						t.Fatal(e)
					}
					closePeer = func() { c.Close() }
					grant = "network=udp:" + c.LocalAddr().String()
					if transport == "server" {
						grant = "network=udp-listen:127.0.0.1:0;send=" + c.LocalAddr().String()
					}
					serve = func() error {
						c.SetDeadline(time.Now().Add(20 * time.Second))
						if transport == "server" {
							return telephonyServer(c)
						}
						for _, mismatch := range []bool{false, true} {
							request, reply := telephonyDialog(transport, mismatch)
							var data [1024]byte
							n, addr, e := c.ReadFromUDP(data[:])
							if e != nil {
								return e
							}
							if !bytes.Equal(data[:n], request) {
								return fmt.Errorf("SIP request %q", data[:n])
							}
							if _, e = c.WriteToUDP(reply, addr); e != nil {
								return e
							}
						}
						return nil
					}
				} else {
					ln, e := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
					if e != nil {
						t.Fatal(e)
					}
					closePeer = func() { ln.Close() }
					grant = "network=connect:" + ln.Addr().String()
					var config *tls.Config
					if transport == "tls" || transport == "register" {
						var root string
						config, root = protocolTLS(t, i.work)
						grant = "secure=connect:" + ln.Addr().String() + ";trust=" + root
					}
					serve = func() error {
						for _, mismatch := range []bool{false, true} {
							request, reply := telephonyDialog(transport, mismatch)
							if transport == "register" {
								request, reply = telephonyRegistration(mismatch)
							}
							deadline := time.Now().Add(20 * time.Second)
							ln.SetDeadline(deadline)
							c, e := ln.Accept()
							if e != nil {
								return e
							}
							c.SetDeadline(deadline)
							if config != nil {
								c = tls.Server(c, config)
							}
							read := make([]byte, len(request))
							_, e = io.ReadFull(c, read)
							if e == nil && !bytes.Equal(read, request) {
								e = fmt.Errorf("SIP request %q", read)
							}
							if e == nil {
								_, e = c.Write(reply[:len(reply)-1])
							}
							if e == nil {
								_, e = c.Write(reply[len(reply)-1:])
							}
							c.Close()
							if e != nil {
								return e
							}
						}
						return nil
					}
				}
				defer closePeer()
				src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "telephony.hap")
				flags := append([]string{"--grant", "argv", "--grant", grant + ";ms=15000"}, mode...)
				exe := i.build(t, src, "telephony", flags...)
				done := make(chan error, 1)
				go func() { done <- serve() }()
				defer func() {
					closePeer()
					if e := <-done; e != nil {
						t.Error(e)
					}
				}()
				if out, err := i.invoke(t, exe, "", 0, transport, short, long, media, control); out != "" || err != "" {
					t.Fatalf("out %q, err %q", out, err)
				}
			})
		}
	}
}

func telephonyServer(conn *net.UDPConn) error {
	var buf [2048]byte
	n, server, err := conn.ReadFromUDP(buf[:])
	if err != nil {
		return err
	}
	if string(buf[:n]) != "ready" {
		return fmt.Errorf("server announcement %q", buf[:n])
	}
	request, expected := telephonyDialog("udp", false)
	observed := fmt.Sprintf(";received=127.0.0.1;rport=%d", conn.LocalAddr().(*net.UDPAddr).Port)
	expected = bytes.Replace(expected, []byte(";rport"), []byte(observed), 1)
	expected = bytes.Replace(expected, []byte("c: text/plain\r\nl: 2"), []byte("Content-Type: text/plain\r\nContent-Length: 2"), 1)
	for i := 0; i < 2; i++ {
		if _, err := conn.WriteToUDP(request, server); err != nil {
			return err
		}
		n, sender, err := conn.ReadFromUDP(buf[:])
		if err != nil {
			return err
		}
		if sender.String() != server.String() || !bytes.Equal(expected, buf[:n]) {
			return fmt.Errorf("response %d from %s: %q, want %q", i, sender, buf[:n], expected)
		}
	}
	return nil
}

// Build complete SIP frames outside the Hapanta encoder. Check the
// unfolded value, binary payload and unconsumed bytes in a single read.
func TestSIPHeaders(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    parsed ← std.realtime.sip.Read raw
    ("invalid" ⍙ parsed).exists : "invalid"
    need ← "need" ⍙ parsed
    need.exists : "need " , std.text.Show need.value
    msg ← parsed.message
    value ← (msg.fields.value[msg.fields.name = "x-list"])[0]
    (std.bytes.Hex std.text.Utf8 value) , "/" , (std.bytes.Hex msg.body) , "/" , std.bytes.Hex msg.rest
`
	base := "MESSAGE sip:b@example.org SIP/2.0\r\nv: SIP/2.0/TCP local;branch=b\r\nf: <sip:a@x>\r\nt: <sip:b@y>\r\ni: a@b\r\nMax-Forwards: 0\r\nCSeq: 15 MESSAGE\r\nc: application/octet-stream\r\n"
	var inputs, expected []string
	add := func(raw, want string) {
		inputs = append(inputs, hex.EncodeToString([]byte(raw)))
		expected = append(expected, want)
	}
	for _, n := range []int{0, 1, 2, 7, 30, 61, 125, 190, 245, 246, 247} {
		ext, plain := "X-List: first", "first"
		for k := 0; k < n; k++ {
			part := fmt.Sprintf("%02d-Ω", k%17)
			ext += []string{"\r\n  ", "\r\n\t", "\r\n \t "}[k%3] + part + " \t"
			plain += " " + part
		}
		wire := base + ext + "\r\nl: 4\r\n\r\n"
		body := "\x00\xff\r\n"
		for _, tail := range []string{"", "SIP/2.0", wire + body} {
			want := hex.EncodeToString([]byte(plain)) + "/00ff0d0a/" + hex.EncodeToString([]byte(tail))
			if n > 246 {
				want = "invalid"
			}
			add(wire+body+tail, want)
		}
		if n <= 246 {
			add(wire+body[:1], "need 3")
		}
	}
	for _, bad := range []string{"l: 7\r\nContent-Length: 7", "l: +1", "l: 16777216", "l: 0\r\nv", "l: 0\r\nX: \x7f", "CSeq: 15 MESSAGE\r\nl: 0"} {
		add(base+"X-List: first\r\n"+bad+"\r\n\r\n", "invalid")
	}
	checkLineApplication(t, code, inputs, expected)
}
