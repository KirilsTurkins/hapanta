# Advanced OAuth

[Library](../../README.md) · [Guides](../README.md) · [std.auth](../../modules.md#auth) · [Security packages](../../packages.md#security)

The modules `std.auth.oauth` and `std.auth.dpop` extend the [OAuth client](authorization.md#oauth-client). A request builder returns a record tagged `request`. Send its value with `⎕ env.exchange std.auth.oauth.Exchange request` using an HTTPS grant for that exact authority. The request contains private data. Never forward it across a redirect, log it or expose it to the browser. Always check the result tag before accessing its fields. Use Unix seconds for clocks and seconds for lifetimes.

[HTTP protocols](../web/http.md) · [Signing keys](certificates.md)

## Discover a server and register a client

Begin with an independently configured [issuer](https://www.rfc-editor.org/rfc/rfc8414.html). `MetadataRequest` builds the well-known GET. `issuer std.auth.oauth.Metadata bytes` validates an authenticated JSON response and returns `metadata`. Exact issuer matching precedes endpoint use. The metadata includes the original document, endpoint URLs, grant and response types, token authentication methods, PKCE methods, DPoP algorithms, issuer response support and PAR requirements. Missing URLs are empty. Check support for the chosen flow and approve each endpoint origin before granting access. The client profile uses HTTPS endpoints without userinfo, query or fragment.

```hapanta
"Discover a path-based issuer and check a response issuer" ⊨
    issuer ← "https://id.example/team"
    req ← (std.auth.oauth.MetadataRequest issuer).request
    req.path ≡ "/.well-known/oauth-authorization-server/team"
    issuer std.auth.oauth.Issuer "org.example.app:/cb?iss=https%3A%2F%2Fid.example%2Fteam&code=ok"
```

For [dynamic registration](https://www.rfc-editor.org/rfc/rfc7591.html), call `std.auth.oauth.Register ⟨registrationEndpoint, metadata⟩`. Supply the server's initial bearer credential as optional `initialAccessToken`. Use protocol field names in the metadata record. Register HTTPS or native redirects for the code flow. For private_key_jwt, supply jwks_uri or an inline public JWKS. Never include a private key or an assigned client secret. The server may change the requested properties. Inspect the returned metadata before use. `std.auth.oauth.Registration bytes` parses the HTTP 201 JSON response into `registered` with clientId, clientSecret, issued, secretExpires and metadata. Zero means the secret has no scheduled expiry. Missing times use ¯1.

```hapanta
"Register a native client" ⊨
    meta ← ⟨("redirect_uris"): ["org.example.app:/cb"], ("token_endpoint_auth_method"): "none"⟩
    req ← std.auth.oauth.Register ⟨registrationEndpoint: "https://id.example/register", metadata: meta⟩
    req.request.path ≡ "/register"
```

## Device authorization

1. Call `std.auth.oauth.DeviceRequest ⟨clientId, deviceEndpoint, tokenEndpoint, scope, now⟩`. The response tag is `device`. For an external authenticated transport use `spec std.auth.oauth.DeviceResponse bytes`.
2. Display userCode and verificationUri. A QR code can use verificationUriComplete when present. Keep deviceCode private.
3. Call `device std.auth.oauth.Poll ⟨now⟩`. Wait at least the returned `wait` seconds or send the returned request. Supply client authentication and a new DPoP proof configuration on each poll when required.
4. Replace the state with `pending` before polling again. Respect the [device flow](https://www.rfc-editor.org/rfc/rfc8628.html) interval and expiry. Stop on tokens, denied, expired or any unhandled failure. With an external transport use `request std.auth.oauth.DeviceResult ⟨bytes⟩` for JSON or `request std.auth.oauth.DeviceResult ⟨timeout: ⟨⟩⟩` to double the polling interval.

```hapanta
"Wait before sending another device grant request" ⊨
    spec ← ⟨clientId: "app", tokenEndpoint: "https://id.example/token", now: 100⟩
    body ← b"{\"device_code\":\"sample\",\"user_code\":\"TEST\",\"verification_uri\":\"https://id.example/go\",\"expires_in\":180}"
    device ← (spec std.auth.oauth.DeviceResponse body).device
    4 = (device std.auth.oauth.Poll ⟨now: 101⟩).wait
```

## Pushed requests and resource indicators

Pass optional `resources` to Begin, token builders or TokenExchange. `std.auth.oauth.Resources words` produces one [resource parameter](https://www.rfc-editor.org/rfc/rfc8707.html) per distinct absolute URI. Choose an authorized subset at redemption. Fragments are rejected.

For [PAR](https://www.rfc-editor.org/rfc/rfc9126.html), set requirePar to true in the Begin configuration to suppress a direct browser URL. Call `std.auth.oauth.Push ⟨started, pushedEndpoint⟩` with the result from Begin and any client credentials. Exchange the request or pass authenticated HTTP 201 bytes to `request std.auth.oauth.Pushed bytes`. Open the new started.url once within expiresIn seconds. Save the new started.session for Callback. The browser URL contains only client_id and request_uri. Callback checks the saved state, redirect, expiry and [issuer](https://www.rfc-editor.org/rfc/rfc9207.html). The standalone Issuer predicate checks only the single decoded iss parameter.

## Client assertions and JWT grants

Use exactly one of clientSecret for HTTP Basic or clientAuth for a signed assertion on a confidential form request. Supply the trusted server issuer alongside clientId. A clientAuth record holds key, now, id and optional lifetime. Generate a fresh ID with `⎕ env.entropy std.auth.dpop.Id ⟨⟩` for every submission. Use separately provisioned keys for each purpose.

* `std.auth.oauth.ClientAssertion ⟨issuer, clientId, key, now, id⟩` issues a typed JWT. [RFC 10070](https://www.rfc-editor.org/rfc/rfc10070.html) requires the server issuer as sole audience, including at the pushed request endpoint. `policy std.auth.oauth.VerifyClient assertion` checks that audience and the registered client's identity. Set requireType to true to require explicit typing. Untyped assertions are otherwise accepted.
* `std.auth.oauth.GrantAssertion ⟨issuer, signer, subject, key, now, id⟩` issues a separate [JWT authorization grant](https://www.rfc-editor.org/rfc/rfc7523.html). Its audience defaults to issuer. To use the token endpoint include tokenEndpoint and specify it as audience. Verify with `policy std.auth.oauth.VerifyGrant assertion`. Present the assertion via `std.auth.oauth.JwtGrant ⟨clientId, tokenEndpoint, assertion⟩`, optionally adding scope, resources and independent client authentication.

Both verifiers use a trusted key, the corresponding expected identity fields, now and a seen vector of used IDs. This profile requires jti and limits assertions to five minutes, with a default lifetime of 60 seconds. Atomically reserve the verified ID through expires before accepting it. Reject concurrent reuse. A verified assertion still requires a server authorization decision.

## Proof of possession

[DPoP](https://www.rfc-editor.org/rfc/rfc9449.html) signing uses an Ed25519 key with alg, seed and publicKey. Use a fresh random id and current now for every proof. `std.auth.dpop.Thumbprint key` gives the SHA-256 public key thumbprint jkt.

* To bind a code, supply dpopKey at Begin. At token redemption provide `dpop: ⟨key, now, id⟩`. Pass the returned jkt and use the same key on subsequent refreshes and resource requests to check the binding locally. Exchange rejects a Bearer fallback. On a nonce challenge, rebuild with the returned nonce and a fresh id. Keep nonce state separate per server. Never retry a request automatically after an uncertain network failure.
* `std.auth.dpop.Proof ⟨key, method, uri, now, id⟩` signs a target without query or fragment. Add nonce when challenged. At a resource also supply accessToken so its hash enters the proof. `spec std.auth.dpop.Authorize ⟨method, uri⟩` prepares the two header values. `⎕ env.exchange std.auth.dpop.WithResource ⟨dpop, method, uri, run⟩` sends both over the pinned HTTPS exchange. The callback receives the [HTTP response](../web/http.md), including any DPoP-Nonce challenge.
* On receipt require a single DPoP header. Verify the access token, audience and permissions independently. Call `policy std.auth.dpop.Verify proof` with method, uri, now, seen and the expected nonce when applicable. For resource access include accessToken and the trusted cnf.jkt as jkt. The verifier defaults to Ed25519 and a 60-second window. Pin alg explicitly for another supported asymmetric verification algorithm. Use maxAge from 1 to 300. Atomically reserve the verified id for the public key through expires.

## Token management

* [Revocation](https://www.rfc-editor.org/rfc/rfc7009.html) uses `std.auth.oauth.Revoke ⟨clientId, revocationEndpoint, token⟩` with optional hint. A successful HTTP 200 returns revoked even for an unknown token.
* [Introspection](https://www.rfc-editor.org/rfc/rfc7662.html) uses `std.auth.oauth.Introspect ⟨clientId, introspectionEndpoint, token⟩` with confidential client authentication and optional hint. `std.auth.oauth.Introspection bytes` returns inactive or active. Check issuer, audiences, expiry, scope and any key binding before granting access.
* [Token exchange](https://www.rfc-editor.org/rfc/rfc8693.html) uses `std.auth.oauth.TokenExchange ⟨clientId, tokenEndpoint, subjectToken, subjectTokenType⟩`. Optional fields include actorToken together with actorTokenType, requestedTokenType, audiences, resources and scope. Inspect issuedTokenType and tokenType. N_A means the result has no access-token usage scheme. `std.auth.oauth.ExchangeResponse bytes` parses an unbound JSON response. The HTTPS exchange also checks the requested token type and DPoP binding.
