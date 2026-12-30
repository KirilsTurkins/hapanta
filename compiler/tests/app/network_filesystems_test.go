package app

import (
	"bytes"
	"crypto/hmac"
	"crypto/sha256"
	"encoding/binary"
	"fmt"
	"io"
	"net"
	"path/filepath"
	"testing"
	"time"
)

// Check sequencing, short replies, the stable-write verifier and opaque
// directory cookies without relying on the library's XDR implementation.
func serveNFSFiles(c net.Conn, read func(net.Conn, uint32) ([]byte, error)) error {
	defer c.Close()
	be := binary.BigEndian
	words := func(v ...uint32) []byte {
		data := make([]byte, 0, len(v)*4)
		for _, x := range v {
			data = be.AppendUint32(data, x)
		}
		return data
	}
	opaque := func(s string) []byte {
		return append(append(words(uint32(len(s))), s...), make([]byte, -len(s)&3)...)
	}
	for i, op := range []uint32{1, 6, 6, 7, 7, 21, 17, 17, 0} {
		xid := uint32(i - 2)
		want := words(xid, 0, 2, 100003, 3, op, 0, 0, 0, 0)
		if op != 0 {
			handle := "obj"
			if op == 17 {
				handle = "dir"
			}
			want = append(want, opaque(handle)...)
		}
		out := words(xid, 1, 0, 0, 0, 0)
		switch i {
		case 0:
			out = append(out, words(13)...)
		case 1, 2:
			offset, data, eof := uint32(3), "ab", uint32(0)
			if i == 2 {
				offset, data, eof = 5, "cde", 1
			}
			want = append(want, words(0, offset, 4)...)
			out = append(out, words(0, 0, uint32(len(data)), eof)...)
			out = append(out, opaque(data)...)
		case 3, 4:
			offset, data, count := uint32(7), "nex", uint32(1)
			if i == 4 {
				offset, data, count = 8, "ext", 3
			}
			want = append(want, words(0, offset, 3, 0)...)
			want = append(want, opaque(data)...)
			out = append(out, words(0, 0, 0, count, 0)...)
			out = append(out, "server01"...)
		case 5:
			want = append(want, words(0, 7, 4)...)
			out = append(out, words(0, 0, 0)...)
			out = append(out, "server01"...)
		case 6, 7:
			name, eof := "one", uint32(0)
			if i == 6 {
				want = append(want, words(0, 0, 0, 0)...)
			} else {
				name, eof = "two", 1
				want = append(want, words(17, 8)...)
				want = append(want, "cookie01"...)
			}
			want = append(want, words(256, 1024)...)
			out = append(out, words(0, 0)...)
			out = append(out, "cookie01"...)
			out = append(out, words(1, 0, uint32(i))...)
			out = append(out, opaque(name)...)
			out = append(out, words(17, uint32(i+2), 0, 1)...)
			out = append(out, opaque(name)...)
			out = append(out, words(0, eof)...)
		case 8:
			be.PutUint32(out, xid+1)
		}
		got, err := read(c, 1<<31)
		if err != nil || !bytes.Equal(got, want) {
			return fmt.Errorf("NFS step %d got %x want %x (%v)", i, got, want, err)
		}
		if _, err = c.Write(append(words(1<<31|uint32(len(out))), out...)); err != nil {
			return err
		}
	}
	var extra [1]byte
	if n, err := c.Read(extra[:]); n != 0 || err != io.EOF {
		return fmt.Errorf("NFS connection reused after XID mismatch, n=%d err=%v", n, err)
	}
	return nil
}

