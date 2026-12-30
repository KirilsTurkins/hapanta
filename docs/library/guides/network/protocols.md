# Internet protocols

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

Use `hapanta standard --modules std.net` to browse the transport and packet interfaces. For example, `hapanta source std.net.ip.Decode` opens the IP packet module. The [real-time protocols](realtime.md) live under `std.realtime`.

[Choose a boundary](#choose-the-boundary) · [Stream security](#stream-security) · [DNS transports](#dns-messages-and-transports)

[Packets](../../../../library/packages/network/packets) · [DNS](../../../../library/packages/network/dns) · [DTLS](../../../../library/packages/network/dtls) · [QUIC](../../../../library/packages/network/quic) · [Proxies](../../../../library/packages/network/proxy) · [Time](../../../../library/packages/network/time)

## Network time

The [date and time guide](../time/calendars.md#network-time) covers `std.net.ntp` and `std.net.nts`. Use a UDP grant for time packets. NTS key establishment uses a separate secure TCP grant with peer verification.

## Stream security

The default Windows Schannel stream provider requires **TLS 1.3** on clients and servers. This includes `std.net.tls`, DNS over TLS and HTTPS connections that use this provider. The default provider disables SSL and TLS 1.0 through 1.2 at credential creation. Only the dedicated [Syslog grant](telemetry.md) also admits TLS 1.2 for RFC 9662. Before releasing the stream it checks the negotiated protocol and allows TLS_AES_128_GCM_SHA256, TLS_AES_256_GCM_SHA384 or TLS_CHACHA20_POLY1305_SHA256. Windows controls suite availability and implements the handshake. Clients verify the granted peer name and certificate against system trust or the configured DER anchor. An unsupported system or peer fails the connection. There is no plaintext or older TLS retry.

This policy follows [TLS 1.3](https://www.rfc-editor.org/rfc/rfc9846.html), [deployment guidance](https://www.rfc-editor.org/rfc/rfc9325.html), [TLS 1.0 and 1.1 deprecation](https://www.rfc-editor.org/rfc/rfc8996.html), [requirements for new protocols](https://www.rfc-editor.org/rfc/rfc9852.html) and [key exchange deprecations](https://www.rfc-editor.org/rfc/rfc10015.html). Requiring TLS 1.3 also excludes legacy RSA key transport and TLS 1.2 finite-field DH suites. Plan a peer upgrade before connecting to a TLS 1.2-only service.

## DTLS 1.3

The `std.net.dtls` module implements a restricted [DTLS 1.3](https://www.rfc-editor.org/rfc/rfc9147.html) profile in Hapanta. Provision both peers with a dedicated, uniformly random 32-byte PSK and the same public identity of 1 through 128 bytes. Never use a password directly. The handshake requires ephemeral P-256 key agreement, TLS_AES_128_GCM_SHA256, eight-byte connection IDs and the [return routability extension](https://www.rfc-editor.org/rfc/rfc9853.html). Windows CNG supplies cryptographic primitives and an opaque ephemeral private key.

**Keep every state private and consume it once.** After success, replace the previous state even when there is no application data. Copying, rolling back or concurrently using an old state can reuse an AEAD nonce or undo replay protection. States contain sensitive byte arrays with no guaranteed erasure. Discard invalid datagrams and keep the last valid state. Close the association on a key limit or provider failure.

| Call | Result and action |
| --- | --- |
| `⎕ env.entropy std.net.dtls.Client spec` | Supply `identity`, `psk` and `peer` (the remote address and port). Send `flight.bytes` and retain `flight.state`. |
| `⎕ env.entropy std.net.dtls.Server spec` | Supply the same fields with the client's address as `peer` and its datagram in `bytes`. Send the returned flight after binder verification. |
| `flight.state std.net.dtls.Finish bytes` | Each side verifies its peer's flight. Send `ready.bytes` (client Finished or server ACK). Use `ready.state` for traffic. |
| `state std.net.dtls.Protect data` | Send `packet.bytes` to `packet.to` and retain `packet.state`. Limit plaintext to 16,384 bytes and keep the datagram within the path MTU. |
| `⎕ env.entropy std.net.dtls.Receive spec` | Supply `state`, `bytes`, observed transport source `from` and monotonic `nowMs`. Retain `received.state`, immediately send nonempty `received.bytes` to `received.to` and deliver `received.data` only for event `"data"`. |

A 64-record replay window allows reordering. A newer authenticated application packet from a different source triggers a basic path challenge. The receiver withholds delivery and keeps its current destination until the candidate returns the authenticated, random eight-byte cookie within one second. A responder may set `preferred: false` to return a path drop. A challenge is answered at its source. Use source addresses supplied by the transport, never an address claimed inside the message.

`⎕ env.network std.net.udp.WithPeer callback` lends raw `send` and `receive` requests under a common deadline and cumulative per-direction byte limits. The client uses its granted UDP destination. A listener pins its first sender before authentication and serves a single peer. This socket cannot migrate. Path migration requires a transport that supplies source addresses and can send to the validated destination.

See the [executable client and server](../../../../library/tests/fixtures/network/dtls.hap) and [independent wire test](../../../../compiler/tests/app/transport_security_test.go). <!-- checkout -->

Both peers must use this profile's extension order and unfragmented flights. There is no certificate mode, HelloRetryRequest, early data, resumption, automatic retransmission, fragmentation or KeyUpdate. Use a fresh handshake after loss or before 2²³ records per direction. The profile has no independent security audit.

## Choose the boundary

The packet functions take positional byte vectors. They run without a grant and return ordinary records. Use them with stored messages and protocol tests. The operations marked with `⎕` ask the host to communicate. Their left argument is a capability supplied at launch. A UDP send takes the **payload** alone because the host adds the IP and UDP headers.

| Operation | Example launch argument | Scope |
| --- | --- | --- |
| Local service with an assigned port | `--grant "network=connect:127.0.0.1:*"` | Pass the announced port (1–65535) in `std.net.WithConnection ⟨port, run⟩`. Only numeric IPv4 and IPv6 loopback addresses admit this wildcard. Fixed grants reject overrides. |
| TCP client or DNS over TCP | `--grant "network=connect:127.0.0.1:8053;ms=2000"` | One peer per borrowed connection |
| TCP listener | `--grant "network=listen:127.0.0.1:0"` | One local endpoint, port assigned by the OS |
| UDP or DNS over UDP | `--grant "network=udp:127.0.0.1:8053;bytes=4096;ms=2000"` | One destination and one datagram per direction |
| [Scoped UDP](local.md#receive-on-one-bound-socket) | `--grant "network=udp-listen:127.0.0.1:0;bytes=8192;ms=5000"` | Receive multiple senders, reply to individual datagrams and optionally join a multicast group |
| [Local stream](local.md#connect-local-processes) | `--grant "network=unix-connect:C:\app\worker.sock"` | One named local socket |
| DTLS peer | `--grant "network=udp:127.0.0.1:4444;bytes=8192;ms=5000" --grant entropy` | One socket across flights. Use `udp-listen:127.0.0.1:4444` on the receiving side. |
| ICMP echo | `--grant "network=echo:[::1];ms=1000"` | One IPv4 or bracketed IPv6 literal, no port |
| DNS over TLS | `--grant "secure=connect:localhost:853;trust=root.der"` | TLS with the granted peer name and trust root |
| DNS over HTTPS | `--grant "exchange=https://localhost:8443;trust=root.der"` | HTTPS origin with a configurable request path |
| Multicast DNS | `--grant "network=udp:224.0.0.251:5353;interface=1;ms=1000"` | One legacy query on the selected interface |
| QUIC | `--grant "network=quic:localhost:4433;alpn=example;ms=5000"` | A peer and application protocol |
| [SOCKS5 or HTTP CONNECT](#proxy-tunnels) | `--grant "network=connect:127.0.0.1:1080"` | The proxy can route onward to destinations it permits |

Replace the example endpoints and interface index with those of your services. A network grant specifies one transport. An incompatible operation returns `⟨denied: ⟨⟩⟩`. Socket grants default to 1 MiB per direction and 30 seconds. Set a smaller bound when a protocol has small messages.

The grant limits the whole operation. A parent deadline can shorten it. On Windows, even with a longer grant, an individual [pending TCP receive](../../../../runtime/standard/network/winsock.hpp) waits at most 30 seconds. Account for idle periods on a persistent connection. A return of `timeout` or `unavailable` does not say whether the peer already received the request. Retry only when the application can safely repeat it.

## IP packets and addressing

[IPv4, RFC 791](https://www.rfc-editor.org/rfc/rfc791.html) and [IPv6, RFC 8200](https://www.rfc-editor.org/rfc/rfc8200.html) share a route record with `source` and `destination`. Each address has a family and exactly 4 or 16 bytes. Parsing accepts address literals without ports, brackets, scope IDs or host names. Formatting follows [RFC 5952](https://www.rfc-editor.org/rfc/rfc5952.html), using lowercase hex, the first longest run of at least two zero groups and dotted decimal for mapped IPv4.

```hapanta
"Wrap an odd-length UDP message in IPv6" ⊨
    ⟨address: src⟩ ↞ std.net.ParseAddress "2001:0DB8::1"
    ⟨address: dst⟩ ↞ std.net.ParseAddress "2001:db8::2"
    route ← ⟨source: src, destination: dst⟩
    ⟨bytes: udp⟩ ↞ route std.net.udp.Encode ⟨from: 53000, to: 53, payload: b"abc"⟩
    packet ← route ∪ ⟨limit: 64, protocol: 17, payload: udp⟩
    ⟨bytes: raw⟩ ↞ std.net.ip.Encode packet
    ⟨packet: parsed⟩ ↞ std.net.ip.Decode raw
    ⟨datagram: result⟩ ↞ route std.net.udp.Decode parsed.payload
    result.checked
    result.payload ≡ b"abc"
    "2001:db8::1" ≡ std.net.FormatAddress parsed.source
```

`Encode` takes the route, `limit` (TTL or hop limit), `protocol` (protocol or first next-header number) and `payload`. Optional fields default to zero or empty bytes. `traffic` holds the entire traffic octet. IPv4 accepts a 16-bit `id`, a packed flags and offset field `fragment` with the reserved bit clear, and up to 40 bytes of word-aligned `options`. IPv6 accepts a 20-bit `flow`. An IPv6 extension chain is carried at the start of the payload. This codec does not follow extension chains, fragment or reassemble packets, route traffic or handle jumbograms.

`Decode` expects exactly one datagram, without link-layer padding. It checks version, lengths and IPv4 header checksum. `Checksum` returns the one's complement of a network-order sum and pads an odd last octet on the right for the calculation. A complete valid checksummed header produces zero.

## Transport and control messages

Both sides of the route must have the same family. Pass the original source and destination in wire order for decoding. A transport checksum covers the pseudo-header made from the route, the protocol number and the transport length. The pseudo-header never appears in the returned vector.

| Protocol | Wire API | Live API |
| --- | --- | --- |
| [TCP, RFC 9293](https://www.rfc-editor.org/rfc/rfc9293.html) | `route std.net.tcp.Encode segment` uses `from`, `to`, `sequence`, `ack`, `flags`, `window` and `payload`. Optional fields are `urgent` and word-aligned `options`. Decode checks the data offset and checksum and returns `segment`. | `std.net.WithConnection` lends a source and sink. `std.net.WithListener` lends a port and accept operation. The host TCP stack handles ordering, retransmission, flow control and shutdown. |
| [UDP, RFC 768](https://www.rfc-editor.org/rfc/rfc768.html) | `Encode` takes ports `from`, `to` and `payload`. Decode returns `datagram` with a `checked` flag. Only IPv4 accepts omitted checksums. A calculated zero is sent as all ones. | `Send` reports `sent` with a byte count. `Exchange` returns `bytes` from the fixed peer. Empty datagrams are valid. A reply larger than the grant yields `limit`, never a prefix. [WithListener, Receive and Reply](local.md) support many senders on one socket. |
| [ICMP, RFC 792](https://datatracker.ietf.org/doc/html/rfc792) and [ICMPv6, RFC 4443](https://www.rfc-editor.org/rfc/rfc4443.html) | `Encode` takes `type`, `code` and a type-specific `body` of at least four bytes. `Echo` accepts `id`, `sequence`, Boolean `reply` and `payload`. Decode returns `message`. The IPv6 checksum includes the pseudo-header. | `⎕ env.network std.net.icmp.Ping b"check"` asks Windows to send one echo. The payload is at most 1024 bytes. The wait is capped at five seconds. Success returns `reply.address` and `reply.ms`. An IP failure can return `unreachable` with a Windows status number. |

## DNS messages and transports

The stub client implements single-question lookups using the domain model in [RFC 1034](https://www.rfc-editor.org/rfc/rfc1034.html) and the message layout in [RFC 1035](https://www.rfc-editor.org/rfc/rfc1035.html). It delegates recursion and caching to the configured resolver.

```hapanta
"Inspect a DNS question without opening a socket" ⊨
    request ← ⟨name: "example.com.", type: 28, id: 21⟩
    ⟨bytes: data⟩ ↞ std.net.dns.Query request
    ⟨message: msg⟩ ↞ std.net.dns.Decode data
    ¬ msg.response
    question ← ⊃ msg.questions[0]
    question.name ≡ "example.com"
    question.type = 28
    ⟨bytes: frame⟩ ↞ std.net.dns.Frame data
    ⟨frame: first⟩ ↞ std.net.dns.Unframe frame , frame
    first.bytes ≡ data
    first.rest ≡ frame
```

`Query` sets recursion desired and defaults to class IN (1) and ID zero. For conventional DNS, supply a fresh unpredictable 16-bit ID for each exchange. Use zero for HTTPS. The codec accepts the root as `"."` and a trailing dot on absolute names. It validates label sizes in UTF-8 bytes and the 255-byte expanded limit. Use ASCII A-labels for internationalized Internet host names. Binary labels containing dots, NUL or malformed UTF-8 are outside the text API.

`Decode` exposes `id`, `flags`, `response`, `truncated`, `rcode` and four vectors of boxed records named `questions`, `answers`, `authority` and `additional`. Each question has a name, numeric type and class. Each resource record also has a TTL, original RDATA bytes in `data` and a typed `value`. A and AAAA carry an address. NS, CNAME and PTR carry a name. MX supplies preference and exchange. SRV supplies priority, weight, port and target. SOA exposes both names, serial and timers. TXT carries up to 1024 boxed byte strings. Other records retain raw bytes. Decompression follows only earlier suffixes and bounds pointer work. The decoder limits the four sections to 1024 entries combined and rejects trailing data.

| Operation | Behavior |
| --- | --- |
| `⎕ env.network std.net.dns.OverUdp request` | Checks the peer, response bit, opcode, ID, question name, type and class. If `truncated` is set, retry over a separately authorized stream. |
| `⎕ env.network std.net.dns.OverTcp request` | Writes a two-byte length followed by a question and reads one complete framed answer. `Unframe` returns `need` with the missing byte count for incomplete frames. |
| `⎕ env.secure std.net.dns.OverTls request` | [DNS over TLS, RFC 7858](https://www.rfc-editor.org/rfc/rfc7858.html) uses the same framing on an authenticated TLS channel, normally port 853. It never falls back to plaintext. |
| `⎕ env.exchange std.net.dns.OverHttps request` | [DNS over HTTPS, RFC 8484](https://www.rfc-editor.org/rfc/rfc8484.html) sends binary POST to `/dns-query` or the supplied `path`. It requires HTTPS, a successful HTTP status and one `application/dns-message` content type. The HTTP transport is HTTP/1.1. |

Every exchange returns a decoded `message` on success. A DNS error such as NXDOMAIN is still a valid message. Inspect `rcode` and the answer count before indexing. A malformed or mismatched answer yields `invalid`. Stream failures, body limits and non-success HTTP statuses remain separate results.

### Local multicast

[Multicast DNS, RFC 6762](https://www.rfc-editor.org/rfc/rfc6762.html) uses `224.0.0.251:5353` or `[ff02::fb]:5353`. Select a link using the network interface index. `std.net.mdns.Query` clears recursion desired and accepts an optional `unicast` flag. `Decode` separates question `unicast` and resource-record `flush` bits from class values. `⎕ env.network std.net.mdns.Lookup ⟨name: "printer.local", type: 28⟩` sends a legacy question from an ephemeral port with multicast TTL or hop limit 255 and waits for one unicast reply. The result is a snapshot. Use [DNS-SD discovery](local.md#browse-and-advertise-services) to collect a burst of responses, publish a service instance or process a goodbye.

## QUIC

[QUIC, RFC 9000](https://www.rfc-editor.org/rfc/rfc9000.html) has two different APIs here. `EncodeInteger` emits the shortest legal representation up to 2⁶² − 1. `DecodeInteger` accepts all four widths and returns the decoded value and remainder. `Inspect` extracts invariant fields from a long header, including the version list for version negotiation. It leaves protected bytes untouched.

`⎕ env.network std.net.quic.Exchange bytes` opens an authenticated connection with the grant's ALPN, sends one bidirectional stream with FIN and collects bytes until peer FIN. The application protocol must support this exchange pattern. HTTP/3, a server API, connection pooling and application-controlled multiplexing are outside this interface.

The [Windows adapter](../../../../runtime/standard/network/quic.cpp) loads the [MsQuic v2 API](https://github.com/microsoft/msquic/tree/v2.5.9/docs) on demand. The runtime checks the application and system locations and can use a signed machine-wide .NET runtime installation. A missing provider reports `unsupported`. System certificate validation applies by default. An explicit `trust=root.der` uses an exclusive trust root and checks the peer name. No system trust settings are changed.

## Printing

Use [IPP encoding and transport](https://www.rfc-editor.org/rfc/rfc8010) with the [IPP model](https://www.rfc-editor.org/rfc/rfc8011) to submit documents or inspect a printer. `std.net.ipp.Request` builds an operation group with UTF-8, the supplied language (default `en`) and the target. Version 257 means IPP/1.1. Use a positive request id and check it on the response.

```hapanta
"Prepare a secure Get-Printer-Attributes operation" ⊨
    ⟨message: request⟩ ↞ std.net.ipp.Request ⟨code: 11, id: 21, printerUri: "ipps://print.example/ipp/print"⟩
    ⟨plan: plan⟩ ↞ std.net.ipp.Plan request
    plan.endpoint.url ≡ "https://print.example:631/ipp/print"
    plan.message.method ≡ "POST"
    (std.net.ipp.Decode plan.message.body).message.id = 21
```

For Print-Job use code 2 with `document` bytes. A job operation takes either `jobUri` or `printerUri` and `jobId`. For Send-Document or Send-URI include the boolean `lastDocument`. Print-URI and Send-URI take a `documentUri`. Use `Operation` to look up all 16 base operation codes.

`Attribute` takes a record with `name`, numeric `tag` and typed `value`. Append the returned attributes to `operationAttributes` or `jobAttributes`. For example, use tag 73 for `document-format` and tag 33 for `copies`. Each message has `version`, `code`, `id`, ordered `groups` and trailing `data`. Each group is a boxed record with a delimiter `tag` and a vector of boxed `attributes`. Use `⊃` to open a group or a job summary. Repeat a name consecutively for multiple values. The codec writes zero-length names for continuations. Tag 52 holds a vector of member attributes. Unknown extension payloads and 11-byte dateTime values use bytes. The codec limits nesting to 16 levels and allows up to 1024 groups and 1024 values per group or collection.

Call `⎕ env.exchange std.net.ipp.Exchange ⟨request: request, maxBytes: 65536⟩` with an exchange grant for the printer. For [IPPS](https://www.rfc-editor.org/rfc/rfc7472), the grant must match the TLS authority. Both schemes default to port 631. For plain IPP the caller must select the matching HTTP grant. The client sends one POST and returns HTTP failures separately from IPP statuses. Applications should inspect the response code before assuming the job was accepted.

`Printer` expects printer-state, printer-is-accepting-jobs and operations-supported. `Jobs` reads each job group containing job-id and job-state. Use `Values` and `Value` for narrower projections. `printer Check request` evaluates common capability and fidelity checks. `job Advance event` models local transitions such as hold, release, start, stop, resume, complete, cancel, abort and restart. The caller supplies authorization, persistent storage, document retrieval and the actual print engine.

### Printer MIB v2

The [Printer MIB](https://www.rfc-editor.org/rfc/rfc3805) uses numeric OID arcs. `std.net.printermib.Object` describes a column, its access mode and index names. `Instance` constructs an instance OID and `Resolve` checks the inverse. Supply readings use the same units for level and capacity. A level of −3 means some supply or receptacle space remains. The application supplies decoded SNMP values, including uptime and Counter32 samples for `Changes`.

```hapanta
"Identify the second supply on the first printer" ⊨
    ⟨oid: oid⟩ ↞ "prtMarkerSuppliesLevel" std.net.printermib.Instance 1‿2
    (std.net.printermib.Resolve oid).instance.indices ≡ 1‿2
    (std.net.printermib.Supply ⟨capacity: 200, level: 50⟩).percent = 25
```

See the [wire and MIB cases](../../../../library/tests/cases/network/printing.hap) and [printer exchange fixture](../../../../library/tests/fixtures/network/printing.hap). <!-- checkout -->

## Proxy tunnels

[SOCKS5, RFC 1928](https://www.rfc-editor.org/rfc/rfc1928.html) supports IPv4, IPv6 and counted domain names. `Greeting` encodes method octets. `Request` takes `host`, `port` and a numeric `command` of 1 for CONNECT, 2 for BIND or 3 for UDP ASSOCIATE. `Reply` returns the status, bound host and port, and unconsumed bytes. `Datagram` and `DecodeDatagram` handle unfragmented UDP relay envelopes. `WithRelay` keeps the control stream open during the datagram callback.

```hapanta
"Ask the proxy to resolve a domain" ⊨
    target ← ⟨command: 1, host: "example.com", port: 443⟩
    ⟨bytes: request⟩ ↞ std.net.proxy.Request target
    (std.bytes.Hex request) ≡ "050100030b6578616d706c652e636f6d01bb"
```

`⎕ env.network std.net.proxy.WithTunnel ⟨host: "example.com", port: 443, run: Talk⟩` connects to the proxy named by the TCP grant. The callback receives `reader`, `sink` and `bound`. Use `std.io.ReadExactly` on that reader so the first application bytes survive a coalesced handshake.

For SOCKS5 BIND, set `command: 2` and add `ready: Announce`. The proxy uses `host` and `port` as the expected remote endpoint. After the first success, `⎕ Announce bound` can advertise the assigned listening address over a separate control channel. Return `⟨ready: true⟩` to wait for the second reply, or `⟨ready: false⟩` to cancel. A refusal at either stage returns `refused`. The final callback gets both `bound` and `remote`. Validate the connecting peer in `remote` before using the stream.

For UDP ASSOCIATE, use a dedicated grant such as `network=connect:127.0.0.1:1080;relay=40000-40015` and `⎕ env.network std.net.proxy.WithRelay ⟨run: Query⟩`. The control request advertises an unknown client endpoint. The relay must return the numeric address of the connected proxy and a nonzero port inside the grant. A hostname, a redirect or an unapproved port yields `denied`. Both sockets share the session deadline. The UDP allowance in each direction starts at the grant's byte limit less the larger of the two control byte counts.

Inside `⎕ Query relay`, call `⎕ relay std.net.proxy.Send ⟨host: "example.com", port: 53, payload: query⟩`. The `sent` count excludes the SOCKS5 envelope. Read one datagram with `⎕ relay std.net.proxy.Receive ⟨timeoutMs: 2000⟩`. The result gives the reported `host`, `port` and `payload`. Match these against the expected application exchange. The encoded datagram is limited to 65507 bytes. Nonzero fragment identifiers produce `fragment`. The relay ends at callback exit or when the proxy closes the TCP connection.

The [proxy session fixture](../../../../library/tests/fixtures/network/proxy.hap) exercises both callbacks against [loopback peers](../../../../compiler/tests/app/network_proxy_test.go). <!-- checkout -->

* The default `protocol: "socks5"` selects CONNECT. An omitted `credentials` offers no authentication. Supply `⟨username, password⟩` to offer only [username and password](https://www.rfc-editor.org/rfc/rfc1929.html). `Login` emits the subnegotiation bytes. Each UTF-8 field takes 1–255 bytes. Method and login rejection return `methodRejected` and `loginRejected`. On success `bound` describes the SOCKS endpoint.
* With `protocol: "http"`, `HttpRequest` builds an [HTTP CONNECT](https://www.rfc-editor.org/rfc/rfc9110.html#section-9.3.6) request with an explicit target port. IPv6 literals receive brackets. Optional credentials go in `Proxy-Authorization` using Basic. The reader accepts up to eight interim responses, rejects 101 and requires a final 2xx. `bound` contains the status and fields.
* `refused` carries the proxy's failure status. Neither method encrypts credentials on the TCP hop. Use a protected path to a trusted proxy. A proxy can route onward to destinations it permits. Enforce destination policy there.

The [executable packet examples](../../../../library/tests/cases/network/packets.hap) cover both successful and malformed messages. The [client fixture](../../../../library/tests/fixtures/network/packets.hap) shows the granted operations and callback shapes used by the [loopback tests](../../../../compiler/tests/app/protocols_test.go). <!-- checkout -->
