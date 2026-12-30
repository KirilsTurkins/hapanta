# Inspect and configure managed devices

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

These clients keep transport grants separate from message policy. Use SNMP to exchange typed variables, NETCONF for XML operations in a negotiated session and RESTCONF for HTTP resources. Use the actual model and access policy of the target device when constructing changes.

## Poll a variable with SNMP

A variable binding has an integer vector `oid` and optionally a typed `value`. Use a vector of boxes for different lengths or kinds. The example creates an offline [SNMPv2c](https://www.rfc-editor.org/rfc/rfc3416.html) exchange. Community strings are sent in the clear.

```hapanta
"Read system uptime from a correlated response" ⊨
    oid ← 1‿3‿6‿1‿2‿1‿1‿3‿0
    policy ← ⟨version: "2c", community: b"fixture"⟩
    get ← ⟨kind: "get", id: 17, bindings: [⊂ ⟨oid: oid⟩]⟩
    value ← ⟨kind: "ticks", data: 256⟩
    response ← ⟨kind: "response", id: 17, bindings: [⊂ ⟨oid: oid, value: value⟩]⟩
    ⟨bytes: data⟩ ↞ std.net.snmp.Encode policy ∪ ⟨pdu: response⟩
    request ← policy ∪ ⟨pdu: get⟩
    ⟨reply: reply⟩ ↞ request std.net.snmp.Reply data
    (⊃ reply.bindings[0]).value ≡ value
    ⟨mismatch: ⟨⟩⟩ ≡ ({18}⌾_.pdu.id request) std.net.snmp.Reply data
```

`Encode` and `Decode` handle versions `"1"`, `"2c"` and `"3"`. A single BER message fits in 65507 bytes. Use `get`, `next` or `set` for a single request. A `bulk` PDU takes `nonRepeaters` and `maxRepetitions`. Walks need an upper bound and a check that each successor OID advances inside the requested subtree. A v1 notification uses `trapV1` and its enterprise, agent, generic, specific and ticks fields. Use `trap` or `inform` with the appropriate notification bindings in newer versions.

Grant `network=udp:192.0.2.7:161;ms=3000` and call `⎕ env.network std.net.snmp.Exchange request`. It sends once and correlates the reply, including the scoped identifiers for v3. Inspect the returned OIDs and per-binding types. Handle a protocol `error`, a v3 `report` and a missing response separately. For unsolicited notifications, use the receiver below.

### Receive traps and acknowledge informs

An SNMPv2c or v3 notification starts with `sysUpTime.0` in hundredths of a second and `snmpTrapOID.0` as an object identifier. Both `Encode` and `Decode` check the names, types and order. `Notification` creates those two bindings. Pass the additional bindings in their declared order.

```hapanta
"Confirm an inform with the original identifier and bindings" ⊨
    receiver ← ⟨version: "2c", community: b"fixture"⟩
    restart ← 1‿3‿6‿1‿6‿3‿1‿1‿5‿2
    ⟨pdu: pdu⟩ ↞ std.net.snmp.Notification ⟨kind: "inform", id: 21, ticks: 52, oid: restart⟩
    request ← receiver ∪ ⟨pdu: pdu⟩
    ⟨bytes: data⟩ ↞ std.net.snmp.Encode request
    ⟨notification: event⟩ ↞ receiver std.net.snmp.Accept data
    event.oid ≡ restart
    0 = ≢ event.bindings
    ⟨reply: reply⟩ ↞ request std.net.snmp.Reply event.acknowledgement
    reply.id = 21
    reply.bindings ≡ pdu.bindings
```

Send an inform with `Exchange`. Send a trap with `Encode` and `std.net.udp.Send`. For a v1 `trapV1` the receiver derives the notification OID from the generic code or the enterprise and specific code using [RFC 3584](https://www.rfc-editor.org/rfc/rfc3584.html#section-3.1). `event.message` retains the complete original PDU. `event.bindings` holds just the notification data.

Use `⎕ listener std.net.snmp.Receive policy` inside [a scoped UDP listener](local.md). It reads once with optional `timeoutMs`, validates the datagram and sends an inform acknowledgement only to the sender. The event includes `sender.address`, `sender.port` and `sender.scopeId`. A trap has empty acknowledgement bytes. An oversized inform gets a `tooBig` response with no bindings, subject to the receiver's `maxSize` and the peer's advertised limit. `Receive` returns `tooBig` without delivering the event. When neither response fits it returns `discarded`. With an application transport, `Accept` supplies the bytes to send in `notification.acknowledgement` or `tooBig`.

For v3, use the sender's authoritative engine for traps and the receiver's for informs. Provision the expected `contextEngine` and `context` explicitly when they differ from that engine and the empty context name. For encrypted informs, reserve a unique reply `salt` before each receive attempt. Keep the two peers' salt allocations disjoint. A receiver must handle duplicate delivery of an inform, even after it has sent an acknowledgement.

### Read a subtree

Use `⎕ env.network std.net.snmp.Walk spec` with a single granted agent. The input combines the same version and authentication settings as `Exchange` with the following fields.

| Field | Meaning |
| --- | --- |
| `oid` | Root numeric OID. Results must be descendants in strictly increasing order. |
| `requestId` | First request ID, incremented for each datagram |
| `limit` | Maximum number of bindings to return, from 1 through 8192 |
| `maxRequests` | Maximum datagrams, default 64 and at most 256 |
| `repetitions` | Use 1 for GetNext or up to 128 for GetBulk. Defaults to 1 for v1 and 16 for later versions. |
| `after` | Last OID from an earlier incomplete page. It must lie within the requested subtree. |

A `walk` contains boxed `bindings`, `last`, `requests` and `complete`. An end-of-view marker, the end of the subtree or a v1 no-such-name response completes the walk. A caller limit can yield an incomplete page. Resume with `after` and fresh reserved identifiers. An empty response or a peer repeating an OID returns `nonIncreasing`. A v3 walk increments `messageId` and, if encrypted, the big-endian salt. Reserve `maxRequests` consecutive IDs and salts before calling, even if the operation fails. A long-running collection should use short pages to keep its trusted clock current.

### Authenticate a v3 message

Start with an independently authorized agent, user and engine ID. Keep the boots counter and estimated engine time in seconds as trusted state. If synchronization is needed, the following two exchanges follow [USM discovery](https://www.rfc-editor.org/rfc/rfc3414.html#section-4).

1. `⎕ env.network std.net.snmp.Discover ⟨messageId⟩` sends an empty discovery GET. Only the matching unknown-engine report produces a `candidate`. This ID is **unverified**. Check it against the provisioned identity. Discovery cannot configure a security policy.
2. `⎕ env.network std.net.snmp.Synchronize ⟨engine, user, key, messageId⟩` uses a fresh, unpredictable message ID and a localized authentication key. It checks a signed time-window report or empty response before returning `clock` with `engine`, `boots` and `time`. Keep IDs unique across attempts. Reject clock rollback against previously authenticated state. Refresh your time estimate from a monotonic clock before normal requests.

For key preparation, `engine std.net.snmp.Localize passwordBytes` produces a localized SHA-256 key for one engine. Use independent credentials for authentication and privacy. The USM profile uses [HMAC-SHA-256-192](https://www.rfc-editor.org/rfc/rfc7860.html). The 32-byte `key` is mandatory. Adding `privacyKey` selects [AES-128-CFB](https://www.rfc-editor.org/rfc/rfc3826.html). It accepts 16 bytes or the first 16 bytes of a 32-byte localized key. Supply a fresh eight-byte `salt` on every encrypted send. Keep that counter unique per key, including across restarts.

```hapanta
"Check engine time and reject a security-level mismatch" ⊨
    engine ← (std.bytes.Unhex "8000000001").bytes
    auth ← ⟨engine: engine, boots: 2, time: 22, user: b"test", key: ([32] ▽ [42u8])⟩
    private ← auth ∪ ⟨privacyKey: ([16] ▽ [21u8])⟩
    pdu ← ⟨kind: "get", id: 1, bindings: [⊂ ⟨oid: 1‿3‿6‿1‿2‿1‿1‿3‿0⟩]⟩
    spec ← ⟨version: "3", messageId: 7, security: private, pdu: pdu, salt: b"12345678"⟩
    ⟨bytes: data⟩ ↞ std.net.snmp.Encode spec
    ⟨message: message⟩ ↞ spec std.net.snmp.Decode data
    message.pdu.id = 1
    ⟨stale: ⟨⟩⟩ ≡ ({173}⌾_.security.time spec) std.net.snmp.Decode data
    ⟨mismatch: ⟨⟩⟩ ≡ ({auth}⌾_.security spec) std.net.snmp.Decode data
```

The repeated bytes in this check are test vectors. The decoder verifies the original bytes before decrypting. It checks the configured engine, user, boots and 150-second time window. The application owns discovery, time synchronization, duplicate suppression, key storage, request IDs and retry policy. There is no unauthenticated v3 fallback.

## Open a NETCONF session

Use the [pinned SSH credentials](remote.md#pin-an-ssh-server) with a grant for the NETCONF service, typically `network=connect:server.example:830`. Set `capabilities` to the supported URIs. Both peers send [hello](https://www.rfc-editor.org/rfc/rfc6241.html) using the version 1.0 delimiter. Subsequent messages use [chunking](https://www.rfc-editor.org/rfc/rfc6242.html) when both peers advertise version 1.1.

```hapanta
"Negotiate NETCONF 1.1 and frame a get operation" ⊨
    caps ← "urn:ietf:params:netconf:base:1.0"‿"urn:ietf:params:netconf:base:1.1"
    client ← ⟨capabilities: caps⟩
    ⟨bytes: hello⟩ ↞ std.net.netconf.Hello client ∪ ⟨session: 9⟩
    ⟨session: session⟩ ↞ client std.net.netconf.Negotiate hello
    session.id = 9
    session.version ≡ "1.1"
    get ← ⟨id: "42", version: session.version, operation: ("get" std.formats.xml.Element ⟨⟩)⟩
    ⟨bytes: data⟩ ↞ std.net.netconf.Request get
    ⟨frame: frame⟩ ↞ session.version std.net.netconf.Unframe data
    ⟨parsed: root⟩ ↞ std.formats.xml.Parse frame.bytes
    (root std.formats.xml.Attribute "message-id").found ≡ "42"
```

Use `⎕ env.network std.net.netconf.WithClient credentials ∪ ⟨capabilities: caps, run: Inspect⟩`. The callback receives `id`, `version`, `capabilities` and the authenticated exchange. Check advertised capabilities before using optional operations. Send one RPC at a time with `⎕ client std.net.netconf.Call ⟨id: "42", operation: node⟩`. The client supplies the negotiated version. A separate authenticated transport may implement `exchange` as a function from framed bytes to `⟨bytes: framedReply⟩`.

Inspect `reply.ok` for `<ok/>` or traverse `reply.root` for data. `errors.items` retains the error type, tag, severity, path, message and original XML element. The 4 MiB framing limit applies to a whole message. Invalid framing closes the live exchange. The client attempts `close-session` when the callback returns normally. Treat `closeFailed` as a session error.

### Subscribe to NETCONF event notifications

The server must advertise the [notification capability](https://www.rfc-editor.org/rfc/rfc5277.html). Build a `create-subscription` operation, send it with `Call` and check for `reply.ok`. The example creates the operation offline.

```hapanta
"Request events from a bounded replay window" ⊨
    window ← ⟨startTime: "2026-01-02T03:00:00Z", stopTime: "2026-01-02T04:00:00Z"⟩
    ⟨operation: subscription⟩ ↞ std.net.netconf.Subscription window ∪ ⟨stream: "alarms"⟩
    rpc ← ⟨version: "1.1", id: "events-1", operation: subscription⟩
    ⟨bytes: data⟩ ↞ std.net.netconf.Request rpc
    ⟨frame: frame⟩ ↞ "1.1" std.net.netconf.Unframe data
    ⟨parsed: root⟩ ↞ std.formats.xml.Parse frame.bytes
    nodes ← std.formats.xml.Elements root
    (std.formats.xml.Name nodes[0]).local ≡ "create-subscription"
```

Omit the stream for the default NETCONF stream. An optional `filter` is a vector of XML elements for subtree selection. Omitting both times requests live events. A `startTime` requests replay, and a `stopTime` must follow it. Comparing a pair requires timestamps representable as exact Unix nanoseconds. The server checks its current time and available replay history.

On a session lent by `WithClient`, `⎕ std.net.netconf.Receive client` yields a `notification` with `eventTime`, parsed `timestamp`, the original `root`, event `data` elements and `kind`. An ordinary `event` can be followed by `replayComplete` and, for a bounded replay, `notificationComplete`. Outside a subscription an empty queue returns `inactive`. For a separate transport, `version std.net.netconf.Notification bytes` decodes one framed message and retains `rest`.

A second subscription returns `busy` until the first finishes and its queued events drain. The `:interleave` capability lets `Call` read through events to find its RPC reply. Those events remain available in arrival order, up to 64 messages totalling 4 MiB. Without interleaving, active sessions reject other RPCs except `close-session`. An invalid completion sequence, a mismatched reply or an overflowing queue stops the session. Reconnect before sending another RPC.

## Build RESTCONF resource paths

A [RESTCONF](https://www.rfc-editor.org/rfc/rfc8040.html) resource consists of a root, ordered steps and optional query parameters. The first step requires a module prefix. Provide raw key values in the YANG list's declared order. Each key is escaped separately.

```hapanta
"Preserve slash and comma inside a list key" ⊨
    parent ← ⟨name: "example:devices"⟩
    child ← ⟨name: "port", keys: "slot/1"‿"a,b"⟩
    query ← [⟨name: "content", value: "config"⟩]
    request ← ⟨method: "GET", steps: (⊂ parent)‿(⊂ child), query: query⟩
    ⟨request: get⟩ ↞ std.net.restconf.Request request
    get.path ≡ "/restconf/data/example:devices/port=slot%2F1,a%2Cb?content=config"
    get.headers[0].value ≡ "application/yang-data+json"
```

Supply `exchange=https://server.example` to `⎕ env.exchange std.net.restconf.Call spec`. The default root is `data`. `operations` and `yang-library-version` have their own path constraints. Choose `application/yang-data+json` or `application/yang-data+xml` in `media`. For writes, pass encoded `body` bytes and optionally `ifMatch` with the entity tag obtained from a previous read. Requests and responses are bounded to 4 MiB. `Reply` distinguishes a data `reply`, `empty`, `unchanged`, modeled `errors` and `httpError`. The client validates envelopes. A schema-aware application still needs to check types, permissions, constraints and device-specific extensions.

[Notification listener](../../../../library/tests/fixtures/network/notifications.hap) · [SNMP and RESTCONF peer](../../../../library/tests/fixtures/network/management.hap) · [NETCONF session](../../../../library/tests/fixtures/network/remote.hap) · [Management integration tests](../../../../compiler/tests/app/network_management_test.go) <!-- checkout -->
