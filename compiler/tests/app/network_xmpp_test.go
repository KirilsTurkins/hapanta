package app

import (
	"bufio"
	"crypto/hmac"
	"crypto/sha256"
	"crypto/tls"
	"encoding/base64"
	"encoding/xml"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// Check the client proof against an independent standard-library derivation.
// Only the two positive cases can reach a fresh stream and resource binding.
func xmppScram(reader *bufio.Reader, scenario string, first []byte, send func(string) error) error {
	const namespace = "urn:ietf:params:xml:ns:xmpp-sasl"
	prefix := "n,,n=alice,r="
	if scenario == "scramNonce" {
		prefix = "n,,n=a=2C=3D,r="
	}
	initial := string(first)
	if !strings.HasPrefix(initial, prefix) {
		return fmt.Errorf("invalid SCRAM username or GS2 header")
	}
	nonce := strings.TrimPrefix(initial, prefix)
	b64 := base64.StdEncoding
	if source, err := b64.DecodeString(nonce); err != nil || len(source) != 18 {
		return fmt.Errorf("expected 18 bytes of fresh nonce")
	}
	combined := nonce + "-server-random"
	salt := []byte("example-salt-012345")
	challenge := "r=" + combined + ",s=" + b64.EncodeToString(salt) + ",i=4096,x=optional"
	switch scenario {
	case "scramNonce":
		challenge = "r=wrong-" + combined + ",s=" + b64.EncodeToString(salt) + ",i=4096"
	case "scramCost":
		challenge = "r=" + combined + ",s=" + b64.EncodeToString(salt) + ",i=99999999"
	case "scramDuplicate":
		challenge += ",r=" + combined
	}
	out := func(kind, message string) error {
		return send("<" + kind + " xmlns='" + namespace + "'>" + b64.EncodeToString([]byte(message)) + "</" + kind + ">")
	}
	if e := out("challenge", challenge); e != nil {
		return e
	}
	if scenario == "scramNonce" || scenario == "scramCost" || scenario == "scramDuplicate" {
		return nil
	}
	read := func() (string, error) {
		var frame struct {
			XMLName xml.Name
			Data    string `xml:",chardata"`
		}
		if err := xml.NewDecoder(reader).Decode(&frame); err != nil {
			return "", err
		}
		if frame.XMLName.Space != namespace || frame.XMLName.Local != "response" {
			return "", fmt.Errorf("expected SASL response, got %q", frame.XMLName.Local)
		}
		payload, err := b64.DecodeString(frame.Data)
		return string(payload), err
	}
	proof, e := read()
	if e != nil {
		return e
	}
	final := "c=biws,r=" + combined
	transcript := []byte(initial[3:] + "," + challenge + "," + final)
	mac := func(key, message []byte) []byte {
		h := hmac.New(sha256.New, key)
		h.Write(message)
		return h.Sum(nil)
	}
	// This fixture uses one SHA-256 block of PBKDF2. Go 1.22 has
	// crypto/hmac but no crypto/pbkdf2 package.
	key := []byte("example")
	block := mac(key, append(salt, 0, 0, 0, 1))
	derived := append([]byte(nil), block...)
	for round := 1; round < 4096; round++ {
		block = mac(key, block)
		for i := range derived {
			derived[i] ^= block[i]
		}
	}
	client := mac(derived, []byte("Client Key"))
	stored := sha256.Sum256(client)
	signature := mac(stored[:], transcript)
	for i := range signature {
		signature[i] ^= client[i]
	}
	if !hmac.Equal([]byte(proof), []byte(final+",p="+b64.EncodeToString(signature))) {
		return fmt.Errorf("SCRAM proof mismatch")
	}
	server := mac(mac(derived, []byte("Server Key")), transcript)
	if scenario == "scramBad" {
		server[0] ^= 1
	}
	check := "v=" + b64.EncodeToString(server)
	if scenario == "scramLast" {
		if e = out("challenge", check); e != nil {
			return e
		}
		empty, e := read()
		if e != nil {
			return e
		}
		if empty != "" {
			return fmt.Errorf("final SASL response must be empty")
		}
		return send("<success xmlns='" + namespace + "'/>")
	}
	return out("success", check)
}

// A direct TLS peer advertises SASL, restarts the XML stream, binds a
// resource and combines a receipt and presence into one transport write.
func xmppFixture(c net.Conn, scenario string) error {
	reader := bufio.NewReader(c)
	send := func(s string) error { _, err := io.WriteString(c, s); return err }
	open := func(features string) error {
		line, e := reader.ReadString('>')
		if e != nil {
			return e
		}
		if !strings.HasPrefix(line, "<stream:stream ") || !strings.Contains(line, "to='example.org'") {
			return fmt.Errorf("stream start %s", line)
		}
		return send("<stream:stream xmlns='jabber:client' xmlns:stream='http://etherx.jabber.org/streams' version='1.0' from='example.org' id='s'><stream:features>" + features + "</stream:features>")
	}
	closeStream := func() error {
		line, e := reader.ReadString('>')
		if e != nil {
			return e
		}
		if line != "</stream:stream>" {
			return fmt.Errorf("expected stream closure")
		}
		return nil
	}
	method := "PLAIN"
	if strings.HasPrefix(scenario, "scram") {
		method = "SCRAM-SHA-256"
	}
	if scenario == "unsupported" {
		method = "EXTERNAL"
	}
	if err := open("<mechanisms xmlns='urn:ietf:params:xml:ns:xmpp-sasl'><mechanism>" + method + "</mechanism></mechanisms>"); err != nil {
		return err
	}
	if scenario == "unsupported" || scenario == "downgrade" {
		return closeStream()
	}
	var auth struct {
		XMLName   xml.Name
		Mechanism string `xml:"mechanism,attr"`
		Data      string `xml:",chardata"`
	}
	if err := xml.NewDecoder(reader).Decode(&auth); err != nil {
		return err
	}
	data, e := base64.StdEncoding.DecodeString(auth.Data)
	if auth.XMLName.Local != "auth" || auth.XMLName.Space != "urn:ietf:params:xml:ns:xmpp-sasl" || auth.Mechanism != method || e != nil {
		return fmt.Errorf("bad SASL header")
	}
	if method == "SCRAM-SHA-256" {
		if e = xmppScram(reader, scenario, data, send); e != nil {
			return e
		}
		if scenario != "scramOK" && scenario != "scramLast" {
			return closeStream()
		}
	} else {
		if string(data) != "\x00alice\x00p" {
			return fmt.Errorf("bad SASL PLAIN response")
		}
		if scenario == "failure" {
			if e = send("<failure xmlns='urn:ietf:params:xml:ns:xmpp-sasl'><not-authorized/></failure>"); e != nil {
				return e
			}
			return closeStream()
		}
		if e = send("<success xmlns='urn:ietf:params:xml:ns:xmpp-sasl'/>"); e != nil {
			return e
		}
	}
	if e = open("<bind xmlns='urn:ietf:params:xml:ns:xmpp-bind'/>"); e != nil {
		return e
	}
	decoder := xml.NewDecoder(reader)
	var binding struct {
		ID       string `xml:"id,attr"`
		Resource string `xml:"bind>resource"`
	}
	if e = decoder.Decode(&binding); e != nil {
		return e
	}
	if binding.ID != "bind-1" || binding.Resource != "Desk" {
		return fmt.Errorf("bind %+v", binding)
	}
	if e = send("<iq type='result' id='bind-1'><bind xmlns='urn:ietf:params:xml:ns:xmpp-bind'><jid>alice@example.org/Desk</jid></bind></iq>"); e != nil {
		return e
	}
	var message struct {
		To      string    `xml:"to,attr"`
		ID      string    `xml:"id,attr"`
		Body    string    `xml:"body"`
		Request *struct{} `xml:"urn:xmpp:receipts request"`
	}
	if e = decoder.Decode(&message); e != nil {
		return e
	}
	if message.To != "bob@example.org" || message.ID != "m1" || message.Body != "hello & goodbye" || message.Request == nil {
		return fmt.Errorf("message %+v", message)
	}
	if e = send("<mess"); e != nil {
		return e
	}
	if e = send("age from='bob@example.org'><received xmlns='urn:xmpp:receipts' id='m1'/></message><presence from='bob@example.org'><show>away</show><status xml:lang='en'>Lunch</status><status xml:lang='de'>Mittag</status><priority>-128</priority></presence>"); e != nil {
		return e
	}
	var ping struct {
		ID   string    `xml:"id,attr"`
		Ping *struct{} `xml:"urn:xmpp:ping ping"`
	}
	if e = decoder.Decode(&ping); e != nil {
		return e
	}
	if ping.ID != "q" || ping.Ping == nil {
		return fmt.Errorf("ping %+v", ping)
	}
	if e = send("<iq type='result' id='q'/>"); e != nil {
		return e
	}
	return closeStream()
}

func TestXMPPSession(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "xmpp.hap")
			flags := append([]string{"--grant", "argv", "--grant", "entropy", "--grant", "secure=connect:" + ln.Addr().String() + ";trust=" + root + ";ms=12000"}, mode...)
			exe := i.build(t, src, "xmpp", flags...)
			serve := func() error {
				for _, scenario := range []string{"chat", "unsupported", "failure", "downgrade", "scramNonce", "scramCost", "scramDuplicate", "scramBad", "scramOK", "scramLast"} {
					deadline := time.Now().Add(18 * time.Second)
					ln.SetDeadline(deadline)
					c, e := ln.Accept()
					if e != nil {
						return e
					}
					c.SetDeadline(deadline)
					session := tls.Server(c, config)
					e = xmppFixture(session, scenario)
					session.Close()
					if e != nil {
						return fmt.Errorf("%s: %w", scenario, e)
					}
				}
				return nil
			}
			done := make(chan error, 1)
			go func() { done <- serve() }()
			defer func() {
				ln.Close()
				if e := <-done; e != nil {
					t.Error(e)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}

func xmppUpgrade(c net.Conn, config *tls.Config, scenario string) error {
	reader := bufio.NewReader(c)
	line, err := reader.ReadString('>')
	if err != nil || !strings.HasPrefix(line, "<stream:stream ") || !strings.Contains(line, "to='example.org'") {
		return fmt.Errorf("expected stream before TLS, got %q (%v)", line, err)
	}
	const namespace = "urn:ietf:params:xml:ns:xmpp-tls"
	offer := "<starttls xmlns='" + namespace + "'><required/></starttls>"
	if scenario == "missing" {
		offer = "<mechanisms xmlns='urn:ietf:params:xml:ns:xmpp-sasl'><mechanism>PLAIN</mechanism></mechanisms>"
	}
	if _, err := io.WriteString(c, "<stream:stream xmlns='jabber:client' xmlns:stream='http://etherx.jabber.org/streams' version='1.0' from='example.org' id='a'><stream:features>"+offer+"</stream:features>"); err != nil {
		return err
	}
	if scenario != "missing" {
		var request struct{ XMLName xml.Name }
		if err := xml.NewDecoder(reader).Decode(&request); err != nil {
			return err
		}
		if request.XMLName.Space != namespace || request.XMLName.Local != "starttls" {
			return fmt.Errorf("expected only STARTTLS before handshake")
		}
		reply := "<proceed xmlns='" + namespace + "'/>"
		switch scenario {
		case "refused":
			reply = "<failure xmlns='" + namespace + "'/>"
		case "wrong":
			reply = "<proceed xmlns='urn:wrong'/>"
		}
		if _, err := io.WriteString(c, reply); err != nil {
			return err
		}
	}
	if scenario == "ok" {
		session := tls.Server(c, config)
		defer session.Close()
		return xmppFixture(session, "chat")
	}
	if _, err := reader.ReadByte(); err != io.EOF {
		return fmt.Errorf("expected close before authentication, got %v", err)
	}
	return nil
}

func TestXMPPUpgrade(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "xmpp.hap")
			grant := "secure=connect:" + ln.Addr().String() + ";upgrade=1;trust=" + root + ";ms=12000"
			flags := append([]string{"--grant", "argv", "--grant", "entropy", "--grant", grant}, mode...)
			exe := i.build(t, src, "upgrade", flags...)
			done := make(chan error, 1)
			go func() {
				for _, scenario := range []string{"missing", "refused", "wrong", "ok"} {
					deadline := time.Now().Add(18 * time.Second)
					ln.SetDeadline(deadline)
					c, err := ln.Accept()
					if err != nil {
						done <- err
						return
					}
					c.SetDeadline(deadline)
					err = xmppUpgrade(c, config, scenario)
					c.Close()
					if err != nil {
						done <- fmt.Errorf("%s: %w", scenario, err)
						return
					}
				}
				done <- nil
			}()
			defer func() {
				ln.Close()
				if err := <-done; err != nil {
					t.Error(err)
				}
			}()
			if out, err := i.invoke(t, exe, "", 0, "upgrade"); out != "" || err != "" {
				t.Fatalf("out %q, err %q", out, err)
			}
		})
	}
}
