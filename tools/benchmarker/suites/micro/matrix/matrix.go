//go:build ignore

package main

func matvec(d *Data) int64 {
	n := d.n
	var norm float64
	for i := 0; i < n; i++ {
		var y float64
		for j, x := range d.x[i*n : (i+1)*n] {
			y += x * d.y[j]
		}
		norm += y * y
	}
	return int64(norm)
}

func matmul(d *Data) int64 {
	n := d.n
	z := make([]float64, n*n)
	for i := 0; i < n; i++ {
		row := z[i*n : (i+1)*n]
		for k, x := range d.x[i*n : (i+1)*n] {
			for j, y := range d.y[k*n : (k+1)*n] {
				row[j] += x * y
			}
		}
	}
	var norm float64
	for _, cell := range z {
		norm += cell * cell
	}
	return int64(norm)
}

func boxBlur(d *Data) int64 {
	n, a := d.n, d.a
	var count int64
	for y := 1; y < n-1; y++ {
		for i := y*n + 1; i < (y+1)*n-1; i++ {
			above := a[i-n-1] + a[i-n] + a[i-n+1]
			middle := a[i-1] + a[i] + a[i+1]
			below := a[i+n-1] + a[i+n] + a[i+n+1]
			if above+middle+below >= 1152 {
				count++
			}
		}
	}
	return count
}

func sobel(d *Data) int64 {
	n, a := d.n, d.a
	var count int64
	for y := 1; y < n-1; y++ {
		for i := y*n + 1; i < (y+1)*n-1; i++ {
			gx := a[i-n+1] - a[i-n-1] + 2*(a[i+1]-a[i-1]) + a[i+n+1] - a[i+n-1]
			gy := a[i+n-1] - a[i-n-1] + 2*(a[i+n]-a[i-n]) + a[i+n+1] - a[i-n+1]
			if max(gx, -gx)+max(gy, -gy) >= 384 {
				count++
			}
		}
	}
	return count
}

func transpose(d *Data) int64 {
	n := d.n
	out := make([]int32, len(d.a))
	for i := 0; i < n; i++ {
		for j := 0; j < n; j++ {
			out[j*n+i] = d.a[i*n+j]
		}
	}
	var sum int32
	for i, x := range out {
		sum += x * int32(1+i%16)
	}
	return int64(sum)
}
