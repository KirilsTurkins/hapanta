//go:build ignore

package main

import "fmt"

type invoice struct {
	day, store, kind int
	units, cents     int64
}

func (i invoice) amount() int64 { return i.units * i.cents }

type orderFeed struct{ data []byte }

func (f *orderFeed) next() invoice {
	record := f.data[:12]
	f.data = f.data[12:]
	digits := func(start, n int) int {
		v := 0
		for _, ch := range record[start : start+n] {
			v = 10*v + int(ch-'0')
		}
		return v
	}
	return invoice{digits(0, 2), digits(2, 2), digits(4, 1), int64(digits(5, 2)), int64(digits(7, 4))}
}

type periodBook struct {
	sales, returns int
	gross, refund  int64
	stores         [16]int64
}

func (p *periodBook) post(order invoice) {
	amount := order.amount()
	switch order.kind {
	case 0:
		p.sales++
		p.gross += amount
		p.stores[order.store] += amount
	case 1:
		p.returns++
		p.refund += amount
		p.stores[order.store] -= amount
	}
}

func (p *periodBook) combine(day *periodBook) {
	p.sales += day.sales
	p.returns += day.returns
	p.gross += day.gross
	p.refund += day.refund
	for id, revenue := range day.stores {
		p.stores[id] += revenue
	}
}

func (p *periodBook) close(id int, out []byte) []byte {
	var total int64
	leader := 0
	for shop, v := range p.stores {
		total += v
		if v > p.stores[leader] {
			leader = shop
		}
	}
	if total != p.gross-p.refund {
		panic("unbalanced revenue")
	}
	return fmt.Appendf(out, "%d,%d,%d,%d,%d,%d\n", id, p.sales, p.returns, p.gross, p.refund, leader)
}

type salesLedger struct{ days [31]periodBook }

func (l *salesLedger) post(v invoice) { l.days[v.day].post(v) }
func (l *salesLedger) ingest(feed orderFeed) {
	for len(feed.data) > 0 {
		l.post(feed.next())
	}
}

func (l *salesLedger) publish() []byte {
	var month periodBook
	csv := []byte("day,sales,returns,gross,refund,leader\n")
	for i := range l.days {
		month.combine(&l.days[i])
		csv = l.days[i].close(i, csv)
	}
	return month.close(31, csv)
}

func analytics(d *Data) []byte {
	var ledger salesLedger
	ledger.ingest(orderFeed{data: d.raw})
	return ledger.publish()
}
