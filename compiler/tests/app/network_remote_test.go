package app

import (
	"bufio"
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdh"
	"crypto/ed25519"
	"crypto/rand"
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// This small, independent peer implements just the exchange expected by the
// fixture. It never runs a shell, reads keys from disk or contacts a service.
func sshWord(n int) []byte             { return binary.BigEndian.AppendUint32(nil, uint32(n)) }
func sshJoin(parts ...[]byte) []byte   { return bytes.Join(parts, nil) }
func sshField(data []byte) []byte      { return sshJoin(sshWord(len(data)), data) }
func sshText(text string) []byte       { return sshField([]byte(text)) }
func sshDigest(parts ...[]byte) []byte { sum := sha256.Sum256(sshJoin(parts...)); return sum[:] }

type sshDirection struct {
	cipher.AEAD
	iv []byte
}

func (d *sshDirection) next() []byte {
	result := bytes.Clone(d.iv)
	binary.BigEndian.PutUint64(d.iv[4:], binary.BigEndian.Uint64(d.iv[4:])+1)
	return result
}

type sshFixturePeer struct {
	reader *bufio.Reader
	io.Writer
	in, out sshDirection
	session []byte
}

func (p *sshFixturePeer) read() ([]byte, error) {
	var head [4]byte
	if _, e := io.ReadFull(p.reader, head[:]); e != nil {
		return nil, e
	}
	n := int(binary.BigEndian.Uint32(head[:]))
	protected := p.in.AEAD != nil
	if n < 12 || n > 65536 || (protected && n%16 != 0) || (!protected && (n+4)%8 != 0) {
		return nil, fmt.Errorf("packet length %d", n)
	}
	if protected {
		n += p.in.Overhead()
	}
	body := make([]byte, n)
	if _, e := io.ReadFull(p.reader, body); e != nil {
		return nil, e
	}
	if protected {
		var err error
		body, err = p.in.Open(nil, p.in.next(), body, head[:])
		if err != nil {
			return nil, err
		}
	}
	padding := int(body[0])
	if padding < 4 || 1+padding >= len(body) {
		return nil, fmt.Errorf("padding %d", padding)
	}
	return body[1 : len(body)-padding], nil
}
func (p *sshFixturePeer) expect(want []byte) error {
	got, err := p.read()
	if err != nil {
		return fmt.Errorf("waiting for %d: %w", want[0], err)
	}
	if !bytes.Equal(want, got) {
		return fmt.Errorf("expected %x, received %x", want, got)
	}
	return nil
}
func (p *sshFixturePeer) send(data []byte, corrupt bool) error {
	block, extra := 8, 4
	if p.out.AEAD != nil {
		block, extra = 16, 0
	}
	pad := 4
	for (1+len(data)+pad+extra)%block != 0 {
		pad++
	}
	padding := make([]byte, pad)
	if _, err := rand.Read(padding); err != nil {
		return err
	}
	body := sshJoin([]byte{byte(pad)}, data, padding)
	head := sshWord(len(body))
	if p.out.AEAD != nil {
		body = p.out.Seal(nil, p.out.next(), body, head)
	}
	if corrupt {
		body[len(body)-1] ^= 1
	}
	_, err := p.Write(sshJoin(head, body))
	return err
}
func (p *sshFixturePeer) packet(typ byte, parts ...[]byte) error {
	return p.send(append([]byte{typ}, sshJoin(parts...)...), false)
}
func (p *sshFixturePeer) handshake(scenario string) error {
	ident := "SSH-2.0-TestPeer"
	if _, err := io.WriteString(p.Writer, "A notice\r\n"+ident+"\r\n"); err != nil {
		return err
	}
	line, err := p.reader.ReadString('\n')
	if err != nil {
		return err
	}
	if line != "SSH-2.0-Hapanta_1\r\n" {
		return fmt.Errorf("bad banner %q", line)
	}
	initial := "initial"
	// Only the two negative handshake cases change the initial exchange.
	if scenario == "pin" || scenario == "signature" {
		initial = scenario
	}
	if err = p.exchange(initial, false); err != nil {
		return err
	}
	if scenario == "pin" || scenario == "signature" {
		return nil
	}
	hostType := sshText("ssh-ed25519")
	service := sshText("ssh-userauth")
	if err = p.expect(append([]byte{5}, service...)); err != nil {
		return err
	}
	if err = p.send(append([]byte{6}, service...), scenario == "tag"); err != nil {
		return err
	}
	if scenario == "tag" {
		return nil
	}
	userKey := ed25519.NewKeyFromSeed(bytes.Repeat([]byte{7}, 32))
	userBlob := sshField(sshJoin(hostType, sshField(userKey.Public().(ed25519.PublicKey))))
	request := sshJoin([]byte{50}, sshText("alice"), sshText("ssh-connection"), sshText("publickey"), []byte{1}, hostType, userBlob)
	signature := ed25519.Sign(userKey, sshJoin(sshField(p.session), request))
	if err = p.expect(sshJoin(request, sshField(sshJoin(hostType, sshField(signature))))); err != nil {
		return fmt.Errorf("client signature: %w", err)
	}
	if err = p.packet(52); err != nil {
		return err
	}
	if err = p.expect(sshJoin([]byte{90}, sshText("session"), sshWord(0), sshWord(1048576), sshWord(32768))); err != nil {
		return err
	}
	if err = p.packet(91, sshWord(0), sshWord(43), sshWord(0), sshWord(32768)); err != nil {
		return err
	}
	if scenario == "shell" || scenario == "plain" || scenario == "noPty" {
		return p.openShell(scenario)
	}
	op, name := "exec", "fixture"
	if scenario == "sftp" {
		op, name = "subsystem", "sftp"
	} else if scenario == "netconf" || scenario == "legacy" || scenario == "badchunk" || scenario == "events" || scenario == "serial" || scenario == "badEvent" {
		op, name = "subsystem", "netconf"
	}
	if err = p.expect(sshJoin([]byte{98}, sshWord(43), sshText(op), []byte{1}, sshText(name))); err != nil {
		return err
	}
	credit := 1048576
	if scenario == "exec" {
		credit = 2
	}
	if err = p.packet(93, sshWord(0), sshWord(credit)); err != nil {
		return err
	}
	return p.packet(99, sshWord(0))
}

func (p *sshFixturePeer) exchange(scenario string, peerFirst bool) error {
	hostType := sshText("ssh-ed25519")
	cipherName := sshText("aes128-gcm@openssh.com")
	mac := sshText("hmac-sha2-256")
	cookie := make([]byte, 16)
	if _, err := rand.Read(cookie); err != nil {
		return err
	}
	init := sshJoin([]byte{20}, cookie, sshText("diffie-hellman-group14-sha256,ecdh-sha2-nistp256"), hostType, cipherName, cipherName, mac, mac, sshText("none"), sshText("none"), make([]byte, 13))
	offer := func() error {
		if scenario == "rotation" {
			// A guessed packet for the first (unsupported) KEX must be
			// discarded without consuming the actual ECDH reply.
			init[len(init)-5] = 1
			if err := p.send(init, false); err != nil {
				return err
			}
			return p.packet(30, sshText("discard this guess"))
		}
		return p.send(init, false)
	}
	if peerFirst {
		if err := offer(); err != nil {
			return err
		}
	}
	client, err := p.read()
	if err != nil {
		return err
	}
	if client[0] != 20 {
		return fmt.Errorf("KEXINIT missing")
	}
	if !peerFirst {
		if scenario == "active" {
			// Already on the wire when the client initiates KEX.
			if err = p.packet(94, sshWord(0), sshText("out")); err != nil {
				return err
			}
		}
		if err = offer(); err != nil {
			return err
		}
	}
	pub, err := p.read()
	if err != nil {
		return err
	}
	if len(pub) != 70 || pub[0] != 30 || binary.BigEndian.Uint32(pub[1:]) != 65 {
		return fmt.Errorf("bad client public point")
	}
	curve := ecdh.P256()
	private, err := curve.GenerateKey(rand.Reader)
	if err != nil {
		return err
	}
	point, err := curve.NewPublicKey(pub[5:])
	if err != nil {
		return err
	}
	secret, err := private.ECDH(point)
	if err != nil {
		return err
	}
	secret = bytes.TrimLeft(secret, "\x00")
	if len(secret) > 0 && secret[0] >= 128 {
		secret = append([]byte{0}, secret...)
	}
	k := sshField(secret)
	seed := byte(42)
	if scenario == "changed" {
		seed++
	}
	key := ed25519.NewKeyFromSeed(bytes.Repeat([]byte{seed}, 32))
	host := sshField(sshJoin(hostType, sshField(key.Public().(ed25519.PublicKey))))
	serverPoint := sshField(private.PublicKey().Bytes())
	hash := sshDigest(sshText("SSH-2.0-Hapanta_1"), sshText("SSH-2.0-TestPeer"), sshField(client), sshField(init), host, pub[1:], serverPoint, k)
	sig := ed25519.Sign(key, hash)
	if scenario == "signature" {
		sig[0] ^= 1
	}
	if err = p.packet(31, host, serverPoint, sshField(sshJoin(hostType, sshField(sig)))); err != nil {
		return err
	}
	if scenario == "pin" || scenario == "signature" || scenario == "changed" {
		if _, err = p.reader.ReadByte(); err == nil {
			return fmt.Errorf("continued SSH after rejected host")
		} else if ne, ok := err.(net.Error); ok && ne.Timeout() {
			return err
		}
		return nil
	}
	if err = p.expect([]byte{21}); err != nil {
		return err
	}
	if err = p.packet(21); err != nil {
		return err
	}
	if p.session == nil {
		p.session = hash
	}
	derive := func(letter byte) []byte { return sshDigest(k, hash, []byte{letter}, p.session) }
	direction := func(letter byte) sshDirection {
		block, _ := aes.NewCipher(derive(letter + 2)[:16])
		aead, _ := cipher.NewGCM(block)
		return sshDirection{aead, derive(letter)[:12]}
	}
	p.in, p.out = direction('A'), direction('B')
	return nil
}

func (p *sshFixturePeer) input(data []byte) error {
	return p.expect(sshJoin([]byte{94}, sshWord(43), sshField(data)))
}
func (p *sshFixturePeer) output(data []byte) error {
	if err := p.packet(94, sshWord(0), sshField(data)); err != nil {
		return err
	}
	return p.expect(sshJoin([]byte{93}, sshWord(43), sshWord(len(data))))
}
func (p *sshFixturePeer) openShell(scenario string) error {
	credit := 4
	if scenario != "plain" {
		// ECHO off, UTF-8 input on, initial speed 38400, TTY_OP_END.
		modes := sshJoin([]byte{53}, sshWord(0), []byte{42}, sshWord(1), []byte{128}, sshWord(38400), []byte{0})
		if err := p.expect(sshJoin([]byte{98}, sshWord(43), sshText("pty-req"), []byte{1}, sshText("xterm"),
			sshWord(80), sshWord(24), sshWord(0), sshWord(0), sshField(modes))); err != nil {
			return err
		}
		if scenario == "noPty" {
			if err := p.packet(100, sshWord(0)); err != nil {
				return err
			}
			if _, err := p.reader.ReadByte(); err != io.EOF {
				return fmt.Errorf("unexpected packet after PTY refusal: %v", err)
			}
			return nil
		}
		if err := p.packet(93, sshWord(0), sshWord(2)); err != nil {
			return err
		}
		credit -= 2
		if err := p.packet(99, sshWord(0)); err != nil {
			return err
		}
	}
	// Unlike exec and subsystem, shell has no trailing SSH string.
	if err := p.expect(sshJoin([]byte{98}, sshWord(43), sshText("shell"), []byte{1})); err != nil {
		return err
	}
	if err := p.packet(93, sshWord(0), sshWord(credit)); err != nil {
		return err
	}
	return p.packet(99, sshWord(0))
}

func (p *sshFixturePeer) shell(terminal bool) error {
	if err := p.output([]byte("ready")); err != nil {
		return err
	}
	if terminal {
		if err := p.expect(sshJoin([]byte{98}, sshWord(43), sshText("window-change"), []byte{0},
			sshWord(120), sshWord(40), sshWord(960), sshWord(640))); err != nil {
			return err
		}
	}
	if err := p.input([]byte("line")); err != nil {
		return err
	}
	if err := p.expect(sshJoin([]byte{96}, sshWord(43))); err != nil {
		return err
	}
	if err := p.output([]byte("done")); err != nil {
		return err
	}
	if err := p.packet(96, sshWord(0)); err != nil {
		return err
	}
	if err := p.packet(98, sshWord(0), sshText("exit-status"), []byte{0}, sshWord(3)); err != nil {
		return err
	}
	if err := p.packet(97, sshWord(0)); err != nil {
		return err
	}
	return p.expect(sshJoin([]byte{97}, sshWord(43)))
}

func (p *sshFixturePeer) execute(scenario string) error {
	if scenario == "exec" {
		if err := p.input([]byte("he")); err != nil {
			return err
		}
		// Interleave output with a stalled write. The client must
		// retain the output and replenish credit on consumption.
		if err := p.packet(94, sshWord(0), sshText("out")); err != nil {
			return err
		}
		if err := p.packet(93, sshWord(0), sshWord(3)); err != nil {
			return err
		}
		if err := p.input([]byte("llo")); err != nil {
			return err
		}
	} else if err := p.input([]byte("hello")); err != nil {
		return err
	}
	if err := p.expect(sshJoin([]byte{96}, sshWord(43))); err != nil {
		return err
	}
	switch scenario {
	case "changed":
		return p.exchange("changed", true)
	case "active":
		// Five protected messages up to the channel confirmation,
		// followed by eleven transport notices reach the soft bound.
		for i := 0; i < 11; i++ {
			if err := p.packet(2, sshText("notice")); err != nil {
				return err
			}
		}
		if err := p.exchange("active", false); err != nil {
			return err
		}
	}
	if err := p.expect(sshJoin([]byte{93}, sshWord(43), sshWord(3))); err != nil {
		return err
	}
	if err := p.output([]byte("put")); err != nil {
		return err
	}
	if err := p.packet(95, sshWord(0), sshWord(1), sshText("diagnostic")); err != nil {
		return err
	}
	if err := p.expect(sshJoin([]byte{93}, sshWord(43), sshWord(10))); err != nil {
		return err
	}
	if err := p.packet(96, sshWord(0)); err != nil {
		return err
	}
	if err := p.packet(98, sshWord(0), sshText("exit-status"), []byte{0}, sshWord(17)); err != nil {
		return err
	}
	if err := p.packet(97, sshWord(0)); err != nil {
		return err
	}
	return p.expect(sshJoin([]byte{97}, sshWord(43)))
}
func (p *sshFixturePeer) sftp() error {
	packet := func(typ byte, id int, parts ...[]byte) []byte {
		return sshField(sshJoin([]byte{typ}, sshWord(id), sshJoin(parts...)))
	}
	status := func(id, code int) []byte { return packet(101, id, sshWord(code), sshText(""), sshText("")) }
	h := sshText("handle")
	offset := func(n int) []byte { return binary.BigEndian.AppendUint64(nil, uint64(n)) }
	// A version frame crosses SSH packet boundaries inside its length field.
	version := packet(2, 3, sshText("fixture"), sshText("1"))
	if err := p.input(packet(1, 3)); err != nil {
		return err
	}
	if err := p.output(version[:2]); err != nil {
		return err
	}
	// Change keys in the middle of a subsystem frame.
	if err := p.exchange("rotation", true); err != nil {
		return err
	}
	if err := p.output(version[2:]); err != nil {
		return err
	}
	for _, tc := range []struct{ req, reply []byte }{
		{packet(3, 1, sshText("file"), sshWord(1), sshWord(0)), packet(102, 1, h)},
		{packet(5, 2, h, offset(0), sshWord(4)), packet(103, 2, sshText("abc"))},
		{packet(5, 5, h, offset(3), sshWord(1)), status(5, 1)},
		{packet(4, 0, h), status(0, 0)},
		{packet(3, 1, sshText("file"), sshWord(26), sshWord(0)), packet(102, 1, h)},
		{packet(6, 2, h, offset(0), sshText("xyz")), status(2, 0)},
		{packet(4, 0, h), status(0, 0)},
		{packet(3, 1, sshText("file"), sshWord(1), sshWord(0)), packet(102, 1, h)},
		{packet(5, 2, h, offset(0), sshWord(2)), packet(103, 2, sshText("ab"))},
		{packet(4, 0, h), status(0, 0)},
	} {
		if err := p.input(tc.req); err != nil {
			return err
		}
		if err := p.output(tc.reply); err != nil {
			return err
		}
	}
	return p.expect(sshJoin([]byte{97}, sshWord(43)))
}

// Read and write NETCONF over the authenticated SSH channel. Every server
// fragment occupies its own channel packet, including the split delimiter.
func (p *sshFixturePeer) netconf(scenario string) error {
	const ns = "urn:ietf:params:xml:ns:netconf:base:1.0"
	const first = "<capability>urn:ietf:params:netconf:base:1.0</capability>"
	const second = "<capability>urn:ietf:params:netconf:base:1.1</capability>"
	const start = "<hello xmlns=\"" + ns + "\"><capabilities>"
	const end = "</hello>]]>]]>"
	if err := p.input([]byte(start + first + second + "</capabilities>" + end)); err != nil {
		return err
	}
	legacy := scenario == "legacy"
	offers := first
	if !legacy {
		offers += second
	}
	subscription := scenario == "events" || scenario == "serial" || scenario == "badEvent"
	if subscription {
		offers += "<capability>urn:ietf:params:netconf:capability:notification:1.0</capability>"
		if scenario != "serial" {
			offers += "<capability>urn:ietf:params:netconf:capability:interleave:1.0</capability>"
		}
	}
	if err := p.output([]byte(start + offers + "</capabilities><session-id>9</session-id></hello>]]>")); err != nil {
		return err
	}
	if err := p.output([]byte("]]>")); err != nil {
		return err
	}
	if subscription {
		return p.notifications(scenario)
	}
	for _, pair := range []struct{ id, op, response string }{
		{"42", "get", "<ok/>"},
		{"43", "get", "<rpc-error><error-type>protocol</error-type><error-tag>in-use</error-tag><error-severity>error</error-severity></rpc-error>"},
		{"close", "close-session", "<ok/>"},
	} {
		attrs := " xmlns=\"" + ns + "\" message-id=\"" + pair.id + "\""
		msg := "<rpc" + attrs + "><" + pair.op + "/></rpc>"
		if legacy {
			msg += "]]>]]>"
		} else {
			msg = fmt.Sprintf("\n#%d\n%s\n##\n", len(msg), msg)
		}
		if err := p.input([]byte(msg)); err != nil {
			return err
		}
		if scenario == "badchunk" {
			if err := p.output([]byte("\n#01\na\n##\n")); err != nil {
				return err
			}
			break
		}
		reply := "<rpc-reply" + attrs + ">" + pair.response + "</rpc-reply>"
		if legacy {
			if err := p.output([]byte(reply + "]]>]]>")); err != nil {
				return err
			}
		} else {
			wire := fmt.Sprintf("\n#5\n%s\n#%d\n%s\n##\n", reply[:5], len(reply)-5, reply[5:])
			for _, part := range []string{wire[:3], wire[3:7], wire[7:]} {
				if err := p.output([]byte(part)); err != nil {
					return err
				}
			}
		}
	}
	return p.expect(sshJoin([]byte{97}, sshWord(43)))
}

func (p *sshFixturePeer) notifications(scenario string) error {
	const base = "urn:ietf:params:xml:ns:netconf:base:1.0"
	const ns = "urn:ietf:params:xml:ns:netconf:notification:1.0"
	const marker = "urn:ietf:params:xml:ns:netmod:notification"
	frame := func(xml string) []byte {
		return []byte(fmt.Sprintf("\n#%d\n%s\n##\n", len(xml), xml))
	}
	request := func(id, operation string) error {
		return p.input(frame("<rpc xmlns=\"" + base + "\" message-id=\"" + id + "\">" + operation + "</rpc>"))
	}
	reply := func(id string) []byte {
		return frame("<rpc-reply xmlns=\"" + base + "\" message-id=\"" + id + "\"><ok/></rpc-reply>")
	}
	notice := func(content string) []byte {
		return frame("<notification xmlns=\"" + ns + "\"><eventTime>2026-01-02T03:04:05Z</eventTime>" + content + "</notification>")
	}
	sub := "<create-subscription xmlns=\"" + ns + "\"><stream>alarms</stream>" +
		"<startTime>2026-01-02T03:00:00Z</startTime><stopTime>2026-01-02T04:00:00Z</stopTime></create-subscription>"
	if err := request("7", sub); err != nil {
		return err
	}
	if err := p.output(reply("7")); err != nil {
		return err
	}
	if scenario == "badEvent" {
		if err := p.output(notice("<notificationComplete xmlns=\"" + marker + "\"/>")); err != nil {
			return err
		}
		return p.expect(sshJoin([]byte{97}, sshWord(43)))
	}
	batch := append(notice("<alarm xmlns=\"urn:test\">temperature</alarm>"),
		notice("<replayComplete xmlns=\""+marker+"\"/>")...)
	if scenario == "events" {
		if err := request("8", "<get/>"); err != nil {
			return err
		}
		// Two events arrive before the RPC reply in the same SSH packet.
		batch = append(batch, reply("8")...)
	}
	if err := p.output(batch); err != nil {
		return err
	}
	if err := p.output(notice("<notificationComplete xmlns=\"" + marker + "\"/>")); err != nil {
		return err
	}
	if err := request("9", "<get/>"); err != nil {
		return err
	}
	if err := p.output(reply("9")); err != nil {
		return err
	}
	if err := request("close", "<close-session/>"); err != nil {
		return err
	}
	if err := p.output(reply("close")); err != nil {
		return err
	}
	return p.expect(sshJoin([]byte{97}, sshWord(43)))
}

func TestRemoteSessions(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "remote.hap")
			flags := append([]string{"--grant", "entropy", "--grant", "network=connect:" + ln.Addr().String() + ";ms=20000;bytes=131072"}, mode...)
			exe := i.build(t, src, "remote", flags...)
			serve := func() error {
				for _, scenario := range []string{"exec", "active", "changed", "pin", "signature", "tag", "shell", "plain", "noPty", "sftp", "netconf", "legacy", "events", "serial", "badEvent", "badchunk"} {
					deadline := time.Now().Add(25 * time.Second)
					ln.SetDeadline(deadline)
					conn, err := ln.Accept()
					if err != nil {
						return fmt.Errorf("%s accept: %w", scenario, err)
					}
					conn.SetDeadline(deadline)
					p := sshFixturePeer{reader: bufio.NewReader(conn), Writer: conn}
					err = p.handshake(scenario)
					if err == nil {
						switch scenario {
						case "exec", "active", "changed":
							err = p.execute(scenario)
						case "shell", "plain":
							err = p.shell(scenario == "shell")
						case "sftp":
							err = p.sftp()
						case "netconf", "legacy", "events", "serial", "badEvent", "badchunk":
							err = p.netconf(scenario)
						}
					}
					conn.Close()
					if err != nil {
						return fmt.Errorf("%s session: %w", scenario, err)
					}
				}
				return nil
			}
			done := make(chan error, 1)
			go func() { done <- serve() }()
			defer func() {
				ln.Close()
				if err := <-done; err != nil {
					t.Error(err)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}
