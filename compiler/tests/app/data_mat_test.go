package app

import (
	"bytes"
	"compress/zlib"
	"encoding/binary"
	"io"
	"testing"
)

// Use a double matrix with an inline uint8 payload, as emitted by
// MATLAB when the double elements fit in a smaller physical type.
func checkMAT(t *testing.T, encode func(string) []byte, check func(string, []byte, bool)) {
	t.Helper()
	big := make([]byte, 128)
	copy(big, "MATLAB 5.0 MAT-file")
	copy(big[124:], []byte{1, 0, 'M', 'I'})
	for _, word := range []uint32{
		14, 48, // miMATRIX
		6, 8, 6, 0, // mxDOUBLE_CLASS
		5, 8, 2, 2, // dimensions
		0x00010001, 0x78000000, // x
		0x00040002, 0x01030204, // column-major
	} {
		big = binary.BigEndian.AppendUint32(big, word)
	}
	check("matdouble", big, true)
	for _, off := range []int{135, 151, 167, 168, 176} {
		bad := bytes.Clone(big)
		bad[off] ^= 1
		check("badmat", bad, true)
	}

	five := encode("mat5")
	check("mat", five, true)
	le := binary.LittleEndian
	if len(five) < 136 || string(five[126:128]) != "IM" || le.Uint32(five[128:]) != 15 || int(le.Uint32(five[132:])) != len(five)-136 {
		t.Fatal("bad compressed MAT directory")
	}
	reader, err := zlib.NewReader(bytes.NewReader(five[136:]))
	if err != nil {
		t.Fatal(err)
	}
	frame, err := io.ReadAll(io.LimitReader(reader, 1024))
	if err != nil {
		t.Fatal(err)
	}
	if err = reader.Close(); err != nil {
		t.Fatal(err)
	}
	if len(frame) != 88 || le.Uint32(frame) != 14 || le.Uint32(frame[4:]) != 80 ||
		le.Uint32(frame[16:]) != 12 || le.Uint32(frame[32:]) != 2 || le.Uint32(frame[36:]) != 3 ||
		le.Uint32(frame[56:]) != 5 || le.Uint32(frame[60:]) != 24 {
		t.Fatalf("unexpected numeric MAT element %x", frame)
	}
	for i, want := range []uint32{1, 4, 2, 5, 3, 6} {
		if le.Uint32(frame[64+4*i:]) != want {
			t.Fatalf("bad column order at %d", i)
		}
	}
	five[len(five)-1] ^= 1
	check("badmat", five, true)

	seven := encode("mat73")
	check("mat", seven, true)
	if len(seven) < 608 || !bytes.HasPrefix(seven, []byte("MATLAB 7.3 MAT-file")) ||
		string(seven[512:520]) != "\x89HDF\r\n\x1a\n" || le.Uint64(seven[536:]) != 512 ||
		le.Uint64(seven[552:]) != uint64(len(seven)) || !bytes.Contains(seven, []byte("MATLAB_class")) {
		t.Fatal("bad MAT 7.3 user block, class, base address or file extent")
	}
	seven[537] = 0
	check("badmat", seven, true)
}
