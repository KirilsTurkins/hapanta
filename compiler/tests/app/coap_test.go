package app

import (
	"bytes"
	"crypto/tls"
	"encoding/binary"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// Independent peers use literal wire bytes, including a fragmented response
// and a Ping between the CSM and the response.
func TestCoAP(t *testing.T) {
	i := installed(t)
	src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "coap.hap")
	cfg, trust := protocolTLS(t, i.work)
	ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer ln.Close()
	udp, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
	if err != nil {
		t.Fatal(err)
	}
	defer udp.Close()
	addr := ln.Addr().String()
	build := func(name, network string) string {
		return i.build(t, src, name, "--grant", "argv", "--grant", "stdout", "--grant", "network="+network+";ms=7000", "--grant", "secure=connect:"+addr+";trust="+trust+";ms=7000")
	}
	packet := build("coap-udp", "udp:"+udp.LocalAddr().String())
	stream := build("coap-stream", "connect:"+addr)
	run := func(t *testing.T, exe, mode string, want int, serve func() error) {
		t.Helper()
		done := make(chan error, 1)
		go func() { done <- serve() }()
		out := command{dir: i.work, isolated: true, exit: want, silentExit: true}.execute(t, exe, mode)
		if err := <-done; err != nil {
			t.Fatal(err)
		}
		if mode == "senml" {
			var rows []struct {
				N, U string
				T, V float64
			}
			if err := json.Unmarshal(out.stdout, &rows); err != nil {
				t.Fatal(err)
			}
			if len(rows) != 2 || rows[0].N != "dev:t" || rows[1].U != "Cel" || rows[0].T != 1700000000 || rows[1].T != 1700000001 || rows[0].V != 21.5 || rows[1].V != 22.25 {
				t.Fatalf("unexpected measurements %s", out.stdout)
			}
		}
		if len(out.stderr) != 0 || (mode != "senml" && len(out.stdout) != 0) {
			t.Fatalf("unexpected output %q %q", out.stdout, out.stderr)
		}
	}
	for _, tc := range []struct {
		name, reply string
		code        int
	}{
		{"udp", "6145123461ff3233", 0},
		{"senml", "6145123461c16eff" + hex.EncodeToString([]byte(`[{"bn":"dev:","bt":1700000000,"bu":"Cel","n":"t","t":1,"v":22.25},{"n":"t","v":21.5}]`)), 0},
		{"wrong-token", "6145123462ff3233", 3},
		{"empty-payload-marker", "6145123461ff", 2},
	} {
		t.Run(tc.name, func(t *testing.T) {
			run(t, packet, tc.name, tc.code, func() error {
				if err := udp.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
					return err
				}
				buf := make([]byte, 1500)
				n, peer, err := udp.ReadFromUDP(buf)
				if err != nil {
					return err
				}
				if hex.EncodeToString(buf[:n]) != "4101123461b474656d70" {
					return fmt.Errorf("unexpected datagram %x", buf[:n])
				}
				reply, err := hex.DecodeString(tc.reply)
				if err != nil {
					return err
				}
				_, err = udp.WriteToUDP(reply, peer)
				return err
			})
		})
	}
	for _, mode := range []string{"tcp", "tls", "missing-csm"} {
		t.Run(mode, func(t *testing.T) {
			want := 0
			if mode == "missing-csm" {
				want = 2
			}
			run(t, stream, mode, want, func() error {
				if err := ln.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
					return err
				}
				c, err := ln.Accept()
				if err != nil {
					return err
				}
				defer c.Close()
				if err = c.SetDeadline(time.Now().Add(10 * time.Second)); err != nil {
					return err
				}
				if mode == "tls" {
					c = tls.Server(c, cfg.Clone())
					defer c.Close()
				}
				expect := func(s string) error {
					want, err := hex.DecodeString(s)
					if err != nil {
						return err
					}
					got := make([]byte, len(want))
					if _, err = io.ReadFull(c, got); err != nil {
						return err
					}
					if !bytes.Equal(got, want) {
						return fmt.Errorf("received %x, expected %x", got, want)
					}
					return nil
				}
				if err = expect("80e1231000004301010c"); err != nil {
					return err
				}
				if mode == "missing-csm" {
					_, err = c.Write([]byte{0, 226})
					return err
				}
				if _, err = c.Write([]byte{0, 225}); err != nil {
					return err
				}
				if err = expect("510161b474656d70"); err != nil {
					return err
				}
				if _, err = c.Write([]byte{0, 0, 0, 226}); err != nil {
					return err
				}
				if err = expect("00e3"); err != nil {
					return err
				}
				for _, fragment := range [][]byte{{0x31}, {69, 'a', 255}, {'2', '3'}} {
					if _, err = c.Write(fragment); err != nil {
						return err
					}
				}
				return nil
			})
		})
	}
}

