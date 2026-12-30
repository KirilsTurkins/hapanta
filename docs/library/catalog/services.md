# Storage, HTTP and security

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#storage) · [Dispatch exercise](../maintainers/trials.md#dispatch-with-an-absent-plan) · [Provider boundary](../maintainers/contracts.md#what-a-provider-owes)

The public contract describes values and operations. The [default installation](../maintainers/distribution.md) includes implementations for the database, gateway, client and security ports. An application can compose them without imposing any of them on array calculations.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| auth.oidc.discovery | security/oauth/client | D | auth.oauth.extensions formats.json.document uri.reference text.search text.units | pure | MetadataRequest Metadata |
| auth.oidc.response | security/oauth/client | D | auth.oidc.operations auth.oauth.client bytes.hash.operations bytes.url text.units text.fields | pure | TokenResponse |
| auth.oidc.code | security/oauth/client | D | auth.oauth.code uri.fields bytes.url crypto.entropy.bytes | entropy | Begin |
| auth.kerberos.ticket | security/kerberos | C | app.process.launch text.units | spawn | Acquire |
| auth.saml.operations | security/saml | D | formats.xml.write formats.xml.query uri.reference uri.parts bytes.base jose.jwa.signature compress.deflate.codec time.wire text.units text.fields text.join text.search bytes.hash.operations | pure | Redirect Bearer |
| crypto.est.operations | security/certificates | D | crypto.x509.profile bytes.base crypto.signatures text.units | pure | Request Prepare Renewal Response |
| auth.oidc.operations | security/oauth/client | D | jose.jwt.claims formats.json.document text.fields uri.reference | pure | Verify |
| auth.webauthn.operations | security/passkeys | D | crypto.signatures jose.jwa.signature formats.asn1.document formats.json.document bytes.url text.units cbor.codec bytes.hash.operations | pure | Register Verify |
| storage.kv.memory | storage/keyvalue | C | - | local | Memory |
| storage.kv.access | storage/keyvalue | C | - | store | Get ReplaceIf |
| storage.kv.remote | storage/keyvalue | C | - | journal | Read CompareExchange |
| http.fixture | web/http/core | C | - | pure | TestUser |
| http.grants | web/http/core | C | - | pure | Can |
| http.json | web/http/core | C | formats.json.write | pure | Json |
| http.fields | web/http/core | D | - | pure | ParseFields |
| http.semantics | web/http/core | D | time.maildate.wire calendar.days text.words text.fields text.join text.unicode text.units text.search | pure | Method Values Date Preconditions Range Negotiate |
| http.route | web/http/core | C | uri.reference | pure | Get Put Post Delete |
| http.client | web/http/core | C | uri.reference | client | Send |
| http.server | web/http/core | C | http.route | server | Serve |
| http.exchange | web/http/core | D | uri.reference task.stream.pull | exchange | WithExchange |
| web.graphql.http | web/graphql | B | formats.json.interchange formats.json.document formats.json.write text.words formats.json.null uri.reference | pure | Request Reply |
| web.sse.events | web/events | B | text.fields text.units text.join uri.reference | pure | Start Feed Parse Request |
| web.sse.client | web/events | D | web.sse.events http.exchange task.stream.pull text.unicode text.words text.search | exchange | Listen |
| storage.embedded.rows | storage/embedded | B | formats.json.interchange formats.json.document | pure | Result |
| storage.embedded.run | storage/embedded | D | storage.embedded.rows app.process.launch | spawn | Run |
| storage.sqlite.wire | storage/embedded | B | bytes.fixed text.units text.words | pure | Query Header Record |
| storage.duckdb.query | storage/embedded | B | text.units text.words | pure | Query |
| storage.clickhouse.http | storage/clickhouse | B | formats.json.interchange formats.json.document text.words text.units | pure | Query Columns |
| storage.mssql.wire | storage/mssql | B | bytes.fixed text.utf16.codec | pure | Query Read Rows |
| storage.cassandra.wire | storage/cassandra | B | bytes.fixed text.units | pure | Startup Query Read Rows |
| storage.mongodb.wire | storage/mongodb | B | bytes.fixed text.units | pure | Document Encode Command Read |
| storage.s3.sign | storage/s3 | D | crypto.mac bytes.base text.fields text.search text.join text.units bytes.hash.operations | pure | Sign |
| storage.s3.client | storage/s3 | D | storage.s3.sign http.exchange io.read | exchange | Exchange |
| storage.mysql.wire | storage/mysql | B | text.units | pure | Packet Read Join Length Field Greeting Authenticate Login Command Reply Row Column Execute Result Query |
| storage.redis.wire | storage/redis | B | text.fields text.join text.search text.show text.units | pure | Command Write Read Publish Pipeline Replies Subscription |
| storage.redis.session | storage/redis | D | storage.redis.wire net.client io.bytes task.stream.pull | network | Execute |
| storage.sql.session | storage/relational | D | - | database | WithSession |
| storage.sql.transaction | storage/relational | D | storage.sql.session | database | Transaction |
| storage.sql.rows | storage/relational | D | storage.sql.session task.stream.pull | database | WithRows |
| storage.sql.exec | storage/relational | D | storage.sql.session | database | Execute |
| net.address | network/transport | B | bytes.base math.number.convert text.join text.units text.show | pure | ParseAddress FormatAddress |
| net.resolve | network/transport | C | net.address | resolver | Resolve |
| net.client | network/transport | D | net.address task.stream.pull | network | WithConnection |
| net.connect | network/transport | D | net.client net.address task.stream.pull | network | WithListener |
| net.tls.client | network/transport | D | task.stream.pull | secure | WithClient |
| net.tls.session | network/transport | D | net.tls.client task.stream.pull | secure | WithServer |
| net.unix.stream | network/transport | C | task.stream.pull | network | WithConnection WithListener |
| crypto.entropy.bytes | security/host | D | - | entropy | Bytes |
| auth.hotp.counter | security/otp | D | text.units crypto.compare | pure | Generate Verify |
| auth.totp.time | security/otp | D | text.units crypto.compare | pure | Generate Verify |
| jose.jwa.signature | security/jose | D | text.units crypto.mac crypto.signatures crypto.compare | pure | Sign Verify |
| jose.jwk.keys | security/jose | D | jose.jwa.signature bytes.url formats.json.document formats.json.write | pure | Encode Decode Select |
| jose.jws.compact | security/jose | D | jose.jwa.signature bytes.url formats.json.document formats.json.write text.join text.search text.units | pure | Sign Verify |
| scim.resources | directory/scim/core | D | formats.json.interchange text.unicode text.fields text.join text.show time.timestamp.wire uri.reference uri.fields bytes.base collections.multimap.groups | pure | Parse Write Schema ResourceType Config Filter Matches Create Replace Patch Search Next Request Bulk BulkResponse Error Apply RunBulk |
| scim.events.tokens | directory/scim/events | D | scim.resources jose.jws.compact | pure | Event Issue Verify Accepted Transaction |
| jose.jwt.claims | security/jose | D | jose.jws.compact formats.json.document formats.json.write | pure | Issue Verify |
| jose.jwe.direct | security/jose | D | bytes.url crypto.signatures formats.json.document text.search text.units crypto.compare | pure | Decrypt |
| jose.jwe.encrypt | security/jose | D | jose.jwe.direct crypto.entropy.bytes formats.json.write text.join | entropy | Encrypt |
| auth.dpop.proof | security/oauth/proofs | D | jose.jwa.signature jose.jwk.keys formats.json.document formats.json.write bytes.url uri.reference text.fields text.search text.units text.unicode crypto.compare bytes.hash.operations | pure | Thumbprint Proof Verify Authorize |
| auth.dpop.random | security/oauth/proofs | D | crypto.entropy.bytes bytes.url | entropy | Id |
| auth.dpop.resource | security/oauth/proofs | D | auth.dpop.proof http.exchange | exchange | WithResource |
| auth.oauth.client | security/oauth/client | D | auth.dpop.proof jose.jwt.claims text.fields formats.json.write bytes.url uri.reference uri.fields uri.parts formats.json.document text.search text.units text.unicode crypto.compare bytes.hash.operations | pure | Challenge VerifyPkce Callback TokenRequest RefreshRequest ClientCredentials TokenResponse Bearer ParseBearer Allows |
| auth.oauth.extensions | security/oauth/client | D | auth.oauth.client | pure | MetadataRequest Metadata DeviceRequest DeviceResponse Poll DeviceResult Revoke Introspect Introspection TokenExchange ExchangeResponse Resources Push Pushed Issuer ClientAssertion VerifyClient GrantAssertion VerifyGrant JwtGrant Register Registration |
| auth.oauth.code | security/oauth/client | D | auth.oauth.client crypto.entropy.bytes | entropy | Begin |
| auth.oauth.exchange | security/oauth/client | D | auth.oauth.client auth.oauth.extensions http.exchange http.semantics io.read text.words | exchange | Exchange |
| crypto.pem.blocks | security/encoding | B | bytes.base text.units text.words | pure | Encode Decode |
| crypto.pkcs8.keys | security/keys | B | text.show text.join | pure | Encode Decode Pack Unpack |
| crypto.x509.names | security/certificates | C | text.fields text.join text.search text.units encoding.punycode.codec | pure | Domain Mailbox |
| crypto.x509.profile | security/certificates | C | crypto.x509.names text.show | pure | Certificate Crl Unsigned |
| crypto.x509.validation | security/certificates | C | crypto.x509.profile | pure | Validate CheckCrl Policies |
| crypto.compare | security/cryptography | B | - | pure | FixedEqual |
| crypto.mac | security/cryptography | D | bytes.hash.operations | pure | HmacSha256 |
| crypto.hkdf | security/cryptography | D | crypto.mac | pure | HkdfSha256 |
| crypto.argon | security/cryptography | B | - | pure | Argon2id Argon2i Argon2d |
| crypto.aead | security/cryptography | B | - | pure | ChaCha20Poly1305Seal ChaCha20Poly1305Open |
| crypto.sign | security/cryptography | D | bytes.hash.operations | pure | Ed25519Sign Ed25519Verify |
| crypto.signatures | security/cryptography | D | crypto.sign | pure | Ed25519PublicKey |
| crypto.secret.access | security/host | D | - | vault | WithSecret |

