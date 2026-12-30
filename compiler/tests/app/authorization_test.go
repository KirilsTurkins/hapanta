package app

import (
	"bytes"
	"crypto"
	"crypto/aes"
	"crypto/cipher"
	"crypto/ecdsa"
	"crypto/ed25519"
	"crypto/elliptic"
	"crypto/hmac"
	"crypto/rand"
	"crypto/rsa"
	_ "crypto/sha1"
	"crypto/sha256"
	_ "crypto/sha512"
	"encoding/base64"
	"encoding/binary"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
)

func TestAuthorization(t *testing.T) {
	t.Run("flow", testAuthorizationFlow)
	t.Run("vectors", testAuthorizationVectors)
	t.Run("compact", testCompactSignatures)
	t.Run("counters", testAuthenticationCounters)
	t.Run("passkey", testPasskey)
	t.Run("saml", testSAML)
}

func testAuthorizationFlow(t *testing.T) {
	i := installed(t)
	config, trust := protocolTLS(t, i.work)
	endpoint := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Method != "POST" || r.URL.RawQuery != "" || r.ParseForm() != nil {
			t.Error("unexpected OAuth request")
			w.WriteHeader(400)
			return
		}
		switch r.URL.Path {
		case "/token":
			if r.PostForm.Get("grant_type") != "authorization_code" || r.PostForm.Get("client_id") != "test" ||
				r.PostForm.Get("redirect_uri") != "org.test.app:/oauth" || r.PostForm.Get("code") != "a+b" ||
				len(r.PostForm.Get("code_verifier")) != 43 || r.Header.Get("Authorization") != "" {
				t.Error("wrong authorization code parameters")
			}
		case "/client":
			client, secret, ok := r.BasicAuth()
			if !ok || client != "test" || secret != "a%3Ab" || r.PostForm.Get("grant_type") != "client_credentials" || len(r.PostForm) != 1 {
				t.Error("wrong client credentials parameters")
			}
		case "/resource":
			if r.Header.Get("Authorization") != "Bearer test-access" || len(r.Header.Values("Authorization")) != 1 {
				t.Error("expected a single bearer credential")
			}
			w.WriteHeader(204)
			return
		case "/redirect":
			w.Header().Set("Location", "/unexpected")
			w.WriteHeader(307)
			return
		case "/plain":
			w.Header().Set("Content-Type", "text/plain")
			io.WriteString(w, `{"access_token":"unexpected","token_type":"Bearer"}`)
			return
		default:
			t.Error("unexpected token endpoint")
			w.WriteHeader(404)
			return
		}
		w.Header().Set("Content-Type", "application/json;charset=UTF-8")
		w.Header().Set("Cache-Control", "no-store")
		io.WriteString(w, `{"access_token":"test-access","token_type":"Bearer","expires_in":600}`)
	}))
	endpoint.TLS = config
	endpoint.StartTLS()
	defer endpoint.Close()
	for n, mode := range bothModes {
		args := append([]string{"--grant", "argv", "--grant", "entropy", "--grant", "exchange=" + endpoint.URL + ";trust=" + trust}, mode...)
		exe := i.build(t, "library/tests/fixtures/security/oauth.hap", fmt.Sprintf("oauth%d", n), args...)
		out, stderr := i.invoke(t, exe, "", 0, endpoint.URL)
		if out != "" || stderr != "" {
			t.Fatal("unexpected output from OAuth client")
		}
	}
}

