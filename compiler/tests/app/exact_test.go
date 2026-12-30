package app

import (
	"flag"
	"fmt"
	"math"
	"math/big"
	"math/rand"
	"strings"
	"testing"
)

var exactProgram = flag.String("exact-program", "", "compiled exact arithmetic driver")

type exactBatch struct {
	commands strings.Builder
	want     []string
}

func (b *exactBatch) add(command, answer string) {
	b.commands.WriteString(command)
	b.commands.WriteByte('\n')
	b.want = append(b.want, answer)
}
func (b *exactBatch) check(t *testing.T) {
	t.Helper()
	out := command{stdin: []byte(b.commands.String())}.execute(t, *exactProgram)
	if len(out.stderr) != 0 {
		t.Fatalf("arithmetic driver: %s", out.stderr)
	}
	replies := strings.Split(strings.TrimSuffix(strings.ReplaceAll(string(out.stdout), "\r\n", "\n"), "\n"), "\n")
	if len(replies) != len(b.want) {
		t.Fatalf("got %d answers for %d expressions", len(replies), len(b.want))
	}
	for i, want := range b.want {
		if replies[i] != want {
			t.Fatalf("expression %d: %s\ngot %s\nwant %s", i, strings.Split(b.commands.String(), "\n")[i], replies[i], want)
		}
	}
	t.Logf("%d independent answers", len(replies))
}

func TestExact(t *testing.T) {
	if *exactProgram == "" {
		t.Skip("requires -exact-program")
	}
	t.Run("rationals", testRationals)
	t.Run("division", testDivision)
	t.Run("products", testWideProducts)
	t.Run("combinatorics", testCombinatorics)
}

func powTwo(bits int) *big.Int               { return new(big.Int).Lsh(big.NewInt(1), uint(bits)) }
func offsetBig(v *big.Int, n int64) *big.Int { return new(big.Int).Add(v, big.NewInt(n)) }
func factorBig(v *big.Int, n int64) *big.Int { return new(big.Int).Mul(v, big.NewInt(n)) }
func randomBig(rng *rand.Rand, bits int, nonzero bool) *big.Int {
	n := new(big.Int).Rand(rng, powTwo(bits))
	if n.Sign() == 0 && nonzero {
		n.SetInt64(1)
	}
	if rng.Intn(2) == 0 {
		n.Neg(n)
	}
	return n
}
func hexBig(v *big.Int) string    { return fmt.Sprintf("%#x", v) }
func exactWord(v *big.Rat) string { return strings.Replace(v.RatString(), "/", "r", 1) }

