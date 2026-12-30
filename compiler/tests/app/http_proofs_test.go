package app

import (
	"crypto/hmac"
	"crypto/sha256"
	"crypto/sha512"
	"encoding/base64"
	"encoding/hex"
	"fmt"
	"math/rand"
	"net/url"
	"strings"
	"testing"
)

// The accelerator and portable transforms must produce the same field
// grammar and hash the exact byte string across both padding boundaries.
func TestDigestFields(t *testing.T) {
	var lines, want []string
	rng := rand.New(rand.NewSource(9530))
	for _, n := range []int{0, 1, 2, 3, 31, 32, 54, 55, 56, 57, 63, 64, 65, 110, 111, 112, 113, 127, 128, 129, 255, 256, 511, 4096} {
		data := make([]byte, n)
		rng.Read(data)
		small, large := sha256.Sum256(data), sha512.Sum512(data)
		lines = append(lines, hex.EncodeToString(data))
		want = append(want, "sha-256=:"+base64.StdEncoding.EncodeToString(small[:])+":, sha-512=:"+base64.StdEncoding.EncodeToString(large[:])+":")
	}
	checkLineApplication(t, `Evaluate line ←
    ⟨bytes: data⟩ ↞ std.bytes.Unhex line
    ⟨value: small⟩ ↞ "sha-256" std.http.digest.Make data
    ⟨value: large⟩ ↞ "sha-512" std.http.digest.Make data
    field ← small , ", " , large
    ⟨verified: names⟩ ↞ field std.http.digest.Check data
    names ≢ "sha-256"‿"sha-512" : "missing digest"
    field
`, lines, want)
	t.Logf("verified SHA-256 and SHA-512 fields over %d message sizes", len(lines))
}

// Derive the canonical base independently. Compare the bytes before
// authenticating them, including the space after a blank parameter value.
func TestHTTPProofs(t *testing.T) {
	var lines, want []string
	const params = `("@method" "@authority" "@query-param";name="a+b" "x-extra" "x-extra";bs);created=18;keyid="key";alg="hmac-sha256"`
	form := func(value string) string {
		return strings.NewReplacer("~", "%7E", "%2A", "*").Replace(url.QueryEscape(value))
	}
	pieces := []string{"", " ", "+", "%", "Grüße", "☃", "*", "~", "a&=b", "/c?", "\n", " !'()", "café"}
	for n := 0; n < 96; n++ {
		value := pieces[n%len(pieces)] + strings.Repeat(pieces[(n+3)%len(pieces)], n/len(pieces))
		tail := fmt.Sprintf("field #%d", n)
		base := `"@method": pOsT
"@authority": example.org
"@query-param";name="a+b": ` + form(value) + `
"x-extra": abc, ` + tail + `
"x-extra";bs: :YWJj:, :` + base64.StdEncoding.EncodeToString([]byte(tail)) + `:
"@signature-params": ` + params
		key := strings.Repeat("x", 32+n)
		mac := hmac.New(sha256.New, []byte(key))
		mac.Write([]byte(base))
		lines = append(lines, key+" "+tail+"|"+strings.ReplaceAll(url.QueryEscape(value), "+", "%20"))
		want = append(want, hex.EncodeToString([]byte(base))+" s=:"+base64.StdEncoding.EncodeToString(mac.Sum(nil))+":")
	}
	checkLineApplication(t, `name Field value ← ⟨name: name, value: value⟩
Evaluate line ←
    ⟨cut: first⟩ ↞ " " std.text.Cut line
    ⟨cut: parts⟩ ↞ "|" std.text.Cut first.after
    uri ← "https://EXAMPLE.org:443/?z=0&a%20b=" , parts.after
    fields ← ["X-Extra" Field " abc\t " ⋄ "x-extra" Field ("\t" , parts.before , " ")]
    request ← ⟨method: "pOsT", uri: uri, fields: fields⟩
    input ← "s=(\"@method\" \"@authority\" \"@query-param\";name=\"a+b\" \"x-extra\" \"x-extra\";bs);created=18;keyid=\"key\";alg=\"hmac-sha256\""
    options ← ⟨label: "s", input: input, key: std.text.Utf8 first.before, keyid: "key", algorithm: "hmac-sha256"⟩
    ⟨base: base⟩ ↞ request std.http.signature.Base options
    ⟨signed: signed⟩ ↞ request std.http.signature.Sign options
    policy ← options ∪ signed ∪ ⟨now: 18, maxAge: 0, covered: base.covered⟩
    ⟨verified: ids⟩ ↞ request std.http.signature.Verify policy
    ids ≢ base.covered : "coverage"
    (std.bytes.Hex base.bytes) , " " , signed.signature
`, lines, want)
	t.Logf("verified %d HTTP signature bases, HMAC fields and coverage lists", len(lines))
}
