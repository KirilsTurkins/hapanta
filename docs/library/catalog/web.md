# HTTP, WebSocket and WebDAV contracts

[Library](../README.md) · [Catalog](README.md) · [Wire formats, state and examples](../guides/web/http.md) · [HTTP semantics](services.md) · [Advanced HTTP](../guides/web/advanced-http.md) · [Advanced WebDAV](../guides/web/webdav.md)

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| http.altsvc.codec | web/http/metadata | D | http.semantics http.structured.codec text.fields text.join text.search text.show text.units text.words uri.parts uri.reference | pure | Parse Write Select Frame Read |
| http.bhttp.codec | web/http/binary | D | http.semantics net.quic.integer text.fields text.show text.unicode text.units text.words uri.reference bytes.fixed | pure | Request Response Parse |
| http.digest.codec | web/http/signatures | D | bytes.base http.structured.codec crypto.compare bytes.hash.operations | pure | Make Check Want Choose |
| http.metadata.codec | web/http/metadata | D | calendar.days http.semantics text.locale.parse time.maildate.wire http.structured.codec text.fields text.join text.search text.unicode text.units text.words uri.parts uri.reference | pure | Lifecycle Dates Encode Decode Disposition Attachment WellKnown |
| http.signature.codec | web/http/signatures | D | bytes.base crypto.mac crypto.sign http.semantics http.structured.codec text.fields text.join text.show text.unicode text.units text.words uri.form uri.reference crypto.compare | pure | Base Sign Verify |
| http.status.codec | web/http/metadata | D | http.semantics http.link.codec http.structured.codec text.join | pure | Cache Proxy Write Code EarlyData EarlyHints |
| http.linktemplate.codec | web/http/metadata | D | http.structured.codec uri.template.expand uri.reference | pure | Parse Expand |
| http.ohttp.codec | web/http/oblivious | D | http.bhttp.codec crypto.mac | pure | Config Keys Open Unseal |
| http.prefer.codec | web/http/metadata | D | http.structured.codec text.fields text.join text.unicode text.units text.words | pure | Parse Write Applied Dav |
| http.priority.codec | web/http/priority | D | http.v2.codec http.v3.codec net.quic.integer http.structured.codec text.show text.units | pure | Parse Write Update Read |
| web.securitytxt.codec | web/discovery | D | http.semantics text.locale.tag text.fields text.join text.unicode text.units time.timestamp.wire uri.reference | pure | Parse Write Check |
| http.ohttp.random | web/http/oblivious | D | http.ohttp.codec crypto.entropy.bytes | entropy | Gateway Encapsulate Respond |
| http.cache.codec | web/http/state | D | http.semantics text.fields text.join text.search text.show text.unicode text.units text.words | pure | Directives Store Lookup Revalidate Invalidate |
| http.cookie.codec | web/http/state | D | http.semantics text.fields text.join text.search text.unicode text.units text.words | pure | Parse Set Store Select Header |
| http.hpack.codec | web/http/compression | D | text.fields text.join text.search text.unicode text.units text.words | pure | Start Encode Decode Huffman Unhuffman |
| http.v1.codec | web/http/v1 | D | http.fields http.semantics text.fields text.join text.search text.show text.unicode text.units text.words uri.reference | pure | ParseRequest ParseResponse WriteRequest WriteResponse Transition |
| http.v2.codec | web/http/v2 | D | http.hpack.codec http.semantics text.fields text.join text.search text.unicode text.units text.words uri.reference | pure | Preface Frame Read Start Receive Headers Request |
| http.v2.client | web/http/v2 | D | http.v2.codec net.tls.client io.bytes io.exact task.using | secure | WithStream |
| http.v2.stream | web/http/v2 | D | - | scope | Send Next |
| http.v3.codec | web/http/v3 | D | http.semantics http.qpack.codec net.quic.integer text.fields text.join text.search text.unicode text.units text.words uri.reference | pure | Frame Read Start Receive Headers Request |
| http.auth.codec | web/http/auth | D | bytes.base http.semantics text.fields text.join text.search text.unicode text.units text.words bytes.hash.operations | pure | Basic ParseBasic Challenge Digest |
| http.link.codec | web/http/metadata | D | http.semantics text.fields text.join text.search text.unicode text.units text.words uri.reference | pure | Parse Write |
| http.multipart.codec | web/http/content | D | http.fields http.semantics text.fields text.join text.search text.unicode text.units text.words | pure | Parse Write |
| http.problem.codec | web/http/content | D | formats.json.document formats.json.interchange formats.json.write uri.reference | pure | Parse Write |
| http.qpack.codec | web/http/compression | D | text.fields text.join text.search text.unicode text.units text.words | pure | Start Encode Decode Insert Receive Feedback |
| http.structured.codec | web/http/structured | D | bytes.base text.fields text.join text.search text.show text.unicode text.units text.words | pure | Parse Write |
| dav.responses | web/dav/core | B | - | pure | Reduce |
| dav.acl.rules | web/dav/core | B | uri.reference text.units text.fields | pure | Allows Replace |
| dav.acl.read | web/dav/core | B | dav.acl.rules formats.xml.document formats.xml.query text.words | pure | Parse Privileges Restrictions ParseReport |
| dav.acl.wire | web/dav/core | D | dav.codec dav.acl.rules formats.xml.write uri.reference text.fields text.units text.unicode | pure | Set Report |
| dav.order.positions | web/dav/core | B | uri.reference text.units text.words text.unicode | pure | Position ParsePosition |
| dav.order.sequence | web/dav/core | B | uri.reference text.units | pure | Bind Unbind Apply |
| dav.order.read | web/dav/core | B | uri.reference text.units text.words formats.xml.document formats.xml.query | pure | Parse |
| dav.order.wire | web/dav/core | D | dav.codec uri.reference text.units text.unicode formats.xml.write | pure | Create Patch |
| dav.version.responses | web/dav/core | B | formats.xml.document formats.xml.query uri.reference text.fields text.words | pure | ParseReport |
| dav.version.labels | web/dav/core | B | uri.parts text.units | pure | Label ParseLabel |
| dav.version.history | web/dav/core | B | uri.reference text.fields text.units | pure | Start Apply |
| dav.version.wire | web/dav/core | D | dav.codec uri.reference text.fields text.units text.unicode formats.xml.write | pure | Request Report |
| dav.codec | web/dav/core | D | http.semantics http.v1.codec text.fields text.join text.search text.unicode text.units text.words uri.reference formats.xml.document formats.xml.query formats.xml.write | pure | Request MultiStatus Propfind If Extended |
| web.websocket.handshake | web/websocket | D | bytes.base text.fields text.join | pure | Upgrade Verify Accept Extensions |
| web.websocket.frames | web/websocket | D | text.units | pure | Frame Read Start |
| web.websocket.codec | web/websocket | D | web.websocket.handshake web.websocket.frames compress.deflate.codec text.unicode text.words uri.reference | pure | Connect Receive Compress Expand Uri |

