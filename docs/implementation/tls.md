# TLS on Linux and macOS

The [secure stream provider](../../runtime/platform/posix/tls/provider.cpp) is shared by the TLS grant, HTTPS, project peers, in-band upgrades and PostgreSQL. It is an experimental first-party implementation. It has not had an independent security review. Keep production credentials and sensitive traffic off this provider pending review.

## Connection policy

The [handshake](../../runtime/platform/posix/tls/handshake.cpp) implements a restricted [TLS 1.3](https://www.rfc-editor.org/rfc/rfc8446) profile. Client and server exchange ephemeral P-256 shares. A server may request a P-256 share once if the client advertised the group but initially supplied another one. The handshake keeps the first client hello in the transcript through the synthetic message hash. The two suites are AES-128-GCM and ChaCha20-Poly1305 with SHA-256. The listener signs with ECDSA P-256. A client verifies ECDSA on P-256, P-384 and P-521 or RSA-PSS using a conventional RSA public key.

The [record layer](../../runtime/platform/posix/tls/record.cpp) checks record sizes, authenticates the header, separates traffic keys by direction and limits the number of records encrypted with a key. The [session](../../runtime/platform/posix/tls/session.cpp) supports concurrent input and output, fragmented handshake messages and KeyUpdate. Reaching the end of the underlying socket without an authenticated close notification reports `tlsTruncated`. A stream requested with ALPN becomes available to the caller only if the peer chose that identifier. The [exporter](../../runtime/platform/posix/tls/keys.hpp) derives the two NTS keys from the same authenticated session.

This profile has no resumption, early data, client certificate enrollment or cookie-only retries. A requested client certificate gets an empty certificate list. The dedicated Syslog grant currently accepts TLS 1.3 only on these hosts. No TLS negotiation failure permits a plaintext retry.

## Trust

- A client with `;trust=/absolute/path/anchor.der` accepts only paths under that DER CA. The root file is bounded to 1 MiB. A peer can omit the root. A root sent over the connection has no independent authority.
- A project connection pins the exact DER leaf from the live owner's private connection file. The client verifies the name `localhost` and requires proof of possession in the handshake.
- With no explicit anchor, Linux reads the operating system's PEM trust data from known system locations. The reader does not use environment variables, execute helper programs or load a TLS library. A system without a usable CA bundle needs an explicit anchor. On macOS, Security.framework evaluates the chain with an SSL hostname policy and [network fetching disabled](https://developer.apple.com/documentation/security/sectrustsetnetworkfetchallowed%28_%3A_%3A%29).
- The [certificate reader](../../runtime/platform/posix/tls/certificate.cpp) checks validity times, key usage, server purpose and DNS or IP subject alternative names. It does not substitute a common name. Supply ASCII DNS labels, including A-labels for internationalized names. The supported DNS wildcard replaces only the leftmost label. See [RFC 9525](https://www.rfc-editor.org/rfc/rfc9525).
- The [first-party path verifier](../../runtime/platform/posix/tls/trust.cpp) accepts a leaf-first path of at most 16 certificates. It checks issuer signatures, CA constraints and path length. Supply any required intermediates in order. Unsupported critical extensions, name constraints and policy constraints fail closed. Only ECDSA and RSA PKCS#1 SHA-2 certificate signatures are supported by this reader. It does not fetch issuers, perform online revocation checks or implement general [PKIX path discovery](https://www.rfc-editor.org/rfc/rfc5280). These limits can exclude otherwise valid public sites.

## Listener credentials

Use `cert=development` only for a localhost listener. Its ephemeral certificate includes localhost, 127.0.0.1 and ::1. Each listener creates a fresh private key and writes nothing to the trust store. The development launcher also accepts `HAPANTA_DEV_CERT` for a provisioned identity.

For a service, supply `cert=/absolute/path/chain.pem` with an owner-only regular file such as mode 0600. The file must belong to the effective user. Symbolic links at the final component are refused. Protect the enclosing directory. Include one unencrypted P-256 private key in PKCS#8 or [SEC 1](https://www.rfc-editor.org/rfc/rfc5915) format and the certificate chain, starting with the leaf. The loader checks that the public key matches and verifies the supplied chain. A grant contains the selector and reads the key when the program starts. Never put private key bytes in a grant.

The existing 40-hex-digit certificate selector also works with a combined PEM credential under `Hapanta/TLS/` followed by the lowercase leaf thumbprint. This is a credential lookup key only. Linux uses the session keyring. macOS uses the generic password service `Hapanta` and the full selector as its account. These stores have a 64 KiB input bound in this provider.

## Checks

Use `ctest --test-dir build -R '^platform\.transport\.' --output-on-failure` after a native build. The [transport tests](../../compiler/tests/app/transport_security_test.go) run against Go's standard-library TLS peer. [Listener tests](../../compiler/tests/app/transport_posix_test.go) supply both private key encodings and a separate untrusted issuer. [NTS](../../compiler/tests/app/network_time_test.go) compares a proof over both exporter directions without printing the keys. [HTTP/2](../../compiler/tests/app/network_http_stream_test.go) exercises a connection where the server declined the application protocol. These are interoperability and regression tests.