// Compare all three transport headers at each expansion boundary. Check
// the full body, stream remainder and short final byte inside the program
// to keep the result small even for the 65,805-byte length transition.
func TestCoAPFraming(t *testing.T) {
	const code = `Evaluate line ←
    dims ← (ℤ[2] std.formats.json.Decode std.text.Utf8 line).decoded
    token ← [dims[0]] ▽ [37u8]
    data ← [dims[1]] ▽ [115u8]
    m ← ⟨code: 2, id: 65278, type: "non", token: token, payload: data⟩
    datagram ← (std.coap.Encode m).bytes
    stream ← (std.coap.reliable.Frame m).bytes
    ws ← (std.coap.reliable.WebSocket m).bytes
    Same msg ← (msg.code = 2) ∧ (token ≡ msg.token) ∧ data ≡ msg.payload
    ¬ Same (std.coap.Decode datagram).message : "datagram"
    parsed ← (std.coap.reliable.Read stream , b"next").frame
    (¬ Same parsed.message) ∨ b"next" ≢ parsed.rest : "stream"
    ¬ Same (std.coap.reliable.UnwebSocket ws).message : "websocket"
    1 ≠ (std.coap.reliable.Read ¯1 ↓ stream).need : "truncated"
    count ← (≢ token) + (≢ data) + ≢ ⍸ [0 < ≢ data]
    Header bytes ←
        start ← (≢ bytes) - count
        Suffix _ ←
            0 = ≢ data : token
            token , [255u8] , data
        (Suffix 0) ≢ start ↓ bytes : "payload"
        std.bytes.Hex start ↑ bytes
    (Header datagram) , "/" , (Header stream) , "/" , Header ws
`
	extra := func(size int) (byte, []byte) {
		switch {
		case size < 13:
			return byte(size), nil
		case size < 269:
			return 13, []byte{byte(size - 13)}
		case size < 65805:
			return 14, binary.BigEndian.AppendUint16(nil, uint16(size-269))
		default:
			return 15, binary.BigEndian.AppendUint32(nil, uint32(size-65805))
		}
	}
	var cases, want []string
	for _, token := range []int{0, 1, 8, 9, 12, 13, 268, 269, 65804} {
		tk, ext := extra(token)
		for _, size := range []int{0, 1, 11, 12, 267, 268, 65803, 65804} {
			cases = append(cases, fmt.Sprintf("[%d,%d]", token, size))
			if size != 0 {
				size++ // payload marker
			}
			n, body := extra(size)
			udp := append([]byte{0x50 | tk, 2, 0xfe, 0xfe}, ext...)
			stream := append([]byte{n<<4 | tk}, body...)
			stream = append(append(stream, 2), ext...)
			websocket := append([]byte{tk, 2}, ext...)
			want = append(want, fmt.Sprintf("%x/%x/%x", udp, stream, websocket))
		}
	}
	checkLineApplication(t, code, cases, want)
	t.Logf("verified %d token and payload length pairs", len(cases))
}
