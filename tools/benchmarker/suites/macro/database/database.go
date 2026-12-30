//go:build ignore

package main

import "encoding/binary"

type transfer struct {
	from, to byte
	amount   uint16
}
type transaction struct {
	commit   bool
	postings [3]transfer
}
type journal struct{ pending []byte }

func (j *journal) next() transaction {
	p := j.pending[:10]
	j.pending = j.pending[10:]
	tx := transaction{commit: p[0] != 0}
	for i := range tx.postings {
		at := 1 + 3*i
		tx.postings[i] = transfer{p[at], p[at+1], uint16(p[at+2])}
	}
	return tx
}

type accountStore struct{ balances [64]uint16 }
type checkpoint [128]byte

func (s *accountStore) post(p transfer) bool {
	if s.balances[p.from] < p.amount {
		return false
	}
	s.balances[p.from] -= p.amount
	s.balances[p.to] += p.amount
	return true
}

func (tx transaction) apply(store *accountStore) bool {
	staged := *store
	for _, p := range tx.postings {
		if !staged.post(p) {
			return false
		}
	}
	if tx.commit {
		*store = staged
	}
	return tx.commit
}

func (s *accountStore) snapshot() checkpoint {
	var encoded checkpoint
	for i, v := range s.balances {
		binary.LittleEndian.PutUint16(encoded[2*i:], v)
	}
	return encoded
}

func (c checkpoint) recover() accountStore {
	var s accountStore
	for i := range s.balances {
		s.balances[i] = binary.LittleEndian.Uint16(c[2*i:])
	}
	return s
}

type recoveryService struct {
	store   accountStore
	history []byte
}

func (s *recoveryService) replay(log journal) []byte {
	for len(log.pending) > 0 {
		tx := log.next()
		var status byte
		if tx.apply(&s.store) {
			status = 1
		}
		s.history = append(s.history, status)
		if len(s.history)%256 == 0 {
			image := s.store.snapshot()
			s.store = image.recover()
		}
	}
	final := s.store.snapshot()
	return append(s.history, final[:]...)
}

func database(d *Data) []byte {
	service := recoveryService{history: make([]byte, 0, d.n+128)}
	for i, x := range d.raw[:64] {
		service.store.balances[i] = uint16(x)
	}
	return service.replay(journal{pending: d.raw[64:]})
}
