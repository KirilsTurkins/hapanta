package app

import (
	"crypto/sha256"
	"crypto/sha512"
	"fmt"
	"testing"
)

// Hash slices starting at an unaligned byte. A complete block must
// remain available to Finish and a second branch from the same prefix.
// This exercises both the system and portable providers where available.
func TestDigestBlocks(t *testing.T) {
	const program = `Evaluate line ←
    p ← "|" std.text.Split line
    alg ← p[0]
    cut ← (ℤ std.math.number.Parse p[1]).number
    b ← 1 ↓ (std.bytes.Unhex p[2]).bytes
    start ← (std.bytes.hash.Start alg).state
    prefix ← start std.bytes.hash.Feed cut ↑ b
    state ← prefix std.bytes.hash.Feed cut ↓ b
    digest ← (alg std.bytes.hash.Sum b).digest
    (std.bytes.hash.Finish state) ≢ digest : "chunk mismatch"
    (std.bytes.Hex digest) , "|" , std.bytes.Hex std.bytes.hash.Finish prefix
`
	var cases, expected []string
	sum := func(name string, b []byte) string {
		switch name {
		case "sha256":
			return fmt.Sprintf("%x", sha256.Sum256(b))
		case "sha384":
			return fmt.Sprintf("%x", sha512.Sum384(b))
		default:
			return fmt.Sprintf("%x", sha512.Sum512(b))
		}
	}
	for _, name := range []string{"sha256", "sha384", "sha512"} {
		for _, n := range []int{0, 1, 7, 31, 54, 55, 56, 57, 63, 64, 65, 110, 111, 112, 113, 119, 120, 127, 128, 129, 191, 192, 193, 239, 240, 255, 256, 257, 511, 512, 513} {
			b := make([]byte, n)
			for i := range b {
				b[i] = byte(79*i + 31*n)
			}
			cut := n
			if n > 64 {
				cut = 64
			}
			if n > 128 {
				cut = 128
			}
			if n > 256 {
				cut = 257
			}
			cases = append(cases, fmt.Sprintf("%s|%d|ff%x", name, cut, b))
			expected = append(expected, sum(name, b)+"|"+sum(name, b[:cut]))
		}
	}
	checkLineApplication(t, program, cases, expected)
}
