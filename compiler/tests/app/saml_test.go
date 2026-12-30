package app

import (
	"crypto"
	"crypto/ecdsa"
	"crypto/elliptic"
	"crypto/rand"
	"crypto/rsa"
	"crypto/sha256"
	"encoding/base64"
	"fmt"
	"strings"
	"testing"
)

// The two signed byte strings are literal canonical XML. The transmitted
// envelope uses inherited namespaces, different attribute order, entities
// and empty-element syntax, independently of Hapanta's normalization.
func testSAML(t *testing.T) {
	i := installed(t)
	const assertion = "urn:oasis:names:tc:SAML:2.0:assertion"
	const protocol = "urn:oasis:names:tc:SAML:2.0:protocol"
	const ds = "http://www.w3.org/2000/09/xmldsig#"
	const exc = "http://www.w3.org/2001/10/xml-exc-c14n#"
	const instant = "2026-01-01T00:00:00Z"
	const attrs = ` ID="_a" IssueInstant="` + instant + `" Version="2.0"`
	const issuer = `<s:Issuer>https://id.test</s:Issuer>`
	const subject = `<s:Subject><s:NameID>user &amp; guest</s:NameID><s:SubjectConfirmation Method="urn:oasis:names:tc:SAML:2.0:cm:bearer">` +
		`<s:SubjectConfirmationData InResponseTo="_123" NotOnOrAfter="2026-01-01T00:00:30Z" Recipient="https://app.test/acs"></s:SubjectConfirmationData></s:SubjectConfirmation></s:Subject>`
	const conditions = `<s:Conditions NotBefore="` + instant + `" NotOnOrAfter="2026-01-01T00:01:00Z"><s:AudienceRestriction><s:Audience>app</s:Audience></s:AudienceRestriction></s:Conditions>`
	const login = `<s:AuthnStatement AuthnInstant="` + instant + `"><s:AuthnContext><s:AuthnContextClassRef>urn:oasis:names:tc:SAML:2.0:ac:classes:PasswordProtectedTransport</s:AuthnContextClassRef></s:AuthnContext></s:AuthnStatement>`
	const attribute = `<s:AttributeStatement><s:Attribute FriendlyName="A&#x9;B&#xA;C&#xD;&amp;&lt;>&quot;" Name="org"><s:AttributeValue xml:lang="en">A&#xD;&lt;B&gt;</s:AttributeValue></s:Attribute></s:AttributeStatement>`
	const tail = "\n" + subject + conditions + login + attribute + `</s:Assertion>`
	const canonical = `<s:Assertion xmlns:s="` + assertion + `"` + attrs + `>` + issuer + "\n " + tail
	digest := sha256.Sum256([]byte(canonical))
	method := func(name, url string) string {
		return `<ds:` + name + ` Algorithm="` + url + `"></ds:` + name + `>`
	}
	signed := func(algorithm string) string {
		return `<ds:SignedInfo xmlns:ds="` + ds + `">` + method("CanonicalizationMethod", exc) +
			method("SignatureMethod", "http://www.w3.org/2001/04/xmldsig-more#"+algorithm+"-sha256") +
			`<ds:Reference URI="#_a"><ds:Transforms>` + method("Transform", ds+"enveloped-signature") + method("Transform", exc) +
			`</ds:Transforms>` + method("DigestMethod", "http://www.w3.org/2001/04/xmlenc#sha256") +
			`<ds:DigestValue>` + base64.StdEncoding.EncodeToString(digest[:]) + `</ds:DigestValue></ds:Reference></ds:SignedInfo>`
	}
	wire := func(info string, sig []byte) string {
		outer := `<p:Response xmlns:s="` + assertion + `" xmlns:p="` + protocol + `" xmlns:ds="` + ds + `" ID="_r" IssueInstant="` + instant + `" Version="2.0" InResponseTo="_123" Destination="https://app.test/acs">` +
			issuer + `<p:Status><p:StatusCode Value="urn:oasis:names:tc:SAML:2.0:status:Success"/></p:Status>`
		head := `<s:Assertion Version="2.0" ID="_a" IssueInstant="` + instant + `">` + issuer + "\n "
		info = strings.Replace(info, ` xmlns:ds="`+ds+`"`, "", 1)
		info = strings.ReplaceAll(info, `"></ds:Transform>`, `"/>`)
		content := strings.ReplaceAll(tail, "&#xD;", "&#13;")
		content = strings.Replace(content, "&#x9;", "&#9;", 1)
		content = strings.Replace(content, "&#xA;", "&#10;", 1)
		content = strings.Replace(content, "&lt;>&quot;", "&lt;&gt;&#34;", 1)
		content = strings.Replace(content, "user &amp; guest", "user &#38; guest", 1)
		return outer + head + "<ds:Signature>" + info + "<ds:SignatureValue>\n" + base64.StdEncoding.EncodeToString(sig) +
			"\n</ds:SignatureValue><ds:KeyInfo><ds:KeyName>ignored</ds:KeyName></ds:KeyInfo></ds:Signature>" + content + "</p:Response>"
	}
	ec, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	info := signed("ecdsa")
	h := sha256.Sum256([]byte(info))
	r, s, err := ecdsa.Sign(rand.Reader, ec, h[:])
	if err != nil {
		t.Fatal(err)
	}
	sig := make([]byte, 64)
	r.FillBytes(sig[:32])
	s.FillBytes(sig[32:])
	input := wire(info, sig)
	standalone := strings.TrimSuffix(input[strings.Index(input, "<s:Assertion "):], "</p:Response>")
	standalone = strings.Replace(standalone, "<s:Assertion ", `<s:Assertion xmlns:ds="`+ds+`" xmlns:s="`+assertion+`" `, 1)
	key, err := rsa.GenerateKey(rand.Reader, 2048)
	if err != nil {
		t.Fatal(err)
	}
	info = signed("rsa")
	h = sha256.Sum256([]byte(info))
	rsig, err := rsa.SignPKCS1v15(rand.Reader, key, crypto.SHA256, h[:])
	if err != nil {
		t.Fatal(err)
	}
	doc := wire(info, rsig)
	rsig[0] ^= 1
	invalid := wire(info, rsig)
	script := fmt.Sprintf(`
Bytes hex ← (std.bytes.Unhex hex).bytes
ec ← ⟨alg: "ES256", x: Bytes "%x", y: Bytes "%x"⟩
rsa ← ⟨alg: "RS256", n: Bytes "%x", e: Bytes "010001"⟩
now ← (std.time.ParseInstant "2026-01-01T00:00:00Z").parsed
policy ← ⟨issuer: "https://id.test", audience: "app", request: "_123", consumer: "https://app.test/acs", now: now⟩
key Read xml ← (policy ∪ ⟨key: key⟩) std.auth.saml.Bearer std.text.Utf8 xml
xml ← %q
Invalid value ← ("invalid" ⍙ value).exists
Reject pair ← Invalid ec Read std.text.Replace ⟨find: pair[0], with: pair[1], in: xml⟩

"Externally signed ES256 and RS256 assertions" ⊨
    ⟨bearer: first⟩ ↞ ec Read xml
    first.subject ≡ "user & guest"
    first.id ≡ "_a"
    first ≡ (ec Read %q).bearer
    ⟨bearer: second⟩ ↞ rsa Read %q
    first ≡ second

"Reject bad signatures, changed signed data and wrong keys" ⊨
    Invalid rsa Read %q
    Invalid rsa Read xml
    Reject "user &#38; guest"‿"someone else"
    Reject "Name=\"org\""‿"Name=\"team\""
    Reject "A&#9;B"‿"A B"
    Reject "B&#10;C"‿"B C"
    Reject "URI=\"#_a\""‿"URI=\"#_r\""
    Reject "enveloped-signature"‿"other-transform"
    Reject "ecdsa-sha256"‿"rsa-sha256"

"Reject wrapping, duplicate IDs and invalid response bindings" ⊨
    Reject "<ds:KeyInfo>"‿"<ds:KeyInfo><s:Assertion ID=\"_a\"/>"
    Reject "</p:Response>"‿"<s:Assertion ID=\"_other\"/></p:Response>"
    Reject "ID=\"_r\""‿"ID=\"_a\""
    Reject "status:Success"‿"status:Requester"
    Reject "InResponseTo=\"_123\""‿"InResponseTo=\"_other\""
    Reject "user &#38; guest"‿"user<!--split--> &#38; guest"
    Reject "<ds:KeyInfo>"‿"<ds:KeyInfo xml:base=\"https://unknown.test/\">"
    Reject "<ds:KeyInfo>"‿"<ds:KeyInfo><ds:Signature/></ds:KeyInfo>"
    Invalid ec Read "<broken"
`, ec.X.FillBytes(make([]byte, 32)), ec.Y.FillBytes(make([]byte, 32)), key.N.Bytes(), input, standalone, doc, invalid)
	file := i.write(t, script)
	for _, mode := range bothModes {
		i.test(t, file, 3, mode...)
	}
}