func testRationals(t *testing.T) {
	rng := rand.New(rand.NewSource(379))
	var batch exactBatch
	add := func(x, y *big.Rat, source string) {
		if source == "" {
			source = exactWord(x) + " " + exactWord(y)
		}
		less := "0"
		if x.Cmp(y) < 0 {
			less = "1"
		}
		want := []string{exactWord(x), exactWord(y), exactWord(new(big.Rat).Add(x, y)),
			exactWord(new(big.Rat).Sub(x, y)), exactWord(new(big.Rat).Mul(x, y)),
			exactWord(new(big.Rat).Quo(x, y)), less}
		batch.add(source, strings.Join(want, " "))
	}
	integer := func(x *big.Int) *big.Rat { return new(big.Rat).SetInt(x) }
	frac := func(x, y *big.Int) *big.Rat { return new(big.Rat).SetFrac(x, y) }
	for _, bits := range []int{1, 8, 31, 32, 63, 64, 65, 96, 128, 191, 257, 521, 1536} {
		for range 32 {
			add(integer(randomBig(rng, bits, false)), integer(randomBig(rng, 1+rng.Intn(bits), true)), "")
		}
	}
	for range 512 {
		add(frac(randomBig(rng, 133, true), randomBig(rng, 110, true)), frac(randomBig(rng, 133, true), randomBig(rng, 110, true)), "")
	}
	small, ok := new(big.Rat).SetString("1.234e-50")
	if !ok {
		t.Fatal("failed to construct decimal")
	}
	add(small, big.NewRat(-255, 1), "1.234e-50 -0xFF")
	add(big.NewRat(math.MinInt64, 1), big.NewRat(-1, 1), "")
	add(big.NewRat(0, 1), big.NewRat(1, 3), "0 33r99")
	for range 100 {
		bits := 2 + rng.Intn(511)
		d := randomBig(rng, bits, true)
		add(frac(randomBig(rng, bits, true), d), frac(randomBig(rng, bits, true), d), "")
	}
	// Shared factors with unequal cofactors, cancellation and exact zero.
	for _, bits := range []int{3, 19, 32, 63, 64, 65, 128, 193, 256, 385, 521} {
		g := offsetBig(powTwo(bits), 37)
		times := func(n, d int64) *big.Rat { return frac(factorBig(g, n), big.NewInt(d)) }
		over := func(n, d int64) *big.Rat { return frac(big.NewInt(n), factorBig(g, d)) }
		add(over(1, 5), over(-2, 3), "")
		add(over(7, 1), over(-7, 1), "")
		add(times(-17, 29), over(3, 5), "")
		add(times(7, 2), times(-1, 19), "")
		add(times(3, 7), times(2, 7), "")
		add(integer(g), big.NewRat(3, 11), "")
		add(big.NewRat(3, 11), times(-1, 1), "")
		add(big.NewRat(0, 1), times(-1, 13), "")
	}
	for _, bits := range []int{32, 64, 65, 66, 95, 96, 97, 128, 255, 256, 257, 511, 512, 513, 1536, 4096} {
		x, y := offsetBig(powTwo(bits), -1), factorBig(powTwo(bits), -1)
		add(integer(x), integer(y), hexBig(x)+" "+hexBig(y))
		add(integer(x), big.NewRat(1, 1), "000000000000"+x.String()+" 0x000000000000000000001")
	}
	batch.check(t)
}

func testDivision(t *testing.T) {
	rng := rand.New(rand.NewSource(8379))
	var batch exactBatch
	add := func(x, y *big.Int, hex bool) {
		q, r := new(big.Int).QuoRem(x, y, new(big.Int))
		source := x.String() + " " + y.String()
		if hex {
			source = hexBig(x) + " " + hexBig(y)
		}
		batch.add("div "+source, q.String()+" "+r.String())
	}
	for _, bits := range []int{32, 33, 63, 64, 65, 66, 95, 96, 97, 127, 128, 129, 160, 511, 1024, 3072} {
		power := powTwo(bits)
		for _, y := range []*big.Int{offsetBig(power, -1), offsetBig(power, 1), new(big.Int).Add(power, offsetBig(powTwo(bits/2), 3))} {
			for _, q := range []*big.Int{big.NewInt(0), big.NewInt(1), big.NewInt(2), offsetBig(powTwo(32), -1), powTwo(32), offsetBig(powTwo(64), 1)} {
				for _, rem := range []*big.Int{big.NewInt(0), big.NewInt(1), new(big.Int).Rsh(y, 1), offsetBig(y, -1)} {
					x := new(big.Int).Add(new(big.Int).Mul(y, q), rem)
					for _, a := range []int64{1, -1} {
						for _, b := range []int64{1, -1} {
							add(factorBig(x, a), factorBig(y, b), true)
						}
					}
				}
			}
		}
	}
	// A normalized remainder can have far fewer digits than the divisor.
	// Keep both signs and the inline and allocated sides of the boundary.
	wide := offsetBig(powTwo(32*4098), 93)
	for _, bits := range []int{32, 63, 64, 65, 130} {
		rem := offsetBig(powTwo(bits), -1)
		x := new(big.Int).Add(factorBig(wide, 7), rem)
		add(x, wide, true)
		add(factorBig(x, -1), wide, true)
	}
	for range 12000 {
		bits := 1 + rng.Intn(768)
		add(randomBig(rng, 1+rng.Intn(2*bits+256), false), randomBig(rng, bits, true), false)
	}
	batch.check(t)
}

