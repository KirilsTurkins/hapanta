# Telemetry and observability

[Library](../../README.md) · [Guides](../README.md) · [std.telemetry](../../modules.md#telemetry) · [Network packages](../../packages.md#network)

The modules below handle transport and wire formats. The application owns the endpoints, credentials, sampling policy, storage, access controls and retention period. Packet sections, DNS names and log messages can contain sensitive data. Limit what you collect.

[IPFIX and PSAMP](../../../../library/packages/network/telemetry/flow) · [Syslog](../../../../library/packages/network/telemetry/syslog) · [C-DNS](../../../../library/packages/network/telemetry/dns)

## Syslog

For application metrics, traces and logs see [Prometheus and OTLP](../application/observability.md).

Use [std.net.syslog.Parse and Write](../messaging/mail.md#syslog) for RFC 5424 message bytes. [Syslog over TLS](https://www.rfc-editor.org/rfc/rfc5425.html) prefixes each message with its decimal octet count and one space. Embedded line breaks are ordinary message bytes. Unframe consumes one frame and returns the tail. A need result indicates an incomplete frame. Lengths must be positive, have no leading zero and fit the 1 MiB message limit.

```hapanta
"Keep a second Syslog frame buffered" ⊨
    data ← b"<34>1 - server app - - - ready"
    wire ← (std.net.syslog.Frame data).bytes
    first ← (std.net.syslog.Unframe wire , wire).frame
    first.message.body ≡ b"ready"
    first.rest ≡ wire
```

Convert a validated `std.telemetry.log.Event` to wire bytes with FromEvent. Supply the facility, host, application name and private enterprise number. The event name becomes MSGID. Fields become escaped parameters on one structured data element. Use names that fit Syslog's 32-byte identifier limits. Filter sensitive fields before conversion.

```hapanta
"Send a warning to the local0 facility" ⊨
    entry ← std.telemetry.log.Event ⟨level: "warning", name: "retry", fields: ⟨reason: "busy"⟩⟩
    opts ← ⟨facility: 16, enterprise: 32473, host: "host", app: "app"⟩
    data ← (opts std.net.syslog.FromEvent entry).bytes
    (std.net.syslog.Parse data).message.severity = 4
```

With a secure grant call `⎕ env.secure std.net.syslog.WithClient ⟨run: Send⟩`. The callback receives a peer with source and sink. Write each message with `⎕ peer.sink std.net.syslog.WriteFrame data`. A server uses WithServer with a listener callback. Inside the accepted connection, open one `std.io.WithReader` on peer.source and reuse that reader for successive `⎕ reader std.net.syslog.ReadFrame ⟨⟩` calls. A successful read has a message field. Retaining the reader preserves prefetched bytes.

For example, the launcher grant `secure=connect:logs.example:6514;profile=syslog;ms=10000` selects the dedicated [RFC 9662](https://www.rfc-editor.org/rfc/rfc9662.html) profile. For a listener use `secure=listen:localhost:6514;cert=development;profile=syslog` only for local testing. Provision a certificate thumbprint for deployment. Schannel handles negotiation and the client verifies the receiver certificate and peer name. TLS 1.3 is preferred. The dedicated profile also accepts TLS 1.2 with ECDHE and AES-GCM using RSA or ECDSA authentication. Application data starts after the handshake. No early data or plaintext retry is used. The existing TLS 1.3-only secure grant also works with Syslog. The listener does not authenticate a client certificate. Authorize senders separately.

For [UDP](https://www.rfc-editor.org/rfc/rfc5426.html), use a network grant such as `network=udp:logs.example:514` and call `⎕ env.network std.net.syslog.SendUdp ⟨family: "ipv4", bytes: data⟩`. Use `⎕ env.network std.net.syslog.ReceiveUdp ⟨⟩` on a UDP listener for one message. No length prefix or delimiter is added. Choose the actual IP family. An explicit limit is the known safe UDP payload budget. Oversized messages return limit without truncation. UDP offers no confidentiality or delivery guarantee.

```hapanta
"Check the conservative 480-byte IPv4 and 1180-byte IPv6 budgets" ⊨
    data ← b"<34>1 - server app - - - " , ([480] ▽ [65u8])
    ⟨limit: "datagram"⟩ ≡ ⟨family: "ipv4"⟩ std.net.syslog.Datagram data
    data ≡ (⟨family: "ipv6"⟩ std.net.syslog.Datagram data).bytes
```

## IPFIX

Maintain separate [IPFIX](https://www.rfc-editor.org/rfc/rfc7011.html) sessions for each peer, transport session, direction and observation domain. Start with `std.net.ipfix.Session ⟨domain: 42⟩`. The sequence defaults to zero. A message carries an export time in Unix seconds and ordered boxed sets. Encode returns encoded.bytes, encoded.count and encoded.session. Decode requires exactly one complete message. On a stream call `std.net.ipfix.Unframe buffer` first. Retain the buffer on need and read at least that many more bytes. On success use frame.domain to select the session, decode frame.bytes and keep frame.rest for the next message. Adopt the returned session only after success. Each Data Record advances the sequence, including Options Data Records. A discontinuity can indicate loss or reordering.

```hapanta
"Publish a template and use it in the same IPFIX message" ⊨
    s ← (std.net.ipfix.Session ⟨domain: 42⟩).session
    fields ← [8 std.net.ipfix.Field 4 ⋄ 2 std.net.ipfix.Field 3]
    layout ← 256 std.net.ipfix.Template fields
    row ← [⊂ 192u8‿0u8‿2u8‿1u8 ⋄ ⊂ (3 std.net.ipfix.Unsigned 70000).bytes]
    data ← 256 std.net.ipfix.Data [⊂ row]
    result ← (s std.net.ipfix.Encode ⟨time: 100, sets: [layout ⋄ data]⟩).encoded
    msg ← (s std.net.ipfix.Decode result.bytes).message
    set ← ⊃ msg.sets[1]
    values ← ⊃ set.rows[0]
    70000 = (set.fields[1] std.net.ipfix.Number ⊃ values[1]).number
    msg.session.sequence = 1
```

* `std.net.ipfix.Element id` returns the [IANA registry](https://www.iana.org/assignments/ipfix/ipfix.xhtml) name, type, semantics, units and status, following the [information model](https://www.rfc-editor.org/rfc/rfc7012.html). Unknown IDs stay opaque. Numeric helpers handle unsigned values and reduced integer widths. Number also reads signed32, dateTimeSeconds and dateTimeMilliseconds. Preserve other field types as wire bytes.
* Field order and duplicate IDs matter. Length 65535 selects variable-length encoding. Override the enterprise field with a positive private enterprise number for a vendor-specific field. Template IDs range from 256 to 65535. `id std.net.ipfix.Options ⟨scope, fields⟩` places scope fields first.
* Use `2 std.net.ipfix.Withdraw id` for a template or 3 for an options template. Use the same ID as the kind for a withdrawal of all templates of that kind. On UDP set udp to true and refresh templates before the lifetime expires. The default cache lifetime is 1800 seconds measured against export time. Discard state on exporter restart. A UDP exporter cannot send withdrawals. A UDP collector ignores them. A missingTemplate result leaves state unchanged.
* The bounded codec supports up to 1024 cached templates, 512 fields per template and 4096 records per Data Set. Framing and transport are independent. Send encoded.bytes with a granted socket and pass received message bytes to Decode.

### Flow aggregation

To use a decoded Data Set, call `8‿12 std.net.ipfix.Flows set` for keys consisting of the source and destination IPv4 addresses. Pass the resulting flows to Aggregate with an interval in milliseconds. Use distinct standard field IDs in the desired order. Each key and the packet and octet delta counters must occur once. Supply flow start and end in milliseconds (152 and 153) or seconds (150 and 151). A complete millisecond pair takes precedence. Enterprise fields never stand in for standard fields.

For [RFC 7015](https://www.rfc-editor.org/rfc/rfc7015.html), project each flow to a key such as a subnet, service or address pair. Use common integer time units and half-open intervals. A zero-duration event belongs to the interval containing its start. Choose the method with the `method` field. The default `proportional` weights bins by overlap duration. `uniform` gives each touched bin equal weight. Both use cumulative integer differences to preserve totals. `start`, `end` and `mid` place all packets and octets in one bin. Every touched bin still reports the original flows present, initiated and completed there. A call handles up to 4096 contributions.

```hapanta
"Aggregate two time intervals without losing a packet" ⊨
    flow ← ⟨key: "dns", start: 5, end: 15, packets: 3, octets: 100⟩
    bins ← (⟨interval: 10⟩ std.net.ipfix.Aggregate [flow]).flows
    3 = +/ bins.packets
    50‿50 ≡ bins.octets
```

## Packet sampling

The [PSAMP protocol](https://www.rfc-editor.org/rfc/rfc5476.html) uses IPFIX templates and the [PSAMP information elements](https://www.rfc-editor.org/rfc/rfc5477.html). The application supplies observations and independent random draws.

| Algorithm | Selector fields | Input to Select |
| --- | --- | --- |
| 1 systematic count | interval and space in packets | zero-based position |
| 2 systematic time | interval and space in microseconds | elapsed microseconds |
| 3 random n out of N | size and population | zero-based position, taken so far, uniform integer draw below population minus position |
| 4 uniform probability | probability as f64 | uniform f64 draw from zero up to, excluding, one |
| 5 property match | distinct IPFIX fields and a boxed values vector | boxed values in field order, empty octets for unavailable properties |

Property matches require every value to equal its configured wire bytes. Use the same field widths on both sides. A missing property excludes the packet. Scope and algorithm IDs are reserved in the Options Template.

```hapanta
"Export one packet section with its selector and statistics" ⊨
    s ← (std.net.ipfix.Session ⟨domain: 42⟩).session
    sel ← ⟨id: 5, algorithm: 1, interval: 1, space: 9⟩
    (sel std.net.psamp.Select ⟨position: 10⟩).selected
    sample ← ⟨milliseconds: 1234, size: 96, bytes: b"header"⟩
    spec ← ⟨time: 2, sequence: 7, point: 1, selector: sel, observed: 10, selected: 1, packets: [⊂ sample]⟩
    result ← (s std.net.psamp.Report spec).encoded
    msg ← (s std.net.ipfix.Decode result.bytes).message
    packet ← ⊃ (std.net.psamp.Inspect ⊃ msg.sets[7]).packets[0]
    packet.bytes ≡ sample.bytes
```

For a selection sequence, supply boxed selectors and matching inputs in order. Cascade stops at the first rejection and returns the number of stages passed. Advance each stage's position and statistics only for the packets that reach it.

```hapanta
"Apply a time window after a packet count selector" ⊨
    count ← ⟨id: 22, algorithm: 1, interval: 1, space: 1⟩
    clock ← ⟨id: 12, algorithm: 2, interval: 10, space: 90⟩
    inputs ← [⊂ ⟨position: 2⟩ ⋄ ⊂ ⟨elapsed: 10⟩]
    result ← ([⊂ count ⋄ ⊂ clock] std.net.psamp.Cascade inputs).selection
    (¬ result.selected) ∧ result.passed = 1
```

Report accepts a single selector and count or a boxed vector of up to 32 selectors with distinct IDs and a matching vector of non-increasing cumulative selected counts. It reserves three template IDs plus one per selector starting at templateId, default 256. Empty packets allow a statistics-only update. The packet set contains variable-length dataLinkFrameSection bytes, original frame sizes and observation times in milliseconds. Use a fresh template range when changing layouts. Inspect reads this basic report profile. Other fields remain accessible through IPFIX.

## Compacted DNS

[CDNS](https://www.rfc-editor.org/rfc/rfc8618.html) stores single-question transactions in C-DNS 1.0 CBOR blocks. Use full IPv4 or IPv6 octets, uncompressed DNS wire names including the terminating root label, absolute query time and signed response delay in ticks. Transport codes include 0 for UDP, 1 for TCP, 2 for TLS, 3 for DTLS and 4 for HTTPS. Tables deduplicate addresses, names, class/type pairs and signatures per block. The encoder accepts up to 4096 records per call and defaults to 512 per block.

```hapanta
"Store and resolve a compact DNS transaction" ⊨
    q ← ⟨time: 1234, delay: 4, client: 192u8‿0u8‿2u8‿1u8, server: 192u8‿0u8‿2u8‿53u8, clientPort: 40123, serverPort: 53, transport: 0, id: 8, name: ([3u8] , b"www" , [0u8]), class: 1, type: 1, rcode: 0⟩
    data ← (std.net.cdns.Encode ⟨ticksPerSecond: 1000, records: [⊂ q]⟩).bytes
    capture ← (std.net.cdns.Decode data).capture
    q ≡ ⊃ (⊃ capture.blocks[0]).records[0]
```

Decode returns block records and original CBOR cursors for additional fields. For an unmatched query omit delay and rcode. For an unmatched response omit delay and use the response time as time. The projection requires the other fields in the example. Full DNS packet and resource-record reconstruction is outside this projection.

The same file can include addressEvents and malformed, each a boxed vector. The encoder groups items by kind in separate blocks and shares the 4096-item limit across the file. Supply rrTypes when there are no transactions. Decoded blocks expose all three vectors. A block without a timestamp has start equal to ¯1. Preserve malformed payloads as opaque bytes.

```hapanta
"Record an ICMP event and an undecodable DNS payload" ⊨
    client ← 192u8‿0u8‿2u8‿1u8
    event ← ⟨client: client, type: 2, code: 3, transport: 0, count: 8⟩
    item ← ⟨client: client, clientPort: 1053, server: 192u8‿0u8‿2u8‿53u8, serverPort: 53, transport: 0, time: 1200, payload: 255u8‿0u8⟩
    spec ← ⟨ticksPerSecond: 1000, rrTypes: 1‿28, addressEvents: [⊂ event], malformed: [⊂ item]⟩
    blocks ← (std.net.cdns.Decode (std.net.cdns.Encode spec).bytes).capture.blocks
    event ≡ ⊃ (⊃ blocks[0]).addressEvents[0]
    item ≡ ⊃ (⊃ blocks[1]).malformed[0]
```