## Example · Parse an address without opening a connection

An address parser can reject malformed input before any resolver, socket or listener is acquired.

```hapanta
"Address spelling is separate from network access" ⊨
    ⟨address: loopback⟩ ↞ std.net.ParseAddress "0:0:0:0:0:0:0:1"
    (std.net.FormatAddress loopback) ≡ "::1"
    (std.net.ParseAddress "localhost") ≡ ⟨invalid: ⟨⟩⟩
```

`localhost` is a host name. Deciding where it points requires a different operation and the appropriate authority. A successful parse gives an address value and makes no assertion about reachability.

## Storage

Choose the abstraction by the operation the application owns.

- For atomic replacement of a single value, use the [key-value store](#small-in-process-store).
- For a borrowed transaction or row cursor, use [SQL sessions](#sql-sessions).
- For database-specific query plans and result sets, see [query providers](../guides/messaging/brokers.md#query-plans). [MongoDB and S3](../guides/messaging/brokers.md#documents-and-objects) use document and object interfaces.
- For [Redis](../guides/messaging/brokers.md#redis) and [MySQL](../guides/messaging/brokers.md#mysql) frames, supply the connection bytes yourself or use Redis `Execute` with a TCP grant for one pipeline.

### Small in-process store

The [memory store](../../../library/packages/storage/keyvalue/kv.hap) uses a sorted directory and one independent versioned cell per text key. Each value has a fixed form for the life of its key. The [storage adapter](../../../compiler/tests/regression/workspace/dispatch/storage.hap) uses `Memory`, `Get` and `ReplaceIf`.

| Call | Effect and result |
| --- | --- |
| `⎕ std.storage.kv.Memory entries` | Make a fresh isolated store from a vector of `⟨key,value⟩` snapshots. Reject duplicate initial keys. An empty vector creates an empty store. Two performances create two stores. |
| `⎕ db std.storage.kv.Get key` | One read. Return `present` with a snapshot or `absent` with unit. Mutating the store later cannot change the snapshot. |
| `⎕ db std.storage.kv.ReplaceIf ⟨key,field,expected,value⟩` | Test the focused field with `≡` and replace the entire value at the same instant if equal. `changed` carries a flag. False for both a miss and a mismatch, with no change. Never creates a key. |

The focus is a total, pure field selection on the stored form. The replacement is already computed. No externally supplied I/O or arbitrary transaction callback runs inside the comparison. Two writers racing against one version can both succeed if a replacement leaves the version unchanged. The application must enforce monotonically advancing, never-reused versions when it needs conflict detection. Atomic visibility here promises nothing about crash survival.

### Beyond memory

`std.storage.kv.Read` returns `present` with a snapshot including a revision, `absent` with unit, or a driver failure. `std.storage.kv.CompareExchange` accepts `⟨key, revision, value⟩`. Supply `⟨absent: ⟨⟩⟩` as the revision to insert a missing key. A commit returns the new revision. A stale revision gives `conflict`, a foreign revision or incompatible replacement gives `rejected`. A durable adapter can also report `unavailable` or `indeterminate`. Reconcile a lost acknowledgement by reading. Revisions belong to one store and key, independent of domain counters.

In memory, the public operations run as Hapanta equations. Readers use binary search and keep a direct handle to the selected cell. Insertions replace the directory and retry when another insertion wins first. Replacing an existing entry never rewrites the directory. Durable grants delegate reads and exchanges to the selected journal driver.

Require a contract for deletion and recreation, retention, read consistency, scope of a conditional write, isolation, acknowledgement durability and deduplication lifetime. Bulk reads, scans, change feeds and leases can be separate port forms. Replication, consensus and data placement belong to a selected database package. A memory test double must be able to simulate delayed replies, conflicts and lost acknowledgements to qualify for the richer port.

## SQL sessions

The complete edition ships scoped SQL for [both database profiles](../maintainers/distribution.md#default-implementations). The common CRUD, schema and recovery operations live in [`std.storage.db`](application.md#records-relations-and-queries). Raw SQL remains useful for complex queries and engine-specific features.

| Request on `std.storage.sql` | Boundary |
| --- | --- |
| `⎕ database std.storage.sql.WithSession run` | Acquire one connection under the configured pool limit and wait budget. Lend a session to `run`. Reset or discard on exit. Never return an open session. |
| `⎕ session std.storage.sql.Transaction ⟨isolation,run⟩` | Lend an exclusive transaction. The local store accepts `serializable`. PostgreSQL also supports `readCommitted` and `repeatableRead`. Other levels give `unsupportedIsolation`. Commit only an explicit `commit` answer. On other replies roll back, preserve cleanup failures and distinguish uncertain commit. Never replay a callback implicitly. |
| `⎕ session std.storage.sql.WithRows ⟨statement,params,row,run⟩` | Validate column bindings, lend a bounded cursor source, preserve ordered rows and close it on every exit. A transaction can supply the session for this operation. |
| `⎕ session std.storage.sql.Execute ⟨statement,params⟩` | Execute one authorized statement with a positional vector of at most 1,024 parameters. Box mixed types and array-valued parameters. `⟨some: x⟩` binds `x` and `⟨null: ⟨⟩⟩` binds SQL NULL. The same rules apply to `WithRows`. Return the affected row count with the driver’s defined count semantics or a classified failure. Provisional inside a transaction. |

The provider must declare pool limits, cancellation behavior, permitted statements, binding types and transaction rules. An unsupported dialect feature fails explicitly. Do not emit SQL by concatenating text from a request. Validate identifier selection against an admitted schema. Review [parameter binding guidance](https://cheatsheetseries.owasp.org/cheatsheets/SQL_Injection_Prevention_Cheat_Sheet.html) and the [separation of connections and cursors](https://peps.python.org/pep-0249/).

Run the same cases against the embedded and PostgreSQL integrations. Cover SQL NULL versus absent rows, column types, duplicate labels, exact decimal scale, timestamp policy, empty results, bounded fetch, partial read failure, rollback, lost commit response, pool exhaustion and cross-tenant cleanup. Unsupported shared codecs must fail before serving. Further database engines can implement the same contract.

## HTTP primitives

For typed paths, authentication, operation contracts, production hosting and live connections see the [backend framework](backend.md). Keep these lower-level operations usable in small adapters.

### Values

- `status std.http.Json answer` returns exactly `⟨status,body⟩` with `body` produced by `std.formats.json.Encode`. The response has no hidden session or header field. A JSON service adapter declares the media type. Adding a field to this record would break structural callers.
- `std.http.TestUser grants` creates a test principal from a vector of grants. `user std.http.Can grant` tests exact membership by `≡`, without I/O. The [private module](../../../library/packages/web/http/core/visitors.hap) seals the original vector. A boxed grant stays boxed. The search stops at the first match, so later cells need no comparison. It supplies no password checking, role inheritance, pattern matching or network identity. Empty grants deny everything. The production boundary accepts only authenticated principals established by its configured provider. A test principal or a JSON field called `user` carries no production authority.
- `path std.http.Put handler` and the parallel `Get`, `Post` and `Delete` operations create route values. The right operand is a request builder, as in `"/plans/day" std.http.Put {store Respond ⍵}`. Construction calls no handler. A route matches a literal absolute path and a method. The initial paths have no authority, query, fragment, templates, dot segments or escaped separators. Reject ambiguous and duplicate routes before binding.

### Read an ASCII field section

`std.http.ParseFields bytes` accepts a positional byte vector containing just the field lines of an HTTP/1 message. Separate adjacent lines with CRLF. Omit the start line, the terminating CRLF and the blank line. The [parser](../../../library/packages/web/http/headers/parser.hap) uses the [field-line syntax](https://www.rfc-editor.org/rfc/rfc9112.html#section-5) and the [token alphabet](https://www.rfc-editor.org/rfc/rfc9110.html#section-5.6.2) with an ASCII-only value profile.

```hapanta
"Repeated HTTP fields keep their original order" ⊨
    raw ← b"X-Tag: red\r\nX-Tag:\tblue "
    ⟨fields: pairs⟩ ↞ std.http.ParseFields raw
    pairs ≡ [⟨name: "x-tag", value: "red"⟩ ⋄ ⟨name: "x-tag", value: "blue"⟩]
```

Names are nonempty tokens. The colon follows the name immediately. Values may contain visible ASCII, spaces and horizontal tabs. The parser removes just the leading and trailing spaces and tabs. It lowercases field names, preserves the order of every occurrence and returns `⟨fields: pairs⟩`. An empty section returns an empty vector of `⟨name: text, value: text⟩`. Bad separators, folded lines, controls outside that profile and non-ASCII bytes give `⟨malformed: ⟨⟩⟩`.

A section over 65,536 bytes returns `⟨limit: "bytes"⟩` before scanning. A well-formed section with over 128 fields returns `⟨limit: "fields"⟩`. Apply any smaller transport limit while reading. The caller must enforce required names, duplicate policies and [body framing](https://www.rfc-editor.org/rfc/rfc9112.html#section-6.3) before consuming a body. For example, a fixed-length adapter can reject transfer coding and require one valid length. Use the higher-level server for complete request handling.

### Requests

The [client port](../../guides/providers.md#a-bounded-client) supplies one `send` request verb. `⎕ client std.http.Send ⟨method,path,body⟩` sends one bounded request to an origin chosen by the supplied client. The path is origin-relative. Body is a byte vector. `received` contains the entire `⟨status,body⟩`, including 4xx and 5xx statuses. `unavailable` with unit means no complete response was obtained. It says nothing about whether a write happened. The driver cannot automatically retry, switch origins, follow redirects, forward credentials, consult a global cookie jar or grow the body without bound.

`⎕ server std.http.Serve routes` uses a supplied listener capability. The launcher owns the address, transport requirements, authentication provider, concurrency and shutdown policy. The server validates the method, path and framing, enforces size and time budgets and creates the handler's `⟨user,body⟩`. The compact listener supplies an anonymous visitor with no grants. Only the test server supplies fixture grants. Match once, build and perform the selected handler once per admitted request. Handlers return a response value. A different incoming delivery is a different request. The request retains its [startup checks](backend.md#host-an-application) in a supervised application.

Return `stopped` with unit after a clean stop and drain, `invalidRoutes` with the offending position before startup or `unavailable` with unit for a service-level failure. A single rejected request is an HTTP response. Shutdown stops admission before draining or cancelling active handlers and releasing their borrows. Report handler faults at the service boundary without serializing internal exceptions or secrets.

`⎕ client std.http.WithExchange ⟨message,run⟩` admits one streaming request. The client owns the origin and grant. Set requireTls for an authenticated HTTPS channel. For [Basic, Bearer or DPoP credentials](../guides/security/authorization.md#oauth-client), pass authorization with requireAuthority on the exchange record to bind the request to an exact HTTPS authority. The validated message carries a method, relative target, repeated headers and bounded body source. Lend `run` a response head, a borrowed body source and a trailer reader usable only after the body ends. A response status is data. Close or reset on early exit. A failure reports the phase, including whether the request could have been applied. Redirect decisions require a separate explicit request. Preserve repeated header order where significant. Put server and client protocol limits around compression and decoding as well as wire bytes. Middleware assembles ordinary port adapters. Standards such as [HTTP semantics and retry conditions](https://www.rfc-editor.org/rfc/rfc9110.html#section-9.2.2) and [problem details](https://www.rfc-editor.org/rfc/rfc9457.html) constrain particular adapters. The compact API deliberately takes a conservative retry policy.

On a fixed remote exchange, `allowGzip: true` permits one outbound `Content-Encoding: gzip` field. A gzip response also requires `Accept-Encoding: gzip` on that request. The bytes remain encoded until a bounded decoder runs. Local app routing, inbound requests and the compact client retain their original coding rules. The [OTLP exporter](../guides/application/observability.md) and [Connect client](../guides/messaging/rpc.md#connect-over-http) enforce their own decoded limits.

`encodedKeys: true` permits escaped delimiters in opaque keys on a fixed HTTPS origin. It covers [RESTCONF list keys](../guides/network/management.md#build-restconf-resource-paths) after a literal equals sign and [Matrix identifiers](../guides/messaging/chat.md#use-the-matrix-client-server-api) beginning with an escaped sigil. Do not use this option to interpret routing or grant paths. Double escapes, backslashes and dot segments are rejected.

## Security and transport

See [authentication and authorization](../guides/security/authorization.md) for supported JOSE algorithms, OAuth client flows and one-time passwords. [Advanced OAuth](../guides/security/advanced-oauth.md) covers proof-bound credentials and extension grants.

See [certificates and key formats](../guides/security/certificates.md) for PEM, PKCS #8, policy processing and offline X.509 validation.

`key std.crypto.HmacSha256 message` takes two positional byte vectors and returns the 32-byte authentication tag. The [provider boundaries](../sources.md#cryptographic-inputs-and-results) explain how each target computes the tag. Compare a received tag with `expected std.crypto.FixedEqual received`. Unequal lengths return false. Equal lengths cause every pair of bytes to be inspected. These are pure operations on caller-supplied bytes. They do not acquire, isolate or erase a key. See the [interoperability tests](../../../library/tests/cases/security/crypto.hap) for [RFC 4231](https://www.rfc-editor.org/rfc/rfc4231.html#section-4) examples.

See the [crypto contracts and implementation boundaries](../sources.md#cryptographic-inputs-and-results) for key derivation, authenticated encryption and signatures.

The [bundled service](backend.md#host-an-application) and client require verified transport. The [network modules](../modules.md#net) cover direct socket access and TLS. An HTTP capability grants no direct access to arbitrary sockets, keys or secret material. See `std.crypto.entropy`, `std.crypto.secret` and the [authentication package](backend.md#authority-and-identity) for their separate access requirements.

To open a TCP connection, call `⎕ env.network std.net.WithConnection ⟨run: Exchange, bytes: 4096, ms: 5000⟩`. A callback receives a source and sink for one connection. `std.net.WithListener` lends the bound port number and an `accept` request that lends a connection to its own callback. Use `std.net.tls.WithClient` or `std.net.tls.WithServer` with a `secure` grant. The application cannot switch a TCP grant to TLS, switch a client to a listener or choose a peer through the request. The [TCP provider](../../../runtime/standard/network/sockets.cpp) sets `TCP_NODELAY` on connected and accepted sockets so successive short writes can be sent promptly. A read may still combine writes or return only part of one.

The [transport adapter](../../../library/packages/network/transport/transport.hap) accepts a callback directly or a record containing `run` and optional nonnegative `bytes` and `ms`. The effective byte budget in each direction is the smaller of the application request and the grant. The earliest of the parent deadline, grant timeout and requested timeout wins. A zero timeout expires before the socket opens. The [loopback checks](../../../compiler/tests/app/transport_bounds_test.go) cover tighter and wider requests, an outstanding read at timeout and a fragmented reply on a fresh connection.

| Boundary | Required decisions |
| --- | --- |
| `std.net` | The pure address operations preserve IPv4 and IPv6 families. Resolution receives a separate grant. Restrict addresses after resolution, again on redirect and at connect time. Stream connections and listeners are scoped. A [UDP listener](../guides/network/local.md#receive-on-one-bound-socket) preserves datagram boundaries, restricts replies to the sender and joins only the granted group. [Unix sockets](../guides/network/local.md#connect-local-processes) bind or connect at the granted path. |
| `std.net.tls` | A verified channel wraps an admitted transport. Require explicit peer identity, trust policy, failure reporting and protocol negotiation. Enforce certificate and endpoint verification, fail closed and prohibit automatic insecure fallback. Platform trust updates have their own operational lifecycle. |
| `std.crypto.entropy` | `⎕ source std.crypto.entropy.Bytes count` returns `⟨bytes: data⟩` for 0 through 65,536 bytes from the system entropy source. An exact integer outside that range returns `limit` before allocation. A provider failure returns `unavailable`. There is no deterministic fallback. |
| `std.crypto.secret` | `⎕ vault std.crypto.secret.WithSecret ⟨name,run⟩` lends a scoped secret reference that can authorize a narrow operation without making plaintext ordinary copyable text. Redact display, traces, snapshots, diagnostics and test reports. Disallow accidental serialization, global retention and use beyond the scope. |

Use established, reviewed implementations for cryptography, credentials and key management. No custom algorithms, embedded keys or generic “disable verification” switches. Algorithm catalogs, certificate stores, hardware modules, identity systems and compliance policies evolve in provider packages. Review [TLS recommendations](https://www.rfc-editor.org/rfc/rfc9325.html), [transport security guidance](https://cheatsheetseries.owasp.org/cheatsheets/Transport_Layer_Security_Cheat_Sheet.html) and [cryptographic storage guidance](https://cheatsheetseries.owasp.org/cheatsheets/Cryptographic_Storage_Cheat_Sheet.html) when qualifying a concrete provider.


## Identity protocol profiles

- `std.auth.oidc.MetadataRequest` appends `/.well-known/openid-configuration` to an HTTPS issuer after removing a trailing slash. Use `std.auth.oauth.Exchange` or pass the authenticated JSON bytes to `issuer std.auth.oidc.Metadata bytes`. The latter requires an exact issuer match, code flow, a JWKS URI, subject types and advertised RS256 support. Advertised scopes must include openid and advertised PKCE methods must include S256. The result adds `subjectTypes`, `idTokenAlgorithms`, `scopes` and `userInfoEndpoint` to the OAuth metadata. Trust decisions about keys and algorithms stay with the relying application.
- `std.auth.oidc.Begin` requires the openid scope and adds an independent nonce to the OAuth code flow. Pass the session through `std.auth.oauth.Callback` and the grant through `std.auth.oauth.TokenRequest`. Give the authenticated token endpoint body to `std.auth.oidc.TokenResponse` with that grant, key and current time. A supplied `at_hash` must match the Base64url-encoded left half of the access-token digest. The pinned JOSE algorithm selects SHA-256, SHA-384 or SHA-512. Reject other algorithms when this claim is present.
- `std.auth.oidc.Verify` verifies a signed, typed JWT with one configured audience, a nonempty subject, issue and expiry times and the expected nonce. A supplied authorized party must match the client. Pin the issuer and signing key. Consume the nonce once in the surrounding code flow.
- `std.auth.webauthn.Register` accepts none attestation with a canonical Ed25519 (COSE -19 or -8) or P-256 (ESP256 -9 or ES256 -7) key. Pin the offered identifiers with `algorithms` and keep the returned `algorithm` with the credential. The stored `publicKey` is 32 Ed25519 bytes or the 65-byte uncompressed P-256 point starting with 04. `Verify` requires the corresponding signature (Ed25519 bytes or a DER ECDSA sequence), user presence and verification, the exact HTTPS origin for the configured ASCII RP host (no port or path), and a fresh challenge of at least 16 bytes. No extensions or cross-origin ceremonies. Store credentials by account and ID. Consume challenges once and atomically update nonzero signature counters. None attestation makes no device provenance claim.
- `std.auth.saml.Redirect` builds an unsigned SAML 2.0 AuthnRequest for a configured HTTPS identity provider. Supply a random 16 to 64 byte request ID and at most 80 UTF-8 bytes of relay state. For `Bearer`, supply exactly one of a configured `key` (RS256 or ES256) and a trusted `verify` callback that returns the authenticated assertion cursor. Both paths check issuer, audience, assertion validity, HTTPS recipient, request ID, confirmation expiry and authentication instant. Reserve the assertion ID atomically until expiry before authorizing a session.
- Pinned SAML verification accepts UTF-8 XML, either one signed Assertion or a successful Response addressed to this request with that directly signed child. It requires an enveloped signature over the assertion ID, SHA-256, exclusive canonicalization without comments or a prefix list, and one same-document reference. Keys in the message are ignored. The profile rejects duplicate assertions or signatures, additional IDs, XML base attributes, comments, processing instructions, address restrictions and unsigned assertions. Limits are 131072 bytes, depth 16, 1024 nodes and 1024 attributes.
- `std.auth.kerberos.Acquire` runs a granted Windows klist program with the arguments get and a service/host principal. It reports the exit status on failure. The system owns the ticket cache.
- `std.crypto.est.Request` signs an Ed25519 PKCS #10 request with a single UTF-8 common name of 1 to 64 bytes. `Prepare` supplies the Base64 body and relative simpleenroll or simplereenroll POST path. Use an authenticated EST transport. `Response` extracts one matching Ed25519 leaf from a Base64 certs-only response. Treat the returned `candidate` as untrusted until `std.crypto.x509.Validate` checks the path and expected identity. `Renewal` reports a renewal window from an already validated DER certificate, with Unix seconds and a nonnegative lead time.
