//go:build ignore

package main

import (
	"slices"
	"sort"
)

func lowerBound(d *Data) int64 {
	var total int64
	for _, q := range d.b {
		total += int64(sort.Search(len(d.a), func(i int) bool { return d.a[i] >= q }))
	}
	return total
}

func sortKeys(d *Data) int64 {
	keys := slices.Clone(d.a)
	slices.Sort(keys)
	var sum int32
	for i, x := range keys {
		sum += int32(i%16+1) * x
	}
	return int64(sum)
}

func linearSearch(d *Data) int64 {
	total := 0
	for _, q := range d.b {
		i := slices.Index(d.a, q)
		if i < 0 {
			i = d.n
		}
		total += i
	}
	return int64(total)
}

func mergeSorted(d *Data) int64 {
	merged := make([]int32, 0, len(d.a)+len(d.b))
	x, y := d.a, d.b
	for len(x) > 0 && len(y) > 0 {
		if x[0] <= y[0] {
			merged = append(merged, x[0])
			x = x[1:]
		} else {
			merged = append(merged, y[0])
			y = y[1:]
		}
	}
	merged = append(merged, x...)
	merged = append(merged, y...)
	var sum int32
	for i, v := range merged {
		sum += v * int32(i%16+1)
	}
	return int64(sum)
}

func uniqueKeys(d *Data) int64 {
	var seen [4096]bool
	var count int64
	for _, x := range d.a {
		if !seen[x] {
			seen[x] = true
			count++
		}
	}
	return count
}

func inversions(d *Data) int64 {
	var count int32
	for i, x := range d.a {
		for _, y := range d.a[i+1:] {
			if x > y {
				count++
			}
		}
	}
	return int64(count)
}

func kadane(d *Data) int64 {
	var sum, best int32
	for _, x := range d.a {
		sum = max(0, sum+x)
		best = max(best, sum)
	}
	return int64(best)
}

func sieve(d *Data) int64 {
	marked := make([]bool, d.n+1)
	for p := 2; p*p <= d.n; p++ {
		if !marked[p] {
			for i := p * p; i <= d.n; i += p {
				marked[i] = true
			}
		}
	}
	var count int64
	for _, skip := range marked[2:] {
		if !skip {
			count++
		}
	}
	return count
}

func editDistance(d *Data) int64 {
	row := make([]int, d.n+1)
	for j := range row {
		row[j] = j
	}
	for i, x := range d.a {
		diag := i
		row[0] = i + 1
		for j, y := range d.b {
			cost := diag
			if x != y {
				cost++
			}
			diag, row[j+1] = row[j+1], min(row[j]+1, row[j+1]+1, cost)
		}
	}
	return int64(row[d.n])
}

func knapsack(d *Data) int64 {
	var best [257]int32
	for i, w := range d.a {
		for j := 256; j >= int(w); j-- {
			best[j] = max(best[j], best[j-int(w)]+d.b[i])
		}
	}
	return int64(best[256])
}

func substring(d *Data) int64 {
	var count int32
	for i := 0; i <= len(d.a)-4; i++ {
		if d.a[i] == d.b[0] && d.a[i+1] == d.b[1] && d.a[i+2] == d.b[2] && d.a[i+3] == d.b[3] {
			count++
		}
	}
	return int64(count)
}

func intervals(d *Data) int64 {
	var end, count int32
	for i, x := range d.a {
		if x >= end {
			end = d.b[i]
			count++
		}
	}
	return int64(count)
}

func lis(d *Data) int64 {
	lens := make([]int, d.n)
	best := 0
	for i, x := range d.a {
		size := 1
		for j, y := range d.a[:i] {
			if y < x {
				size = max(size, lens[j]+1)
			}
		}
		lens[i] = size
		best = max(best, size)
	}
	return int64(best)
}

func relax(d *Data) int64 {
	cur := append([]int32(nil), d.c...)
	next := make([]int32, d.n)
	for step := 0; step < 6; step++ {
		for v, best := range cur {
			for e := 4 * v; e < 4*v+4; e++ {
				best = min(best, d.b[e]+cur[d.a[e]])
			}
			next[v] = best
		}
		cur, next = next, cur
	}
	var total int32
	for _, cost := range cur {
		total += cost
	}
	return int64(total)
}
