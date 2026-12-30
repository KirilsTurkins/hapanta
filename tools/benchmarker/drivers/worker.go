//go:build ignore

package main

import (
	"bufio"
	"bytes"
	"fmt"
	"os"
	"strconv"
	"syscall"
	"unsafe"
)

type Data struct {
	n       int
	a, b, c []int32
	x, y    []float64
	raw     []byte
}

var workloads = map[string]func(*Data) int64{
	// SUITE_CASES
}

var systems = map[string]func(*Data) []byte{
	// SYSTEM_CASES
}

func main() {
	run := workloads[os.Args[1]]
	system := systems[os.Args[1]]
	words := bufio.NewScanner(os.Stdin)
	words.Split(bufio.ScanWords)
	number := func() int {
		if !words.Scan() {
			panic("incomplete input")
		}
		n, err := strconv.Atoi(words.Text())
		if err != nil {
			panic(err)
		}
		return n
	}
	vector := func(n int) []int32 {
		v := make([]int32, n)
		for i := range v {
			v[i] = int32(number())
		}
		return v
	}
	doubles := func(v []int32) []float64 {
		out := make([]float64, len(v))
		for i, x := range v {
			out[i] = float64(x)
		}
		return out
	}
	n, na, nb, nc := number(), number(), number(), number()
	d := &Data{n: n, a: vector(na), b: vector(nb), c: vector(nc)}
	switch os.Args[2] {
	case "double", "rows", "matrix":
		d.x, d.y = doubles(d.a), doubles(d.b)
		d.a, d.b = nil, nil
	case "bytes", "system":
		d.raw = make([]byte, len(d.a))
		for i, v := range d.a {
			d.raw[i] = byte(v)
		}
		d.a = nil
	}
	var original []byte
	if system != nil {
		original = system(d)
		fmt.Println(original)
	}
	// On Windows the monotonic clock behind time.Since can return the same
	// value for a whole batch. Use the same counter as the C and C++ workers.
	kernel := syscall.MustLoadDLL("kernel32.dll")
	defer kernel.Release()
	counter := kernel.MustFindProc("QueryPerformanceCounter")
	var stamp int64
	read := func(proc *syscall.Proc) int64 {
		ok, _, err := proc.Call(uintptr(unsafe.Pointer(&stamp)))
		if ok == 0 {
			panic(err)
		}
		return stamp
	}
	fmt.Println(read(kernel.MustFindProc("QueryPerformanceFrequency")))
	for {
		count := number()
		if count == 0 {
			return
		}
		var ticks, answer int64
		for i := 0; i < count; i++ {
			var value int64
			if system != nil {
				start := read(counter)
				body := system(d)
				ticks += read(counter) - start
				if !bytes.Equal(body, original) {
					panic("system output changed")
				}
				value = int64(len(body))
			} else {
				start := read(counter)
				value = run(d)
				ticks += read(counter) - start
			}
			if i > 0 && value != answer {
				panic("unstable result")
			}
			answer = value
		}
		fmt.Println(ticks, answer)
	}
}
