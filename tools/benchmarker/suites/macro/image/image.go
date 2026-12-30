//go:build ignore

package main

import "fmt"

type pgmReader struct{ data []byte }
type grayFrame struct {
	width, height int
	pixels        []byte
}
type lightMap struct {
	width, height, total int
	levels               []int32
}
type contactSheet struct {
	width, height int
	pixels        []byte
}

func (r *pgmReader) dimension(delimiter byte) int {
	v := 0
	for r.data[0] != delimiter {
		v = 10*v + int(r.data[0]-'0')
		r.data = r.data[1:]
	}
	r.data = r.data[1:]
	return v
}

func (r *pgmReader) next() grayFrame {
	r.data = r.data[3:]
	w, h := r.dimension(' '), r.dimension('\n')
	r.data = r.data[4:]
	frame := grayFrame{w, h, r.data[:w*h]}
	r.data = r.data[w*h:]
	return frame
}

func (f grayFrame) preview() lightMap {
	w, h := f.width/2, f.height/2
	m := lightMap{width: w, height: h, levels: make([]int32, w*h)}
	for y := 0; y < h; y++ {
		for x := 0; x < w; x++ {
			p := f.pixels[2*(y*f.width+x):]
			level := int(p[0]) + int(p[1]) + int(p[f.width]) + int(p[f.width+1])
			m.levels[y*w+x] = int32(level)
			m.total += level
		}
	}
	return m
}

func (m lightMap) threshold(i int) byte {
	if int(m.levels[i])*len(m.levels) >= m.total {
		return 255
	}
	return 0
}

func (s *contactSheet) place(slot int, m lightMap) {
	if s.pixels == nil {
		s.width, s.height = 4*m.width, 4*m.height
		s.pixels = make([]byte, s.width*s.height)
	}
	origin := (slot/4)*m.height*s.width + (slot%4)*m.width
	for y := 0; y < m.height; y++ {
		for x := 0; x < m.width; x++ {
			s.pixels[origin+y*s.width+x] = m.threshold(y*m.width + x)
		}
	}
}

func (s *contactSheet) encode() []byte {
	header := fmt.Appendf(nil, "P5\n%d %d\n255\n", s.width, s.height)
	return append(header, s.pixels...)
}

func image(d *Data) []byte {
	input := pgmReader{d.raw}
	var sheet contactSheet
	for slot := 0; slot < 16; slot++ {
		sheet.place(slot, input.next().preview())
	}
	return sheet.encode()
}
