package app

import (
	"crypto/ed25519"
	"crypto/hmac"
	"crypto/sha256"
	"encoding/hex"
	"fmt"
	"math/rand"
	"testing"
)

// Use the Go standard library as an independent Ed25519 implementation.
// Exercise SHA-512 block boundaries, embedded NULs and sliced seed storage.
func TestStandardCrypto(t *testing.T) {
	var cases, answers []string
	for _, size := range []int{0, 1, 31, 32, 47, 48, 63, 64, 111, 112, 127, 128, 255, 1024} {
		message := make([]byte, size)
		for i := range message {
			message[i] = byte(i * 83)
		}
		seed := sha256.Sum256(message)
		key := ed25519.NewKeyFromSeed(seed[:])
		sig := ed25519.Sign(key, message)
		cases = append(cases, fmt.Sprintf("00%x:%x:%x", seed, message, sig))
		answers = append(answers, fmt.Sprintf("%x:%x:true", key.Public().(ed25519.PublicKey), sig))
	}
	checkLineApplication(t, `Evaluate line ←
    parts ← ":" std.text.Split line
    seed ← 1 ↓ (std.bytes.Unhex parts[0]).bytes
    message ← (std.bytes.Unhex parts[1]).bytes
    expected ← (std.bytes.Unhex parts[2]).bytes
    key ← std.crypto.Ed25519PublicKey seed
    signature ← seed std.crypto.Ed25519Sign message
    valid ← key std.crypto.Ed25519Verify ⟨message: message, signature: expected⟩
    (std.bytes.Hex key) , ":" , (std.bytes.Hex signature) , ":" , ⍕ valid
`, cases, answers)
	compareFaults(t, `Call i ←
    i ≡ "0" : ⟨salt: b"", info: b"", length: 8161⟩ std.crypto.HkdfSha256 b"key"
    i ≡ "1" : ⟨salt: b"short", memoryKiB: 8, lanes: 1, passes: 1, length: 32⟩ std.crypto.Argon2id b"p"
    i ≡ "2" : ⟨salt: b"12345678", memoryKiB: 15, lanes: 2, passes: 1, length: 32⟩ std.crypto.Argon2id b"p"
    i ≡ "3" : ⟨salt: b"12345678", memoryKiB: 8, lanes: 0, passes: 1, length: 32⟩ std.crypto.Argon2id b"p"
    i ≡ "4" : ⟨key: [32] ▽ [0u8], nonce: std.text.Utf8 i, aad: b""⟩ std.crypto.ChaCha20Poly1305Seal b""
    i ≡ "5" : (std.text.Utf8 i) std.crypto.Ed25519Sign b""
    std.crypto.Ed25519PublicKey std.text.Utf8 i
⎕ Main env ⇐
    _ ← ⎕ std.io.console.Print Call env.argv[0]
    0
`, 7, ".hap:")
}

// Compare complete outputs, including byte 8160 at counter 255.
// Keep the oracle on the Go 1.22 APIs supported by the test module.
func TestHKDF(t *testing.T) {
	rng := rand.New(rand.NewSource(5869))
	data := func(n int) []byte {
		buf := make([]byte, n)
		rng.Read(buf)
		return buf
	}
	var cases, answers []string
	for i, length := range []int{0, 1, 16, 31, 32, 33, 42, 63, 64, 65, 90, 128, 255, 256, 257, 8160} {
		salt := data([]int{0, 0, 64, 65, 63, 131, 7, 57}[i%8])
		info, ikm := data(i*13), data(i*17)
		prk := hmac.New(sha256.New, salt)
		prk.Write(ikm)
		key := prk.Sum(nil)
		var prev, out []byte
		for block := 1; len(out) < length; block++ {
			expand := hmac.New(sha256.New, key)
			expand.Write(prev)
			expand.Write(info)
			expand.Write([]byte{byte(block)})
			prev = expand.Sum(nil)
			out = append(out, prev...)
		}
		cases = append(cases, fmt.Sprintf("%d:%x:%x:%x", length, salt, info, ikm))
		answers = append(answers, hex.EncodeToString(out[:length]))
	}
	plan := checkLineApplication(t, `Bytes s ← (std.bytes.Unhex s).bytes
Evaluate line ←
    parts ← ":" std.text.Split line
    ⟨number: length⟩ ↞ ℤ std.math.number.Parse std.text.Utf8 parts[0]
    params ← ⟨length: length, salt: Bytes parts[1], info: Bytes parts[2]⟩
    std.bytes.Hex params std.crypto.HkdfSha256 Bytes parts[3]
`, cases, answers)
	requireText(t, plan, "HkdfSha256  borrowed byte calls=2", "Expand  borrowed byte calls=1")
	t.Logf("verified full output at %d HKDF lengths", len(cases))
}

// Verification needs no signing provider. Feed a public key and
// detached signature from an independent implementation.
func TestVerifyEd25519(t *testing.T) {
	var cases, answers []string
	for _, size := range []int{0, 1, 47, 48, 63, 64, 111, 112, 127, 128, 2048} {
		message := make([]byte, size)
		for i := range message {
			message[i] = byte(19 + i*67)
		}
		seed := sha256.Sum256(message)
		key := ed25519.NewKeyFromSeed(seed[:])
		pub := key.Public().(ed25519.PublicKey)
		sig := ed25519.Sign(key, message)
		check := func(body, signature []byte) {
			cases = append(cases, fmt.Sprintf("%x:%x:%x", pub, body, signature))
			answers = append(answers, fmt.Sprint(ed25519.Verify(pub, body, signature)))
		}
		check(message, sig)
		check(append(message, 0), sig)
		check(message, sig[:63])
	}
	checkLineApplication(t, `Bytes s ← (std.bytes.Unhex s).bytes
Evaluate line ←
    parts ← ":" std.text.Split line
    key ← Bytes parts[0]
    ⍕ key std.crypto.Ed25519Verify ⟨message: Bytes parts[1], signature: Bytes parts[2]⟩
`, cases, answers)
	t.Logf("verified %d detached signatures and negative controls", len(cases))
}