// Script both authenticated share setup and lower-level file I/O.
// The peer independently verifies RPC record marks and SMB MACs.
func TestNetworkFilesystems(t *testing.T) {
	for index, mode := range bothModes {
		t.Run(fmt.Sprintf("mode%d", index), func(t *testing.T) {
			i := installed(t)
			ln, err := net.ListenTCP("tcp4", &net.TCPAddr{IP: net.IPv4(127, 0, 0, 1)})
			if err != nil {
				t.Fatal(err)
			}
			defer ln.Close()
			src := filepath.Join(i.root, "library", "tests", "fixtures", "network", "filesystems.hap")
			exe := i.build(t, src, "filesystems", append([]string{"--grant", "network=connect:" + ln.Addr().String() + ";ms=9000"}, mode...)...)
			be, le := binary.BigEndian, binary.LittleEndian
			sign := func(p []byte) []byte {
				mac := hmac.New(sha256.New, bytes.Repeat([]byte{42}, 16))
				mac.Write(p[:48])
				mac.Write(make([]byte, 16))
				mac.Write(p[64:])
				return mac.Sum(nil)[:16]
			}
			read := func(c net.Conn, mask uint32) ([]byte, error) {
				var head [4]byte
				if _, e := io.ReadFull(c, head[:]); e != nil {
					return nil, e
				}
				n := be.Uint32(head[:]) ^ mask
				if n > 65536 {
					return nil, fmt.Errorf("frame length %d", n)
				}
				packet := make([]byte, n)
				_, e := io.ReadFull(c, packet)
				return packet, e
			}
			send := func(c net.Conn, p []byte) error {
				_, e := c.Write(append(be.AppendUint32(nil, uint32(len(p))), p...))
				return e
			}
			// Check a complete two-step SPNEGO exchange and signed disk share.
			share := func(c net.Conn, corrupt bool) error {
				defer c.Close()
				commands := []uint16{0, 1, 1, 3, 5, 5, 8, 6, 4, 2}
				file := bytes.Repeat([]byte{25}, 16)
				for id, code := range commands {
					p, err := read(c, 0)
					if err != nil {
						return fmt.Errorf("share command %d: %w", id, err)
					}
					if len(p) < 68 || le.Uint64(p[24:]) != uint64(id) || le.Uint16(p[12:]) != code || le.Uint16(p[14:]) != 1 {
						return fmt.Errorf("header id=%d size=%d", id, len(p))
					}
					if id >= 1 && le.Uint16(p[6:]) != 1 {
						return fmt.Errorf("credit charge %d", id)
					}
					session, tree := uint64(0), uint32(0)
					if id >= 2 {
						session = 7
					}
					if id >= 4 && id <= 8 {
						tree = 5
					}
					if le.Uint64(p[40:]) != session || le.Uint32(p[36:]) != tree {
						return fmt.Errorf("session or tree %d", id)
					}
					if id >= 3 {
						if le.Uint32(p[16:]) != 8 || !hmac.Equal(sign(p), p[48:64]) {
							return fmt.Errorf("unsigned share call %d", id)
						}
					} else if le.Uint32(p[16:]) != 0 || !bytes.Equal(p[48:64], make([]byte, 16)) {
						return fmt.Errorf("premature signing %d", id)
					}
					r := append([]byte(nil), p[:64]...)
					le.PutUint32(r[16:], 1)
					size := func(n int, field uint16) {
						r = append(r, make([]byte, n)...)
						le.PutUint16(r[64:], field)
					}
					switch id {
					case 0:
						if len(p) != 102 || le.Uint16(p[100:]) != 528 || le.Uint16(p[68:]) != 3 {
							return fmt.Errorf("dialect")
						}
						size(64, 65)
						le.PutUint16(r[66:], 1)
						le.PutUint16(r[68:], 528)
						le.PutUint32(r[88:], 4)
						for _, i := range []int{92, 96, 100} {
							le.PutUint32(r[i:], 65536)
						}
						le.PutUint16(r[120:], 128)
						le.PutUint16(r[122:], 5)
						r = append(r, "hello"...)
					case 1, 2:
						want, token := "first", "challenge"
						if id == 2 {
							want, token = "second", "final"
						}
						if len(p) != 88+len(want) || le.Uint16(p[64:]) != 25 || p[67]&2 == 0 || le.Uint16(p[76:]) != 88 || int(le.Uint16(p[78:])) != len(want) || string(p[88:]) != want {
							return fmt.Errorf("setup %d", id)
						}
						size(8, 9)
						le.PutUint64(r[40:], 7)
						le.PutUint16(r[68:], 72)
						le.PutUint16(r[70:], uint16(len(token)))
						r = append(r, token...)
						if id == 1 {
							le.PutUint32(r[8:], 0xc0000016)
						}
					case 3:
						path := []byte{}
						for _, v := range "\\\\loopback\\docs" {
							path = le.AppendUint16(path, uint16(v))
						}
						if len(p) < 72 || !bytes.Equal(p[72:], path) {
							return fmt.Errorf("share name")
						}
						le.PutUint32(r[36:], 5)
						size(16, 16)
						r[66] = 1
					case 4:
						// An authenticated server error consumes an ID but leaves the share usable.
						le.PutUint32(r[8:], 0xc0000034)
						size(9, 9)
					case 5:
						if len(p) != 128 || string(p[120:]) != "n\x00o\x00t\x00e\x00" {
							return fmt.Errorf("open")
						}
						size(88, 89)
						le.PutUint64(r[112:], 6)
						copy(r[128:], file)
					case 6:
						if len(p) != 113 || !bytes.Equal(p[80:96], file) || le.Uint32(p[68:]) != 6 {
							return fmt.Errorf("read")
						}
						size(16, 17)
						r[66] = 80
						le.PutUint32(r[68:], 6)
						r = append(r, "stored"...)
					case 7:
						if len(p) != 88 || !bytes.Equal(p[72:], file) {
							return fmt.Errorf("close")
						}
						size(60, 60)
					default:
						size(4, 4)
					}
					if id >= 2 {
						le.PutUint32(r[16:], 9)
						copy(r[48:64], sign(r))
					}
					if id == 2 && corrupt {
						r[48] ^= 1
						if err = send(c, r); err != nil {
							return err
						}
						var scratch [1]byte
						if n, err := c.Read(scratch[:]); n != 0 || err != io.EOF {
							return fmt.Errorf("client continued after signature failure: %v", err)
						}
						return nil
					}
					if err = send(c, r); err != nil {
						return err
					}
				}
				return nil
			}
			serve := func() error {
				deadline := time.Now().Add(45 * time.Second)
				ln.SetDeadline(deadline)
				files, err := ln.Accept()
				if err != nil {
					return err
				}
				files.SetDeadline(deadline)
				if err = serveNFSFiles(files, read); err != nil {
					return err
				}
				for _, corrupt := range []bool{true, false} {
					c, e := ln.Accept()
					if e != nil {
						return e
					}
					c.SetDeadline(deadline)
					if e = share(c, corrupt); e != nil {
						return e
					}
				}
				rpc, e := ln.Accept()
				if e != nil {
					return e
				}
				rpc.SetDeadline(deadline)
				defer rpc.Close()
				p, e := read(rpc, 1<<31)
				if e != nil {
					return e
				}
				if len(p) != 60 || be.Uint32(p) != 42 || be.Uint32(p[12:]) != 100003 || be.Uint32(p[20:]) != 6 || string(p[44:48]) != "obj\x00" || be.Uint64(p[48:]) != 17 || be.Uint32(p[56:]) != 3 {
					return fmt.Errorf("RPC %x", p)
				}
				body := make([]byte, 44)
				be.PutUint32(body, 42)
				be.PutUint32(body[4:], 1)
				be.PutUint32(body[32:], 3)
				be.PutUint32(body[36:], 1)
				be.PutUint32(body[40:], 3)
				body = append(body, "abc\x00"...)
				if e = send(rpc, body[:9]); e != nil {
					return e
				}
				if _, e = rpc.Write(append(be.AppendUint32(nil, 1<<31|uint32(len(body)-9)), body[9:]...)); e != nil {
					return e
				}
				c, e := ln.Accept()
				if e != nil {
					return e
				}
				defer c.Close()
				c.SetDeadline(deadline)
				req, e := read(c, 0)
				if e != nil {
					return e
				}
				if len(req) != 102 || le.Uint16(req[100:]) != 528 || le.Uint16(req[68:]) != 3 {
					return fmt.Errorf("negotiate %x", req)
				}
				answer := append([]byte(nil), req[:64]...)
				le.PutUint32(answer[16:], 1)
				answer = append(answer, make([]byte, 64)...)
				le.PutUint16(answer[64:], 65)
				le.PutUint16(answer[66:], 3)
				le.PutUint16(answer[68:], 528)
				le.PutUint32(answer[92:], 65536)
				le.PutUint32(answer[96:], 65536)
				le.PutUint32(answer[100:], 65536)
				if e = send(c, answer); e != nil {
					return e
				}
				for id := 2; id <= 3; id++ {
					req, e = read(c, 0)
					if e != nil {
						return e
					}
					if len(req) != 113 || le.Uint16(req[12:]) != 8 || le.Uint64(req[24:]) != uint64(id) || le.Uint64(req[72:]) != 1 || !hmac.Equal(req[48:64], sign(req)) {
						return fmt.Errorf("signed read %x", req)
					}
					answer = append([]byte(nil), req[:64]...)
					le.PutUint32(answer[16:], 9)
					answer = append(answer, make([]byte, 16)...)
					le.PutUint16(answer[64:], 17)
					answer[66] = 80
					le.PutUint32(answer[68:], 3)
					answer = append(answer, "abc"...)
					copy(answer[48:64], sign(answer))
					if id == 3 {
						answer[80] ^= 1
					}
					if e = send(c, answer); e != nil {
						return e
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

// Build RPC markers and signed directory records independently of the
// library's byte and collection helpers. Keep the next record in the input.
func TestShareRecords(t *testing.T) {
	const code = `Evaluate line ←
    data ← (std.bytes.Unhex line).bytes
    Nfs _ ←
        result ← std.net.nfs.Unframe data
        ("limit" ⍙ result).exists : "limit"
        frame ← result.frame
        (std.bytes.Hex frame.bytes) , "/" , std.bytes.Hex frame.rest
    data[0] ≠ 254u8 : Nfs 0
    req ← ⟨operation: "queryDirectory", id: 2, tree: 5, session: 7, key: b"0123456789abcdef"⟩
    result ← req std.net.smb.Reply data
    ("invalid" ⍙ result).exists : "invalid"
    ("unauthenticated" ⍙ result).exists : "unauthenticated"
    entries ← result.reply.result.entries
    (std.text.Show +/ entries.index) , "/" , "" std.text.Join entries.name
`
	var rows, want []string
	for _, count := range []int{1, 2, 3, 7, 8, 31, 100, 191, 192, 193, 512, 1023, 1024, 1025} {
		var wire, body []byte
		for i := 0; i < count; i++ {
			n := uint32((i*3 + count) % 7)
			marker := n
			if i == count-1 {
				marker |= 1 << 31
			}
			wire = binary.BigEndian.AppendUint32(wire, marker)
			d := bytes.Repeat([]byte{byte(i)}, int(n))
			wire = append(wire, d...)
			body = append(body, d...)
		}
		wire = append(wire, 128, 0, 0, 0)
		rows = append(rows, fmt.Sprintf("%x", wire))
		answer := fmt.Sprintf("%x/80000000", body)
		if count > 1024 {
			answer = "limit"
		}
		want = append(want, answer)
	}
	le := binary.LittleEndian
	for _, count := range []int{1, 2, 3, 8, 32, 63, 128, 255, 257, 512} {
		raw := make([]byte, 72+16*count)
		copy(raw, "\xfeSMB")
		le.PutUint16(raw[4:], 64)
		le.PutUint16(raw[12:], 14)
		le.PutUint32(raw[16:], 9)
		le.PutUint64(raw[24:], 2)
		le.PutUint32(raw[36:], 5)
		le.PutUint64(raw[40:], 7)
		le.PutUint16(raw[64:], 9)
		le.PutUint16(raw[66:], 72)
		le.PutUint32(raw[68:], uint32(len(raw)-72))
		var letters []byte
		for j := 0; j < count; j++ {
			record := raw[72+j*16:]
			if j+1 < count {
				le.PutUint32(record, 16)
			}
			le.PutUint32(record[4:], uint32(j+1))
			le.PutUint32(record[8:], 2)
			record[12] = byte(65 + j%26)
			letters = append(letters, record[12])
		}
		sign := func() {
			clear(raw[48:64])
			h := hmac.New(sha256.New, []byte("0123456789abcdef"))
			h.Write(raw)
			copy(raw[48:64], h.Sum(nil)[:16])
			rows = append(rows, fmt.Sprintf("%x", raw))
		}
		sign()
		want = append(want, fmt.Sprintf("%d/%s", count*(count+1)/2, letters))
		raw[72] = 3
		rows = append(rows, fmt.Sprintf("%x", raw))
		want = append(want, "unauthenticated")
		sign()
		want = append(want, "invalid")
	}
	checkLineApplication(t, code, rows, want)
	t.Logf("verified %d stream fragments and signed directory responses", len(rows))
}