// Independent JOSE producers. Only ephemeral public parameters, test
// messages and synthetic symmetric fixtures are written to the test file.
// Build the signing input independently for all three HMAC sizes. Exercise
// both detached modes, including arbitrary octets that cannot be JSON text.
func testCompactSignatures(t *testing.T) {
	var src strings.Builder
	src.WriteString(`secret ← [64] ▽ [7u8]
Check spec ←
    data ← (u8 ⍕ 256 ∣ ⍳ spec.size).packed
    key ← ⟨alg: spec.alg, key: secret, b64: spec.encoded, detached: spec.detached⟩
    ⟨token: token⟩ ↞ key std.jose.jws.Sign data
    parts ← "." std.text.Split token
    parts[0] ≢ spec.header : false
    parts[2] ≢ spec.signature : false
    spec.detached ∧ parts[1] ≢ "" : false
    ⟨verified: v⟩ ↞ (key ∪ ⟨payload: data⟩) std.jose.jws.Verify token
    v.bytes ≡ data

`)
	key := bytes.Repeat([]byte{7}, 64)
	encoded := base64.RawURLEncoding.EncodeToString
	cases := 0
	for _, hash := range []crypto.Hash{crypto.SHA256, crypto.SHA384, crypto.SHA512} {
		alg := fmt.Sprintf("HS%d", hash.Size()*8)
		for _, mode := range []string{"attached", "detached", "raw"} {
			fmt.Fprintf(&src, "%q ⊨\n", alg+" "+mode)
			header := fmt.Sprintf(`{"alg":%q}`, alg)
			if mode == "raw" {
				header = fmt.Sprintf(`{"alg":%q,"b64":false,"crit":["b64"]}`, alg)
			}
			head := encoded([]byte(header))
			for _, n := range []int{0, 1, 2, 3, 46, 63, 64, 65, 257, 65536} {
				payload := make([]byte, n)
				for i := range payload {
					payload[i] = byte(i)
				}
				mac := hmac.New(hash.New, key)
				io.WriteString(mac, head+".")
				if mode == "raw" {
					mac.Write(payload)
				} else {
					io.WriteString(mac, encoded(payload))
				}
				fmt.Fprintf(&src, "    Check ⟨alg: %q, detached: %t, encoded: %t, size: %d, header: %q, signature: %q⟩\n",
					alg, mode != "attached", mode != "raw", n, head, encoded(mac.Sum(nil)))
				cases++
			}
			src.WriteByte('\n')
		}
	}
	i := installed(t)
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, 9, mode...)
	}
	t.Logf("verified %d compact signing inputs in both modes", cases)
}

func testAuthorizationVectors(t *testing.T) {
	i := installed(t)
	tests, err := os.ReadFile(filepath.Join(i.root, "library", "tests", "fixtures", "security", "authorization.hap"))
	if err != nil {
		t.Fatal(err)
	}
	var src strings.Builder
	src.Write(tests)
	b64 := base64.RawURLEncoding.EncodeToString
	encode := func(s string) string { return b64([]byte(s)) }
	pubKey, privateKey, err := ed25519.GenerateKey(rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	jwk := fmt.Sprintf(`{"kty":"OKP","crv":"Ed25519","x":"%s"}`, b64(pubKey))
	head := encode(`{"alg":"Ed25519","typ":"JWT"}`)
	claims := encode(`{"iss":"service","aud":"app","exp":80}`)
	input := head + "." + claims
	token := input + "." + b64(ed25519.Sign(privateKey, []byte(input)))
	fmt.Fprintf(&src, `
"Independent Ed25519 JWT" ⊨
    verify ← ("Ed25519" std.jose.jwk.Decode b%q).key
    policy ← ⟨key: verify, issuer: "service", audience: "app", now: 70⟩
    80 = (policy std.jose.jwt.Verify %q).verified.expires

"Reject authenticated but unsupported protected headers" ⊨
    policy ← ⟨key: signer, issuer: "service", audience: "app", now: 70⟩
`, jwk, token)
	for _, extra := range []string{
		`"jku":"https://other.example/keys"`,
		`"crit":["b64"],"b64":false`,
		`"crit":["unknown"],"unknown":true`,
		`"alg":"HS256"`,
		`"kid":"other"`,
	} {
		header := encode(`{"kid":"local","typ":"JWT","alg":"HS256",` + extra + `}`)
		data := header + "." + claims
		mac := hmac.New(crypto.SHA256.New, []byte("12345678901234567890123456789012"))
		mac.Write([]byte(data))
		fmt.Fprintf(&src, "    Invalid policy std.jose.jwt.Verify %q\n", data+"."+b64(mac.Sum(nil)))
	}
	rsaKey, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		t.Fatal(err)
	}
	for j, h := range []crypto.Hash{crypto.SHA256, crypto.SHA384, crypto.SHA512} {
		size := h.Size() * 8
		curve := []elliptic.Curve{elliptic.P256(), elliptic.P384(), elliptic.P521()}[j]
		ec, err := ecdsa.GenerateKey(curve, rand.Reader)
		if err != nil {
			t.Fatal(err)
		}
		width := (curve.Params().BitSize + 7) / 8
		pub := elliptic.Marshal(curve, ec.X, ec.Y)
		for _, prefix := range []string{"HS", "ES", "RS", "PS"} {
			alg := fmt.Sprintf("%s%d", prefix, size)
			head := encode(fmt.Sprintf(`{"alg":"%s"}`, alg))
			input := head + "." + encode("content")
			hash := h.New()
			hash.Write([]byte(input))
			digest := hash.Sum(nil)
			var sig []byte
			var jwk string
			switch prefix {
			case "HS":
				key := []byte(strings.Repeat("x", h.Size()))
				mac := hmac.New(h.New, key)
				mac.Write([]byte(input))
				sig = mac.Sum(nil)
				jwk = fmt.Sprintf(`{"kty":"oct","key_ops":["verify"],"k":"%s"}`, b64(key))
			case "ES":
				r, s, err := ecdsa.Sign(rand.Reader, ec, digest)
				if err != nil {
					t.Fatal(err)
				}
				sig = append(r.FillBytes(make([]byte, width)), s.FillBytes(make([]byte, width))...)
				jwk = fmt.Sprintf(`{"kty":"EC","crv":"%s","x":"%s","y":"%s"}`, curve.Params().Name, b64(pub[1:1+width]), b64(pub[1+width:]))
			default:
				jwk = fmt.Sprintf(`{"kty":"RSA","n":"%s","e":"AQAB"}`, b64(rsaKey.N.Bytes()))
				if prefix == "RS" {
					sig, err = rsa.SignPKCS1v15(rand.Reader, rsaKey, h, digest)
				} else {
					sig, err = rsa.SignPSS(rand.Reader, rsaKey, h, digest, &rsa.PSSOptions{SaltLength: rsa.PSSSaltLengthEqualsHash})
				}
				if err != nil {
					t.Fatal(err)
				}
			}
			fmt.Fprintf(&src, `
"Independent %s compact signature" ⊨
    verify ← (%q std.jose.jwk.Decode b%q).key
    b"content" ≡ (verify std.jose.jws.Verify %q).verified.bytes
    Invalid verify std.jose.jws.Verify %q
    Invalid verify std.jose.jwa.Sign b"data"
`, alg, alg, jwk, input+"."+b64(sig), head+"."+encode("altered")+"."+b64(sig))
		}
		key := strings.Repeat("x", 16+8*j)
		alg := fmt.Sprintf("A%dGCM", len(key)*8)
		block, err := aes.NewCipher([]byte(key))
		if err != nil {
			t.Fatal(err)
		}
		aead, err := cipher.NewGCM(block)
		if err != nil {
			t.Fatal(err)
		}
		head := encode(fmt.Sprintf(`{"enc":"%s","alg":"dir"}`, alg))
		iv := make([]byte, 12)
		rand.Read(iv)
		sealed := aead.Seal(nil, iv, []byte("content"), []byte(head))
		prefix := head + ".." + b64(iv) + "." + b64(sealed[:7]) + "."
		good := prefix + b64(sealed[7:])
		sealed[7] ^= 1
		fmt.Fprintf(&src, `
"Independent %s compact encryption" ⊨
    aes ← ⟨alg: %q, key: b%q⟩
    b"content" ≡ (aes std.jose.jwe.Decrypt %q).bytes
    Invalid aes std.jose.jwe.Decrypt %q
`, alg, alg, key, good, prefix+b64(sealed[7:]))
	}
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, 27, mode...)
	}
}

