package app

import (
	"crypto"
	"crypto/ecdsa"
	"crypto/elliptic"
	"crypto/rand"
	"crypto/rsa"
	"crypto/x509"
	"crypto/x509/pkix"
	"encoding/asn1"
	"encoding/base64"
	"encoding/pem"
	"fmt"
	"math/big"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

// Generate an isolated PKI. Only public DER fixtures go into the test program.
// The verifier takes an explicit time. No certificate is installed on the host.
func TestCertificates(t *testing.T) {
	t.Run("envelopes", testKeyEnvelopes)
	t.Run("algorithms", testCertificateAlgorithms)
	i := installed(t)
	var src strings.Builder
	emit := func(name string, der []byte) {
		fmt.Fprintf(&src, "%s ← (std.bytes.Unbase64 %q).bytes\n", name, base64.StdEncoding.EncodeToString(der))
	}
	key := func() *ecdsa.PrivateKey {
		k, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
		if err != nil {
			t.Fatal(err)
		}
		return k
	}
	now := time.Unix(1780000000, 0).UTC()
	template := func(n int64, name string) *x509.Certificate {
		return &x509.Certificate{SerialNumber: big.NewInt(n), Subject: pkix.Name{CommonName: name}, NotBefore: now.Add(-time.Hour), NotAfter: now.Add(time.Hour), BasicConstraintsValid: true}
	}
	issue := func(name string, c, parent *x509.Certificate, pub, signer *ecdsa.PrivateKey) *x509.Certificate {
		der, err := x509.CreateCertificate(rand.Reader, c, parent, &pub.PublicKey, signer)
		if err != nil {
			t.Fatal(err)
		}
		emit(name, der)
		result, err := x509.ParseCertificate(der)
		if err != nil {
			t.Fatal(err)
		}
		return result
	}
	rk, ik, lk := key(), key(), key()
	ca := template(1, "Test root")
	ca.IsCA = true
	ca.KeyUsage = x509.KeyUsageCertSign | x509.KeyUsageCRLSign
	root := issue("root", ca, ca, rk, rk)
	limited := *ca
	limited.PermittedDNSDomainsCritical = true
	limited.PermittedEmailAddresses = []string{"xn--bcher-kva.example"}
	issue("limited", &limited, &limited, rk, rk)
	limited.ExcludedEmailAddresses = []string{"xn--bcher-kva.example"}
	issue("forbidden", &limited, &limited, rk, rk)
	limited.PermittedEmailAddresses = []string{"example.com"}
	limited.PermittedDNSDomains = []string{"example"}
	issue("allowed", &limited, &limited, rk, rk)
	limited.PermittedDNSDomains = []string{"ample"}
	issue("wrongSuffix", &limited, &limited, rk, rk)
	badCA := *ca
	badCA.KeyUsage = 0
	issue("noUsage", &badCA, &badCA, rk, rk)
	badCA.KeyUsage = x509.KeyUsageCertSign
	issue("noCrlSign", &badCA, &badCA, rk, rk)
	list := func(name string, issuer *x509.Certificate, signer *ecdsa.PrivateKey, revoked bool) {
		crl := &x509.RevocationList{Number: big.NewInt(17), ThisUpdate: now.Add(-time.Minute), NextUpdate: now.Add(time.Minute)}
		if revoked {
			crl.RevokedCertificateEntries = []x509.RevocationListEntry{{SerialNumber: big.NewInt(2), RevocationTime: now.Add(-time.Minute), ReasonCode: 1}}
		}
		data, err := x509.CreateRevocationList(rand.Reader, crl, issuer, signer)
		if err != nil {
			t.Fatal(err)
		}
		emit(name, data)
	}
	list("clean", root, rk, false)
	list("revoked", root, rk, true)
	leaf := template(2, "Test leaf")
	leaf.KeyUsage = x509.KeyUsageDigitalSignature
	leaf.ExtKeyUsage = []x509.ExtKeyUsage{x509.ExtKeyUsageServerAuth}
	leaf.DNSNames = []string{"xn--bcher-kva.example"}
	leaf.EmailAddresses = []string{"User@EXAMPLE.com"}
	leaf.PolicyIdentifiers = []asn1.ObjectIdentifier{{1, 2, 3, 4}}
	cert := issue("leaf", leaf, root, lk, rk)
	emit("expectedPem", pem.EncodeToMemory(&pem.Block{Type: "CERTIFICATE", Bytes: cert.Raw}))
	emit("spki", cert.RawSubjectPublicKeyInfo)
	emit("subject", cert.RawSubject)
	noRev := pkix.Extension{Id: asn1.ObjectIdentifier{2, 5, 29, 56}, Value: asn1.NullBytes}
	leaf.ExtraExtensions = []pkix.Extension{noRev}
	issue("shortLived", leaf, root, lk, rk)
	leaf.OCSPServer = []string{"http://example.test/ocsp"}
	issue("conflict", leaf, root, lk, rk)
	leaf.OCSPServer = nil
	leaf.CRLDistributionPoints = []string{"http://example.test/issuer.crl"}
	issue("crlConflict", leaf, root, lk, rk)
	leaf.CRLDistributionPoints = nil
	responder := *leaf
	responder.ExtKeyUsage = []x509.ExtKeyUsage{x509.ExtKeyUsageOCSPSigning}
	responder.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{1, 3, 6, 1, 5, 5, 7, 48, 1, 5}, Value: asn1.NullBytes}}
	issue("responder", &responder, root, lk, rk)
	invalid := *leaf
	invalid.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{1, 2, 3, 45}, Critical: true, Value: asn1.NullBytes}}
	issue("unknownCritical", &invalid, root, lk, rk)
	leaf.ExtraExtensions[0].Critical = true
	issue("criticalNoRev", leaf, root, lk, rk)
	broken := *ca
	broken.ExtraExtensions = []pkix.Extension{noRev}
	issue("noRevCA", &broken, &broken, rk, rk)
	leaf.ExtraExtensions = nil
	leaf.DNSNames = nil
	leaf.EmailAddresses = nil
	// otherName [0] with id-on-SmtpUTF8Mailbox and an explicit UTF8String.
	asn := func(value any) []byte {
		raw, err := asn1.Marshal(value)
		if err != nil {
			t.Fatal(err)
		}
		return raw
	}
	mailbox := asn1.RawValue{Class: 2, Tag: 0, IsCompound: true, Bytes: asn(asn1.RawValue{Tag: 12, Bytes: []byte("é@xn--bcher-kva.example")})}
	other := asn1.RawValue{Class: 2, Tag: 0, IsCompound: true, Bytes: append(asn(asn1.ObjectIdentifier{1, 3, 6, 1, 5, 5, 7, 8, 9}), asn(mailbox)...)}
	leaf.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{2, 5, 29, 17}, Value: asn([]asn1.RawValue{other})}}
	issue("smtp", leaf, root, lk, rk)
	mid := template(3, "Intermediate")
	mid.KeyUsage = ca.KeyUsage
	mid.IsCA = true
	mid.PolicyIdentifiers = []asn1.ObjectIdentifier{{1, 2, 3, 5}, {1, 2, 3, 6}}
	type mapping struct{ From, To asn1.ObjectIdentifier }
	mid.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{2, 5, 29, 33}, Value: asn([]mapping{
		{asn1.ObjectIdentifier{1, 2, 3, 5}, asn1.ObjectIdentifier{1, 2, 3, 4}},
		{asn1.ObjectIdentifier{1, 2, 3, 6}, asn1.ObjectIdentifier{1, 2, 3, 4}},
	})}}
	intermediate := issue("intermediate", mid, root, ik, rk)
	leaf.ExtraExtensions = nil
	issue("mapped", leaf, intermediate, lk, ik)
	leaf.PolicyIdentifiers = []asn1.ObjectIdentifier{{2, 5, 29, 32, 0}}
	issue("wild", leaf, root, lk, rk)
	leaf.PolicyIdentifiers = nil
	issue("absent", leaf, root, lk, rk)
	list("secondList", intermediate, ik, false)
	// An intermediate can require explicit policy on the next certificate.
	mid.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{2, 5, 29, 36}, Critical: true, Value: []byte{0x30, 3, 0x80, 1, 0}}}
	issue("explicitCA", mid, root, ik, rk)
	mid.ExtraExtensions = []pkix.Extension{{Id: asn1.ObjectIdentifier{2, 5, 29, 54}, Critical: true, Value: []byte{2, 1, 0}}}
	issue("noWildcardCA", mid, root, ik, rk)
	tests, err := os.ReadFile(filepath.Join(i.root, "library", "tests", "fixtures", "security", "certificates.hap"))
	if err != nil {
		t.Fatal(err)
	}
	src.Write(tests)
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, 13, mode...)
	}
}