// Vary both aspect ratio and carry patterns at 32- and 64-bit limb
// boundaries, and verify both orders of the same product.
func testWideProducts(t *testing.T) {
	var batch exactBatch
	// A long prefix must not contribute any high digits to a spilled value.
	padding := strings.Repeat("0", 1<<16)
	batch.add("mul -"+padding+"18446744073709551616 1", "-18446744073709551616")
	batch.add("mul 0x"+padding+"10000000000000001 -1", "-18446744073709551617")
	rng := rand.New(rand.NewSource(9380))
	pair := func(x, y *big.Int) {
		answer := new(big.Int).Mul(x, y).String()
		batch.add("mul "+hexBig(x)+" "+hexBig(y), answer)
		batch.add("mul "+y.String()+" "+x.String(), answer)
	}
	for _, m := range []int{1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 16, 24, 30, 31, 32, 33, 34, 47, 48, 63, 64, 65, 95, 96, 127, 128, 129, 257} {
		seen := map[int]bool{}
		for _, n := range []int{1, 2, 3, m, m + 1, (m + 1) / 2, 1 + (m+1)/2} {
			if seen[n] {
				continue
			}
			seen[n] = true
			a, b := powTwo(64*m), powTwo(64*n)
			lowA, lowB := powTwo(64*m-32), powTwo(64*n-32)
			pair(offsetBig(a, -1), offsetBig(b, -1))
			pair(offsetBig(factorBig(a, -1), -1), offsetBig(b, -1))
			pair(offsetBig(factorBig(lowA, -1), 1), offsetBig(factorBig(lowB, -1), 1))
			pair(new(big.Int).Add(a, offsetBig(lowA, 1)), new(big.Int).Add(b, offsetBig(lowB, 1)))
			pair(randomBig(rng, 64*m, false), randomBig(rng, 64*n, false))
		}
	}
	for _, k := range []int64{19, 20, 37, 38, 39, 57, 58, 77, 114, 771, 1520, 4097} {
		for _, delta := range []int64{-1, 0, 1} {
			x := offsetBig(new(big.Int).Exp(big.NewInt(10), big.NewInt(k), nil), delta)
			batch.add("mul -00000"+x.String()+" 1", "-"+x.String())
			batch.add("mul -0x0000"+x.Text(16)+" 1", "-"+x.String())
		}
	}
	batch.check(t)
}

func testCombinatorics(t *testing.T) {
	var batch exactBatch
	choose := func(n, k uint64) {
		answer := new(big.Int)
		if k <= n {
			count := min(k, n-k)
			if n <= math.MaxInt64 {
				answer.Binomial(int64(n), int64(count))
			} else {
				// Binomial only accepts signed arguments. For larger
				// inputs use the product of a short consecutive range.
				answer.SetInt64(1)
				for j := uint64(0); j < count; j++ {
					answer.Mul(answer, new(big.Int).SetUint64(n-j))
				}
				answer.Quo(answer, new(big.Int).MulRange(1, int64(count)))
			}
		}
		batch.add(fmt.Sprintf("choose %d %d", n, k), answer.String())
	}
	inputs := make([]uint64, 40)
	for i := range inputs {
		inputs[i] = uint64(i)
	}
	inputs = append(inputs, 63, 64, 65, 127, 128, 129, 255, 256, 257, 511, 512, 513, 997, 1024, 3277, 8192)
	for _, n := range inputs {
		batch.add(fmt.Sprintf("factorial %d", n), new(big.Int).MulRange(1, int64(n)).String())
		seen := map[uint64]bool{}
		for _, k := range []uint64{0, 1, 2, 3, 31, 32, 33, n / 2, n/2 + 1, n - 1, n, n + 1, math.MaxUint64} {
			if !seen[k] {
				choose(n, k)
				seen[k] = true
			}
		}
	}
	for _, n := range []uint64{math.MaxUint32, 1 << 32, 1 << 63, math.MaxUint64} {
		for _, k := range []uint64{0, 1, 2, 3, 17, 32, 33, 127, 128, 256, 513} {
			choose(n, k)
			choose(n, n-k)
		}
	}
	for _, n := range []uint64{256, 257, 2047, 2048, 2049, 4095, 4096, 4097, 16381, 65537} {
		for _, k := range []uint64{127, 128, 129, n / 16, n/16 + 1, n / 3, n / 2, n/2 + 1} {
			choose(n, k)
		}
	}
	batch.check(t)
}
