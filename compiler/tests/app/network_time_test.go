package app

import (
	"bytes"
	"crypto/hmac"
	"crypto/sha256"
	"crypto/tls"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"io"
	"net"
	"strings"
	"testing"
	"time"
)

// Compare a proof over both directional keys without printing either secret.
func TestNTSKeyEstablishment(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			checkNTSExporter(t, mode)
		})
	}
}

func checkNTSExporter(t *testing.T, mode []string) {
	i := installed(t)
	config, trust := protocolTLS(t, i.work)
	config.MinVersion = tls.VersionTLS13
	config.NextProtos = []string{"ntske/1"}
	listener, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer listener.Close()
	src := i.write(t, `Report ⟨session: s⟩ ← std.bytes.Hex s.c2s std.crypto.HmacSha256 s.s2c
Report …failure ← std.text.Show failure
⎕ Main env ⇐
    reply ← ⎕ env.secure std.net.nts.Establish ⟨⟩
    _ ← ⎕ std.io.console.Print Report reply
    0
`)
	flags := append([]string{"--grant", "secure=connect:" + listener.Addr().String() + ";trust=" + trust + ";ms=7000"}, mode...)
	client := i.build(t, src, "nts", flags...)
	serve := func() (string, error) {
		conn, err := listener.Accept()
		if err != nil {
			return "", err
		}
		defer conn.Close()
		if err := conn.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
			return "", err
		}
		server := tls.Server(conn, config)
		defer server.Close()
		if err := server.Handshake(); err != nil {
			return "", err
		}
		state := server.ConnectionState()
		if state.NegotiatedProtocol != "ntske/1" {
			return "", fmt.Errorf("missing NTS ALPN")
		}
		hello, _ := hex.DecodeString("80010002000080040002000f80000000")
		buf := make([]byte, len(hello))
		if _, err := io.ReadFull(server, buf); err != nil {
			return "", err
		}
		if !bytes.Equal(hello, buf) {
			return "", fmt.Errorf("unexpected negotiation request")
		}
		reply := append(hello[:12:12], 0, 5, 0, 16)
		reply = append(reply, []byte("abcdefghijklmnop")...)
		reply = append(reply, hello[12:]...)
		for _, piece := range [][]byte{reply[:5], reply[5:]} {
			if _, err := server.Write(piece); err != nil {
				return "", err
			}
		}
		key := func(direction byte) ([]byte, error) {
			return state.ExportKeyingMaterial("EXPORTER-network-time-security", []byte{0, 0, 0, 15, direction}, 32)
		}
		clientKey, err := key(0)
		if err != nil {
			return "", err
		}
		serverKey, err := key(1)
		if err != nil {
			return "", err
		}
		mac := hmac.New(sha256.New, clientKey)
		mac.Write(serverKey)
		return hex.EncodeToString(mac.Sum(nil)), nil
	}
	done := make(chan string, 1)
	if err := listener.SetDeadline(time.Now().Add(12 * time.Second)); err != nil {
		t.Fatal(err)
	}
	go func() {
		proof, err := serve()
		if err != nil {
			proof = "server error: " + err.Error()
		}
		done <- proof
	}()
	out, stderr := i.invoke(t, client, "", 0)
	expected := <-done
	if strings.HasPrefix(expected, "server error:") {
		t.Fatalf("%s, client %s", expected, out)
	}
	if stderr != "" || strings.TrimSpace(out) != expected {
		t.Fatalf("TLS exporter mismatch or negotiation failure: %s %s", out, stderr)
	}
}

func TestNetworkTimeDatagrams(t *testing.T) {
	i := installed(t)
	udp, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer udp.Close()
	src := i.write(t, `⎕ Main env ⇐
    reply ← ⎕ env.network std.net.ntp.Exchange ⟨unixNanoseconds: 0⟩
    reply.packet.stratum = 2 : 0
    1
`)
	client := i.build(t, src, "ntp", "--grant", "network=udp:"+udp.LocalAddr().String()+";ms=5000")
	if err := udp.SetDeadline(time.Now().Add(7 * time.Second)); err != nil {
		t.Fatal(err)
	}
	done := make(chan error, 1)
	go func() {
		var data [512]byte
		n, source, err := udp.ReadFromUDP(data[:])
		if err == nil {
			if n != 48 || data[0] != 35 || source.Port == 123 || source.Port == 0 {
				err = fmt.Errorf("invalid client packet or source port")
			} else {
				data[0], data[1] = 36, 2
				copy(data[24:32], data[40:48])
				copy(data[32:40], data[40:48])
				_, err = udp.WriteToUDP(data[:48], source)
			}
		}
		done <- err
	}()
	i.success(t, client, "", "")
	if err := <-done; err != nil {
		t.Fatal(err)
	}
}

// Compare the complete request with unsigned 32.32 arithmetic. Go's
// UnixNano would overflow for some of the remote era boundaries.
func TestNTPEras(t *testing.T) {
	const source = `Evaluate line ←
    parts ← (ℤ[2] std.formats.json.Decode std.text.Utf8 line).decoded
    t ← ⟨unixNanoseconds: parts[1] + 1000000000 × parts[0]⟩
    raw ← (std.net.ntp.Request t).bytes
    packet ← (std.net.ntp.Decode raw).packet
    back ← (t std.net.ntp.Instant packet.transmit).instant
    back ≢ t : "wrong era"
    (std.net.ntp.Encode packet).bytes ≢ raw : "encoding mismatch"
    std.bytes.Hex raw
`
	var cases, expected []string
	for era := int64(-9); era <= 32; era++ {
		for _, sec := range []int64{-1, 0, 1, 1<<31 - 1} {
			for _, nanos := range []uint64{0, 1, 333333333, 500000001, 999999999} {
				cases = append(cases, fmt.Sprintf("[%d,%d]", (era<<32)+sec-2208988800, nanos))
				raw := make([]byte, 48)
				raw[0], raw[2], raw[3] = 0x23, 6, 0xec
				binary.BigEndian.PutUint32(raw[40:], uint32(sec))
				binary.BigEndian.PutUint32(raw[44:], uint32((nanos<<32)/1_000_000_000))
				expected = append(expected, hex.EncodeToString(raw))
			}
		}
	}
	checkLineApplication(t, source, cases, expected)
	t.Logf("%d NTP era, fraction and wire comparisons per mode", len(cases))
}
