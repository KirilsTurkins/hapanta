# Certificates and key formats

[Library](../../README.md) · [Guides](../README.md) · [std.crypto](../../modules.md#crypto) · [Security packages](../../packages.md#security)

These modules use positional byte vectors. **Only a successful `std.crypto.x509.Validate` establishes a trusted path.** Decoding PEM, reading a certificate or evaluating certificate policies alone cannot authenticate a peer. The caller provisions the trusted root separately from the received chain. TLS connections continue to use [the transport provider](../network/protocols.md#stream-security).

[Certificate profiles](../../../../library/packages/security/certificates) · [Key documents](../../../../library/packages/security/keys) · [DER](../../../../library/packages/formats/asn1) · [PEM](../../../../library/packages/security/encoding)

See the [byte and envelope limits](../../../../library/tests/cases/security/envelopes.hap), [path validation cases](../../../../library/tests/fixtures/security/certificates.hap) and [fixture generator](../../../../compiler/tests/app/certificates_test.go). <!-- checkout -->

## PEM

`label std.crypto.pem.Encode bytes` returns `encoded` text with matching boundaries, standard padded Base64, 64-character lines and a final LF. Examples of labels are `CERTIFICATE`, `X509 CRL`, `PUBLIC KEY`, `PRIVATE KEY` and `ENCRYPTED PRIVATE KEY`. Labels are case sensitive. Check the returned label before interpreting a block.

`std.crypto.pem.Decode source` reads the first block after optional introductory lines. The `block` result has `label`, `bytes` and `rest`. Pass `rest` to Decode to read another block. CR, LF and CRLF endings are accepted and the remainder uses LF. The parser accepts ASCII whitespace in the body and rejects other extra characters, mismatched labels and noncanonical padding. It requires a nonempty payload of at most 1 MiB, a label of 1 through 128 printable ASCII bytes and at most 4 MiB of input text. See [RFC 7468](https://www.rfc-editor.org/rfc/rfc7468.html).

```hapanta
"PEM preserves the label and binary payload" ⊨
    encoded ← ("EXAMPLE" std.crypto.pem.Encode 0u8‿255u8).encoded
    block ← (std.crypto.pem.Decode encoded).block
    block.label ≡ "EXAMPLE"
    block.bytes ≡ 0u8‿255u8
```

## Asymmetric key packages

`std.crypto.pkcs8.Decode bytes` returns a `key` with `version`, `algorithm` (the complete DER AlgorithmIdentifier), `oid` and `privateKey` (the contents of the OCTET STRING). Optional `attributes` contain the encoded elements of the implicit SET. Optional `publicKey` contains byte-aligned key bits. Use `std.crypto.pkcs8.Encode key` to get `bytes`. Versions 0 and 1 correspond to v1 and v2 of OneAsymmetricKey. The version follows the public key. Include `publicKey` for version 1 and omit it for version 0. If you supply an explicit `version`, it must agree. Keep the encrypted form separate from both plaintext key fields, `attributes` and `version`.

An EncryptedPrivateKeyInfo decodes to `encrypted` with `algorithm`, `oid` and `encryptedData`. Encode accepts this record as well. The codec leaves encryption, decryption, algorithm-specific key validation and key-pair matching to the caller. **PEM and key packaging provide no secrecy.** These operations use ordinary arrays without guaranteed erasure. Never log private key records.

`std.crypto.pkcs8.Pack keys` takes 1 through 64 boxed plaintext key records. `std.crypto.pkcs8.Unpack bytes` returns `keys` in order. The format is the [RFC 5958](https://www.rfc-editor.org/rfc/rfc5958.html) AsymmetricKeyPackage payload. CMS wrapping is outside this API. Use DER for caller-supplied parameters and attributes. The reader also supports bounded BER lengths, including indefinite constructed key sequences and split octet strings. It accepts low tag numbers and up to 16 nesting levels. Inputs are limited to 1 MiB.

## Certificate inspection

`std.crypto.x509.Certificate bytes` returns `certificate` for one complete DER certificate. The record includes the original `der` and signed `tbs` bytes, signature algorithm and signature bytes, serial number, issuer and subject Names in DER, validity times in Unix seconds, SPKI, key algorithm, public key bits, CA flag, path length, key usage, DNS and email names, policy information and `noRevAvail`. A path length of −1 means absent. `extensions.oids` and `extensions.values` are parallel vectors. Each boxed value holds `critical` and the original inner `bytes`.

`std.crypto.x509.Unsigned ⟨subject: subject, spki: spki⟩` builds an [RFC 9925](https://www.rfc-editor.org/rfc/rfc9925.html) certificate for transporting a DER Name and SubjectPublicKeyInfo. It uses the placeholder issuer, serial 1, validity from 1970 through 9999, parameterless id-alg-unsigned identifiers and zero signature bits. Inspection reports `unsigned: true`. Validation rejects it at every position, including the trust anchor.

## Offline validation

The following fragment assumes a separately trusted CA certificate, an intermediate, a leaf and two complete CRLs. The caller chooses the evaluation time.

```hapanta fragment
chain ← (⊂ intermediate)‿(⊂ leaf)
lists ← (⊂ rootList)‿(⊂ intermediateList)
result ← std.crypto.x509.Validate ⟨root: root, chain: chain, now: seconds, crls: lists, dns: "service.example"⟩
```

- Supply 1 through 16 boxed DER certificates in issuer-first order, **excluding** the root. A leaf signed directly by the root uses `[⊂ leaf]`. Hapanta checks the requested extended key usage along this specific path and rejects critical extensions outside its profile. Windows also requires its chain engine to return the same path using an exclusive in-memory store with issuer downloads disabled. Linux and macOS verify every signature against the preceding issuer’s public key. No certificate is installed.
- Supply `now` as whole Unix seconds from 1970 through 9999. The root must be a currently valid CA. The validator enforces CA signing usage when present, exact DER issuer linkage, path length, supported name constraints, signatures and revocation. Authenticated signatures are restricted to SHA-256, SHA-384 or SHA-512 with RSA PKCS #1 v1.5 (2048–8192 bits) or ECDSA (uncompressed P-256, P-384 or P-521 points). The issuer curve and digest are independent. See [RFC 5480](https://www.rfc-editor.org/rfc/rfc5480#section-2) and [RFC 5758](https://www.rfc-editor.org/rfc/rfc5758#section-3.2).
- `purpose` is a dotted extended-key-usage OID. Its default is TLS server authentication. For email protection use `"1.3.6.1.5.5.7.3.4"`. Supply `dns` or `email` to check a specific subject alternative name. Without these fields the operation makes no identity comparison. DNS checks require an exact canonical name. There is no wildcard expansion or common-name fallback.
- `valid` contains the target `certificate` and `policies`. Treat every other tag as failure, including `invalid`, `untrusted`, `nameMismatch`, `missingCrl`, `stale` and `revoked`.

This is a bounded profile of [RFC 5280](https://www.rfc-editor.org/rfc/rfc5280.html) with [RFC 6818 clarifications](https://www.rfc-editor.org/rfc/rfc6818.html). It excludes unique-ID fields, partial and indirect CRLs, alternate path discovery and unsupported name-constraint types. Each DER object is limited to 1 MiB, each constructed list to 1,024 entries and each extension list to 128. Windows certificate policy can reject additional paths.

### Revocation

`std.crypto.x509.Crl bytes` inspects a complete direct CRL and returns `crl` with issuer, version, `thisUpdate`, `nextUpdate`, list number, authority key identifier, `revoked` serials and extensions. Each boxed item in `entries` carries `serial`, `revocationDate` and a numeric `reason` (−1 if absent). `std.crypto.x509.CheckCrl ⟨issuer: ca, certificate: leaf, crl: list, now: seconds⟩` verifies one list using a **separately authenticated issuer**. The result `clear` concerns only that list. A v3 issuer must have a key usage extension with cRLSign, per [RFC 10007](https://www.rfc-editor.org/rfc/rfc10007.html).

For Validate, supply one boxed CRL per path position, issued by that certificate's parent. Missing lists fail closed. An eligible [RFC 9608](https://www.rfc-editor.org/rfc/rfc9608.html) end entity with the noncritical noRevAvail NULL extension needs no list. The reader rejects this extension on CAs and alongside CRL distribution points, freshest CRL or OCSP access. The other supported exception is an OCSP responder with only the OCSP signing EKU and a noncritical ocsp-nocheck NULL extension. No network revocation lookup is performed.

### Policies

`std.crypto.x509.Policies spec` processes the same `chain` order without validating signatures. Both Policies and Validate accept `initial` (a vector of policy OIDs, default anyPolicy), `explicit`, `inhibitMapping` and `inhibitAny` (flags, default false). **Set `explicit: true` to require a matching policy.** The `policies` result contains `authority` and `accepted` OID vectors.

The [RFC 9618](https://www.rfc-editor.org/rfc/rfc9618.html) calculation merges matching parents, tracks reachable authority policies across mappings and applies the three skip counters. It retains only the current level and does not expand all paths into a tree. It limits each certificate to 64 policy OIDs and 64 mappings and each level to 4,096 associations. The result omits policy qualifiers. The reader rejects IA5String explicitText in a UserNotice under the RFC 6818 profile.

### Internationalized names

`std.crypto.x509.Domain name` returns a lower-case ASCII `domain` using the [same label checks](../../../../library/packages/network/addresses/idna.hap) on all hosts. Hapanta folds ASCII case, requires NFC, checks [contextual characters](https://www.rfc-editor.org/rfc/rfc5892#appendix-A) and applies the [bidirectional rule](https://www.rfc-editor.org/rfc/rfc5893#section-2) across the entire name. The Unicode 18 lookup profile preserves deviation characters, excludes NV8 and XV8 entries and requires exact [Punycode](../../../../library/packages/formats/encoding/punycode.hap) round trips. It rejects compatibility mappings and labels that introduce separators. `std.crypto.x509.Mailbox address` returns a `mailbox` containing the canonical `address`, its `kind` and a DER GeneralName. An ASCII local part uses rfc822Name. A non-ASCII local part uses SmtpUTF8Mailbox. Local parts are preserved byte for byte. The supported syntax is a dot-atom with a DNS domain. The profile rejects quoted local parts, comments and address literals.

DNS constraints match whole labels. Mailbox constraints apply to both representations. A leading dot selects subdomains, while a plain mailbox domain matches only that host. See [RFC 9549](https://www.rfc-editor.org/rfc/rfc9549.html) and [RFC 9598](https://www.rfc-editor.org/rfc/rfc9598.html).
