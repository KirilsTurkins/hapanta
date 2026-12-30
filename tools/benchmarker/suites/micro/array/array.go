//go:build ignore

package main

import "sort"

func filterSum(d *Data) int64 {
	var sum int32
	for i, x := range d.a {
		if d.b[i] < 64 {
			sum += x
		}
	}
	return int64(sum)
}

func prefix(d *Data) int64 {
	var balance, count int32
	for _, x := range d.a {
		balance += x
		if balance > 0 {
			count++
		}
	}
	return int64(count)
}

func groupTotal(d *Data) int64 {
	var totals [256]int32
	for i, group := range d.a {
		totals[group] += d.b[i]
	}
	var best int32
	for _, amount := range totals {
		best = max(best, amount)
	}
	return int64(best)
}

func joinPrices(d *Data) int64 {
	index := make([]int32, len(d.a))
	for i, key := range d.a {
		index[key] = d.b[i]
	}
	var total int32
	for _, key := range d.c {
		total += index[key]
	}
	return int64(total)
}

func ranges(d *Data) int64 {
	sums := make([]int32, d.n+1)
	for i, x := range d.b {
		sums[i+1] = sums[i] + x
	}
	find := func(key int32) int { return sort.Search(d.n, func(i int) bool { return d.a[i] >= key }) }
	var total int64
	for _, lo := range d.c {
		total += int64(sums[find(lo+128)] - sums[find(lo)])
	}
	return total
}

func rule90(d *Data) int64 {
	cur := append([]int32(nil), d.a...)
	next := make([]int32, d.n)
	for step := 0; step < 24; step++ {
		next[0] = cur[d.n-1] ^ cur[1]
		for i := 1; i < d.n-1; i++ {
			next[i] = cur[i-1] ^ cur[i+1]
		}
		next[d.n-1] = cur[d.n-2] ^ cur[0]
		cur, next = next, cur
	}
	var pop int32
	for _, x := range cur {
		pop += x
	}
	return int64(pop)
}
