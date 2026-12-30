package app

import (
	"bytes"
	"crypto/aes"
	"crypto/cipher"
	"crypto/hmac"
	"crypto/sha256"
	"encoding/asn1"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"testing"
	"time"
)

// Use Go's independent ASN.1 encoder and HMAC implementation. The fixture
// has a localized test key and a fixed authoritative-engine clock.
func managerPacket(t *testing.T, id int, response bool) []byte {
	t.Helper()
	der := func(v any) []byte {
		b, e := asn1.Marshal(v)
		if e != nil {
			t.Fatal(e)
		}
		return b
	}
	tlv := func(tag byte, values ...[]byte) []byte {
		data := bytes.Join(values, nil)
		return der(asn1.RawValue{Class: int(tag >> 6), Tag: int(tag & 31), IsCompound: tag&32 != 0, Bytes: data})
	}
	seq := func(parts ...[]byte) []byte { return tlv(48, parts...) }
	engine := []byte{128, 0, 0, 0, 1}
	flags, pduTag := byte(5), byte(0xa0)
	value := asn1.NullBytes
	if response {
		flags, pduTag = 1, 0xa2
		value = tlv(67, []byte{1, 0})
	}
	if id >= 20 {
		// 20 = wrong community, 21 = malformed prefix, 22 = trap,
		// 23 = oversized inform and 24 = ordinary inform.
		community := "receiver"
		if id == 20 {
			community = "wrong"
		}
		tag := byte(166)
		if id == 22 {
			tag = 167
		}
		event := der(asn1.ObjectIdentifier{1, 3, 6, 1, 6, 3, 1, 1, 5, 2})
		first := seq(der(asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 1, 3, 0}), tlv(67, []byte{1, 0}))
		second := seq(der(asn1.ObjectIdentifier{1, 3, 6, 1, 6, 3, 1, 1, 4, 1, 0}), event)
		if id == 21 {
			first, second = second, first
		}
		data := []byte("up")
		if id == 23 {
			data = bytes.Repeat(data, 240)
		}
		rows := seq(first, second, seq(der(asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 1, 5, 0}), der(data)))
		status := 0
		if response {
			tag = 162
			if id == 23 {
				status, rows = 1, seq()
			}
		}
		return seq(der(1), der([]byte(community)), tlv(tag, der(id), der(status), der(0), rows))
	}
	// Use independent DER framing for engine discovery, signed clock
	// synchronization and a bounded two-page numeric OID walk.
	if id >= 11 && id <= 15 {
		req := id - 1
		base := asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 1}
		leaf := func(n int) asn1.ObjectIdentifier { return append(base[:len(base):len(base)], n, 0) }
		binding := func(oid asn1.ObjectIdentifier, value []byte) []byte { return seq(der(oid), value) }
		pduTag, repeats := byte(0xa5), 2
		if req >= 13 {
			pduTag, repeats = 0xa1, 0
		}
		from := base
		if req == 11 {
			from = leaf(9)
		}
		if req == 14 {
			from = leaf(3)
		}
		fields := seq(binding(from, asn1.NullBytes))
		if response {
			pduTag, repeats = 0xa2, 0
			cell := func(oid asn1.ObjectIdentifier) []byte { return binding(oid, tlv(67, []byte{1, 0})) }
			switch req {
			case 10:
				fields = seq(cell(leaf(3)), cell(leaf(9)))
			case 11:
				fields = seq(cell(leaf(10)), cell(asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 2, 1}))
			case 12:
				fields = seq(cell(leaf(3)), cell(leaf(3)))
			case 13:
				fields = seq(cell(leaf(3)))
			case 14:
				fields = seq(binding(leaf(3), tlv(130)))
			}
		}
		return seq(der(1), der([]byte("test")), tlv(pduTag, der(req), der(0), der(repeats), fields))
	}
	if id >= 4 && id <= 6 {
		user := []byte("dev")
		auth := id != 4
		reports := seq()
		boots, clock := 0, 0
		if !auth {
			flags &^= 1
			user = nil
			if !response {
				engine = nil
			}
		}
		if response {
			boots, clock = 14, 910
			counter := 2
			if !auth {
				counter = 4
			}
			oid := der(asn1.ObjectIdentifier{1, 3, 6, 1, 6, 3, 15, 1, 1, counter, 0})
			pduTag = 0xa8
			reports = seq(seq(oid, tlv(65, []byte{1})))
		}
		pdu := tlv(pduTag, der(0), der(0), der(0), reports)
		scope := seq(der(engine), der([]byte{}), pdu)
		header := seq(der(id), der(65507), der([]byte{flags}), der(3))
		data := func(mac []byte) []byte {
			usm := seq(der(engine), der(boots), der(clock), der(user), der(mac), der([]byte{}))
			return seq(der(3), header, der(usm), scope)
		}
		if !auth {
			return data(nil)
		}
		h := hmac.New(sha256.New, bytes.Repeat([]byte{42}, 32))
		h.Write(data(make([]byte, 24)))
		return data(h.Sum(nil)[:24])
	}
	oid := der(asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 1, 3, 0})
	pdu := tlv(pduTag, der(1), der(0), der(0), seq(seq(oid, value)))
	scope := seq(der(engine), der([]byte{}), pdu)
	var salt []byte
	if id >= 9 {
		// Synthetic passphrase. Derive and localize the privacy key independently.
		pass := []byte("example-privacy")
		repeated := bytes.Repeat(pass, 1+(1<<20)/len(pass))
		seed := sha256.Sum256(repeated[:1<<20])
		key := sha256.Sum256(bytes.Join([][]byte{seed[:], engine, seed[:]}, nil))
		block, err := aes.NewCipher(key[:16])
		if err != nil {
			t.Fatal(err)
		}
		salt = binary.BigEndian.AppendUint64(nil, uint64(id))
		if response {
			salt[0] = 1
		}
		iv := binary.BigEndian.AppendUint32(nil, 2)
		iv = binary.BigEndian.AppendUint32(iv, 22)
		iv = append(iv, salt...)
		// USM uses full-block CFB with an external MAC over the ciphertext.
		cipher.NewCFBEncrypter(block, iv).XORKeyStream(scope, scope)
		scope = der(scope)
		flags |= 2
	}
	header := seq(der(id), der(65507), der([]byte{flags}), der(3))
	data := func(mac []byte) []byte {
		usm := seq(der(engine), der(2), der(22), der([]byte("dev")), der(mac), der(salt))
		return seq(der(3), header, der(usm), scope)
	}
	h := hmac.New(sha256.New, bytes.Repeat([]byte{42}, 32))
	h.Write(data(make([]byte, 24)))
	return data(h.Sum(nil)[:24])
}

