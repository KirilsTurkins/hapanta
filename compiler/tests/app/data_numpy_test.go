package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"testing"
)

// Use a header with a different spelling of quotes and dictionary order
// from the writer. Each Fortran record contains a C-order 2-vector.
func numpyRecords(tag string, order binary.AppendByteOrder) []byte {
	fields := fmt.Sprintf(`{"shape":(2, 3), "fortran_order":True,"descr":[("id","|u1"),("","|V3"),("accel","%s",(2,)),("","|V4")]}`, tag)
	b := []byte("\x93NUMPY\x02\x00")
	b = binary.LittleEndian.AppendUint32(b, 180)
	b = append(b, fields...)
	b = append(b, bytes.Repeat([]byte{' '}, 191-len(b))...)
	b = append(b, '\n')
	for _, id := range []byte{1, 4, 2, 5, 3, 6} {
		b = append(b, id, 0, 0, 0)
		b = order.AppendUint16(b, uint16(2*id-2))
		b = order.AppendUint16(b, uint16(2*id-1))
		b = append(b, 0, 0, 0, 0)
	}
	return b
}

func checkNumPy(t *testing.T, data []byte, check func(string, []byte, bool)) {
	t.Helper()
	want := numpyRecords("<i2", binary.LittleEndian)
	if len(data) < 82 || data[6] != 1 || !bytes.Equal(data[len(data)-72:], want[192:]) ||
		!bytes.Contains(data, []byte("('accel', '<i2', (2,))")) || !bytes.Contains(data, []byte("('', '|V4')")) {
		t.Fatalf("unexpected Fortran compound record %x", data)
	}
	check("npyrecords", data, true)
	check("npyrecords", numpyRecords(">i2", binary.BigEndian), true)
	check("badnpy", data[:len(data)-1], true)
	check("badnpy", numpyRecords("|O", binary.LittleEndian), true)
	check("badnpy", numpyRecords("|i2", binary.BigEndian), true)
	// An unpaired surrogate and a field-name injection cannot introduce
	// extra items into the literal grammar.
	check("badnpy", numpyRecords(`\ud800`, binary.LittleEndian), true)
	check("badnpy", numpyRecords(`<i2"),("id",">i2`, binary.LittleEndian), true)
}
