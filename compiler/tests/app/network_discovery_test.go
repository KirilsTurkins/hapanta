package app

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"net"
	"path/filepath"
	"strconv"
	"testing"
	"time"
)

// All wire traffic stays on a nonstandard UDP port on loopback. No host
// network settings change, and no address acquisition packets reach a LAN.
func TestLocalDiscovery(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			peer, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer peer.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "discovery.hap")
			flags := []string{"--grant", "argv", "--grant", "network=udp-listen:127.0.0.1:0;send=" + peer.LocalAddr().String() + ";ms=15000;bytes=16384"}
			exe := i.build(t, src, "discovery", append(flags, mode...)...)
			serve := func() error {
				hexBytes := func(s string) []byte {
					raw, e := hex.DecodeString(s)
					if e != nil {
						panic(e)
					}
					return raw
				}
				ssdp := func(name, st string) []byte {
					return []byte(fmt.Sprintf("HTTP/1.1 200 OK\r\nCACHE-CONTROL: max-age=30\r\nEXT:\r\nSERVER: Example/1 UPnP/1.1 demo/1\r\nUSN: uuid:%s::%s\r\nLOCATION: http://192.0.2.3/description.xml\r\nST: %s\r\n\r\n", name, st, st))
				}
				const service = "055f64656d6f045f746370056c6f63616c00"
				const instance = "0474657374" + service
				const host = "027063056c6f63616c00"
				const duid = "0001000a00030001001122334455"
				const server = "0002000600030001abcd"
				const ia = "00030028000000080000001e000000280005001820010db80000000000000000000000010000003c00000078"
				const hints = "000300280000000800000000000000000005001820010db80000000000000000000000010000000000000000"
				const common = "00080002000000060006001700180052"
				var buf [4096]byte
				var bound int
				for step := 0; step < 10; step++ {
					peer.SetDeadline(time.Now().Add(12 * time.Second))
					n, addr, e := peer.ReadFromUDP(buf[:])
					if e != nil {
						return fmt.Errorf("step %d: %w", step, e)
					}
					raw := buf[:n]
					if step == 2 || step == 5 {
						bound = addr.Port
					}
					if step >= 2 && addr.Port != bound {
						return fmt.Errorf("changed client port in step %d", step)
					}
					var replies [][]byte
					switch step {
					case 0:
						if !bytes.HasPrefix(raw, []byte("M-SEARCH * HTTP/1.1\r\n")) || !bytes.Contains(raw, []byte("ST: upnp:rootdevice\r\n")) {
							return fmt.Errorf("SSDP request %q", raw)
						}
						a, b := ssdp("one", "upnp:rootdevice"), ssdp("two", "upnp:rootdevice")
						replies = [][]byte{ssdp("other", "urn:example:other:1"), a, a, b}
					case 1:
						if !bytes.Equal(raw, hexBytes("000000000001000000000000"+service+"000c8001")) {
							return fmt.Errorf("PTR question %x", raw)
						}
						ptr := hexBytes("000084000000000100000000" + service + "000c0001000000780017" + instance)
						records := hexBytes("000084000000000300000000" + instance + "00218001000000780010000000002382" + host + instance + "0010800100000078000100" + host + "00018001000000780004c0000208")
						replies = [][]byte{{1}, ptr, records, records}
					case 2, 3, 4:
						if n != 300 || raw[0] != 1 || binary.BigEndian.Uint32(raw[4:]) != 42 || !bytes.Equal(raw[28:34], hexBytes("001122334455")) || raw[242] != []byte{1, 3, 7}[step-2] {
							return fmt.Errorf("DHCPv4 step %d %x", step, raw)
						}
						if step == 4 {
							if !bytes.Equal(raw[12:16], []byte{192, 0, 2, 9}) {
								return fmt.Errorf("missing ciaddr")
							}
							continue
						}
						if step == 3 && !bytes.Contains(raw[243:], []byte{50, 4, 192, 0, 2, 9, 54, 4, 192, 0, 2, 1}) {
							return fmt.Errorf("DHCP request lost its server")
						}
						offer := bytes.Clone(raw[:243])
						offer[0] = 2
						offer[242] = []byte{2, 5}[step-2]
						copy(offer[16:], []byte{192, 0, 2, 9})
						replies = [][]byte{append(offer, 54, 4, 192, 0, 2, 1, 51, 4, 0, 0, 2, 88, 255)}
					case 5:
						if !bytes.Equal(raw, hexBytes("0100002a"+duid+"0003000c000000080000000000000000"+common)) {
							return fmt.Errorf("Solicit %x", raw)
						}
						replies = [][]byte{hexBytes("0200002a" + duid + server + ia + "00070001ff")}
					case 6:
						if !bytes.Equal(raw, hexBytes("0300002b"+duid+server+hints+common)) {
							return fmt.Errorf("Request %x", raw)
						}
						replies = [][]byte{hexBytes("0700002b" + duid + server + ia)}
					case 7:
						if !bytes.Equal(raw, hexBytes("0500002c"+duid+server+hints+"00080002007800060006001700180052")) {
							return fmt.Errorf("Renew %x", raw)
						}
						replies = [][]byte{hexBytes("0700002c" + duid + server + ia)}
					case 8:
						if !bytes.Equal(raw, hexBytes("0800002d"+duid+server+hints+"000800020000")) {
							return fmt.Errorf("Release %x", raw)
						}
					case 9:
						if !bytes.Equal(raw, hexBytes("0b00002e000800020000000600080017001800200053")) {
							return fmt.Errorf("Information-request %x", raw)
						}
						// A mismatched transaction cannot replace the stateless parameters.
						replies = [][]byte{hexBytes("0700002f" + server + "00200004000004b0")}
					}
					for _, data := range replies {
						if _, e = peer.WriteToUDP(data, addr); e != nil {
							return e
						}
					}
				}
				return nil
			}
			done := make(chan error, 1)
			go func() { done <- serve() }()
			defer func() {
				peer.Close()
				if e := <-done; e != nil {
					t.Error(e)
				}
			}()
			out, stderr := i.invoke(t, exe, "", 0, strconv.Itoa(peer.LocalAddr().(*net.UDPAddr).Port))
			if out != "" || stderr != "" {
				t.Fatalf("%q %q", out, stderr)
			}
		})
	}
}
