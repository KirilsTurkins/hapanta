package app

import (
	"bytes"
	"compress/gzip"
	"crypto/sha1"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"hash/crc32"
	"strings"
	"testing"
)

// Assemble the peer's bytes with Go primitives so writer and reader cannot
// silently agree on the same length, endian, checksum or escaping error.
func TestBrokerProtocols(t *testing.T) {
	env := installed(t)
	exe := env.build(t, "library/tests/fixtures/messaging/brokers.hap", "broker", "--grant", "argv", "--grant", "stdout")
	invoke := func(t *testing.T, args ...string) string {
		t.Helper()
		out, err := env.invoke(t, exe, "", 0, args...)
		if err != "" {
			t.Fatal(err)
		}
		return strings.TrimSpace(out)
	}
	first := sha256.Sum256([]byte("fixture"))
	second := sha256.Sum256(first[:])
	mask := sha256.Sum256(append(second[:], []byte("01234567890123456789")...))
	mysql := []byte{32, 0, 0, 4}
	for i, v := range first {
		mysql = append(mysql, v^mask[i])
	}
	legacy := sha1.Sum([]byte("fixture"))
	legacySecond := sha1.Sum(legacy[:])
	legacyMask := sha1.Sum(append([]byte("01234567890123456789"), legacySecond[:]...))
	mysqlNative := []byte{20, 0, 0, 4}
	for i, v := range legacy {
		mysqlNative = append(mysqlNative, v^legacyMask[i])
	}
	mqtt := binary.AppendUvarint([]byte{0x32}, 129)
	mqtt = append(mqtt, 0, 1, 'a', 0, 5, 0)
	mqtt = append(mqtt, bytes.Repeat([]byte("x"), 123)...)
	kafka := []byte{0, 18, 0, 3, 0, 0, 0, 8, 0, 3, 'a', 'p', 'p', 0, 8}
	kafka = append(kafka, "hapanta"...)
	kafka = append(kafka, 2, '1', 0)
	kafka = append(binary.BigEndian.AppendUint32(nil, uint32(len(kafka))), kafka...)
	batch := make([]byte, 61)
	binary.BigEndian.PutUint32(batch[12:], ^uint32(0))
	batch[16] = 2
	binary.BigEndian.PutUint64(batch[27:], 1000)
	binary.BigEndian.PutUint64(batch[35:], 1000)
	for i := 43; i < 57; i++ {
		batch[i] = 255
	}
	batch[60] = 1
	batch = append(batch, 16, 0, 0, 0, 2, 'k', 2, 'v', 0)
	binary.BigEndian.PutUint32(batch[8:], uint32(len(batch)-12))
	binary.BigEndian.PutUint32(batch[17:], crc32.Checksum(batch[21:], crc32.MakeTable(crc32.Castagnoli)))
	t.Run("gzip interoperability", func(t *testing.T) {
		var stream bytes.Buffer
		writer := gzip.NewWriter(&stream)
		if _, err := writer.Write(batch[61:]); err != nil {
			t.Fatal(err)
		}
		if err := writer.Close(); err != nil {
			t.Fatal(err)
		}
		packet := append(bytes.Clone(batch[:61]), stream.Bytes()...)
		packet[22] = 1
		binary.BigEndian.PutUint32(packet[8:], uint32(len(packet)-12))
		for _, want := range []string{"ok", "rejected"} {
			// Recompute the outer CRC even for a damaged gzip trailer.
			binary.BigEndian.PutUint32(packet[17:], crc32.Checksum(packet[21:], crc32.MakeTable(crc32.Castagnoli)))
			if got := invoke(t, "batch", hex.EncodeToString(packet)); got != want {
				t.Fatalf("gzip: %s, want %s", got, want)
			}
			packet[len(packet)-8] ^= 1
		}
	})
	damaged := bytes.Clone(batch)
	damaged[62] ^= 1
	cases := []struct {
		name                   string
		output, input, invalid []byte
	}{
		{"redis", []byte("*3\r\n$3\r\nSET\r\n$3\r\nkey\r\n$2\r\n\x00\xff\r\n"), []byte("%1\r\n+a\r\n#t\r\n"), []byte("#x\r\n")},
		{"stomp", []byte("SEND\ndestination:/q\\ca\ncontent-length:2\n\n\x00\xff\x00"), []byte("ACK\r\nid:7\r\n\r\n\x00"), []byte("ACK\nid:\\y\n\n\x00")},
		{"mqtt", mqtt, []byte{0x20, 3, 0, 0, 0}, []byte{0xc0, 0x80, 0}},
		{"mysql", mysql, []byte{1, 0, 0, 4, 0x0e}, []byte{1, 0, 0, 5, 0x0e}},
		{"mysql-native", mysqlNative, mysqlNative, []byte{0, 0, 0, 3}},
		{"amqp", []byte{0, 0, 0, 17, 2, 0, 0, 0, 0, 0x53, 0x10, 0xc0, 4, 1, 0xa1, 1, 'c'}, []byte{0, 0, 0, 8, 2, 0, 0, 0}, []byte{0, 0, 0, 8, 1, 0, 0, 0}},
		{"amqp091", []byte{1, 0, 2, 0, 0, 0, 13, 0, 60, 0, 80, 0, 0, 0, 0, 0, 0, 0, 123, 1, 0xce}, []byte{8, 0, 0, 0, 0, 0, 0, 0xce}, []byte{8, 0, 0, 0, 0, 0, 0, 0}},
		{"kafka", kafka, kafka, []byte{0xff, 0xff, 0xff, 0xff}},
		{"batch", batch, batch, damaged},
	}
	for _, c := range cases {
		t.Run(c.name, func(t *testing.T) {
			raw, err := hex.DecodeString(invoke(t, c.name))
			if err != nil || !bytes.Equal(raw, c.output) {
				t.Fatalf("got %x, want %x (%v)", raw, c.output, err)
			}
			for _, sample := range []struct {
				data []byte
				want string
			}{{c.input, "ok"}, {c.input[:len(c.input)-1], "rejected"}, {c.invalid, "rejected"}} {
				if got := invoke(t, c.name, hex.EncodeToString(sample.data)); got != sample.want {
					t.Errorf("%x: %s, want %s", sample.data, got, sample.want)
				}
			}
		})
	}
}
