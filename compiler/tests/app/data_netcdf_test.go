package app

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"testing"
)

// The fixed scalar is declared between two record variables. It occupies
// the first data position. Offsets in the header point at the first slab.
func netcdfRecords(version byte, gap int) ([]byte, []int) {
	be := binary.BigEndian
	b := []byte{'C', 'D', 'F', version}
	w := func(n uint32) { b = be.AppendUint32(b, n) }
	count := func(n int) {
		if version == 5 {
			w(0)
		}
		w(uint32(n))
	}
	word := func(s string) {
		count(len(s))
		b = append(b, s...)
		for len(b)%4 != 0 {
			b = append(b, 0)
		}
	}
	list := func(tag uint32, n int) { w(tag); count(n) }
	count(2)
	list(10, 2)
	word("time")
	count(0)
	word("site")
	count(3)
	list(0, 0)
	list(11, 3)
	var offsets []int
	variable := func(name string, ids []int, tag uint32, size int) {
		word(name)
		count(len(ids))
		for _, id := range ids {
			count(id)
		}
		if name == "scale" {
			list(12, 1)
			word("units")
			w(2)
			word("mg")
		} else {
			list(0, 0)
		}
		w(tag)
		count(size)
		if version != 1 {
			w(0)
		}
		offsets = append(offsets, len(b))
		w(0)
	}
	variable("x", []int{0, 1}, 4, 12)
	variable("scale", nil, 6, 8)
	variable("seen", []int{0}, 3, 4)
	b = append(b, make([]byte, gap)...)
	for i, delta := range []int{8, 0, 20} {
		be.PutUint32(b[offsets[i]:], uint32(len(b)+delta))
	}
	b = be.AppendUint64(b, 0x3ff8000000000000) // 1.5
	for j, last := range []uint32{0xfffe0000, 0x00030000} {
		for k := 1; k <= 3; k++ {
			w(uint32(3*j + k))
		}
		w(last)
	}
	return b, offsets
}

func checkNetCDF(t *testing.T, encode func(string) []byte, check func(string, []byte, bool)) {
	t.Helper()
	for _, v := range []byte{1, 2, 5} {
		mode := fmt.Sprintf("cdf%d", v)
		want, offsets := netcdfRecords(v, 0)
		if got := encode(mode); !bytes.Equal(got, want) {
			t.Fatalf("CDF-%d record layout = %x, expected %x", v, got, want)
		}
		reserved, _ := netcdfRecords(v, 32)
		check(mode, reserved, true)
		check("badcdf", want[:len(want)-1], true)
		check("badcdf", append(bytes.Clone(want), 0), true)
		// Aligned yet overlapping fields, or an offset inside the header.
		for _, off := range offsets {
			broken := bytes.Clone(want)
			binary.BigEndian.PutUint32(broken[off:], uint32(len(broken)-40))
			if off == offsets[1] {
				binary.BigEndian.PutUint32(broken[off:], 32)
			}
			check("badcdf", broken, true)
		}
		if v > 1 {
			broken := bytes.Clone(want)
			broken[offsets[0]-1] = 1
			check("badcdf", broken, true)
		}
	}
}