## From values to a connection

A parsed frame, cookie or challenge grants no access to sockets, credentials or clocks. The [HTTP exchange contract](services.md#http-primitives) describes how a client lends a response body to an application. [RPC and events](../guides/messaging/brokers.md#rpc-and-events) shows how the application chooses an envelope or consumes an event stream. See the [wire tests](../../../library/tests/cases/web/http-wire.hap) and [field tests](../../../library/tests/cases/web/http-state.hap) for protocol vectors and failure cases.

## HTTP contract boundaries

The [wire cases](../../../library/tests/cases/web/http-wire.hap), [state cases](../../../library/tests/cases/web/http-state.hap), [extensions](../../../library/tests/cases/web/http-extensions.hap) and [boundary cases](../../../library/tests/cases/web/http-contracts.hap) exercise these profiles. Keep the last accepted connection state until a complete input succeeds. The limits below are library policy.

| Module under `std.http` | Observable contract and check |
| --- | --- |
| Parent | `ParseFields` accepts up to 128 ASCII fields in 65,536 octets. `Values` retains wire order. `Preconditions` checks tags before dates. `Range` clips inclusive ends to exclusive stops. For [media ranges](https://www.rfc-editor.org/rfc/rfc9110.html#section-12.5.1) an exact zero weight excludes the offer even with a positive wildcard. |
| `v1` | [HTTP/1.1](https://www.rfc-editor.org/rfc/rfc9112.html) consumes one message and retains pipelined bytes. A chunk line may contain 8,192 bytes before CRLF. Chunk extensions must use token names and token or quoted values. Each nonterminal chunk consumes its size line, at least one byte and a CRLF. A zero chunk starts a separate field section limited to 128 fields and 65,536 octets. Framing, connection, host, authorization and upgrade fields are rejected there. Decoded bodies are bounded at 16 MiB. |
| `v2` | [HTTP/2](https://www.rfc-editor.org/rfc/rfc9113.html) uses 31-bit identifiers. Trailers close the stream. Continuations stay on the original stream. `WithStream` requires a verified TLS port with ALPN h2. Its callback owns the borrowed stream only until return. |
| `v3` | [HTTP/3](https://www.rfc-editor.org/rfc/rfc9114.html) separates control and request frames. Client request stream IDs are multiples of four below 2⁶². An unknown body length remains −1 across DATA frames. The caller supplies QUIC and FIN. |
| `hpack` and `qpack` | [HPACK](https://www.rfc-editor.org/rfc/rfc7541.html) and [QPACK](https://www.rfc-editor.org/rfc/rfc9204.html) account for name and value octets plus 32 bytes per decoded field. The sum increases on every field and cannot exceed 65,536. QPACK emits dynamic references only for acknowledged insertions. |
| `structured` | [Structured Fields](https://www.rfc-editor.org/rfc/rfc9651.html) count leading whitespace toward the 65,536-byte limit. Writing an item requires exactly one member and parsing the result must recover the typed value. |
| `bhttp` and `ohttp` | [Known-length envelopes](https://www.rfc-editor.org/rfc/rfc9292.html) include control data, sections, content and zero padding in the same 16 MiB budget. At most 32 interim sections precede a final response. [Oblivious HTTP](https://www.rfc-editor.org/rfc/rfc9458.html) selects a supported pair only at a suite boundary. Use each response context once. |
| `multipart` and `problem` | [Form parts](https://www.rfc-editor.org/rfc/rfc7578.html) retain binary contents and duplicate names. Writers reject possible boundary collisions. [Problem readers](https://www.rfc-editor.org/rfc/rfc9457.html#section-3.1) ignore standard fields of the wrong type. Writers reject them and retain extensions. |
| `cookie` and `cache` | [Cookie selection](https://www.rfc-editor.org/rfc/rfc6265.html) applies expiry, transport, site and partition policy before ordering by path length and creation time. [Cache lookup](https://www.rfc-editor.org/rfc/rfc9111.html) compares the stored Vary snapshot and ages the entry using supplied timestamps. A 304 updates a matching entry. |
| `auth` | [Basic](https://www.rfc-editor.org/rfc/rfc7617.html) splits at the first colon and requires canonical UTF-8 credentials in Base64. [Digest](https://www.rfc-editor.org/rfc/rfc7616.html) requires SHA-256 or SHA-256-sess. The application supplies fresh nonces and controls replay. |
| `digest` and `signature` | [Digest preferences](https://www.rfc-editor.org/rfc/rfc9530.html) use integer weights 0 through 10. The first locally supported maximum wins. [Message verification](https://www.rfc-editor.org/rfc/rfc9421.html) pins the algorithm, key and covered identifiers and checks the caller's age and optional nonce policy. |
| `priority` and `altsvc` | [Priority updates](https://www.rfc-editor.org/rfc/rfc9218.html) distinguish request and push identifiers. [Alternative services](https://www.rfc-editor.org/rfc/rfc7838.html) require origin authorization and a positive remaining lifetime. An advertisement alone never opens a connection. |
| `link` and `linktemplate` | [Link](https://www.rfc-editor.org/rfc/rfc8288.html) protects separators inside quotes. [Link-Template](https://www.rfc-editor.org/rfc/rfc9652.html) binds variables before resolving the target, context and variable base. |
| `metadata`, `prefer` and `status` | [Deprecation](https://www.rfc-editor.org/rfc/rfc9745.html) cannot follow Sunset. [Preferences](https://www.rfc-editor.org/rfc/rfc7240.html) keep the first occurrence. [Cache-Status](https://www.rfc-editor.org/rfc/rfc9211.html) rejects conflicting hit and forward parameters. [Proxy-Status](https://www.rfc-editor.org/rfc/rfc9209.html) retains hop order and extension parameters. |

The [Go checks](../../../compiler/tests/app/http_semantics_test.go) compare both execution modes against independent finite models. For three offers they enumerate four weights on each of three levels in both orders. For an eight-byte entity they enumerate suffix lengths, starts and inclusive ends on both sides of the boundary. The checks cover these finite domains. They do not establish conformance for every HTTP message.

## Example · Keep duplicate cookie names in order

```hapanta
"Read both values before applying application policy" ⊨
    ⟨cookies: pairs⟩ ↞ std.http.cookie.Parse "theme=light; theme=dark"
    pairs.name ≡ "theme"‿"theme"
    pairs.value ≡ "light"‿"dark"
```
