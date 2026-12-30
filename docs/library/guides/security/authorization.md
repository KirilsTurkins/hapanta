# Authentication and authorization

[Library](../../README.md) · [Guides](../README.md) · [std.auth](../../modules.md#auth) · [Security packages](../../packages.md#security)

These modules take positional byte vectors for cryptographic inputs and UTF-8 JSON. Compact tokens and OAuth parameters are text. **Only consume the success tag for the requested operation.** Treat every other result as a failure. Keys, tokens, session records and prepared requests can contain secrets. Keep them out of URLs, logs and diagnostics. The examples use public test data.

[JOSE](../../../../library/packages/security/jose) · [One-time passwords](../../../../library/packages/security/otp) · [OAuth requests](../../../../library/packages/security/oauth/client) · [DPoP](../../../../library/packages/security/oauth/proofs)

See the [executable cases](../../../../library/tests/fixtures/security/authorization.hap), [HTTPS client](../../../../library/tests/fixtures/security/oauth.hap) and [independent fixtures](../../../../compiler/tests/app/authorization_test.go). <!-- checkout -->

## Signed JWTs

Select a key from trusted configuration for the expected issuer and token purpose. Give each key one algorithm and each token class a distinct type and validation policy. Pin the expected issuer and audience independently of the received message. The verifier checks the protected header and signature before parsing claims. The default type is `JWT`. Set `typ` on both key records to require another exact value, such as `at+jwt`.

```hapanta
"Verify a signed token for a specific service" ⊨
    key ← ⟨alg: "HS256", key: b"01234567890123456789012345678901", typ: "at+jwt"⟩
    claims ← ⟨iss: "https://id.example", aud: "orders", sub: "alice", exp: 180⟩
    token ← (key std.jose.jwt.Issue claims).token
    policy ← ⟨key: key, issuer: claims.iss, audience: "orders", now: 120⟩
    result ← policy std.jose.jwt.Verify token
    result.verified.subject ≡ "alice"
    ("invalid" ⍙ ({180}⌾_.now policy) std.jose.jwt.Verify token).exists
```

This [RFC 7519](https://www.rfc-editor.org/rfc/rfc7519.html) profile requires `iss`, `aud` and `exp`. Audience can be one string or a nonempty array of distinct strings. Dates are nonnegative integral Unix seconds. Expiration is exclusive. The verifier checks `nbf` and `iat` when present. Optional policy fields include `subject`, `leeway` from 0 to 120 seconds and `maxAge` in seconds, which requires `iat`. Use a trusted clock. The verified record contains issuer, subject, audiences, id, issued, notBefore, expires and the original JSON claims cursor. Validate application-specific claims, subject ownership and permissions before granting access. Store consumed identifiers if a token must be single-use.

## JOSE algorithms and keys

The [JWA](https://www.rfc-editor.org/rfc/rfc7518.html) profile implements the following algorithms. The `alg` field comes from the caller. The implementation uses [fully specified Ed25519](https://www.rfc-editor.org/rfc/rfc9864.html), rejects the deprecated EdDSA identifier and rejects unsigned tokens. It does not negotiate algorithms, resolve URLs or use an embedded key. See [JWT best practices](https://www.rfc-editor.org/rfc/rfc8725.html).

| Algorithm | Operations | Key fields |
| --- | --- | --- |
| HS256, HS384, HS512 | Sign and verify | key with at least 32, 48 or 64 random bytes |
| Ed25519 | Sign and verify | publicKey with 32 bytes and a matching 32-byte seed for signing |
| ES256, ES384, ES512 | Verify | x and y on P-256, P-384 or P-521 in 32, 48 or 66 bytes each |
| RS256, RS384, RS512, PS256, PS384, PS512 | Verify | n with 2048 to 8192 bits and full high bit, e with at most 32 bits |
| A128GCM, A192GCM, A256GCM | Encrypt and decrypt with direct key management | key with exactly 16, 24 or 32 bytes |

`key std.jose.jwa.Sign bytes` returns signature bytes. `key std.jose.jwa.Verify ⟨message, signature⟩` returns a flag. Use fixed-width concatenated ECDSA components and digest-length PSS salts. A shared MAC key allows every verifier to issue tokens.

`alg std.jose.jwk.Decode bytes` imports a [JWK](https://www.rfc-editor.org/rfc/rfc7517.html) as a key record. `⟨kid, alg⟩ std.jose.jwk.Select bytes` selects a unique ID in a trusted local JWKS of at most 128 entries. Optional algorithm, use and key operations must agree with the requested key. Keep imported operation restrictions in force. `std.jose.jwk.Encode key` emits JSON bytes with public fields for asymmetric keys. **Symmetric export contains the entire secret.** Do not publish it. Only Ed25519 supports private asymmetric import.

## Compact signatures and encryption

`key std.jose.jws.Sign payload` returns a token. `key std.jose.jws.Verify token` returns authenticated bytes and a header cursor under `verified`. An optional `kid` or `typ` must match exactly. For detached [JWS](https://www.rfc-editor.org/rfc/rfc7515.html), specify `detached: true` on both sides and include `payload` on the verification key. Add `b64: false` on both sides for [unencoded octets](https://www.rfc-editor.org/rfc/rfc7797.html) with the critical b64 parameter. JWTs always use attached, encoded payloads.

`⎕ env.entropy std.jose.jwe.Encrypt ⟨key, plaintext⟩` produces compact [JWE](https://www.rfc-editor.org/rfc/rfc7516.html) with a fresh 96-bit IV, protected header, empty encrypted key and 128-bit tag. `key std.jose.jwe.Decrypt token` releases bytes only after authentication. The key record pins the content algorithm and optional kid and cty. The header uses `alg` equal to `dir` and `enc` equal to the content algorithm. Use a dedicated random key and rotate well before 2³² encryptions across all writers. To receive a signed JWT inside a JWE, require `cty` equal to `JWT`, decrypt, decode UTF-8 and independently verify the inner token.

The profile excludes JSON serializations of JWS and JWE, compression, key wrapping and automatic nesting. Compact input is limited to 128 KiB and payloads to 64 KiB. JSON objects have budgets of 64 KiB, depth 16, 1024 items and 64 digits per number.

## OAuth client

See [advanced OAuth](advanced-oauth.md) for metadata, registration, device authorization, PAR, resource indicators, JWT client authentication, token management, exchange and DPoP.

The [OAuth 2.0](https://www.rfc-editor.org/rfc/rfc6749.html) client uses an external browser, [S256 PKCE](https://www.rfc-editor.org/rfc/rfc7636.html) and an issuer-bearing callback. Provision endpoints, client registration and redirect independently of incoming messages. HTTPS endpoints must have no userinfo, query or fragment. The client omits implicit and password grants in line with [current security guidance](https://www.rfc-editor.org/rfc/rfc9700.html).

1. Call `⎕ env.entropy std.auth.oauth.Begin spec` with authorizationEndpoint, tokenEndpoint, issuer, clientId, redirectUri, scope and now in Unix seconds. Save the returned started.session privately, bound to the initiating user. Open started.url in the system browser. When requirePar is true, use the URL from a successful pushed request. The state and PKCE verifier each use 32 independent random bytes.
2. Consume the session once and call `session std.auth.oauth.Callback ⟨uri, now⟩`. It checks the complete redirect, state, [iss response parameter](https://www.rfc-editor.org/rfc/rfc9207.html), ten-minute deadline and duplicate parameters. Accept only the grant result. For [native applications](https://www.rfc-editor.org/rfc/rfc8252.html) use a claimed HTTPS redirect, a reverse-domain scheme such as org.example.app:/callback or a bound 127.0.0.1 or [::1] listener with an explicit port. Redirects exclude queries and fragments. The application owns browser launch, registration and listener lifetime.
3. Call `std.auth.oauth.TokenRequest grant`. Confidential clients can add clientSecret to the grant for HTTP Basic authentication. For refresh use `std.auth.oauth.RefreshRequest ⟨tokenEndpoint, clientId, refreshToken⟩` with optional scope and clientSecret. For service accounts use `std.auth.oauth.ClientCredentials ⟨tokenEndpoint, clientId, clientSecret⟩` with optional scope.
4. Send the resulting request using `⎕ env.exchange std.auth.oauth.Exchange request` on the exact granted HTTPS authority. Redirects fail. With a separate authenticated transport, pass the successful JSON response bytes to `std.auth.oauth.TokenResponse`. A tokens result supplies accessToken, refreshToken, expiresIn and scope. Missing lifetime has value ¯1. Establish an expiry policy and atomically replace rotated refresh tokens. An omitted scope inherits the original grant.

`std.auth.oauth.Bearer token` formats an Authorization header value. `std.auth.oauth.ParseBearer header` parses one [Bearer](https://www.rfc-editor.org/rfc/rfc6750.html) credential. For a protected resource, call `⎕ env.exchange std.http.WithExchange ⟨message, run, requireAuthority, authorization⟩` with the exact configured HTTPS authority and the returned header text. The exchange rejects credentials on a different authority, a project port or a plaintext connection. The Authorization field stays reserved in ordinary message headers. On receipt, require exactly one Authorization header, authenticated TLS and a trusted resource origin. Reject query or body credentials. Authenticate the token and its audience before using `granted std.auth.oauth.Allows requested` for space-separated case-sensitive scopes. The library provides client and resource helpers. Applications own token storage, one-time code redemption and authorization server policy.

```hapanta
"Check a saved S256 PKCE challenge" ⊨
    verifier ← "dBjftJeZ4CVP-mB92K27uhbUJU1p1r_wW1gFWFOEjXk"
    challenge ← (std.auth.oauth.Challenge verifier).challenge
    challenge std.auth.oauth.VerifyPkce verifier
    "read write" std.auth.oauth.Allows "read"
```

## One-time passwords

[HOTP](https://www.rfc-editor.org/rfc/rfc4226.html) uses HMAC-SHA-1 and an unsigned 64-bit counter. [TOTP](https://www.rfc-editor.org/rfc/rfc6238.html) accepts SHA1, SHA256 or SHA512, a positive period in seconds and a nonnegative epoch. Defaults are SHA1, 30 and 0. Both require at least 16 secret bytes per user. Use a random secret as long as the chosen hash output. The digits setting allows 6 through 8 and defaults to 6.

```hapanta
"Advance the counter after a successful check" ⊨
    spec ← ⟨key: b"12345678901234567890"⟩
    code ← (spec std.auth.hotp.Generate 0).code
    result ← (spec ∪ ⟨counter: 0⟩) std.auth.hotp.Verify code
    result.verified.next = 1
```

HOTP verification starts at counter and optionally searches lookAhead additional counters from 0 through 10. For TOTP use `spec std.auth.totp.Generate now` and `(spec ∪ ⟨now, next⟩) std.auth.totp.Verify code`. Set next to the first unused counter, initially zero. Optional window allows up to two steps on either side of now. Use the smallest practical window. Atomically advance persistent state to verified.next before accepting a code and throttle failed attempts per account. Never wrap an exhausted HOTP counter.

## Check a role and an attribute rule

Build these policy inputs only from verified identity and resource data.

```hapanta
"Apply a role and a required team" ⊨
    grants ← [⟨role: "writer", right: "edit", resource: "article"⟩]
    request ← ⟨roles: ["writer"], right: "edit", resource: "article"⟩
    grants std.auth.access.Roles request
    allow ← ⊂ ⟨effect: "allow", when: ⟨team: "a"⟩⟩
    [allow] std.auth.access.Attributes ⟨team: "a"⟩
    ¬ [allow] std.auth.access.Attributes ⟨team: "b"⟩
```

For [OpenID Connect discovery](https://openid.net/specs/openid-connect-discovery-1_0.html), prepare the request with `std.auth.oidc.MetadataRequest` and send it with `std.auth.oauth.Exchange`. The configured issuer `https://id.test/tenant` uses the path `/tenant/.well-known/openid-configuration`. If you already have the authenticated response bytes, `issuer std.auth.oidc.Metadata bytes` performs the same issuer, endpoint and capability checks. Pin the signing algorithm and trusted key separately.

For OpenID Connect, start with `std.auth.oidc.Begin` and the OAuth code-flow settings including the openid scope. Store the returned session privately. Consume it once with `std.auth.oauth.Callback`. Submit the prepared token request over authenticated TLS and pass the success body to `std.auth.oidc.TokenResponse` with the grant, a pinned key and the current Unix time in seconds. Use a typed JWT with one audience. When the [access-token hash](https://openid.net/specs/openid-connect-core-1_0.html#CodeIDToken) is present, the pinned signing algorithm determines the SHA-2 variant.

For passkeys, bind each challenge to one ceremony and account. Use a lowercase ASCII DNS host as `rp` and its exact HTTPS origin. Give `std.auth.webauthn.Register` the COSE identifiers offered in `algorithms`. The none-attestation profile accepts canonical Ed25519 (`¯19` or `¯8`) and P-256 (`¯9` or `¯7`) keys. The [fully specified identifiers](https://www.rfc-editor.org/rfc/rfc9864.html) are `¯19` and `¯9`.

Save the returned credential, including `algorithm`. Verify an assertion with those stored fields, `rp`, `origin` and a fresh `challenge`. Pass the original [WebAuthn](https://www.w3.org/TR/webauthn-3/) client data and signature bytes to `std.auth.webauthn.Verify`. Update the counter before starting a session.

Use a separate 32-byte random bearer for `std.web.session.Create`. Persist only the returned server snapshot. Serialize touches, rotations and revocations. Windows credential access remains scoped to the granted target with `std.crypto.secret.WithSecret`.

## SAML bearer assertions

Use `std.auth.saml.Redirect` with a configured HTTPS identity provider that accepts unsigned requests. Store the generated request ID and bind it to a one-use browser session. Decode the POST form field `SAMLResponse` from Base64, then pass the original XML bytes to `policy std.auth.saml.Bearer xml`.

Supply `issuer`, `audience`, `consumer`, `request`, a trusted `now` instant and a pinned `key`. A successful `bearer` result contains the assertion ID, issuer, subject and expiry in Unix nanoseconds. Reject replays by reserving the issuer and assertion ID together before starting a session.

This [SAML 2.0](https://docs.oasis-open.org/security/saml/v2.0/saml-core-2.0-os.pdf) profile checks a directly signed assertion with RSA or ECDSA over SHA-256, an enveloped signature transform followed by [exclusive canonicalization](https://www.w3.org/TR/2002/REC-xml-exc-c14n-20020718/) and no comments or inclusive prefix list. A signature only on the outer response is outside this profile. For other signature policies, supply a trusted `verify` callback in place of `key`. It must return `⟨verified: assertion⟩` for the exact XML cursor it authenticated. Never use a parser alone as that callback.
