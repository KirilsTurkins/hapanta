# Exchange Thrift, Cap’n Proto and Connect RPC messages

[Library](../../README.md) · [Guides](../README.md) · [std.rpc](../../modules.md#rpc) · [Messaging packages](../../packages.md#messaging)

The caller supplies the service schema and chooses an endpoint. `std.formats` owns the representation of values. `std.rpc` owns method selection, envelopes, call correlation and transport. For the existing provider interfaces and gRPC see [Databases, brokers and RPC](brokers.md#provider-contracts).

## Apache Thrift

For a multiplexed call, include the service in the request name. Match the method alone in the response. For an application exception supply `error` without `fields`. Duplicate set elements, map keys and structure field IDs are rejected.

The [binary and compact protocols](https://github.com/apache/thrift/tree/master/doc/specs) encode structs as fields with signed 16-bit IDs. A field takes `id`, `type` and `value`. Use a vector of boxes to keep heterogeneous values. Each struct, including nested structs, uses the same representation.

```hapanta
"Encode a compact struct with a boolean list" ⊨
    flags ← ⟨type: "bool", items: [⊂ true ⋄ ⊂ false]⟩
    fields ← [⊂ ⟨id: 3, type: "list", value: flags⟩]
    ⟨bytes: data⟩ ↞ std.formats.thrift.EncodeCompact fields
    data ≡ (std.bytes.Unhex "3921010200").bytes
    ⟨fields: fields⟩ ≡ std.formats.thrift.DecodeCompact data
    ⟨bytes: binary⟩ ↞ std.formats.thrift.Encode fields
    ⟨fields: fields⟩ ≡ std.formats.thrift.Decode binary
```

Use `binary` for both raw data and IDL strings. Encode text as UTF-8 before packing the field. `double` takes an f64 and `uuid` takes 16 bytes. A `list` or `set` has one element type and boxed items. A `map` has `keyType`, `valueType` and boxed `⟨key, value⟩` items. Check decoded types against the IDL. Duplicate field IDs, repeated set elements and repeated map keys are invalid.

```hapanta
"Match a framed Thrift reply by method and sequence number" ⊨
    input ← [⊂ ⟨id: 1, type: "i32", value: 42⟩]
    call ← ⟨kind: "call", method: "add", sequence: 7, fields: input⟩
    output ← [⊂ ⟨id: 0, type: "i32", value: 43⟩]
    ⟨bytes: data⟩ ↞ std.rpc.thrift.Write call ∪ ⟨kind: "reply", fields: output⟩
    ⟨message: msg⟩ ↞ std.rpc.thrift.Read data , data
    msg.rest ≡ data
    ⟨result: 43⟩ ≡ call std.rpc.thrift.Reply msg
    ⟨mismatch: ⟨⟩⟩ ≡ call std.rpc.thrift.Reply {8}⌾_.sequence msg
```

`Write` defaults to strict binary v1 and a four-byte network-order frame length. Use `protocol: "compact"` for compact v1. `framed: false` is available for a complete in-memory record only. Framed `Read` returns `need` if data is missing. A multiplexed call can use `Service:method`. The response names the method. Field zero is a return value. The other outcomes are `void`, an IDL `declared` field, an application `exception`, or `mismatch`.

`⎕ env.secure std.rpc.thrift.OverTls spec` uses `secure=connect:server.example:9090`. `OverTcp` takes `network=connect:server.example:9090` for a trusted network. Both perform one framed exchange, up to 16 MiB per frame. A `oneway` call returns `sent` without waiting for a reply. This confirms only the local write.

## Cap’n Proto

A struct contains a word-aligned data section and boxed pointers. The [wire format](https://capnproto.org/encoding.html) uses eight-byte little-endian words. Supply the actual layout and default-value masks specified by the schema. Pointers can be `null`, `struct`, a primitive `list`, `pointers`, an inline `composite` list or a `capability` index.

```hapanta
"Pack a struct and recover its text pointer" ⊨
    ⟨pointer: label⟩ ↞ std.formats.capnp.Text "λ"
    input ← ⟨kind: "struct", data: b"01234567", pointers: [⊂ label]⟩
    ⟨bytes: raw⟩ ↞ std.formats.capnp.Encode input
    ⟨bytes: packed⟩ ↞ std.formats.capnp.Pack raw
    ⟨bytes: bytes⟩ ↞ std.formats.capnp.Unpack packed
    ⟨root: output⟩ ↞ std.formats.capnp.Decode bytes
    output.data ≡ input.data
    ⟨decoded: "λ"⟩ ≡ std.formats.capnp.AsText ⊃ output.pointers[0]
```

`Encode` creates one segment. `Read` returns the segment slices and untouched remainder. `Decode` accepts exactly one unpacked message, including multi-segment messages with single- and double-far pointers. A data-only root struct returns `data` directly. Traversal is bounded and distinguishes cycles from sibling references to the same target. `Pack` and `Unpack` handle word compression separately. Limit unpacked input to 16 MiB.

The [two-party RPC](https://capnproto.org/rpc.html) codec represents bootstrap, call, return, finish, release and abort. In a bootstrap response the capability index selects an entry in the sender-hosted table.

```hapanta
"Resolve an imported capability from a bootstrap answer" ⊨
    query ← ⟨kind: "bootstrap", id: 5⟩
    cap ← ⟨kind: "capability", index: 0⟩
    response ← ⟨kind: "return", id: 5, content: cap, caps: [7]⟩
    ⟨bytes: data⟩ ↞ std.rpc.capnp.Write response
    ⟨message: answer⟩ ↞ std.rpc.capnp.Read data
    ⟨bootstrap: 7⟩ ≡ query std.rpc.capnp.Reply answer
```

`⎕ env.secure std.rpc.capnp.WithTls ⟨run: Query⟩` bootstraps the service on a verified connection. `WithConnection` uses a TCP grant. Within the callback, use `⎕ client std.rpc.capnp.Call ⟨id: 1, interfaceId: 11, method: 5, content: args⟩`. The interface ID is 64-bit and the method ordinal 16-bit. Supply a distinct nonzero question ID. The session finishes responses when required and releases the bootstrap capability on normal return. Live calls are sequential, use unpacked framing and expect data results. The codec also represents a promised answer without transforms. General promise pipelining, arbitrary capability transfer, third parties and IDL generation are outside this profile.

## Connect over HTTP

A [Connect](https://connectrpc.com/docs/protocol/) descriptor identifies the fully qualified service, method, codec and cardinality. The default is unary Protobuf. Pass serialized `payload` bytes. With `codec: "json"` supply an encoded JSON message. Metadata and trailers are ordered `⟨name, value⟩` records. Names ending in `-bin` carry base64. Protocol-owned headers cannot be overridden through metadata.

```hapanta
"Round-trip a unary JSON call and its trailing metadata" ⊨
    method ← ⟨service: "example.v1.Greeter", method: "Say", codec: "json"⟩
    spec ← method ∪ ⟨payload: b"{\"q\":\"one\"}", timeoutMs: 2000, gzip: true⟩
    ⟨request: req⟩ ↞ std.rpc.connect.Request spec
    ⟨call: call⟩ ↞ method std.rpc.connect.Parse req
    call.payload ≡ spec.payload
    trailers ← [⟨name: "x-zone", value: "east"⟩]
    ⟨response: response⟩ ↞ call std.rpc.connect.Response ⟨payload: b"{}", trailers: trailers⟩
    ⟨result: result⟩ ↞ spec std.rpc.connect.Reply response
    result.trailers ≡ trailers
```

Unary calls use POST. Use `get: true` only when the method is declared `safe: true`. GET embeds the message in the URI, where logs and caches can retain it. `timeoutMs` communicates the deadline to the peer. Zero expires locally. Set the exchange grant's `ms` for a hard local bound.

```hapanta
"Finish a server stream after two data envelopes" ⊨
    method ← ⟨service: "example.v1.Feed", method: "List", mode: "server"⟩
    messages ← [⊂ b"first" ⋄ ⊂ b"second"]
    ⟨response: response⟩ ↞ method std.rpc.connect.Response ⟨messages: messages, gzip: true⟩
    ⟨result: result⟩ ↞ method std.rpc.connect.Reply response
    result.messages ≡ messages
    ⟨invalid: ⟨⟩⟩ ≡ method std.rpc.connect.Reply {¯1 ↓ response.body}⌾_.body response
```

Streaming uses a vector of boxed message bytes. `server` requires one request message. A successful `client` stream returns exactly one message. `Write` and `Read` take a left flag for per-message gzip. `End` emits the final response envelope. Use `ParseEnd` on its payload. The stream must end exactly once. `fault` preserves the error code, message, typed details, trailers and any preceding stream messages.

`⎕ env.exchange std.rpc.connect.Call spec` requires a fixed HTTPS exchange by default. For a loopback test receiver, explicitly select `requireTls: false`. The client buffers a bounded response of up to 16 MiB. It accepts unary and finite client or server streams. Use a stream for an interactive bidirectional call.

### Exchange messages before half-close

Grant `secure=connect:api.example.org:443;ms=15000;bytes=2097152` and call `⎕ env.secure std.rpc.connect.WithStream spec`. Supply `service`, `method`, `authority: "api.example.org"`, `mode: "bidi"` and a `run` callback. Omit `messages` and `payload` from the opening record. The callback borrows a [duplex HTTP/2 stream](../web/http.md#exchange-a-live-http2-stream).

| Callback operation | Effect |
| --- | --- |
| `⎕ session std.rpc.connect.Send ⟨payload: first⟩` | Frame a message and return `sent.count` and `sent.closed` |
| `⎕ session std.rpc.connect.Receive ⟨⟩` | Wait for a `message` with `headers` and `payload`, an `end` with trailing metadata, or a `fault` |
| `⎕ session std.rpc.connect.Send ⟨payload: last, end: true⟩` | Send a final message and half-close the request |
| `⎕ session std.rpc.connect.Send ⟨end: true⟩` | Half-close without adding another message |

Read through the end envelope. A successful response prefix can still be followed by a fault. A missing terminal envelope or bytes after it are invalid. The `client` mode requires one response on success. The `server` mode takes exactly one request, including a possible zero-byte Protobuf message. The stream limits each direction to 65,536 messages, 16 MiB on the wire and 16 MiB after expansion. A fresh gzip context belongs to each compressed message.

[Interactive client](../../../../library/tests/fixtures/network/rpc-stream.hap) and [independent HTTP/2 peer](../../../../compiler/tests/app/network_rpc_stream_test.go). <!-- checkout -->

[Thrift and Cap’n Proto sessions](../../../../library/tests/fixtures/network/wire-rpc.hap) · [Connect client](../../../../library/tests/fixtures/network/connect.hap) · [HTTPS peer](../../../../compiler/tests/app/network_connect_test.go) <!-- checkout -->
