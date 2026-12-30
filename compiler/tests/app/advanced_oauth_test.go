package app

import (
	"crypto/ecdsa"
	"crypto/ed25519"
	"crypto/elliptic"
	"crypto/rand"
	"crypto/sha256"
	"encoding/base64"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"testing"
)

func TestAdvancedOAuth(t *testing.T) {
	i := installed(t)
	t.Run("independent-proofs", func(t *testing.T) { testOAuthProofs(t, i) })
	config, trust := protocolTLS(t, i.work)
	b64 := base64.RawURLEncoding
	hash := func(s string) string {
		sum := sha256.Sum256([]byte(s))
		return b64.EncodeToString(sum[:])
	}
	public := ed25519.NewKeyFromSeed([]byte("12345678901234567890123456789012")).Public().(ed25519.PublicKey)
	x := b64.EncodeToString(public)
	jkt := hash(fmt.Sprintf(`{"crv":"Ed25519","kty":"OKP","x":"%s"}`, x))
	verify := func(jwt, typ string) map[string]any {
		parts := strings.Split(jwt, ".")
		if len(parts) != 3 {
			t.Error("expected compact signed JWT")
			return nil
		}
		sig, err := b64.DecodeString(parts[2])
		if err != nil || !ed25519.Verify(public, []byte(parts[0]+"."+parts[1]), sig) {
			t.Error("invalid Ed25519 signature")
		}
		decode := func(s string) map[string]any {
			raw, err := b64.DecodeString(s)
			var object map[string]any
			if err != nil || json.Unmarshal(raw, &object) != nil {
				t.Error("bad JWT encoding")
			}
			return object
		}
		header := decode(parts[0])
		if header["typ"] != typ || header["alg"] != "Ed25519" {
			t.Error("incorrect JOSE header")
		}
		if typ == "dpop+jwt" {
			jwk, _ := header["jwk"].(map[string]any)
			if len(jwk) != 3 || jwk["kty"] != "OKP" || jwk["crv"] != "Ed25519" || jwk["x"] != x {
				t.Error("expected only the public key in proof")
			}
		}
		return decode(parts[1])
	}
	server := httptest.NewUnstartedServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		origin := "https://" + r.Host
		issuer := origin + "/tenant"
		w.Header().Set("Content-Type", "application/json")
		w.Header().Set("Cache-Control", "no-store")
		if r.URL.Path == "/tenant/.well-known/openid-configuration" {
			if r.Method != "GET" || r.URL.RawQuery != "" || r.Header.Get("Authorization") != "" {
				t.Error("unexpected OpenID discovery request")
			}
			fmt.Fprintf(w, `{"issuer":"%[1]s/tenant","token_endpoint":"%[1]s/token","authorization_endpoint":"%[1]s/auth","response_types_supported":["code"],"jwks_uri":"%[1]s/keys","subject_types_supported":["pairwise"],"id_token_signing_alg_values_supported":["ES256","RS256"]}`, origin)
			return
		}
		if r.URL.Path == "/.well-known/oauth-authorization-server/tenant" {
			if r.Method != "GET" {
				t.Error("discovery method")
			}
			fmt.Fprintf(w, `{"issuer":"%[1]s/tenant","token_endpoint":"%[1]s/token","authorization_endpoint":"%[1]s/auth","response_types_supported":["code"],"device_authorization_endpoint":"%[1]s/device","registration_endpoint":"%[1]s/register","introspection_endpoint":"%[1]s/check","revocation_endpoint":"%[1]s/revoke","pushed_authorization_request_endpoint":"%[1]s/par","require_pushed_authorization_requests":true}`, origin)
			return
		}
		if r.URL.Path == "/api" {
			claims := verify(r.Header.Get("DPoP"), "dpop+jwt")
			if r.Method != "GET" || r.URL.RawQuery != "v=1" || r.Header.Get("Authorization") != "DPoP sample" || claims["ath"] != hash("sample") || claims["htm"] != "GET" || claims["htu"] != origin+"/api" {
				t.Error("incorrect proof-bound resource request")
			}
			w.WriteHeader(204)
			return
		}
		if r.Method != "POST" || r.URL.RawQuery != "" {
			t.Error("expected POST with no query")
		}
		if r.URL.Path == "/register" {
			var meta struct {
				Redirects []string `json:"redirect_uris"`
			}
			if r.Header.Get("Authorization") != "Bearer test" || r.Header.Get("Content-Type") != "application/json" || json.NewDecoder(r.Body).Decode(&meta) != nil || len(meta.Redirects) != 1 || meta.Redirects[0] != "org.test.app:/oauth" {
				t.Error("registration payload")
			}
			w.WriteHeader(201)
			io.WriteString(w, `{"client_id":"new","redirect_uris":["org.test.app:/oauth"],"token_endpoint_auth_method":"none"}`)
			return
		}
		if r.ParseForm() != nil {
			t.Error("invalid form")
			w.WriteHeader(400)
			return
		}
		value := r.PostForm.Get
		switch r.URL.Path {
		case "/par":
			claims := verify(value("client_assertion"), "client-authentication+jwt")
			if claims["iss"] != "app" || claims["sub"] != "app" || claims["aud"] != issuer || claims["exp"] != float64(160) || value("client_assertion_type") != "urn:ietf:params:oauth:client-assertion-type:jwt-bearer" || len(r.PostForm["client_id"]) != 1 || value("client_id") != "app" || value("resource") != "urn:example:api" || value("dpop_jkt") != jkt || len(value("code_challenge")) != 43 || value("code_verifier") != "" {
				t.Error("PAR client assertion or parameters")
			}
			w.WriteHeader(201)
			io.WriteString(w, `{"request_uri":"urn:example:ref","expires_in":60}`)
		case "/token":
			switch value("grant_type") {
			case "urn:ietf:params:oauth:grant-type:device_code":
				if value("device_code") != "private" {
					t.Error("missing device code")
				}
				w.WriteHeader(400)
				io.WriteString(w, `{"error":"slow_down"}`)
			case "urn:ietf:params:oauth:grant-type:token-exchange":
				if value("subject_token") != "sample" || value("requested_token_type") != "urn:example:token" {
					t.Error("exchange parameters")
				}
				io.WriteString(w, `{"issued_token_type":"urn:example:token","access_token":"converted","token_type":"Bearer"}`)
			case "authorization_code":
				claims := verify(r.Header.Get("DPoP"), "dpop+jwt")
				if claims["htu"] != origin+"/token" || claims["htm"] != "POST" || claims["ath"] != nil || claims["iat"] != float64(101) || len(value("code_verifier")) != 43 {
					t.Error("token request proof")
				}
				if claims["nonce"] == nil {
					w.Header().Set("DPoP-Nonce", "another")
					w.WriteHeader(400)
					io.WriteString(w, `{"error":"use_dpop_nonce"}`)
					return
				}
				if claims["nonce"] != "another" || claims["jti"] != "retry" {
					t.Error("proof retry")
				}
				io.WriteString(w, `{"token_type":"DPoP","access_token":"sample"}`)
			default:
				t.Error("unexpected grant")
				w.WriteHeader(400)
			}
		case "/device":
			if value("client_id") != "app" || value("scope") != "read" {
				t.Error("device parameters")
			}
			fmt.Fprintf(w, `{"user_code":"TEST","device_code":"private","verification_uri":"%s/activate","expires_in":300}`, origin)
		case "/check", "/revoke":
			id, secret, ok := r.BasicAuth()
			if !ok || id != "app" || secret != "pass" || value("token") != "sample" {
				t.Error("token management request")
			}
			if r.URL.Path == "/check" {
				fmt.Fprintf(w, `{"active":true,"cnf":{"jkt":"%s"}}`, jkt)
			}
		default:
			t.Error("unexpected endpoint")
			w.WriteHeader(404)
		}
	}))
	server.TLS = config
	server.StartTLS()
	defer server.Close()
	for n, mode := range bothModes {
		i.test(t, filepath.Join(i.root, "library", "tests", "fixtures", "security", "oauth-proofs.hap"), 7, mode...)
		args := append([]string{"--grant", "argv", "--grant", "entropy", "--grant", "exchange=" + server.URL + ";trust=" + trust}, mode...)
		exe := i.build(t, "library/tests/fixtures/security/oauth-endpoints.hap", fmt.Sprintf("advancedoauth%d", n), args...)
		out, stderr := i.invoke(t, exe, "", 0, server.URL)
		if out != "" || stderr != "" {
			t.Fatal("unexpected OAuth client output")
		}
	}
}

