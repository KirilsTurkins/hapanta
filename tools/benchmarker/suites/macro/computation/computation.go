//go:build ignore

package main

import "fmt"

type stockEvent struct{ kind, sku, units, time int }
type purchase struct{ placed, remaining int }
type shipment struct{ units, age int }
type deliveryStats struct {
	shipped, cancelled, count int
	wait                      int64
}
type inventory struct {
	stock, pending int
	orders         []purchase
	stats          deliveryStats
}
type warehouse struct{ products [16]inventory }

func (s *deliveryStats) ship(item shipment) {
	s.shipped += item.units
	s.count++
	s.wait += int64(item.units) * int64(item.age)
}

func (p *inventory) consume(amount, time int, cancel bool) {
	for amount > 0 && len(p.orders) != 0 {
		first := &p.orders[0]
		units := min(amount, first.remaining)
		if cancel {
			p.stats.cancelled += units
		} else {
			p.stats.ship(shipment{units, time - first.placed})
			p.stock -= units
		}
		p.pending -= units
		amount -= units
		first.remaining -= units
		if first.remaining == 0 {
			p.orders = p.orders[1:]
		}
	}
}

func (p *inventory) apply(event stockEvent) {
	switch event.kind {
	case 0:
		p.stock += event.units
	case 1:
		p.orders = append(p.orders, purchase{event.time, event.units})
		p.pending += event.units
	case 2:
		p.consume(event.units, event.time, true)
	}
	p.consume(p.stock, event.time, false)
}

func (w *warehouse) replay(data []byte) {
	for i := range w.products {
		w.products[i].stock = 12
	}
	for i := 0; i < len(data); i += 3 {
		event := stockEvent{int(data[i]), int(data[i+1]), int(data[i+2]), i / 3}
		w.products[event.sku].apply(event)
	}
}

func (p *inventory) report(out []byte, sku int) []byte {
	reorder := max(0, 20+p.pending-p.stock)
	return fmt.Appendf(out, "%d,%d,%d,%d,%d,%d,%d,%d,%d\n", sku, p.stock, p.pending, p.stats.shipped, p.stats.cancelled, reorder, len(p.orders), p.stats.count, p.stats.wait)
}

func (w *warehouse) replenishment() []byte {
	out := []byte("sku,onhand,pending,shipped,cancelled,reorder,open,deliveries,wait\n")
	for i := range w.products {
		out = w.products[i].report(out, i)
	}
	return out
}

func computation(d *Data) []byte {
	var w warehouse
	w.replay(d.raw)
	return w.replenishment()
}