// Register an independently encoded EC2 key and verify an assertion
// signed over the original authenticator data and clientDataJSON bytes.
func testPasskey(t *testing.T) {
	i := installed(t)
	key, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	rp := sha256.Sum256([]byte("id.test"))
	att := append(rp[:], 0x45)
	att = append(att, make([]byte, 20)...)
	att = append(att, 0, 3, 'k', 'e', 'y', 0xa5, 1, 2, 3, 0x26, 0x20, 1, 0x21, 0x58, 32)
	att = append(att, key.X.FillBytes(make([]byte, 32))...)
	att = append(att, 0x22, 0x58, 32)
	att = append(att, key.Y.FillBytes(make([]byte, 32))...)
	// The none attestation statement is an empty CBOR map.
	envelope := []byte("\xa3\x63fmt\x64none\x67attStmt\xa0\x68authData\x58")
	envelope = append(envelope, byte(len(att)))
	envelope = append(envelope, att...)
	auth := append(rp[:], 5, 0, 0, 0, 7)
	challenge := make([]byte, 32)
	if _, err := rand.Read(challenge); err != nil {
		t.Fatal(err)
	}
	client := fmt.Sprintf(`{"origin":"https://id.test", "type":"webauthn.get","challenge":"%s","crossOrigin":false}`, base64.RawURLEncoding.EncodeToString(challenge))
	clientHash := sha256.Sum256([]byte(client))
	digest := sha256.Sum256(append(auth, clientHash[:]...))
	signature, err := ecdsa.SignASN1(rand.Reader, key, digest[:])
	if err != nil {
		t.Fatal(err)
	}
	file := i.write(t, fmt.Sprintf(`
Bytes hex ← (std.bytes.Unhex hex).bytes
Invalid result ← ("invalid" ⍙ result).exists
"Passkey ES256 binds the exact ceremony bytes" ⊨
    create ← b"independent-enrollment-challenge"
    scope ← ⟨rp: "id.test", origin: "https://id.test", challenge: create⟩
    data ← std.formats.json.Encode ⟨type: "webauthn.create", origin: scope.origin, challenge: std.bytes.Base64Url create⟩
    attestation ← Bytes "%x"
    ⟨credential: c⟩ ↞ scope std.auth.webauthn.Register ⟨id: b"key", client: data, attestation: attestation⟩
    c.algorithm = ¯7
    policy ← scope ∪ c ∪ ⟨challenge: Bytes "%x"⟩
    signature ← Bytes "%x"
    client ← Bytes "%x"
    proof ← ⟨id: c.id, authenticator: Bytes "%x", client: client, signature: signature⟩
    ⟨verified: ok⟩ ↞ policy std.auth.webauthn.Verify proof
    ok.counter = 7
    ⟨verified: _⟩ ↞ (policy ∪ ⟨algorithm: ¯9⟩) std.auth.webauthn.Verify proof
    Invalid (policy ∪ ⟨algorithm: ¯19⟩) std.auth.webauthn.Verify proof
    Invalid (policy ∪ ⟨counter: 0.5⟩) std.auth.webauthn.Verify proof
    Invalid (policy ∪ ⟨counter: ok.counter⟩) std.auth.webauthn.Verify proof
    Invalid policy std.auth.webauthn.Verify proof ∪ ⟨client: (client , b" ")⟩
    Invalid policy std.auth.webauthn.Verify proof ∪ ⟨signature: (signature , [0u8])⟩
    Invalid policy std.auth.webauthn.Verify proof ∪ ⟨signature: ¯1 ↓ signature⟩
    Invalid policy std.auth.webauthn.Verify proof ∪ ⟨authenticator: ((¯1 ↓ proof.authenticator) , [8u8])⟩
`, envelope, challenge, signature, client, auth))
	for _, mode := range bothModes {
		i.test(t, file, 1, mode...)
	}
}