func testNotificationReceiver(t *testing.T, mode []string) {
	t.Helper()
	i := installed(t)
	src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "notifications.hap")
	args := []string{"--grant", "network=udp-listen:127.0.0.1:0;ms=15000;bytes=8192", "--grant", "argv"}
	exe := i.build(t, src, "notifications", append(args, mode...)...)
	port, finish := scopedProtocolServer(t, exe, "receive")
	dst := &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: port}
	open := func() *net.UDPConn {
		conn, err := net.DialUDP("udp4", nil, dst)
		if err != nil {
			t.Fatal(err)
		}
		t.Cleanup(func() { conn.Close() })
		return conn
	}
	first, second := open(), open()
	for id := 20; id <= 24; id++ {
		conn := first
		if id == 24 {
			conn = second
		}
		if _, err := conn.Write(managerPacket(t, id, false)); err != nil {
			t.Fatal(err)
		}
		// The first three messages must produce no datagram. Reading the
		// first reply on the same socket verifies this without a sleep.
		if id < 23 {
			continue
		}
		conn.SetReadDeadline(time.Now().Add(10 * time.Second))
		buf := make([]byte, 1024)
		n, err := conn.Read(buf)
		want := managerPacket(t, id, true)
		if err != nil || !bytes.Equal(buf[:n], want) {
			t.Errorf("notification %d acknowledgement %x, want %x (%v)", id, buf[:n], want, err)
			break
		}
	}
	finish()
}