// Check the inbound verifier with compact JWTs produced outside Hapanta.
func testOAuthProofs(t *testing.T, i installation) {
	b64 := base64.RawURLEncoding.EncodeToString
	encode := func(s string) string { return b64([]byte(s)) }
	key, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	jwk := fmt.Sprintf(`{"crv":"P-256","kty":"EC","x":"%s","y":"%s"}`, b64(key.X.FillBytes(make([]byte, 32))), b64(key.Y.FillBytes(make([]byte, 32))))
	thumb := sha256.Sum256([]byte(jwk))
	proof := func(public string) string {
		header := fmt.Sprintf(`{"typ":"dpop+jwt","alg":"ES256","jwk":%s}`, public)
		input := encode(header) + "." + encode(`{"htm":"POST","htu":"https://id.test/token","iat":110,"jti":"external"}`)
		digest := sha256.Sum256([]byte(input))
		r, s, err := ecdsa.Sign(rand.Reader, key, digest[:])
		if err != nil {
			t.Fatal(err)
		}
		sig := make([]byte, 64)
		r.FillBytes(sig[:32])
		s.FillBytes(sig[32:])
		return input + "." + b64(sig)
	}
	pub, signer, err := ed25519.GenerateKey(rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	client := func(audience string) string {
		claims := fmt.Sprintf(`{"iss":"app","sub":"app","aud":"%s","exp":150,"jti":"one"}`, audience)
		input := encode(`{"alg":"Ed25519"}`) + "." + encode(claims)
		return input + "." + b64(ed25519.Sign(signer, []byte(input)))
	}
	file := i.write(t, fmt.Sprintf(`
Invalid value ← ("invalid" ⍙ value).exists
"Independent ES256 proof with a public JWK" ⊨
    policy ← ⟨alg: "ES256", uri: "https://id.test/token", method: "POST", now: 111, seen: 0 ↑ [""]⟩
    proof ← %q
    %q ≡ (policy std.auth.dpop.Verify proof).verified.jkt
    Invalid (policy ∪ ⟨alg: "Ed25519"⟩) std.auth.dpop.Verify proof
    Invalid policy std.auth.dpop.Verify %q

"Untyped assertion and PAR audience rules" ⊨
    key ← ("Ed25519" std.jose.jwk.Decode b%q).key
    policy ← ⟨clientId: "app", issuer: "https://id.test", now: 111, key: key, seen: 0 ↑ [""]⟩
    assertion ← %q
    "one" ≡ (policy std.auth.oauth.VerifyClient assertion).verified.id
    Invalid (policy ∪ ⟨requireType: true⟩) std.auth.oauth.VerifyClient assertion
    Invalid policy std.auth.oauth.VerifyClient %q
`, proof(jwk), b64(thumb[:]), proof(strings.TrimSuffix(jwk, "}")+`,"d":"forbidden"}`),
		fmt.Sprintf(`{"kty":"OKP","crv":"Ed25519","x":"%s"}`, b64(pub)), client("https://id.test"), client("https://id.test/par")))
	for _, mode := range bothModes {
		i.test(t, file, 2, mode...)
	}
}
