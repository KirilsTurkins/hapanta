//go:build ignore

package main

import (
	"bytes"
	"encoding/binary"
)

type blockCodec struct{}
type archiveWriter struct {
	file        []byte
	base, entry int
	codec       blockCodec
}
type archiveReader struct {
	index, payload []byte
	codec          blockCodec
}

func (blockCodec) encode(out, data []byte) []byte {
	var scratch [256]byte
	pairs := scratch[:0]
	for i := 0; i < len(data); {
		end := i + 1
		for end < len(data) && data[end] == data[i] {
			end++
		}
		pairs = append(pairs, byte(end-i), data[i])
		i = end
	}
	if len(pairs) < 128 {
		return append(append(out, byte(len(pairs)/2)), pairs...)
	}
	return append(append(out, 0), data...)
}

func (blockCodec) decode(src, dst []byte) []byte {
	count := int(src[0])
	if count == 0 {
		copy(dst, src[1:129])
		return src[129:]
	}
	for i := 0; i < count; i++ {
		n := int(src[1+2*i])
		for j := range dst[:n] {
			dst[j] = src[2+2*i]
		}
		dst = dst[n:]
	}
	if len(dst) != 0 {
		panic("bad frame")
	}
	return src[1+2*count:]
}

func newArchive(count int) archiveWriter {
	base := 6 + 4*(count+1)
	header := make([]byte, base)
	copy(header, "HPA2")
	binary.LittleEndian.PutUint16(header[4:], uint16(count))
	return archiveWriter{file: header, base: base, entry: 10}
}

func (w *archiveWriter) add(file []byte) {
	for len(file) > 0 {
		w.file = w.codec.encode(w.file, file[:128])
		file = file[128:]
	}
	binary.LittleEndian.PutUint32(w.file[w.entry:], uint32(len(w.file)-w.base))
	w.entry += 4
}

func openArchive(file []byte) archiveReader {
	if string(file[:4]) != "HPA2" {
		panic("bad archive header")
	}
	base := 6 + 4*(1+int(binary.LittleEndian.Uint16(file[4:])))
	return archiveReader{index: file[6:base], payload: file[base:]}
}
func (r archiveReader) offset(id int) int { return int(binary.LittleEndian.Uint32(r.index[4*id:])) }
func (r archiveReader) restore(id int, dst []byte) {
	src := r.payload[r.offset(id):r.offset(id+1)]
	for len(dst) > 0 {
		src = r.codec.decode(src, dst[:128])
		dst = dst[128:]
	}
	if len(src) > 0 {
		panic("bad file boundary")
	}
}

func verifiedBackup(source []byte) []byte {
	w := newArchive(len(source) / 1024)
	for i := 0; i < len(source); i += 1024 {
		w.add(source[i : i+1024])
	}
	r := openArchive(w.file)
	var restored [1024]byte
	for i := len(r.index)/4 - 2; i >= 0; i-- {
		r.restore(i, restored[:])
		if !bytes.Equal(restored[:], source[i*1024:(i+1)*1024]) {
			panic("backup restore mismatch")
		}
	}
	return w.file
}

func compression(d *Data) []byte { return verifiedBackup(d.raw) }
