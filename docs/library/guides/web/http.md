# Web protocols

[Library](../../README.md) · [Guides](../README.md) · [std.http](../../modules.md#http) · [Web packages](../../packages.md#web)

The `std.http` codecs follow the HTTP contract boundaries. They operate on bytes, records and explicit state. The caller supplies the transport and any required timestamps. Keep a separate state for each direction of each connection. Replace state only after consuming a successful result.

[Advanced HTTP](advanced-http.md) · [Declarations](../../modules.md#stdhttp) · [Transport](../network/protocols.md)

[HTTP contract boundaries](../../catalog/web.md#http-contract-boundaries) <!-- checkout -->

[HTTP/1](../../../../library/packages/web/http/v1) · [HTTP/2](../../../../library/packages/web/http/v2) · [HTTP/3](../../../../library/packages/web/http/v3) · [Cookies and caching](../../../../library/packages/web/http/state) · [WebSocket](../../../../library/packages/web/websocket) · [WebDAV](../../../../library/packages/web/dav)

For GraphQL calls and server-sent events, see [RPC and events](../messaging/brokers.md#rpc-and-events).

Use `std.http.Send` for the installed HTTP client. For a duplex request, `std.http.v2.WithStream` opens one TLS stream and requires HTTP/2 through ALPN. The wire codecs remain available independently. An application using HTTP/3 supplies its own QUIC streams.

## HTTP messages

Use an ordered vector of `⟨name, value⟩` text records. Repeated fields retain their order. Call `fields std.http.Values name` for case-insensitive lookup. In particular, keep each Set-Cookie field separate. Use `[]` when there are no fields. An explicitly empty value is still a field.

For HTTP/1.1, feed the reader raw bytes. Preserve the entire prefix until a complete message arrives. Pass only `rest` to the next parse. The 65,536-byte head budget includes the start line and field separators. The final CRLF pair needs four additional bytes. Keep trailers separate from the initial fields.

```hapanta
"Parse one HTTP request and keep pipelined input" ⊨
    input ← b"GET /notes HTTP/1.1\r\nHost: example.org\r\nAccept: text/*\r\n\r\nNEXT"
    ⟨request: r⟩ ↞ std.http.v1.ParseRequest input
    r.rest ≡ b"NEXT"
    accept ← (r.fields std.http.Values "accept")[0]
    ("text/plain"‿"application/json" std.http.Negotiate accept).selected ≡ "text/plain"
    (32 std.http.Range "bytes=-5").ranges[0].start = 27
    offers ← "text/html"‿"application/json"
    (offers std.http.Negotiate "*/*, text/html;q=0").selected ≡ "application/json"
```

## Semantics and framing

[HTTP semantics](https://www.rfc-editor.org/rfc/rfc9110.html) are shared across versions.

* `Method` reports safety, idempotence and potential cacheability. `Date` accepts the three HTTP date layouts and returns Unix seconds. Supply an entity with `exists`, quoted `etag` and `modified` seconds to `entity std.http.Preconditions request`. The result is 0 to proceed, 304 for an unchanged retrieval or 412 after a failed precondition. Strong and weak comparisons differ.
* `Range` accepts up to 128 byte ranges and produces half-open intervals. Use `start…stop` to slice the representation. `unsatisfied` includes the total size for a 416. Apply If-Range before using these intervals.
* `Negotiate` chooses between bare media types using exact matches, wildcards and q weights. Parameter matching, language and content coding negotiation remain application choices.

For [HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9112.html), parse CRLF-delimited messages with `ParseRequest` or `method std.http.v1.ParseResponse bytes`. Preserve the method for HEAD and CONNECT. Retain the input on `incomplete` and retry after reading more. A close-delimited response requires EOF before parsing. On success, consume `body` and `trailers` separately from `rest`. Limits include 64 KiB for the head and 16 MiB for a decoded body. Chunk size lines are limited to 8,192 bytes before CRLF. Count the generated Content-Length against the 128-field budget. The reader accepts chunked bodies and rejects conflicting lengths or simultaneous Transfer-Encoding and Content-Length.

Use `WriteRequest` with `method`, `target`, `fields` including Host and byte vector `body`. Use `method std.http.v1.WriteResponse response` with `status`, optional `reason`, `fields` and `body`. Omit framing headers. Both writers compute the length when applicable.

**Protocol changes** require an explicit decision. [RFC 9931](https://www.rfc-editor.org/rfc/rfc9931.html) covers optimistic transmission around CONNECT and Upgrade. Wait for a successful CONNECT response or a matching 101 before sending bytes of the new protocol. Check `request std.http.v1.Transition response`, then validate the selected protocol's own handshake. Never reinterpret unaccepted early bytes as another request. When rejecting CONNECT, the response writer sets Connection to close. The proxy must close the transport after the response and discard any pending bytes.

## Cache decisions

[HTTP caching](https://www.rfc-editor.org/rfc/rfc9111.html) uses explicit GET entries. Keep private caches separate per principal. Do not log the request or stored fields. An entry can include credentials.

1. Supply `request` with `uri`, `method`, `shared`, `sent` and `fields`. Supply `reply` with `status`, `received`, `fields` and `body`. Times are Unix seconds. `request std.http.cache.Store reply` returns an entry or a refusal. It inspects no-store, private, authorized requests, Vary and status. Partial responses are excluded.
2. `entry std.http.cache.Lookup request` compares the URI and Vary values. A missing field, an empty value and two repeated fields are distinct variants. Preserve their order. Age includes network delay, apparent age and residence time. The outgoing value saturates at 2,147,483,648 seconds. Shared s-maxage takes priority over max-age, then Expires. Entries without an explicit lifetime become stale immediately. Inspect `hit`, `validate`, `miss` or `gatewayTimeout`. Handle only-if-cached misses locally.
3. Forward the returned validators for stale content. Use `entry std.http.cache.Revalidate update` for a matching 304 with `sent`, `received`, `status` and `fields`. If the 304 supplies an ETag, it must agree with the stored field. Store a fresh 200 as a new entry. After successful unsafe methods, remove entries where `entry std.http.cache.Invalidate result` is true. Handle related URIs, eviction and concurrent requests in the cache owner.

## Cookies and form submissions

[Cookie storage](https://www.rfc-editor.org/rfc/rfc6265.html) uses explicit request context. Obtain a canonical ASCII host, schemeful site decision, public suffix and partition key from trusted application policy. A domain cookie needs the actual public suffix for that host. Avoid deriving it from the final label. Supply the request path without query, transport security, HTTP API access, top-level navigation and Unix seconds.

```hapanta
"Keep a session cookie out of cross-site subrequests" ⊨
    ctx ← ⟨host: "shop.example.org", path: "/orders", now: 100, secure: true, http: true, sameSite: true, topLevel: false, method: "GET", partition: "https://example.org"⟩
    ⟨jar: jar⟩ ↞ [] std.http.cookie.Store ctx ∪ ⟨field: "__Host-id=a; Path=/; Secure; HttpOnly"⟩
    (std.http.cookie.Header jar std.http.cookie.Select ctx) ≡ "__Host-id=a"
    0 = ≢ jar std.http.cookie.Select ctx ∪ ⟨sameSite: false⟩
```

Parse incoming Cookie with `Parse` and individual Set-Cookie with `Set`. Store each update even when it deletes a cookie. Selection favors longer paths and older creation times. Drop session cookies at the session boundary. The jar uses Lax by default, requires Secure with SameSite=None and Partitioned, checks __Secure- and __Host- prefixes case-insensitively and caps persistence at 400 days. Partitioning is an additional policy. This is a strict cookie syntax profile with explicit site and public suffix inputs, without a browser's legacy recovery heuristics.

Track the [6265bis draft](https://datatracker.ietf.org/doc/draft-ietf-httpbis-rfc6265bis/) and [RFC Editor metadata](https://www.rfc-editor.org/rfc/rfc6265.json). The draft remains separate from the published baseline. Review the final replacement and its tests when the metadata changes.

Run the [offline checks](../../../../library/tests/cookie-publication/rules.hap) and check the publication client with `hapanta build library/tests/cookie-publication/workspace.hap --target check-review`. To query the registry, run the [publication checker](../../../../library/tests/cookie-publication/main.hap) from the checkout root. <!-- checkout -->

```sh
hapanta run library/tests/cookie-publication/main.hap --grant argv --grant stdout --grant "client=https://www.rfc-editor.org;ms=30000;bytes=1048576"
```

For a dated report and a terminal bell when a new replacement appears, add `--grant clock --grant sink=stderr --grant files=rw:build -- -report status.txt -notify` to that command. The directory must exist. The checker returns 0 for no replacement, 2 for a published replacement and 1 on error. A failed request or invalid document leaves the previous report intact.

For [multipart/form-data](https://www.rfc-editor.org/rfc/rfc7578.html), pass a boundary without the leading two hyphens. `boundary std.http.multipart.Write parts` accepts boxed records. Each has text `name`, flag `file`, text `filename` and `media`, and raw `body` bytes. Use an empty `filename` when `file` is false. UTF-8 filenames in quoted parameters are valid. The `filename*` parameter is forbidden in form data. Choose a new boundary on collision. `boundary std.http.multipart.Parse data` preserves repeated names and file order. The parser limits input to 16 MiB and 1,024 parts. Treat filenames as untrusted display metadata and choose storage paths independently.

## HTTP/2 and HTTP/3

Both versions represent field values with UTF-8 text and use lowercase field names with pseudo-fields before ordinary fields. Supply method, scheme, authority, path, additional fields and body to the request builders. Use separate receive and send contexts. Configure TLS, peer verification, stream ownership, flow-control updates, cancellation, timeouts and connection shutdown in the transport. These codecs cover request and response exchange without server push.

```hapanta
"Read headers on a client-initiated bidirectional QUIC stream" ⊨
    stream ← std.http.v3.Start ⟨stream: 0⟩
    fields ← [⟨name: "accept", value: "application/json"⟩]
    request ← ⟨method: "GET", scheme: "https", authority: "example.org", path: "/", fields: fields, body: b""⟩
    sent ← stream std.http.v3.Request request
    decoded ← stream std.http.v3.Receive (std.http.v3.Read sent.bytes).frame
    (decoded.fields std.http.Values ":authority") ≡ ["example.org"]
```

### HTTP/2 frames and HPACK

* [HTTP/2](https://www.rfc-editor.org/rfc/rfc9113.html) uses `⟨type, flags, stream, payload⟩` frames. Pass one non-ACK SETTINGS frame on stream zero to `std.http.v2.Preface` and send the returned `bytes`. A server consumes the 24 magic octets before calling `Read`. Pass each complete frame to `state std.http.v2.Receive frame`, send any `reply`, retain `state` and continue with `rest`. Header continuations cannot interleave. Receive windows include padding.
* `std.http.v2.Start ⟨⟩` defaults to 4,096 bytes of HPACK capacity, a 65,535-byte initial stream window and 16,384-byte frames. Set `capacity`, `window` or `maximum` to match local limits. Supply an odd `stream` to `Request`. It emits one message up to the initial credit. Track actual available send credit and peer SETTINGS across messages. Use `Headers` with `stream`, `fields`, `end` and optional `trailers` plus individual DATA frames for streaming.
* [HPACK](https://www.rfc-editor.org/rfc/rfc7541.html) uses one ordered table per direction of the connection. `std.http.hpack.Start 4096` initializes the table. Both `state std.http.hpack.Encode fields` and `state std.http.hpack.Decode bytes` return the next state. Huffman encoding is optional and the decoder checks padding and EOS. Credential and cookie fields use never-indexed literals. Keep compression contexts isolated across trust boundaries.

### Exchange a live HTTP/2 stream

Use a grant such as `secure=connect:service.example:443;ms=15000;bytes=2097152`. Call `⎕ env.secure std.http.v2.WithStream spec` with a request `method`, `authority`, an origin-form `path` and a `run` callback. Match the authority to the granted origin. Optional `headers` are lower-case name and value records. Do not include pseudo-fields. The client supplies them in order, sends its preface, disables push and processes the server settings before invoking the callback. A server that does not select `h2` receives no HTTP request.

1. For a bodyless request set `end: true` in the opening specification. Otherwise call `⎕ stream std.http.v2.Send ⟨bytes: data, end: false⟩` for each chunk. Finish with `end: true`, with or without bytes. The client splits writes at the frame and credit bounds. A declared Content-Length must match.
2. Call `⎕ stream std.http.v2.Next ⟨⟩` for each event. A `headers` event contains `status`, `headers` and `end`. A `data` event contains unpadded `bytes` and `end`. A `trailers` event completes the response. A later read returns `closed`.
3. Interleave reads and writes in the callback. The client processes pings, frame continuations, SETTINGS and WINDOW_UPDATE while waiting for credit. Incoming events awaiting delivery are bounded by 16 MiB and 2,048 events. A write accepts at most 16 MiB. The grant limits the whole exchange.
4. Treat `reset`, `goaway` or a framing error as terminal. Unfinished work is cancelled when the callback returns. The client opens one stream per connection and provides neither server push nor a multiplexing pool.

The underlying `std.net.tls.WithClient` also accepts `alpn` for another protocol, expressed as one nonempty byte vector of up to 255 bytes. It verifies the selected protocol before lending the source and sink. Omitting `alpn` preserves the ordinary byte stream contract.

[Flow-control fixture](../../../../library/tests/fixtures/network/http-stream.hap) · [TLS and frame peer](../../../../compiler/tests/app/network_http_stream_test.go) <!-- checkout -->

### HTTP/3 streams and QPACK

* [HTTP/3](https://www.rfc-editor.org/rfc/rfc9114.html) uses `⟨type, payload⟩` frames and QUIC variable-length integers. Consume the unidirectional stream type separately. Initialize `std.http.v3.Start ⟨control: true⟩` for SETTINGS. Start request streams with the QUIC stream ID. Pass complete frames from `Read` to `Receive`. A control stream starts with one SETTINGS frame containing up to 4,096 pairs in 64 KiB. This profile rejects push promises. Stream FIN ends the message. Reject a premature FIN when the request state's remaining length is positive. Keep the connection's QPACK state available to each stream.
* [QPACK](https://www.rfc-editor.org/rfc/rfc9204.html) starts with zero active table space. Pass the negotiated maximum to `std.http.qpack.Start`. Forward `Insert` bytes to the encoder stream. Apply complete instructions with `Receive` and send `feedback` back on the decoder stream. Apply those bytes with `Feedback`. Encode a field section with `state std.http.qpack.Encode ⟨stream, fields⟩`. The encoder references acknowledged entries only. Retain the returned `state` across streams. When using HTTP/3 `Headers` or `Request`, retain `state.codec` for the next stream. Each section acknowledgement releases the oldest outstanding section on its stream. Cancellation releases all sections on that stream. Retry a blocked insert after enough feedback arrives to evict the oldest entries.
* `state std.http.qpack.Decode ⟨stream: id, bytes: block⟩` can return `blocked` with the required insert count. Retain the section, apply the missing instructions and retry with updated state. Relay section acknowledgments and handle stream cancellations. Pass the updated table as `codec` to HTTP/3. Enforce the negotiated blocked-stream budget at connection level.

## WebSocket

[WebSocket](https://www.rfc-editor.org/rfc/rfc6455.html) uses a version 13 handshake. Validate the target, Origin and access policy before `Upgrade`. For HTTP/1.1, generate a fresh random 16-byte key and base64-encode it. Check `request std.web.websocket.Verify response` before using the stream. Subprotocol selection must match an offer. [RFC 7936](https://www.rfc-editor.org/rfc/rfc7936.html) concerns the subprotocol registry. `Uri` supports ws and wss including [well-known paths](https://www.rfc-editor.org/rfc/rfc8307.html).

For [HTTP/2](https://www.rfc-editor.org/rfc/rfc8441.html) or [HTTP/3](https://www.rfc-editor.org/rfc/rfc9220.html), wait for peer setting 8 with value 1. `peer std.web.websocket.Connect ⟨uri: address, fields: extra⟩` builds an extended CONNECT with `:protocol` set to websocket. Encode its fields with the version's `Headers` operation. Verify a successful response before sending WebSocket frames in DATA. The HTTP/1.1 key and accept pair do not apply.

```hapanta
"Read a masked text frame using the RFC example key" ⊨
    frame ← ⟨opcode: 1, fin: true, payload: b"Hello", mask: (std.bytes.Unhex "37fa213d").bytes, compressed: false⟩
    ⟨bytes: wire⟩ ↞ std.web.websocket.Frame frame
    read ← true std.web.websocket.Read wire
    state ← std.web.websocket.Start ⟨compression: false, limit: 1024⟩
    (state std.web.websocket.Receive read.frame).bytes ≡ b"Hello"
```

Use a fresh unpredictable four-byte mask per client frame. Servers use `b""`. Read with `true` at the server and `false` at the client. Pass the decoded frame to `Receive` for fragment assembly, UTF-8 validation and close handling. With the standalone codec, handle ping, pong and close replies in the application. A frame carries at most 16 MiB. The receiver checks the cumulative message and expanded byte counts against `limit`. Retain the returned state after a fragment or control event. An invalid text message returns `invalidText` and a malformed frame returns `protocolError`.

[Per-message DEFLATE](https://www.rfc-editor.org/rfc/rfc7692.html) supports full windows and independent contexts in both directions. Negotiate with `Extensions`. Compress the complete payload before fragmentation. Set the compressed bit on the first frame only. `limit std.web.websocket.Expand payload` caps output. Decline compression when persistent context is required.

## Typed fields and application formats

| Facility | Usage |
| --- | --- |
| [Structured Fields](https://www.rfc-editor.org/rfc/rfc9651.html) | Use `"item"`, `"list"` or `"dictionary"` on the left of `std.http.structured.Parse`. A field has boxed members with kind, value, parameters and a dictionary key where applicable. Decimal values are exact thousandths. Dates are epoch seconds. Inner lists contain boxed items. Repeated dictionary keys and parameters keep their first position and final value. `Write` checks the serialized form and requires unique keys. Parsing and writing each allow at most 65,536 bytes. |
| [Problem Details](https://www.rfc-editor.org/rfc/rfc9457.html) | `std.http.problem.Write` encodes a record. `Parse` returns JSON details with a document cursor for extensions. Missing type defaults to about:blank. The reader compares status numbers exactly, including their decimal exponents. Zero represents an absent or unusable status. The actual HTTP status remains authoritative. |
| [Web Linking](https://www.rfc-editor.org/rfc/rfc8288.html) | `std.http.link.Parse` returns boxed target and parameter records. Resolve relative references against the representation context, respecting anchor. `Write` escapes quoted values. |
| [Basic](https://www.rfc-editor.org/rfc/rfc7617.html) | `std.http.auth.Basic` takes username and password. `ParseBasic` reads UTF-8 credentials and splits at the first colon. Use an authenticated TLS channel. Base64 provides no secrecy. |
| [Digest](https://www.rfc-editor.org/rfc/rfc7616.html) | Parse one challenge with `std.http.auth.Challenge`. Supply method, uri, username, password, qop, eight-digit hexadecimal nc and a fresh cnonce to `challenge std.http.auth.Digest spec`. Include body bytes for auth-int. Use SHA-256 or SHA-256-sess, optionally with userhash. An omitted algorithm selects the historical MD5 default and returns `unsupported`, as does every explicit MD5 variant. Nonce lifecycle and server verification belong to the application. |

```hapanta
"Read a typed dictionary and an extension on a problem" ⊨
    ⟨field: f⟩ ↞ "dictionary" std.http.structured.Parse "v=1.500, enabled=?1"
    (std.http.structured.Write f).value ≡ "v=1.5, enabled"
    ⟨bytes: data⟩ ↞ std.http.problem.Write ⟨status: 429, title: "Slow down", retry: 30⟩
    ⟨problem: p⟩ ↞ std.http.problem.Parse data
    (ℤ std.formats.json.As (p.document std.formats.json.At "retry").found).decoded = 30
```

## WebDAV

See [Advanced WebDAV](webdav.md) for access control, DeltaV, ordered collections, synchronization and response preferences.

For [WebDAV](https://www.rfc-editor.org/rfc/rfc4918.html), `std.dav.Propfind` takes a list of DAV property names, an empty vector for allprop or `["*"]` for propname. `std.dav.Extended` builds [extended MKCOL](https://www.rfc-editor.org/rfc/rfc5689.html) from a namespace URI, local name and displayName. XML serialization escapes the display name.

`std.dav.Request` accepts method, authority, target and optional fields and body. Supply Depth, Destination, Lock-Token and If as appropriate. Parse an If field with `std.dav.If`. Each boxed list carries a resource URI and conjunctive terms. Evaluate alternative lists against actual lock and entity state. For a 207 use `MultiStatus` and inspect each resource's status or each property group's status and XML nodes. Lock persistence, authorization, property mutation and filesystem operations are outside the codec.

[Loopback and interoperability tests](../../../../compiler/tests/app/web_test.go) · [Frame and compression tests](../../../../library/tests/cases/web/http-wire.hap) · [Values and WebDAV tests](../../../../library/tests/cases/web/http-state.hap) <!-- checkout -->
