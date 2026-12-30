//go:build ignore

package main

import "encoding/binary"

type orderStatus byte

const (
	unseen orderStatus = iota
	paid
	refunded
	declined
)

type marketOrder struct{ buyer, shop, courier, units, price byte }
type marketStream []byte
type marketRequest struct {
	id     int
	refund bool
}

func (stream marketStream) request(i int) marketRequest {
	p := stream[8*i:]
	return marketRequest{int(binary.LittleEndian.Uint16(p[1:])), p[0] == 1}
}

func (stream marketStream) lookup(id int) marketOrder {
	p := stream[8*id:]
	return marketOrder{p[3], p[4], p[5], p[6], p[7]}
}

// Escrow splits the debit into merchant proceeds and delivery fees.
// A refund reverses both the direction and the order of the postings.
func (o marketOrder) settlement(refund bool) transaction {
	escrow := 56 + o.shop%8
	total, fee := uint16(o.price)*uint16(o.units), uint16(o.units)
	postings := [3]transfer{{o.buyer, escrow, total}, {escrow, 32 + o.shop, total - fee}, {escrow, 48 + o.courier, fee}}
	if refund {
		postings[0], postings[2] = postings[2], postings[0]
		for i, p := range postings {
			postings[i] = transfer{p.to, p.from, p.amount}
		}
	}
	return transaction{true, postings}
}

type checkoutService struct {
	accounts accountStore
	catalog  marketStream
	states   []orderStatus
	sales    salesLedger
	receipts []byte
}

func (s *checkoutService) handle(r marketRequest, day int) byte {
	status := s.states[r.id]
	if !r.refund && status != unseen || status == refunded {
		return 3
	}
	if r.refund && status != paid {
		return 4
	}
	order := s.catalog.lookup(r.id)
	tx := order.settlement(r.refund)
	if !tx.apply(&s.accounts) {
		if !r.refund {
			s.states[r.id] = declined
		}
		return 0
	}
	code := paid
	if r.refund {
		code = refunded
	}
	s.states[r.id] = code
	s.sales.post(invoice{day, int(order.shop), int(code - 1), int64(order.units), int64(order.price)})
	return byte(code)
}

func (s *checkoutService) run(input []byte) {
	s.catalog = input[64:]
	n := len(s.catalog) / 8
	s.states = make([]orderStatus, n)
	s.receipts = make([]byte, n)
	for i, b := range input[:64] {
		s.accounts.balances[i] = uint16(b)
	}
	for i := range s.receipts {
		s.receipts[i] = s.handle(s.catalog.request(i), 31*i/n)
	}
}

func (s *checkoutService) archiveClose() []byte {
	csv := s.sales.publish()
	balance := s.accounts.snapshot()
	bundle := binary.LittleEndian.AppendUint16([]byte("MKT1"), uint16(len(s.receipts)))
	bundle = binary.LittleEndian.AppendUint16(bundle, uint16(len(csv)))
	bundle = append(bundle, s.receipts...)
	bundle = append(bundle, balance[:]...)
	bundle = append(bundle, csv...)
	bundle = append(bundle, make([]byte, (-len(bundle))&1023)...)
	return verifiedBackup(bundle)
}

func marketplace(d *Data) []byte {
	var service checkoutService
	service.run(d.raw)
	return service.archiveClose()
}
