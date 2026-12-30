package app

import (
	"encoding/base64"
	"encoding/hex"
	"fmt"
	"math/rand"
	"strings"
	"testing"
)

func TestBlockText(t *testing.T) {
	t.Run("layouts", testBlockLayouts)
	t.Run("fallback", testBlockFallback)
	t.Run("lifetimes", testGeneratedTextLifetime)
	t.Run("borrowed", testBorrowedTextBlocks)
}

const codec = `Field%[1]s items ←
    alphabet ← b"DE3F7a4c10f23578"
    alphabet[%[2]s ⊤ 256 ⊥ ⊥ items]
Word%[1]s data ←
    n ← ≢ data
    0 = n : "empty"
    pad ← %[3]d ∣ - n
    bytes ← data , pad ↑ b"abcdefgh"
    groups ← (⌊ (≢ bytes) ÷ %[3]d)‿%[3]d ⍴ bytes
    body ← , Field%[1]s⍤1 groups
    results ← ((- pad) ↓ body) , pad ↑ b"!*@#$&+-"
    (std.text.FromUtf8 results).decoded
`

func testBlockLayouts(t *testing.T) {
	var code strings.Builder
	var expected []string
	rng := rand.New(rand.NewSource(424212))
	for k := 1; k <= 8; k++ {
		name := string(rune('A' + k - 1))
		fmt.Fprintf(&code, codec, name, strings.Repeat("16‿", 2*k-1)+"16", k)
		for n := 0; n < 3*k+4; n++ {
			raw := make([]byte, n)
			rng.Read(raw)
			arg := byteStrand(raw)
			if n == 0 {
				arg = `b""`
			}
			fmt.Fprintf(&code, "⎕ std.io.console.Print Word%s %s\n", name, arg)
			if n == 0 {
				expected = append(expected, "empty")
				continue
			}
			pad := (k - n%k) % k
			padded := append(raw, "abcdefgh"[:pad]...)
			const digits = "DE3F7a4c10f23578"
			var word []byte
			for _, x := range padded {
				word = append(word, digits[x>>4], digits[x&15])
			}
			expected = append(expected, string(word[:len(word)-pad])+"!*@#$&+-"[:pad])
		}
	}
	app := source(t, code.String())
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_block_text "); n != 8 {
		t.Fatalf("expected 8 complete encoding proofs, got %d", n)
	}
	for _, flags := range [][]string{{"--no-opt"}, {"--scalar"}, nil} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), expected)
	}
}

func testBlockFallback(t *testing.T) {
	var code strings.Builder
	for i, mod := range [][2]string{
		{"3 ∣ - n", "3 ∣ n"},
		{`b"abcdefgh"`, `b"a"`},
		{"0 = n", "1 = n"},
		{"16‿16‿16‿16‿16‿16", "16‿16‿16‿16"},
		{"data , pad ↑", "(⌽ data) , pad ↑"},
		{"(- pad) ↓", "pad ↓"},
		{"n ← ≢ data", "fail ← data[999]\n    n ← ≢ data"},
		{"∣ - n", "∣ - n + 1"},
		{`pad ↑ b"!*@#$&+-"`, `pad ↑ 255u8‿255u8`},
	} {
		name := string(rune('A' + i))
		src := fmt.Sprintf(codec, name, "16‿16‿16‿16‿16‿16", 3)
		if !strings.Contains(src, mod[0]) {
			t.Fatalf("bad test mutation %d", i)
		}
		code.WriteString(strings.Replace(src, mod[0], mod[1], 1))
		fmt.Fprintf(&code, "⎕ std.io.console.Print Word%s b\"abc\"\n", name)
	}
	if strings.Contains(run(t, "explain", source(t, code.String()), "--ir"), "hp_block_text ") {
		t.Fatal("unproved equation acquired a fast path")
	}
	prefix := fmt.Sprintf(codec, "A", "16‿16‿16‿16‿16‿16", 3)
	compareFaults(t, prefix+`Bad i ←
    i ≡ "0" : WordA 1‿2
    i ≡ "1" : WordA 1‿2 ⍴ b"xy"
    i ≡ "2" : WordA "hello"
    WordA 1u8
⎕ Main env ⇐
    display ← ⎕ std.io.console.Print Bad env.argv[0]
    0
`, 4, "")
}

func testBorrowedTextBlocks(t *testing.T) {
	// All three results outlive a performed request. An arithmetic
	// decline after that request must materialize them exactly once.
	app := source(t, `⎕ n Encode data ←
    bytes ← b"Hi" , data
    url ← std.bytes.Base64Url bytes
    hex ← std.bytes.Hex 1 ↓ bytes
    padded ← std.bytes.Base64 bytes
    _ ← ⎕ std.io.console.Print "encoded"
    ⟨url: url, hex: hex, padded: padded, n: n + 1⟩
⎕ Check data ←
    value ← ⎕ 1152921504606846975 Encode data
    _ ← ⎕ std.io.console.Print value.url
    _ ← ⎕ std.io.console.Print value.hex
    _ ← ⎕ std.io.console.Print value.padded
    ⎕ std.io.console.Print value.n
⎕ Check b""
⎕ Check b"!"
⎕ Check 255u8‿251u8
⎕ Check 0u8‿97u8‿0u8
`)
	var want []string
	for _, tail := range [][]byte{nil, {'!'}, {255, 251}, {0, 'a', 0}} {
		payload := append([]byte("Hi"), tail...)
		want = append(want, "encoded", base64.RawURLEncoding.EncodeToString(payload), hex.EncodeToString(payload[1:]), base64.StdEncoding.EncodeToString(payload), "1152921504606846976")
	}
	ir := run(t, "explain", app, "--ir")
	requireText(t, ir, "Encode  request continuations=1", "hp_block_text ")
	for _, flags := range [][]string{nil, {"--scalar"}, {"--no-opt"}} {
		checkLines(t, run(t, append([]string{"run", app}, flags...)...), want)
	}
}

func testGeneratedTextLifetime(t *testing.T) {
	app := source(t, `Make data ←
    first ← std.bytes.Hex data
    second ← std.bytes.Base64 data
    url ← std.bytes.Base64Url 255u8‿251u8 , data
    more ← std.bytes.Hex ⌽ data
    ⟨first: first, second: second, url: url, more: more⟩
data ← {⍵ , ⍵}⍣14 b"ab"
result ← Make data
⎕ std.io.console.Print result.first
⎕ std.io.console.Print result.second
⎕ std.io.console.Print result.url
⎕ std.io.console.Print result.more
`)
	ir := run(t, "explain", app, "--ir")
	if n := strings.Count(ir, "hp_block_text "); n != 3 {
		t.Fatalf("want block encoders for Hex, Base64 and Base64Url, got %d", n)
	}
	payload := []byte(strings.Repeat("ab", 16384))
	checkLines(t, run(t, "run", app), []string{
		hex.EncodeToString(payload), base64.StdEncoding.EncodeToString(payload),
		base64.RawURLEncoding.EncodeToString(append([]byte{255, 251}, payload...)),
		strings.Repeat("6261", 16384),
	})
}