func TestNetworkManagement(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("notifications%d", index), func(t *testing.T) {
			testNotificationReceiver(t, mode)
		})
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			config, root := protocolTLS(t, i.work)
			peer := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
				if r.Method != "GET" || r.Header.Get("Accept") != "application/yang-data+json" {
					t.Errorf("RESTCONF request %s %v", r.Method, r.Header)
				}
				w.Header().Set("Content-Type", "application/yang-data+json")
				switch r.RequestURI {
				case "/restconf/data/example:devices/device=a%2Fb":
					io.WriteString(w, "{\"example:device\":[{\"id\":\"a/b\"}]}")
				case "/restconf/data/example:missing":
					w.WriteHeader(404)
					io.WriteString(w, "{\"ietf-restconf:errors\":{\"error\":[{\"error-tag\":\"data-missing\"}]}}")
				default:
					t.Errorf("resource %s", r.RequestURI)
					w.WriteHeader(400)
				}
			}))
			peer.TLS = config.Clone()
			peer.StartTLS()
			defer peer.Close()
			s, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer s.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "management.hap")
			flags := []string{"--grant", "network=udp:" + s.LocalAddr().String() + ";ms=7000", "--grant", "exchange=" + peer.URL + ";trust=" + root}
			exe := i.build(t, src, "manager", append(flags, mode...)...)
			queries := [][]byte{managerPacket(t, 7, false), managerPacket(t, 8, false), managerPacket(t, 9, false), managerPacket(t, 10, false)}
			replies := [][]byte{managerPacket(t, 7, true), managerPacket(t, 8, true), managerPacket(t, 9, true), managerPacket(t, 10, true)}
			replies[3][len(replies[3])-1] ^= 1
			replies[1][len(replies[1])-1] ^= 1
			for _, id := range []int{4, 5, 6, 11, 12, 13, 14, 15} {
				queries = append(queries, managerPacket(t, id, false))
				response := managerPacket(t, id, true)
				if id == 6 {
					response[len(response)-1] ^= 1
				}
				replies = append(replies, response)
			}
			serve := func() error {
				var buf [1024]byte
				for step := 0; step < 16; step++ {
					// The server starts before the child executable. Do not spend
					// a packet deadline waiting for process startup. Closing s
					// below still unblocks the first read on a failed launch.
					if step > 0 {
						if err := s.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
							return err
						}
					}
					n, addr, err := s.ReadFromUDP(buf[:])
					if err != nil {
						return fmt.Errorf("management datagram %d: %w", step, err)
					}
					raw := buf[:n]
					var reply []byte
					switch step {
					case 0, 1, 2, 3:
						if !bytes.Equal(raw, queries[step]) {
							return fmt.Errorf("SNMP request %d %x want %x", step, raw, queries[step])
						}
						reply = replies[step]
					case 4:
						if n != 300 || raw[0] != 1 || binary.BigEndian.Uint32(raw[4:]) != 42 || !bytes.Equal(raw[236:243], []byte{99, 130, 83, 99, 53, 1, 1}) {
							return fmt.Errorf("DHCP DISCOVER %x", raw)
						}
						reply = append([]byte(nil), raw[:243]...)
						reply[0] = 2
						reply[242] = 2
						copy(reply[16:], []byte{192, 0, 2, 8})
						reply = append(reply, 54, 4, 192, 0, 2, 1, 255)
					case 5:
						if !bytes.HasPrefix(raw, []byte("M-SEARCH * HTTP/1.1\r\n")) {
							return fmt.Errorf("SSDP search %q", raw)
						}
						reply = []byte("HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=30\r\nEXT:\r\nSERVER: Example/1 UPnP/1.1 demo/1\r\nUSN: uuid:demo::upnp:rootdevice\r\nLOCATION: http://192.0.2.3/description.xml\r\nST: upnp:rootdevice\r\n\r\n")
					case 6, 7:
						// NFSv3 READ with AUTH_NONE, a padded handle and a 64-bit offset.
						want := fmt.Sprintf("%08x", 42+step-6) + "0000000000000002000186a30000000300000006" +
							"00000000000000000000000000000000" + "0000000301020300000000010000000100000008"
						if hex.EncodeToString(raw) != want {
							return fmt.Errorf("NFS READ %x want %s", raw, want)
						}
						// Replay xid 42 on the second call to test reply correlation.
						reply, err = hex.DecodeString("0000002a0000000100000000000000000000000000000000" +
							"000000000000000000000003000000010000000361626300")
						if err != nil {
							return err
						}
					default:
						k := step - 4
						if !bytes.Equal(raw, queries[k]) {
							return fmt.Errorf("management message %d: %x, want %x", step, raw, queries[k])
						}
						reply = replies[k]
					}
					if _, err = s.WriteToUDP(reply, addr); err != nil {
						return err
					}
				}
				return nil
			}
			done := make(chan error, 1)
			go func() { done <- serve() }()
			defer func() {
				s.Close()
				if e := <-done; e != nil {
					t.Error(e)
				}
			}()
			i.success(t, exe, "", "")
		})
	}
}

