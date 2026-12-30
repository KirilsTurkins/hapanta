package app

import (
	"bytes"
	"crypto/hmac"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"testing"
)

// Exercise the public verbs with binary keys and slices. The oracle
// uses the standard Go API independently of both Hapanta paths.
func testBorrowedPairs(t *testing.T) {
	var cases, answers []string
	add := func(key, message, other []byte) {
		mac := hmac.New(sha256.New, key)
		mac.Write(message)
		digest := mac.Sum(nil)
		cases = append(cases, fmt.Sprintf("aa%xbb:%x:%x", key, message, other))
		answers = append(answers, hex.EncodeToString(digest)+"/"+fmt.Sprint(bytes.Equal(message, other)))
	}
	for _, n := range []int{0, 1, 2, 7, 8, 15, 16, 31, 32, 33, 55, 56, 63, 64, 65, 127, 128, 129, 255, 256, 257, 1024, 4097} {
		data := make([]byte, n)
		for i := range data {
			data[i] = byte(11 + i*67)
		}
		key := make([]byte, n%132)
		for i := range key {
			key[i] = byte(7 + i*83)
		}
		add(key, data, data)
		add(key, data, append(bytes.Clone(data), 0))
		if n > 0 {
			add(nil, data, data[:n-1])
		}
		if n == 32 {
			for i := range data {
				changed := bytes.Clone(data)
				changed[i] ^= 1
				add(key, data, changed)
			}
		}
	}
	plan := checkLineApplication(t, `Verify item ←
    key ← item.key[1…(≢ item.key) - 1]
    bytes ← 1 ↓ item.message
    digest ← key std.crypto.HmacSha256 bytes
    same ← bytes std.crypto.FixedEqual item.other
    (std.bytes.Hex digest) , "/" , ⍕ same
Evaluate line ←
    parts ← ":" std.text.Split line
    ⟨bytes: k⟩ ↞ std.bytes.Unhex parts[0]
    ⟨bytes: m⟩ ↞ std.bytes.Unhex parts[1]
    ⟨bytes: other⟩ ↞ std.bytes.Unhex parts[2]
    Verify ⟨key: k, message: (b"!" , m), other: other⟩
`, cases, answers)
	// FixedEqual is a public adapter and Mac a selected private
	// provider. Seeing the comparison alone is insufficient.
	requireText(t, plan, "HmacSha256  borrowed byte calls=1")
	t.Logf("checked %d byte vector pairs", len(cases))
	compareFaults(t, `Call i ←
    i ≡ "0" : (b"key"@[slot]) std.crypto.HmacSha256 b"body"
    i ≡ "1" : b"data" std.crypto.FixedEqual 7u8
    i ≡ "2" : 1‿2 std.crypto.FixedEqual b"data"
    b"key" std.crypto.HmacSha256 (b"data"@[slot])
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print "entered"
    _ ← ⎕ std.io.console.Print Call env.argv[0]
    0
`, 4, "expected")
}