// Certificate signature OIDs select a digest separately from the curve.
// A mutating final byte must invalidate every certificate and CRL.
func testCertificateAlgorithms(t *testing.T) {
	i := installed(t)
	now := time.Unix(1780000000, 0).UTC()
	ec := func(c elliptic.Curve) crypto.Signer {
		private, err := ecdsa.GenerateKey(c, rand.Reader)
		if err != nil {
			t.Fatal(err)
		}
		return private
	}
	rsaKey, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		t.Fatal(err)
	}
	cases := []struct {
		name      string
		signer    crypto.Signer
		algorithm x509.SignatureAlgorithm
	}{
		{"P256 with SHA384", ec(elliptic.P256()), x509.ECDSAWithSHA384},
		{"P384 with SHA256", ec(elliptic.P384()), x509.ECDSAWithSHA256},
		{"P521 with SHA512", ec(elliptic.P521()), x509.ECDSAWithSHA512},
		{"RSA with SHA256", rsaKey, x509.SHA256WithRSA},
		{"RSA with SHA512", rsaKey, x509.SHA512WithRSA},
	}
	leafKey := ec(elliptic.P256())
	var src strings.Builder
	src.WriteString(`Flip data ← (¯1 ↓ data) , [1u8] ⊻∵ ¯1 ↑ data
Decode value ← (std.bytes.Unbase64 value).bytes
`)
	encode := base64.StdEncoding.EncodeToString
	for index, test := range cases {
		root := &x509.Certificate{SerialNumber: big.NewInt(1), Subject: pkix.Name{CommonName: "Offline root"}, NotBefore: now.Add(-time.Hour), NotAfter: now.Add(time.Hour), IsCA: true, BasicConstraintsValid: true, KeyUsage: x509.KeyUsageCertSign | x509.KeyUsageCRLSign}
		rootDER, err := x509.CreateCertificate(rand.Reader, root, root, test.signer.Public(), test.signer)
		if err != nil {
			t.Fatal(err)
		}
		root, err = x509.ParseCertificate(rootDER)
		if err != nil {
			t.Fatal(err)
		}
		leaf := &x509.Certificate{SerialNumber: big.NewInt(int64(index + 2)), Subject: pkix.Name{CommonName: "Server"}, DNSNames: []string{"service.test"}, NotBefore: root.NotBefore, NotAfter: root.NotAfter, SignatureAlgorithm: test.algorithm, KeyUsage: x509.KeyUsageDigitalSignature, ExtKeyUsage: []x509.ExtKeyUsage{x509.ExtKeyUsageServerAuth}}
		der, err := x509.CreateCertificate(rand.Reader, leaf, root, leafKey.Public(), test.signer)
		if err != nil {
			t.Fatal(err)
		}
		list := &x509.RevocationList{Number: big.NewInt(4), ThisUpdate: now.Add(-time.Minute), NextUpdate: now.Add(time.Minute), SignatureAlgorithm: test.algorithm}
		crl, err := x509.CreateRevocationList(rand.Reader, list, root, test.signer)
		if err != nil {
			t.Fatal(err)
		}
		fmt.Fprintf(&src, `
%q ⊨
    ca ← Decode %q
    cert ← Decode %q
    list ← Decode %q
    path ← ⟨root: ca, now: 1780000000, chain: [⊂ cert], crls: [⊂ list], dns: "service.test"⟩
    ("valid" ⍙ std.crypto.x509.Validate path).exists
    ("untrusted" ⍙ std.crypto.x509.Validate {[⊂ Flip cert]}⌾_.chain path).exists
    ("invalid" ⍙ std.crypto.x509.Validate {[⊂ Flip list]}⌾_.crls path).exists
`, test.name, encode(rootDER), encode(der), encode(crl))
	}
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, len(cases), mode...)
	}
}

