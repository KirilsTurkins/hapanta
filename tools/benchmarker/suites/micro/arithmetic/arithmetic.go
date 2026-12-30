//go:build ignore

package main

func quadratic(d *Data) int64 {
	var sum int32
	for _, x := range d.a {
		sum += (3*x+5)*x + 7
	}
	return int64(sum)
}

func dot(d *Data) int64 {
	var sum float64
	for i, x := range d.x {
		sum += x * d.y[i]
	}
	return int64(sum)
}

func circle(d *Data) int64 {
	var hits int32
	for i, x := range d.a {
		y := d.b[i]
		if x*x+y*y <= 100000000 {
			hits++
		}
	}
	return int64(hits)
}

func covariance(d *Data) int64 {
	var x, y, xy int32
	for i, a := range d.a {
		b := d.b[i]
		x += a
		y += b
		xy += a * b
	}
	return int64(d.n)*int64(xy) - int64(x)*int64(y)
}

func gcd(d *Data) int64 {
	var sum int32
	for i, x := range d.a {
		y := d.b[i]
		for y != 0 {
			x, y = y, x%y
		}
		sum += x
	}
	return int64(sum)
}