// Compare the shared ASN.1 owner and the management profile with Go's
// standard encoder across sign, base-128 arc and length transitions.
func TestManagementFields(t *testing.T) {
	const code = `Evaluate line ←
    raw ← (std.bytes.Unhex line).bytes
    Asn _ ←
        decoded ← "der" std.formats.asn1.Decode raw
        ("invalid" ⍙ decoded).exists : "invalid"
        std.bytes.Hex (std.formats.asn1.Encode decoded.value).bytes
    48u8 ≠ raw[0] : Asn 0
    decoded ← ⟨version: "2c", community: b"test"⟩ std.net.snmp.Decode raw
    ("invalid" ⍙ decoded).exists : "invalid"
    std.bytes.Hex (std.net.snmp.Encode decoded.message).bytes
`
	encode := func(v any) []byte {
		b, err := asn1.Marshal(v)
		if err != nil {
			t.Fatal(err)
		}
		return b
	}
	var rows, want []string
	check := func(data []byte, ok bool) {
		rows = append(rows, hex.EncodeToString(data))
		text := "invalid"
		if ok {
			text = hex.EncodeToString(data)
		}
		want = append(want, text)
	}
	for _, n := range []int{0, 1, 2, 127, 128, 255, 256, 16383, 16384, 2147483647} {
		oid := asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, n}
		check(encode(oid), true)
		check(encode(n), true)
		check(encode(-n-1), true)
	}
	for _, n := range []int{0, 1, 127, 128, 255, 256, 1024, 4096} {
		check(encode(bytes.Repeat([]byte{7}, n)), true)
	}
	for _, v := range [][]byte{{2, 2, 0, 1}, {2, 2, 255, 255}, {6, 1, 128}, {6, 2, 128, 1}, {4, 129, 1, 0}, {4, 130, 0, 1, 0}} {
		check(v, false)
	}
	type binding struct {
		OID   asn1.ObjectIdentifier
		Value asn1.RawValue
	}
	type query struct {
		ID, Status, Index int
		Rows              []binding
	}
	type envelope struct {
		Version   int
		Community []byte
		PDU       asn1.RawValue
	}
	for _, count := range []int{1, 2, 7, 8, 16, 128, 256, 512} {
		q := query{ID: -count}
		for i := 0; i < count; i++ {
			q.Rows = append(q.Rows, binding{asn1.ObjectIdentifier{1, 3, 6, 1, 2, 1, 1, 3, i}, asn1.NullRawValue})
		}
		inner := encode(q)
		inner[0] = 0xa0
		data := encode(envelope{1, []byte("test"), asn1.RawValue{FullBytes: inner}})
		check(data, true)
		check(data[:len(data)-1], false)
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d ASN.1 and management envelopes", len(rows))
}
