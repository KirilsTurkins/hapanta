package app

import (
	"bytes"
	"compress/gzip"
	"crypto"
	"crypto/ed25519"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"crypto/x509"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"encoding/xml"
	"io"
	"mime"
	"mime/multipart"
	"net/mail"
	"strings"
	"testing"
)

// Use ephemeral test keys. Go checks the transmitted DKIM signature and
// independently signs a simple/simple message with a nonterminal b tag.
func TestStandardMailAuth(t *testing.T) {
	env := installed(t)
	exe := env.build(t, "library/tests/fixtures/messaging/mailauth.hap", "mailauth", "--grant", "argv", "--grant", "stdout")
	invoke := func(args ...string) string {
		t.Helper()
		out, err := env.invoke(t, exe, "", 0, args...)
		if err != "" {
			t.Fatal(err)
		}
		return strings.TrimSpace(out)
	}
	wire := func(args ...string) []byte {
		t.Helper()
		data, err := hex.DecodeString(invoke(args...))
		if err != nil {
			t.Fatal(err)
		}
		return data
	}
	enc := base64.StdEncoding.EncodeToString
	hx := hex.EncodeToString
	hash := func(s string) []byte { h := sha256.Sum256([]byte(s)); return h[:] }
	for _, profile := range []struct {
		name, kind string
		bits       int
	}{{"ed25519", "ed25519", 0}, {"rsa1024", "rsa", 1024}, {"rsa2048", "rsa", 2048}} {
		t.Run(profile.name, func(t *testing.T) {
			kind := profile.kind
			var args []string
			var key []byte
			var check func([]byte, []byte) bool
			var sign func([]byte) []byte
			if kind == "rsa" {
				priv, err := rsa.GenerateKey(rand.Reader, profile.bits)
				if err != nil {
					t.Fatal(err)
				}
				key, err = x509.MarshalPKIXPublicKey(&priv.PublicKey)
				if err != nil {
					t.Fatal(err)
				}
				args = []string{kind, hx(priv.N.Bytes()), "010001", hx(priv.Primes[0].Bytes()), hx(priv.Primes[1].Bytes())}
				check = func(digest, sig []byte) bool {
					return rsa.VerifyPKCS1v15(&priv.PublicKey, crypto.SHA256, digest, sig) == nil
				}
				sign = func(digest []byte) []byte {
					sig, err := rsa.SignPKCS1v15(rand.Reader, priv, crypto.SHA256, digest)
					if err != nil {
						t.Fatal(err)
					}
					return sig
				}
			} else {
				pub, priv, err := ed25519.GenerateKey(rand.Reader)
				if err != nil {
					t.Fatal(err)
				}
				key = pub
				args = []string{kind, hx(priv.Seed())}
				check = func(digest, sig []byte) bool { return ed25519.Verify(pub, digest, sig) }
				sign = func(digest []byte) []byte { return ed25519.Sign(priv, digest) }
			}
			record := "v=DKIM1; k=" + kind + "; p=" + enc(key)
			data := string(wire(args...))
			before, tail, ok := strings.Cut(data, "\r\n b=")
			if !ok || !strings.Contains(before, "bh="+enc(hash("A test\r\n"))) {
				t.Fatal("missing canonical body hash")
			}
			sig, err := base64.StdEncoding.DecodeString(strings.Split(tail, "\r\n")[0])
			if err != nil {
				t.Fatal(err)
			}
			field := "dkim-signature:" + strings.ReplaceAll(strings.TrimPrefix(before, "DKIM-Signature: "), "\r\n ", " ") + " b="
			if !check(hash("from:User <u@example.org>\r\nsubject:one two three\r\n"+field), sig) {
				t.Fatal("Go rejected DKIM signature")
			}
			verify := func(message, want string) {
				t.Helper()
				if got := invoke("verify", record, hx([]byte(message))); got != want {
					t.Fatalf("got %q, want %q", got, want)
				}
			}
			verify(data, "pass")
			verify(strings.Replace(data, "one", "other", 1), "fail")
			verify(data+"x", "fail")
			prefix := "DKIM-Signature: v=1; a=" + kind + "-sha256; s=mail; d=example.org; h=from; b="
			suffix := "; bh=" + enc(hash("\r\n")) + "; x=101"
			from := "From: user@example.org\r\n"
			signed := prefix + enc(sign(hash(from+prefix+suffix))) + suffix + "\r\n" + from + "\r\n"
			verify(signed, "pass")
			verify(strings.Replace(signed, "x=101", "x=99", 1), "fail")
			if got := invoke("verify", "p=", hx([]byte(signed))); got != "invalid" {
				t.Fatal("accepted revoked key")
			}
		})
	}
	t.Run("failure", func(t *testing.T) {
		msg, err := mail.ReadMessage(bytes.NewReader(wire("failure")))
		if err != nil {
			t.Fatal(err)
		}
		typ, params, err := mime.ParseMediaType(msg.Header.Get("Content-Type"))
		if err != nil || typ != "multipart/report" || params["report-type"] != "feedback-report" {
			t.Fatal("invalid ARF type")
		}
		reader := multipart.NewReader(msg.Body, params["boundary"])
		for i, want := range []string{"text/plain", "message/feedback-report", "text/rfc822-headers"} {
			part, err := reader.NextPart()
			if err != nil || part.Header.Get("Content-Type") != want {
				t.Fatalf("part %d: %v", i, err)
			}
			raw, err := io.ReadAll(part)
			if err != nil {
				t.Fatal(err)
			}
			if i == 1 {
				arf, err := mail.ReadMessage(bytes.NewReader(append(raw, '\r', '\n', '\r', '\n')))
				if err != nil || arf.Header.Get("Identity-Alignment") != "dkim" || arf.Header.Get("DKIM-Selector") != "mail" || arf.Header.Get("Auth-Failure") != "dmarc" {
					t.Fatalf("ARF feedback: %v", err)
				}
			}
			if i == 2 && string(raw) != "From: redacted@example.org" {
				t.Fatal("unexpected message evidence")
			}
		}
		if _, err := reader.NextPart(); err != io.EOF {
			t.Fatal("extra MIME part")
		}
	})
	t.Run("tlsrpt", func(t *testing.T) {
		var report struct {
			Policies []struct {
				Summary map[string]int
				Details []map[string]any `json:"failure-details"`
			}
		}
		if err := json.Unmarshal(wire("tls"), &report); err != nil || len(report.Policies) != 1 {
			t.Fatalf("TLS report: %v", err)
		}
		p := report.Policies[0]
		if p.Summary["total-successful-session-count"] != 12 || len(p.Details) != 1 || p.Details[0]["sending-mta-ip"] != "192.0.2.1" {
			t.Fatalf("TLS policy: %+v", p)
		}
	})
	t.Run("aggregate", func(t *testing.T) {
		zr, err := gzip.NewReader(bytes.NewReader(wire()))
		if err != nil {
			t.Fatal(err)
		}
		data, err := io.ReadAll(zr)
		if err != nil {
			t.Fatal(err)
		}
		if err := zr.Close(); err != nil {
			t.Fatal(err)
		}
		var report struct {
			XMLName xml.Name `xml:"urn:ietf:params:xml:ns:dmarc-2.0 feedback"`
			Org     string   `xml:"report_metadata>org_name"`
			Count   int      `xml:"record>row>count"`
		}
		if err := xml.Unmarshal(data, &report); err != nil || report.Org != "A & B" || report.Count != 4 {
			t.Fatalf("aggregate %+v: %v", report, err)
		}
		var z bytes.Buffer
		writer := gzip.NewWriter(&z)
		if _, err := writer.Write(bytes.Replace(data, []byte("A &amp; B"), []byte("Independent"), 1)); err != nil {
			t.Fatal(err)
		}
		if err := writer.Close(); err != nil {
			t.Fatal(err)
		}
		if got := invoke("read", hx(z.Bytes())); got != "Independent" {
			t.Fatalf("Go gzip read: %s", got)
		}
	})
}