// Test only the envelope. Arbitrary OCTET STRING contents are deliberately
// unrelated to a private key. Use separate Go codecs for DER and PEM.
func testKeyEnvelopes(t *testing.T) {
	i := installed(t)
	type envelope struct {
		Version   int
		Algorithm pkix.AlgorithmIdentifier
		Secret    []byte
		Bits      asn1.BitString `asn1:"optional,tag:1"`
	}
	var src strings.Builder
	src.WriteString(`
Decode data ← (std.bytes.Unbase64 data).bytes
algorithm ← (std.bytes.Unhex "300506032b6570").bytes
Make spec ←
    spec.version = 0 : ⟨algorithm: algorithm, privateKey: Decode spec.secret⟩
    ⟨algorithm: algorithm, privateKey: Decode spec.secret, publicKey: Decode spec.pub⟩
Check spec ←
    der ← Decode spec.der
    key ← (std.crypto.pkcs8.Decode der).key
    spec.version ≢ key.version : false
    (Decode spec.secret) ≢ key.privateKey : false
    der ≢ (std.crypto.pkcs8.Encode Make spec).bytes : false
    der ≢ (std.crypto.pkcs8.Encode key).bytes : false
    spec.pem ≢ ("TEST DATA" std.crypto.pem.Encode der).encoded : false
    part ← (std.crypto.pem.Decode spec.crlf).block
    "TEST DATA" ≢ part.label : false
    "tail\nend" ≢ part.rest : false
    der ≢ part.bytes : false
    ("invalid" ⍙ std.crypto.pkcs8.Decode ¯1 ↓ der).exists
`)
	b64 := base64.StdEncoding.EncodeToString
	sizes := []int{1, 2, 3, 25, 30, 32, 33, 47, 48, 49, 56, 57, 58, 112, 113, 114, 115, 127, 128, 129, 240, 241, 242, 255, 256, 257, 1024}
	for v := 0; v <= 1; v++ {
		fmt.Fprintf(&src, "%q ⊨\n", fmt.Sprintf("Go OneAsymmetricKey %d", v))
		for _, n := range sizes {
			e := envelope{Version: v, Algorithm: pkix.AlgorithmIdentifier{Algorithm: asn1.ObjectIdentifier{1, 3, 101, 112}}, Secret: make([]byte, n)}
			for j := range e.Secret {
				e.Secret[j] = byte(127*j + 17*n)
			}
			if v == 1 {
				e.Bits = asn1.BitString{Bytes: e.Secret, BitLength: n * 8}
			}
			der, err := asn1.Marshal(e)
			if err != nil {
				t.Fatal(err)
			}
			armor := string(pem.EncodeToMemory(&pem.Block{Type: "TEST DATA", Bytes: der}))
			crlf := "first\r" + strings.ReplaceAll(armor, "\n", "\r\n") + "tail\rend\r"
			fmt.Fprintf(&src, "    Check ⟨version: %d, secret: %q, pub: %q, der: %q, pem: %q, crlf: %q⟩\n",
				v, b64(e.Secret), b64(e.Bits.Bytes), b64(der), armor, crlf)
		}
	}
	file := i.write(t, src.String())
	for _, mode := range bothModes {
		i.test(t, file, 2, mode...)
	}
	t.Logf("checked %d Go DER envelopes and PEM blocks in both modes", 2*len(sizes))
}
