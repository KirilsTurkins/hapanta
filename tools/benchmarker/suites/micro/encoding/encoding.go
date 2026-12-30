//go:build ignore

package main

func decimal(d *Data) int64 {
	var sum int64
	for i := 0; i < len(d.raw); i += 8 {
		var value int32
		for _, ch := range d.raw[i : i+8] {
			value = 10*value + int32(ch-'0')
		}
		sum += int64(value)
	}
	return sum
}

func jsonEscape(d *Data) int64 {
	size := int64(len(d.raw) + 2)
	for _, ch := range d.raw {
		switch ch {
		case 8, 9, 10, 12, 13, 34, 92:
			size++
		default:
			if ch < 32 {
				size += 5
			}
		}
	}
	return size
}

func runs(d *Data) int64 {
	var size int64
	for i := 0; i < len(d.a); {
		j := i + 1
		for j < len(d.a) && d.a[j] == d.a[i] {
			j++
		}
		size += 2 * int64((j-i+254)/255)
		i = j
	}
	return size
}

func delta(d *Data) int64 {
	var prev int32
	size := int64(len(d.a))
	for _, x := range d.a {
		diff := x - prev
		z := uint32(diff<<1) ^ uint32(diff>>31)
		if z >= 128 {
			size++
		}
		if z >= 16384 {
			size++
		}
		prev = x
	}
	return size
}

func utf8Size(d *Data) int64 {
	n := len(d.a)
	for _, x := range d.a {
		if x >= 128 {
			n++
		}
		if x >= 2048 {
			n++
		}
		if x >= 65536 {
			n++
		}
	}
	return int64(n)
}
