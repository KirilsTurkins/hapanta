# Advanced HTTP

[Library](../../README.md) · [Guides](../README.md) · [std.http](../../modules.md#http) · [Web packages](../../packages.md#web)

Use the HTTP extension contracts with the ordered field vector that the HTTP parsers return. Values passed to field parsers exclude the field name. Keep the original order of repeated fields. Times in this guide are Unix seconds unless specified otherwise.

[HTTP messages and framing](http.md) · [Declarations](../../modules.md#stdhttpmetadata)

[HTTP extension contracts](../../catalog/web.md#http-contract-boundaries) <!-- checkout -->

[Shared headers](../../../../library/packages/web/http/headers) · [Structured fields](../../../../library/packages/web/http/structured) · [Metadata](../../../../library/packages/web/http/metadata) · [Message signatures](../../../../library/packages/web/http/signatures) · [Oblivious HTTP](../../../../library/packages/web/http/oblivious)

[Version negotiation](#plan-a-version-change) · [Message authentication](#authenticate-a-message) · [Response diagnostics](#diagnose-responses) · [Oblivious HTTP](#oblivious-http)

## Plan a version change

[Deprecation](https://www.rfc-editor.org/rfc/rfc9745.html) marks the date an API became or will become deprecated. [Sunset](https://www.rfc-editor.org/rfc/rfc8594.html) signals when it is expected to stop responding. Either field can stand alone. The serializer rejects a sunset earlier than deprecation. It uses a Structured Field date for Deprecation and an HTTP date in GMT for Sunset.

```hapanta
"Publish a migration window and a link to the replacement guide" ⊨
    ⟨fields: dates⟩ ↞ std.http.metadata.Dates ⟨deprecation: 1735689600, sunset: 1767225600⟩
    dates.value ≡ "@1735689600"‿"Thu, 01 Jan 2026 00:00:00 GMT"
    fields ← dates , [⟨name: "Link", value: "</migration>; rel=deprecation"⟩]
    ⟨lifecycle: window⟩ ↞ std.http.metadata.Lifecycle fields
    window.hasDeprecation ∧ window.hasSunset
    (window.sunset - window.deprecation) = 31536000
```

Check the presence flags before using the timestamps. Zero is a valid instant. A retirement date does not change the cache lifetime of a stored response.

## Authenticate a message

### Digests

[Digest fields](https://www.rfc-editor.org/rfc/rfc9530.html) use a Structured Field dictionary. For Content-Digest, pass the content bytes after removing transfer framing and before undoing any content coding. For Repr-Digest, pass the bytes of the selected representation. A 206 response might contain only a small portion of that representation.

```hapanta
"Select a supported hash and verify the exact bytes" ⊨
    want ← "sha-512=10, sha-256=4"
    choice ← "sha-256"‿"sha-512" std.http.digest.Choose want
    alg ← choice.algorithm
    alg ≡ "sha-512"
    choice.weight = 10
    ⟨value: value⟩ ↞ alg std.http.digest.Make b"hello"
    (value std.http.digest.Check b"hello").verified ≡ ["sha-512"]
    (value std.http.digest.Check b"Hello") ≡ ⟨mismatch: "sha-512"⟩
```

`std.http.digest.Want` reads either Want-Content-Digest or Want-Repr-Digest. Weights are integers from zero to ten. Zero rules out an algorithm and ties use local order. `Choose` ignores unsupported algorithms. `Check` returns `unsupported` if neither `sha-256` nor `sha-512` occurs, and checks every supported digest. A digest alone provides no proof of sender identity.

### HTTP message signatures

For [RFC 9421](https://www.rfc-editor.org/rfc/rfc9421.html), supply an ordered `fields` vector when covering header fields. For requests pass `method` and an absolute HTTP or HTTPS `uri` for the corresponding derived components. For responses pass `status`. A response can also include the original `request`. Supply `target` when the request target differs from the path and query form. Use `trailers` for trailer fields and `types` as a vector of field names and Structured Field kinds for strict serialization.

```hapanta
"Require an explicit signature policy and verify the content separately" ⊨
    body ← b"hello"
    digest ← ("sha-256" std.http.digest.Make body).value
    fields ← [⟨name: "Content-Digest", value: digest⟩]
    msg ← ⟨method: "POST", uri: "https://example.org/items", fields: fields⟩
    input ← "s=(\"@method\" \"@target-uri\" \"content-digest\");created=100;keyid=\"test\""
    key ← [32] ▽ [7u8]
    options ← ⟨input: input, label: "s", key: key, keyid: "test", algorithm: "hmac-sha256"⟩
    ⟨signed: signed⟩ ↞ msg std.http.signature.Sign options
    ids ← "\"@method\""‿"\"@target-uri\""‿"\"content-digest\""
    policy ← options ∪ signed ∪ ⟨covered: ids, now: 110, maxAge: 30⟩
    (msg std.http.signature.Verify policy).verified ≡ ids
    (digest std.http.digest.Check body).verified ≡ ["sha-256"]
```

The example key is public test data. Provision a private key through the application's secret store. Use at least 32 bytes for HMAC-SHA-256. For `ed25519`, sign with a 32-byte seed and verify with the corresponding public key. Send `signed.input` as Signature-Input and `signed.signature` as Signature.

* `message std.http.signature.Base spec` selects one label and returns the canonical bytes, serialized component identifiers and signature parameters. Line separators are LF. There is no final newline.
* Derived components cover method, target URI, authority, scheme, request target, path, query, named query parameter and status. Use the form-encoded name for a named query parameter. A space becomes `+`. Repeated matches are ambiguous and fail. On a response use `req` to select a request component. Field parameters include `req`, `tr`, `sf`, `key` and `bs`. Use `bs` for individual field lines requiring binary wrapping.
* Verification requires the expected label, algorithm, key identifier, ordered component identifiers, current time and maximum age. The `Signature-Input` and `Signature` fields must contain exactly the same unique labels. Each base covers 1 to 128 distinct component identifiers. Verification requires `created ≤ now` and `now − created ≤ maxAge`. When `expires` is present, `now` must be strictly earlier. Supply an expected `nonce` to check a challenge or `tag` to bind a purpose. Keep a replay cache when repeated use is unsafe. Select trusted keys and coverage independently of the received message.
* The verifier authenticates covered fields. Check the digest against the received content before acting on that content. Apply your own access policy after verification.

## Priorities, hints and alternative services

[Priority](https://www.rfc-editor.org/rfc/rfc9218.html) has an urgency from zero (highest) to seven and an incremental flag. An omitted or ill-typed parameter gets its default, urgency three or incremental false. The scheduler decides how to distribute bandwidth.

```hapanta
"Send a request priority update on the HTTP/3 control stream" ⊨
    ⟨priority: p⟩ ↞ std.http.priority.Parse "u=1, i"
    ⟨bytes: data⟩ ↞ 3 std.http.priority.Update ⟨id: 4, priority: p⟩
    event ← 3 std.http.priority.Read data
    event.update.priority.incremental
    event.update.id = 4
    (std.http.priority.Write event.update.priority).value ≡ "u=1, i"
```

Use version 2 for a PRIORITY_UPDATE on stream zero targeting a nonzero stream. Set `push: true` for an even HTTP/2 push stream or an HTTP/3 push ID. HTTP/3 request IDs are multiples of four. The application enforces stream limits and sender direction. The HTTP/2 receiver tracks SETTINGS_NO_RFC7540_PRIORITIES. The HTTP/3 receiver rejects updates on request streams.

For [Alternative Services](https://www.rfc-editor.org/rfc/rfc7838.html), parse an Alt-Svc field using `std.http.altsvc.Parse`. A `clear` advertisement invalidates previous entries. On each selection provide the original hostname, supported protocols, elapsed age including Age, network-change flag and origin authorization. The first eligible alternative wins. An empty host inherits the original host. The default lifetime is 86,400 seconds. Network changes discard entries without `persist=1`.

Use the same canonical ALPN spelling in `entry.protocol` and `context.protocols`. Literal token characters stay literal except for the percent sign, written as `%25`. Use uppercase percent escapes for other octets. This representation preserves ALPN byte sequences that cannot be decoded as UTF-8.

```hapanta
"Route through an alternative without changing the origin" ⊨
    ⟨alternatives: alts⟩ ↞ std.http.altsvc.Parse "h3=\":8443\"; ma=300"
    context ← ⟨originHost: "example.org", protocols: ["h3"], authorized: true, networkChanged: false, age: 20⟩
    ⟨endpoint: e⟩ ↞ alts std.http.altsvc.Select context
    e.host ≡ "example.org"
    e.port = 8443
    e.remaining = 280
```

Authenticate the original origin on the new connection. Keep its URI and authority. The caller manages certificates, the alternative cache and Alt-Used. `std.http.altsvc.Write` emits the understood parameters. For an HTTP/2 ALTSVC frame pass `origin`, `stream` and `alternatives` to `std.http.altsvc.Frame`, then serialize its frame with `std.http.v2.Frame`. Stream zero requires an explicit origin. Other streams inherit the origin and use an empty string. `std.http.altsvc.Read` takes the decoded frame. These advertisements apply to one hop.

### Early data and informational responses

* [Early Data](https://www.rfc-editor.org/rfc/rfc8470.html) uses `std.http.status.EarlyData` with `method`, `early`, `fields`, `replaySafe` and optional response `status`. A marker counts even if malformed. Forward the marker when indicated. The conservative policy permits only safe methods explicitly marked replay-safe. A 425 response to an early request calls for a retry after the handshake. Enforce retry limits and never retry in early data.
* [Early Hints](https://www.rfc-editor.org/rfc/rfc8297.html) uses `std.http.status.EarlyHints` with the boxed links returned by `std.http.link.Parse`. The resulting response has status 103 and an empty body. Send a final response independently. Treat links as tentative, subject to origin and resource policies.

## Diagnose responses

`std.http.status.Cache` and `std.http.status.Proxy` parse [Cache-Status](https://www.rfc-editor.org/rfc/rfc9211.html) and [Proxy-Status](https://www.rfc-editor.org/rfc/rfc9209.html) respectively. Each result contains `status.hops`, a vector of boxed Structured Field items. Each item retains the intermediary identifier and ordered parameters, including extensions. `std.http.status.Write` checks the resulting list before emitting it.

```hapanta
"Distinguish a forwarded cache miss from a downstream hit" ⊨
    word ← "upstream;fwd=miss;stored, edge;hit;ttl=30"
    ⟨status: trace⟩ ↞ std.http.status.Cache word
    (⊃ trace.hops[0]).value ≡ "upstream"
    (std.http.status.Write trace).value ≡ word
    (std.http.status.Proxy "gateway;error=dns_timeout").status.cache = false
```

A cache member cannot combine `hit` and `fwd`. A negative TTL describes staleness. A proxy error can carry a next hop, protocol, received status and details. Encode `next-protocol` as a structured token whenever possible. Use a byte sequence only for ALPN identifiers that cannot be tokens. Avoid exposing private identifiers, cache keys or internal failure details to unauthorized readers. Only intermediaries generate Proxy-Status.

`std.http.status.Code` returns the reason and response policy for the added codes. The cache implementation recognizes the storage prohibitions in [RFC 6585](https://www.rfc-editor.org/rfc/rfc6585.html) and the default cacheability of [RFC 7725](https://www.rfc-editor.org/rfc/rfc7725.html).

| Code | Application behavior |
| --- | --- |
| 103 Early Hints | Continue reading until the final response. |
| 425 Too Early | Wait for the handshake before retrying an early request. |
| 428 Precondition Required | Explain the required request condition, such as If-Match. |
| 429 Too Many Requests | Optionally send Retry-After. |
| 431 Request Header Fields Too Large | Indicate which fields to reduce when appropriate. |
| 451 Unavailable For Legal Reasons | Explain the restriction when possible. A Link with relation blocked-by identifies the implementing entity. |
| 511 Network Authentication Required | Intended for intercepting network infrastructure. |

## Internationalized downloads

[Extended parameter values](https://www.rfc-editor.org/rfc/rfc8187.html) use a charset, an optional language tag and a percent-encoded value. Pass `⟨value, language⟩` to `std.http.metadata.Encode`. The decoder accepts UTF-8. Use a single extended parameter in HTTP. MIME continuation segments belong to [email](../messaging/mail.md).

```hapanta
"Send a filename that also works for ASCII-only clients" ⊨
    spec ← ⟨filename: "café.csv", language: "fr", fallback: "report.csv"⟩
    ⟨value: value⟩ ↞ std.http.metadata.Attachment spec
    ⟨disposition: disposition⟩ ↞ std.http.metadata.Disposition value
    disposition.filename ≡ "café.csv"
    disposition.language ≡ "fr"
```

For [Content-Disposition](https://www.rfc-editor.org/rfc/rfc6266.html), duplicate parameter names are errors. The reader prefers `filename*` and removes directory components. It rejects control characters, empty basenames, `.` and `..`. Apply local naming rules, check file extensions and avoid overwriting existing files. The filename is advisory.

## Preferences and link templates

[Prefer](https://www.rfc-editor.org/rfc/rfc7240.html) conveys optional behavior. `std.http.prefer.Parse` retains the first occurrence of each token and its parameters. Open each boxed preference to read its lowercase `name`, `value` and `params`. Ignore preferences the service does not support. `std.http.prefer.Write` serializes a request. Pass only honored entries to `std.http.prefer.Applied` when constructing Preference-Applied. Include Vary on Prefer when a cacheable representation depends on it.

```hapanta
"Return the first honored preference without its request parameters" ⊨
    ⟨preferences: prefs⟩ ↞ std.http.prefer.Parse "return=minimal; p=1, wait=10"
    first ← ⊃ prefs[0]
    first.name ≡ "return"
    (std.http.prefer.Applied 1 ↑ prefs).value ≡ "return=minimal"
```

The [WebDAV update](https://www.rfc-editor.org/rfc/rfc8144.html) adds depth-noroot and defines how to reduce multistatus responses. Pass the result of `prefs std.http.prefer.Dav request` as the left argument to `std.dav.Reduce` with parsed `responses` and the collection `root` href on the right. [Advanced WebDAV](webdav.md) shows how the policy preserves deletion notices.

* With depth 1 or infinity and depth-noroot, omit the root when appropriate.
* On a minimal PROPFIND or REPORT 207, omit missing-property 404 propstat elements. Substitute a success status if no propstat remains.
* Set `allSucceeded` only after every requested change succeeded. Minimal PROPPATCH can then return 204. MKCOL and MKCALENDAR can return 201 with an empty body.
* Set `readable` after authorizing a read of the current representation. A representation may also be returned for a failed precondition with status 412. A write permission alone is insufficient.

[Link-Template](https://www.rfc-editor.org/rfc/rfc9652.html) uses a Structured Field list of strings. Parse it with `std.http.linktemplate.Parse`, then use the [URI template](../formats/encodings.md) variables to expand both the target and the optional anchor. Read the relation from `rel` and the typed target attributes from `params`. When `var-base` is present, resolve variable names against the returned `variableBase`. Both Link and Link-Template accept registered relation names and absolute URI relations.

```hapanta
"Expand a relative item reference" ⊨
    ⟨templates: links⟩ ↞ std.http.linktemplate.Parse "\"/items/{id}\";rel=\"item\""
    context ← ⟨base: "https://example.org/", values: ⟨id: "a b"⟩⟩
    ⟨link: link⟩ ↞ (⊃ links[0]) std.http.linktemplate.Expand context
    link.target ≡ "https://example.org/items/a%20b"
```

## Publish disclosure information

Use `std.http.metadata.WellKnown` with a single [registered suffix](https://www.rfc-editor.org/rfc/rfc8615.html) to construct a root-relative path. This operation checks syntax and does not register a name. For [security.txt](https://www.rfc-editor.org/rfc/rfc9116.html), serve UTF-8 text/plain over HTTPS at `/.well-known/security.txt`. A file applies to the host where it is published.

```hapanta
"Check the download URI and expiration before displaying a contact" ⊨
    data ← b"Contact: mailto:report@example.org\nExpires: 2030-01-01T00:00:00Z\n"
    ⟨document: doc⟩ ↞ std.web.securitytxt.Parse data
    uri ← "https://example.org" , (std.http.metadata.WellKnown "security.txt").path
    ⟨contacts: contacts⟩ ↞ doc std.web.securitytxt.Check ⟨uri: uri, now: 1767225600⟩
    contacts ≡ ["mailto:report@example.org"]
```

The unsigned UTF-8 document must fit in 1 MiB. Use a colon followed by one space, with LF or CRLF at the end of every line. Include at least one `Contact` in preference order and exactly one `Expires`. You can list language tags in a single `Preferred-Languages` field. Web links must use HTTPS. The parser retains extension fields, discards comments and strips trailing spaces and tabs. `std.web.securitytxt.Write doc.fields` emits CRLF and rejects control characters that could inject a new line.

`doc.expires` is in Unix nanoseconds. Pass Unix seconds to `Check`. The deadline itself is expired. Use the exact HTTPS retrieval URI with no userinfo or fragment. When `Canonical` appears, one value must match that URI. Verify transport, redirects, host scope and any OpenPGP cleartext signature before parsing.

## Oblivious HTTP

[Oblivious HTTP](https://www.rfc-editor.org/rfc/rfc9458.html) separates a relay that sees the client from a gateway that decrypts the request. This implementation uses [HPKE](https://www.rfc-editor.org/rfc/rfc9180.html) base mode with DHKEM(P-256, HKDF-SHA256), HKDF-SHA256 and AES-128-GCM. The suite identifiers are 16, 1 and 1. The gateway private key stays in a Windows CNG handle. Use the entropy grant for operations marked with `⎕`.

| Step | Operation and result |
| --- | --- |
| Provision | `⎕ env.entropy std.http.ohttp.Gateway 7` yields a gateway. Publish only its bytes as application/ohttp-keys through an authenticated channel. |
| Select | `std.http.ohttp.Keys bytes` reads length-prefixed configurations. `std.http.ohttp.Config raw` reads a single unprefixed configuration. Check for an available supported configuration before indexing. |
| Send | `⎕ env.entropy std.http.ohttp.Encapsulate ⟨config: key, request: request⟩` gives a packet. Keep its context private. Send its bytes by POST to the relay as message/ohttp-req. |
| Receive | `gateway std.http.ohttp.Open bytes` authenticates and decodes the request. Apply gateway routing, authorization and replay policies before dispatch. |
| Reply | `⎕ env.entropy std.http.ohttp.Respond ⟨context: opened.context, response: response⟩` returns encrypted bytes. Forward as message/ohttp-res through the relay. |
| Finish | `packet.context std.http.ohttp.Unseal bytes` verifies and decodes the response. Discard both contexts after one exchange. |

```hapanta
"Inspect the inner Binary HTTP request before encapsulation" ⊨
    fields ← [⟨name: "accept", value: "application/json"⟩]
    req ← ⟨method: "GET", scheme: "https", authority: "example.org", path: "/items?limit=1", fields: fields, body: b"", padding: 32⟩
    ⟨bytes: data⟩ ↞ std.http.bhttp.Request req
    ⟨message: decoded⟩ ↞ std.http.bhttp.Parse data
    decoded.path ≡ req.path
    decoded.padding = 32
```

The [Binary HTTP](https://www.rfc-editor.org/rfc/rfc9292.html) encoder uses known lengths by default. Set `indeterminate: true` for terminated field sections and content chunks of up to 16 KiB. Parsing accepts either form, joins chunks into one byte vector and records the framing in `indeterminate`. The parser accepts omitted trailing empty sections. A partially transmitted length, field, chunk or nonzero padding is invalid.

Requests and responses accept UTF-8 field values, optional trailers and zero padding. Responses take `status`, `fields`, `body` and optional `interim` containing boxed status and field records. The encoder and decoder limit complete messages including padding to 16 MiB, sections to 1,024 fields and informational responses to 32. CONNECT and additional HPKE suites are outside this profile. Authenticate the key configuration source. Parsing a key checks the encoding and supported suite, while agreement validates the public point.

The application provides HTTPS transport, an independent relay, key distribution and rotation, gateway destination restrictions and replay prevention. Do not copy identifying outer cookies or credentials into the inner message. Padding is explicit. Never log the HPKE response context or reuse it. Authentication failures must stop processing.

[Regression cases](../../../../library/tests/cases/web/http-extensions.hap) · [Complete encrypted exchange](../../../../library/tests/fixtures/web/ohttp.hap) · [Go HPKE interoperability](../../../../compiler/tests/app/ohttp_interop_test.go) <!-- checkout -->
