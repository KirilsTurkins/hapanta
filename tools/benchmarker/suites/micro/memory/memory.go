//go:build ignore

package main

func stream(d *Data) int64 {
	var sum int32
	for _, x := range d.a {
		sum += x
	}
	return int64(sum)
}

func gather(d *Data) int64 {
	var sum int32
	for _, i := range d.b {
		sum += d.a[i]
	}
	return int64(sum)
}

func walk(d *Data) int64 {
	var v int32
	for i := 0; i < 3*d.n/4+5; i++ {
		v = d.a[v]
	}
	return int64(v)
}

func scatter(d *Data) int64 {
	out := make([]int32, d.n)
	for i, x := range d.a {
		out[d.b[i]] = x
	}
	var sum int32
	for i, x := range out {
		sum += x * int32(1+i%16)
	}
	return int64(sum)
}

func stride(d *Data) int64 {
	var sum int32
	for i := range d.a {
		sum += d.a[(i*257)%d.n]
	}
	return int64(sum)
}
