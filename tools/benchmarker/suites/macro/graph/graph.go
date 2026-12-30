//go:build ignore

package main

import "encoding/binary"

type tripRequest struct{ from, to, closed uint16 }

func (q tripRequest) slot() int {
	return (31*int(q.from) + 7*int(q.to) + int(q.closed)) % 64
}

type timetableReader struct{ raw []byte }

func (r *timetableReader) word() uint16 {
	v := binary.LittleEndian.Uint16(r.raw)
	r.raw = r.raw[2:]
	return v
}

type transitMap [][4]uint16

func (r *timetableReader) load() transitMap {
	network := make(transitMap, r.word())
	for i := range network {
		for j := range network[i] {
			network[i][j] = r.word()
		}
	}
	return network
}

type routePlanner struct {
	network        transitMap
	parents, queue []uint16
}

func (p *routePlanner) route(q tripRequest) []uint16 {
	if q.from == q.closed || q.to == q.closed {
		return nil
	}
	for i := range p.parents {
		p.parents[i] = 65535
	}
	p.parents[q.from] = q.from
	p.queue = append(p.queue[:0], q.from)
	for i := 0; i < len(p.queue); i++ {
		v := p.queue[i]
		if v == q.to {
			return p.trace(q)
		}
		for _, next := range p.network[v] {
			if next != q.closed && p.parents[next] == 65535 {
				p.parents[next] = v
				p.queue = append(p.queue, next)
			}
		}
	}
	return nil
}

func (p *routePlanner) trace(q tripRequest) []uint16 {
	path := p.queue[:0]
	for v := q.to; ; v = p.parents[v] {
		path = append(path, v)
		if v == q.from {
			break
		}
	}
	for i, j := 0, len(path)-1; i < j; i, j = i+1, j-1 {
		path[i], path[j] = path[j], path[i]
	}
	return path
}

type routeCacheEntry struct {
	request    tripRequest
	start, end int
}
type journeyService struct {
	planner  routePlanner
	cache    [64]routeCacheEntry
	manifest []byte
}

func (s *journeyService) serve(q tripRequest) {
	hit := &s.cache[q.slot()]
	if hit.end > 0 && hit.request == q {
		s.manifest = append(s.manifest, s.manifest[hit.start:hit.end]...)
		return
	}
	path := s.planner.route(q)
	start := len(s.manifest)
	for _, x := range []uint16{q.from, q.to, q.closed, uint16(len(path))} {
		s.manifest = binary.LittleEndian.AppendUint16(s.manifest, x)
	}
	for _, v := range path {
		s.manifest = binary.LittleEndian.AppendUint16(s.manifest, v)
	}
	*hit = routeCacheEntry{q, start, len(s.manifest)}
}

func graph(d *Data) []byte {
	r := timetableReader{d.raw}
	network := r.load()
	service := journeyService{planner: routePlanner{network, make([]uint16, len(network)), make([]uint16, 0, len(network))}}
	for len(r.raw) > 0 {
		service.serve(tripRequest{r.word(), r.word(), r.word()})
	}
	return service.manifest
}
