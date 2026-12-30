# Read Modbus, BACnet/IP and OPC UA devices

[Library](../../README.md) · [Guides](../README.md) · [std.hardware](../../modules.md#hardware) · [System packages](../../packages.md#system)

These interfaces use explicit transport grants. The examples below work entirely on values. The linked integration tests use simulated peers on loopback. Before connecting to a device, obtain its register map, object model or address space from its operator. Restrict changes to authorized equipment and treat a timeout after a write as an uncertain result.

## Modbus data and framing

A [Modbus application PDU](https://www.modbus.org/file/secure/modbusprotocolspecification.pdf) starts with a function code. Use zero-based 16-bit addresses. Check the device's documentation before translating a printed register number. Each interval must end within the address space.

| Functions | Request builder | Bounded quantity |
| --- | --- | --- |
| 01, 02 | `ReadCoils`, `ReadDiscrete` | `start`, `count` from 1 through 2000 |
| 03, 04 | `ReadHolding`, `ReadInputs` | `start`, `count` from 1 through 125 |
| 05, 06 | `WriteCoil`, `WriteRegister` | One `address` and `high` flag or 16-bit `value` |
| 15, 16 | `WriteCoils`, `WriteRegisters` | `start` and up to 1968 flags or 123 register values |
| 22 | `MaskWrite` | One `address`, `andMask` and `orMask` |
| 23 | `ReadWrite` | `read` up to 125 registers, `write` up to 121 registers |

```hapanta
"Verify coil bit order and reject nonzero padding" ⊨
    ⟨pdu: request⟩ ↞ std.hardware.modbus.ReadCoils ⟨start: 19, count: 10⟩
    data ← (std.bytes.Unhex "0102cd01").bytes
    ⟨bits: bits⟩ ↞ request std.hardware.modbus.Reply data
    bits ≡ true‿false‿true‿true‿false‿false‿true‿true‿true‿false
    ⟨invalid: ⟨⟩⟩ ≡ request std.hardware.modbus.Reply (std.bytes.Unhex "0102cd05").bytes
    ⟨exception: 2⟩ ≡ request std.hardware.modbus.Reply 129u8‿2u8
```

`Reply` matches the function, count and write echo. `exception` carries a device exception code. `mismatch` indicates a conflicting echo. Registers are unsigned words. The application defines how multi-register values, scaling and signed quantities map to the device.

Use `Tcp` and `ParseTcp` with a transaction ID and unit, or `Rtu` and `ParseRtu` with a serial unit and CRC. `⎕ transport std.hardware.modbus.Call spec` expects `transport.exchange` to send a complete application data unit and return `⟨bytes: reply⟩`. The adapter owns TCP reassembly or serial inter-frame timing. [System operations](operations.md#stdhardware) covers serial grants.

```hapanta
"Correlate a TCP reply with the selected unit and transaction" ⊨
    ⎕ Exchange bytes ←
        ⟨frame: frame⟩ ↞ std.hardware.modbus.ParseTcp bytes
        frame.pdu ≢ (std.bytes.Unhex "0400010001").bytes : ⟨unexpected: ⟨⟩⟩
        std.hardware.modbus.Tcp ⟨unit: frame.unit, transaction: frame.transaction, pdu: (std.bytes.Unhex "04020017").bytes⟩
    ⟨pdu: pdu⟩ ↞ std.hardware.modbus.ReadInputs ⟨start: 1, count: 1⟩
    spec ← ⟨transport: "tcp", transaction: 7, unit: 1, pdu: pdu⟩
    result ← ⎕ ⟨exchange: Exchange⟩ std.hardware.modbus.Call spec
    ⟨registers: [23]⟩ ≡ result
```

## BACnet/IP discovery and properties

`std.hardware.bacnet.Encode` and `Decode` operate on one IPv4 BACnet/IP datagram including BVLC, network and application headers. Use `whoIs` with optional device instance bounds and `iAm` for announcements. For a directed request to a configured peer, call `⎕ env.network std.hardware.bacnet.Call request` with `network=udp:192.0.2.7:47808`.

```hapanta
"Match an announcement only inside the requested device range" ⊨
    query ← ⟨operation: "whoIs", broadcast: true, low: 99, high: 100⟩
    announcement ← ⟨operation: "iAm", device: 100, maximum: 1476, segmentation: 3, vendor: 260⟩
    ⟨bytes: data⟩ ↞ std.hardware.bacnet.Encode announcement
    ⟨packet: packet⟩ ↞ std.hardware.bacnet.Decode data
    ⟨reply: announcement⟩ ≡ query std.hardware.bacnet.Match packet.message
    ⟨mismatch: ⟨⟩⟩ ≡ query std.hardware.bacnet.Match {101}⌾_.device announcement
```

A broadcast can elicit many answers. Use an explicitly granted [UDP listener](../network/local.md) with a fixed broadcast destination and a bounded response window. `broadcast: true` selects broadcast framing and `global: true` requests the all-networks destination. Select the smallest appropriate scope. An I-Am message is an observation and grants no permission to contact another address.

```hapanta
"Correlate Present_Value on one analog input" ⊨
    target ← ⟨object: ⟨type: 0, instance: 1⟩, property: 85, invoke: 4⟩
    read ← target ∪ ⟨operation: "read"⟩
    value ← ⟨kind: "real", value: 22.5f32⟩
    ⟨bytes: data⟩ ↞ std.hardware.bacnet.Encode target ∪ ⟨operation: "readAck", value: value⟩
    ⟨packet: packet⟩ ↞ std.hardware.bacnet.Decode data
    ⟨reply: reply⟩ ↞ read std.hardware.bacnet.Match packet.message
    reply.value ≡ value
```

`read` and `write` are confirmed unicast operations. Use a distinct `invoke` ID and match any `index`. A write accepts a typed scalar and optional `priority` from 1 through 16. The decoder separates acknowledgements from `error`, `reject` and `abort`. The client handles unsegmented property operations. It does not provide BACnet/SC, foreign-device registration or a router.

For [ReadPropertyMultiple](https://bacnet.org/wp-content/uploads/sites/4/2022/08/Encoding.pdf#page=15) use `operation: "readMultiple"` with `invoke` and `groups`. Each group holds an `object` and a nonempty `properties` list of explicit keys. Match the response before using any value. Each returned property has either a typed `value` or an `error` with `class` and `code`. This profile rejects expanding selectors such as ALL. Split requests that exceed the 1476-byte unsegmented APDU bound.

```hapanta
"Read two BACnet properties on one object" ⊨
    keys ← (⊂ ⟨property: 85⟩)‿(⊂ ⟨property: 87, index: 3⟩)
    group ← ⟨object: ⟨type: 0, instance: 1⟩, properties: keys⟩
    query ← ⟨operation: "readMultiple", invoke: 6, groups: [group]⟩
    ⟨bytes: data⟩ ↞ std.hardware.bacnet.Encode query
    ⟨packet: request⟩ ↞ std.hardware.bacnet.Decode data
    (⊃ request.message.groups[0]).properties ≡ keys
```

### Multiple writes and change notifications

For [WritePropertyMultiple](https://bacnet.org/wp-content/uploads/sites/4/2022/08/Encoding.pdf#page=33) use `writeMultiple` with the same grouping. Supply a typed `value` and an optional `priority` on each property. A `writeMultipleAck` acknowledges the request as a whole. A service 16 error identifies the first `failed` object, property and optional index. Earlier changes may already have taken effect. Read back the affected properties before deciding whether to retry.

```hapanta
"Keep write priority separate from the COV increment" ⊨
    target ← ⟨type: 2, instance: 1⟩
    setting ← ⟨property: 85, value: ⟨kind: "real", value: 20.5f32⟩, priority: 10⟩
    group ← ⟨object: target, properties: [setting]⟩
    ⟨bytes: data⟩ ↞ std.hardware.bacnet.Encode ⟨operation: "writeMultiple", invoke: 4, groups: [group]⟩
    ⟨packet: result⟩ ↞ std.hardware.bacnet.Decode data
    (⊃ (⊃ result.message.groups[0]).properties[0]) ≡ setting
    key ← ⟨operation: "subscribeCovProperty", subscriber: 7, object: target, property: 85⟩
    request ← key ∪ ⟨invoke: 5, confirmed: true, lifetime: 60, increment: 0.5f32⟩
    ⟨bytes: lease⟩ ↞ std.hardware.bacnet.Encode request
    ⟨bytes: cancel⟩ ↞ std.hardware.bacnet.Encode key ∪ ⟨invoke: 6⟩
    (std.hardware.bacnet.Decode lease).packet.message ≡ request
    (≢ cancel) < ≢ lease
```

[SubscribeCOVProperty](https://www.ashrae.org/File%20Library/Technical%20Resources/Standards%20and%20Guidelines/Standards%20Addenda/135-1995_Addendum-c.pdf#page=45) takes an explicit property and optional array index. Its optional `increment` is a finite nonnegative `f32`. To monitor the whole object use `subscribeCov` without these fields. Supply both `confirmed` and `lifetime` in seconds to subscribe. Omit both and any increment to cancel. A zero lifetime represents an indefinite object subscription and is available only through the codecs.

Use `⎕ env.network std.hardware.bacnet.WithSubscription plan` to hold one bound socket across a finite subscription. For a loopback device, grant `network=udp-listen:127.0.0.1:0;send=127.0.0.1:47808;ms=15000`. Set `plan.request` to the lease request above, `device` to the expected device instance, `peer` to `⟨address: 127u8‿0u8‿0u8‿1u8, port: 47808⟩` and `run` to the callback. The grant fixes the outgoing destination. The peer filter checks the incoming address and port.

Inside the callback call `⎕ handle std.hardware.bacnet.Receive ⟨⟩`. The default wait is 2000 ms. Override `timeoutMs` on the plan or a read within the grant deadline. Up to 16 initial notifications can arrive before the subscription acknowledgement. A validated `notification` contains the subscriber, object, device, `remaining` lifetime and boxed `properties`. Property subscriptions accept the requested key and at most one Status_Flags value, represented by `⟨kind: "bits", value: true‿false‿false‿false⟩` for the in-alarm flag alone. A confirmed `cov` carries an invoke ID and receives a `covAck` after validation. Unconfirmed notices omit the ID. A mismatch receives no acknowledgement.

Cleanup sends cancellation on the original socket after the callback or a lost initial acknowledgement. A refusal skips cancellation. A `closeFailed` result preserves both the callback `reply` and cleanup `reason`.

The [loopback client](../../../../library/tests/fixtures/network/industrial.hap) exercises the whole sequence. <!-- checkout -->

## OPC UA Binary and UA-TCP

Use `NodeId` and `ParseNodeId` to retain the namespace and identifier type. `Variant` and `ParseVariant` handle supported scalars and homogeneous arrays. For a matrix, set `array: true` and give `dimensions` as 2 to 32 positive lengths. Their product must equal the number of flat elements, at most 16384. A null array uses `⟨⟩`. An empty array contains zero elements. Use flat `flag`, `ℤ`, `f32` or `f64` vectors for Boolean, integer (including DateTime and StatusCode) and floating-point arrays. The decoder returns those vectors directly. Variable-width and structured array elements come back boxed to preserve their separate shapes and nulls. `part.rest` preserves bytes after a decoded value. See [OPC UA Part 6](https://reference.opcfoundation.org/specs/OPC-10000-6/) for the wire types.

```hapanta
"Read a UA NodeId followed by a typed array" ⊨
    id ← ⟨namespace: 2, kind: "string", value: "rpm"⟩
    sample ← ⟨type: 5, array: true, value: 1‿65535⟩
    ⟨bytes: node⟩ ↞ std.hardware.opcua.NodeId id
    ⟨bytes: body⟩ ↞ std.hardware.opcua.Variant sample
    ⟨part: first⟩ ↞ std.hardware.opcua.ParseNodeId node , body
    first.value ≡ id
    ⟨part: second⟩ ↞ std.hardware.opcua.ParseVariant first.rest
    second.value ≡ sample
    0 = ≢ second.rest
```

The decoder boxes array elements so variable-length values keep their original boundaries. The encoder also accepts a uniform vector of numeric values.

**Use an isolated test endpoint.** The current UA-TCP session profile requires explicit `security: "none"` and anonymous access. It does not authenticate the device or provide confidentiality or integrity. Select a server that explicitly supports this policy. A protected endpoint requires an additional security profile.

1. Supply `network=connect:localhost:4840` and `spec` with `endpoint: "opc.tcp://localhost:4840"`, `security: "none"` and a current UA DateTime `timestamp` in 100 ns units since 1601 UTC. `⎕ env.network std.hardware.opcua.Discover spec` exchanges HEL, opens a channel, reads endpoints and closes it. Validate the returned URL, security mode, transport and anonymous token policy.
2. Add `application` with a client URI, `policy` with the selected anonymous token policy ID and a `run` callback. `WithSession` creates and activates the session. Use short sessions within the negotiated lifetime.
3. Within the callback, use `⎕ session std.hardware.opcua.Call ⟨operation: "browse", node: id⟩`. Check each result's status and continue with `⟨operation: "next", continuation: page.continuation⟩` when appropriate. Set `release: true` to release an unwanted continuation point. For `read` supply `items: [⟨node: id⟩]`. For `write` each item includes a typed `value`. Check service and per-item status independently. A reply is not evidence that every item succeeded.
4. Return from the callback to close the session and channel. Use the pure `Encode`, `Decode`, `Request` and `Reply` helpers to inspect separate transport frames and [service messages](https://reference.opcfoundation.org/specs/OPC-10000-4/).

### Resolve a path and invoke a method

Use `operation: "translate"` and supply items with a starting `node` and a relative `path`. Each step contains `namespace` and `name`. To constrain the reference, give its `reference` NodeId and optional `inverse` or `subtypes` flags. The default follows forward references. Inspect each target's `remaining` value. Only 4294967295 means the whole path was resolved. The result also preserves an ExpandedNodeId's `uri` and `server`. A remote server index confers no permission to connect to it.

Use `operation: "call"` and supply `object` and `method` NodeIds and typed `arguments` for each invocation. Inspect `status`, any input argument `results` and the typed `outputs`. The client can report a per-argument failure even when the service responded successfully. See [path translation](https://reference.opcfoundation.org/specs/OPC-10000-4/5.9.4) and [method calls](https://reference.opcfoundation.org/specs/OPC-10000-4/5.12.2).

```hapanta
"Prepare a method argument with a two-dimensional array" ⊨
    object ← ⟨kind: "numeric", namespace: 1, value: 100⟩
    method ← ⟨kind: "numeric", namespace: 1, value: 101⟩
    input ← ⟨type: 5, array: true, dimensions: 2‿2, value: 1‿2‿3‿4⟩
    item ← ⟨object: object, method: method, arguments: [input]⟩
    service ← ⟨operation: "call", items: [item]⟩
    token ← ⟨kind: "numeric", namespace: 1, value: 27⟩
    ⟨bytes: data⟩ ↞ std.hardware.opcua.Request service ∪ ⟨token: token, id: 7, timestamp: 0⟩
    (4 ↑ data) ≡ (std.bytes.Unhex "0100c802").bytes
```

Typed ExtensionObjects use `type: 22` and a value with `typeId`, `encoding` and `body`. The encoding selects absent (`0`), binary (`1`) or XML text (`2`). The caller owns the schema and semantic validation of that body.

### Subscribe to changes and acknowledge delivery

Use the [subscription services](https://reference.opcfoundation.org/specs/OPC-10000-4/5.14) and [monitored item services](https://reference.opcfoundation.org/specs/OPC-10000-4/5.13) through the same `Call` operation. The client runs one service at a time. A `publish` can block while the server waits for a value change or a keep-alive. Choose the server's `timeoutHint` in milliseconds with that delay in mind. The default is 10000. It cannot extend the connection grant.

| Operation | Request fields and result |
| --- | --- |
| `createSubscription` | Supply an `interval` in `f64` milliseconds. Zero or negative requests the fastest rate. Optional `keepAlive` defaults to 10, `lifetime` to three times that count, `maximum` notifications to 0 (unlimited), `enabled` to true and `priority` to 0. Keep the assigned `subscription` and the **revised** interval, lifetime and keep-alive counts. |
| `modifySubscription` | Supply `subscription` and timing options. Change publishing separately. |
| `setPublishingMode` | Supply `enabled` and a vector of `subscriptions`. Each returned status corresponds to one ID. |
| `createMonitoredItems` | Supply `subscription` and `items` with a target `node` and nonzero client `handle`. Each successful result provides a server `monitoredItem` ID, revised `sampling` interval, `queue` size and filter result. |
| `modifyMonitoredItems` | Supply `subscription`, then `monitoredItem` and `handle` per item, with the new sampling, queue and filter parameters. |
| `setMonitoringMode` | Supply `subscription`, a vector of server IDs in `items` and `mode`. Use 0 for disabled, 1 for sampling and 2 for reporting. |
| `setTriggering` | Supply `subscription`, the triggering item ID in `trigger` and disjoint vectors `add` and `remove`. Inspect both status lists. |
| `publish` | Optionally include `acknowledgements`, each with a `subscription` and `sequence`. Read `result.results` in acknowledgement order. The server independently selects `result.subscription` for the new `result.message`. |
| `republish` | Supply `subscription` and a missing `sequence`. A response for another sequence returns `mismatch`. |
| `transferSubscriptions` | Supply `subscriptions` and optionally `initial: true`. Check each `status` and the list of `available` sequence numbers. Permission to transfer is determined by the server. |
| `deleteMonitoredItems` | Supply `subscription` and the server IDs in `items`. |
| `deleteSubscriptions` | Supply the vector of `subscriptions` to remove. A normal session close also requests deletion of remaining subscriptions. |

A batch accepts up to 1024 operations. Identifiers are positive 32-bit integers. The lifetime must cover at least three keep-alive periods. For a monitored data value, `attribute` defaults to 13, `sampling` to `¯1f64` (the subscription rate), `queue` to 1, `discardOldest` to true and `mode` to 2. Use `timestamps` on the batch to request source (0), server (1), both (2, default) or neither (3). A [data change filter](https://reference.opcfoundation.org/specs/OPC-10000-4/7.22.2) selects status (0), status and value (1), or status, value and timestamp (2). The `deadband` values 0, 1 and 2 select none, absolute or percent. Supply a nonnegative binary64 `value`, at most 100 for a percentage.

```hapanta
"Request a monitored value with a deadband and correlate its client handle" ⊨
    token ← ⟨kind: "numeric", namespace: 1, value: 27⟩
    node ← ⟨kind: "numeric", namespace: 1, value: 10⟩
    filter ← ⟨trigger: 1, deadband: 1, value: 2.5f64⟩
    item ← ⟨node: node, handle: 12, sampling: 40f64, filter: filter, queue: 4⟩
    request ← ⟨operation: "createMonitoredItems", subscription: 41, items: [item]⟩
    header ← ⟨token: token, id: 7, timestamp: 0⟩
    ⟨bytes: data⟩ ↞ std.hardware.opcua.Request request ∪ header
    (4 ↑ data) ≡ (std.bytes.Unhex "0100ef02").bytes
    head ← (std.bytes.Unhex "01003d03000000000000000007000000000000000000000000000000").bytes
    report ← (std.bytes.Unhex "2900000001000000070000000107000000090000000000000001000000").bytes
    body ← (std.bytes.Unhex "01002b030112000000010000000c00000001072c000000000000000000000000000000").bytes
    poll ← header ∪ ⟨operation: "publish"⟩
    ⟨reply: reply⟩ ↞ poll std.hardware.opcua.Reply head , report , body
    notice ← ⊃ reply.result.message.notifications[0]
    change ← ⊃ notice.items[0]
    (change.handle = item.handle) ∧ change.data.value.value = 44
```

For event selection use `attribute: 12`, `sampling: 0f64` and `filter: ⟨fields: fields⟩`. Each field supplies a `path` of qualified names such as `[⟨namespace: 0, name: "Time"⟩]`. It defaults to BaseEventType and the Value attribute. Up to 256 fields are supported with an empty where clause. Filter results remain typed ExtensionObjects.

Inspect `message.keepAlive` before processing a delivery. A keep-alive carries the next sequence number and needs no acknowledgement. Data changes contain `handle` and `data`, including the value, status and timestamps. Event items carry `handle` and boxed `fields`. Status notifications carry `status`. Unknown extension payloads retain the type ID and body. For a retrievable delivery, record it durably before acknowledging it in a later `publish`. Deduplicate replays. If `available` is empty the server has no retained messages to acknowledge. Issue another publish promptly when `more` is true.

The client requests no diagnostics. It rejects nonempty diagnostic arrays. A failed session release returns `closeFailed` with the callback reply and cleanup reason.

Use the [loopback example](../../../../library/tests/fixtures/network/industrial.hap) for the full sequence. <!-- checkout -->

### Handle transport limits

A UA-TCP `MSG` frame carries `chunk: "C"` for a continuation, `"F"` for the final part or `"A"` for an abort. The client enforces the negotiated send and receive buffers, a 1 MiB service body limit, at most 256 chunks per message and any stricter server limits on requests. A rejected local size check consumes no sequence number. The channel checks the request, sequence, channel and token on each response chunk before joining its payload. A valid [message abort](https://reference.opcfoundation.org/specs/OPC-10000-6/6.7.3) yields `aborted` with `status` and `reason`. A later call can still use the channel. A mismatched sequence terminates the exchange.

[Industrial client fixture](../../../../library/tests/fixtures/network/industrial.hap) · [Simulated devices](../../../../compiler/tests/app/network_industrial_test.go) <!-- checkout -->