// Compare all supported digit widths and digest profiles with the Go
// HMAC implementation. The largest time uses an exact integer beyond
// 64 bits, while the keyed moving factor still fits eight octets.
func testAuthenticationCounters(t *testing.T) {
	var inputs, expected []string
	key := []byte("public-test-key-0123456789")
	for _, alg := range []crypto.Hash{crypto.SHA1, crypto.SHA256, crypto.SHA512} {
		for digits, modulus := 6, uint32(1000000); digits <= 8; digits, modulus = digits+1, modulus*10 {
			for _, n := range []uint64{0, 1, 3, 7, 9, 10, 35, 100, 255, 256, 1234567, 1<<32 - 1, 1 << 32, 1<<53 + 1, 1 << 63, ^uint64(0)} {
				var raw [8]byte
				binary.BigEndian.PutUint64(raw[:], n)
				mac := hmac.New(alg.New, key)
				mac.Write(raw[:])
				digest := mac.Sum(nil)
				offset := digest[len(digest)-1] & 15
				value := binary.BigEndian.Uint32(digest[offset:]) & 0x7fffffff
				code := fmt.Sprintf("%0*d", digits, value%modulus)
				name := strings.ReplaceAll(alg.String(), "-", "")
				inputs = append(inputs, fmt.Sprintf("%s %d %d %s", name, digits, n, code))
				expected = append(expected, code)
			}
		}
	}
	checkLineApplication(t, `Number word ← (ℤ std.math.number.Parse word).number
Evaluate line ←
    fields ← " " std.text.Split line
    counter ← Number fields[2]
    params ← ⟨key: b"public-test-key-0123456789", digits: Number fields[1], hash: fields[0]⟩
    now ← 101 + 17 × counter
    timed ← params ∪ ⟨next: counter, now: now, period: 17, epoch: 101⟩
    ⟨verified: result⟩ ↞ timed std.auth.totp.Verify fields[3]
    result.next ≠ counter + 1 : "counter"
    code ← (timed std.auth.totp.Generate now).code
    fields[0] ≢ "SHA1" : code
    ⟨verified: found⟩ ↞ (params ∪ ⟨counter: counter⟩) std.auth.hotp.Verify fields[3]
    found ≢ result : "different counter"
    (params std.auth.hotp.Generate counter).code ≢ code : "different code"
    code
`, inputs, expected)
	t.Logf("verified %d fixed-width authentication codes", len(inputs))
}
