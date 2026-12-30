# CoAP and sensor measurements

[Library](../../README.md) · [Guides](../README.md) · [std.coap](../../modules.md#coap) · [Network packages](../../packages.md#network)

Start with `std.formats.senml` for sensor data. Only `std.coap.client` needs transport grants. The remaining operations are pure. They consume values, including caller-supplied clocks, and return a record whose field names indicate the outcome. The examples below use known valid inputs. Check the result field before projecting it on untrusted input.

[CoAP sources](../../../../library/packages/network/coap) · [SenML](../../../../library/packages/formats/senml) · [Concise problem details](../../../../library/packages/network/coap/problem)

## From measurements to arrays

[SenML](https://www.rfc-editor.org/rfc/rfc8428.html) uses a vector of boxed records. The record keys are the short JSON labels, including `vd` for raw bytes. `Json`, `Cbor` and `Xml` return bytes. `ParseJson`, `ParseCbor` and `ParseXml` return records. The readers ignore unrecognized optional fields and reject unknown names ending in an underscore. CBOR readers also handle tag 4 decimal fractions with integer exponents and mantissas. They support complete packs up to 100000 records. Streaming SenSML and EXI are outside these codecs.

```hapanta
"Read temperatures in timestamp order" ⊨
    pack ← [⊂ ⟨bn: "dev:", n: "t", bu: "Cel", bt: 1700000000, v: 22, t: 1⟩ ⋄ ⊂ ⟨n: "t", v: 21, t: 0⟩]
    raw ← (std.formats.senml.Cbor pack).bytes
    rows ← (std.formats.senml.ParseCbor raw).records
    a ← (std.formats.senml.Columns ⟨records: rows⟩).columns
    "dev:t"‿"dev:t" ≡ a.names
    (f64 std.math.number.Convert 43).converted = +/ a.values
    2 = ≢ (std.formats.senml.Pack a).records
```

`Resolve` combines inherited base fields with individual readings. Supply `now` in Unix seconds when the pack includes relative timestamps. An unresolved time yields `relative`. `Columns` requires a numeric value in each record. It returns aligned text vectors `names` and `units` and binary64 vectors `times` and `values`. Keep the resolved records if you also need sums, update times or nonnumeric readings. `Pack` checks the four column lengths and produces explicit records.

[Feature checking](https://www.rfc-editor.org/rfc/rfc9100.html) compares bit sets. For example, `42 std.formats.senml.Features 26` reports unsupported feature 4. The codecs accept the base version 10 and version 26 with secondary unit names. Unit strings are preserved without conversion. Pass a narrower `supported` bitmap to `Resolve` or `Columns` to enforce application policy.

## CoAP messages

[Datagrams](https://www.rfc-editor.org/rfc/rfc7252.html) carry a type (`con`, `non`, `ack` or `rst`), a numeric code and a 16-bit message ID. Use the actual code octet, for example 69 for 2.05 Content. Token, options and payload default to empty. Options are boxed records in nondecreasing option-number order. `Uint` and `Number` convert unsigned option values to and from zero to four octets.

```hapanta
"Send a reading as a piggybacked reply" ⊨
    path ← ⟨number: 11, value: b"temp"⟩
    q ← ⟨type: "con", id: 1, code: 1, token: b"a", options: [⊂ path]⟩
    body ← (std.formats.senml.Json [⊂ ⟨n: "t", v: 21⟩]).bytes
    format ← ⟨number: 12, value: (std.coap.Uint 110).bytes⟩
    r ← (q std.coap.Respond ⟨code: 69, options: [⊂ format], payload: body⟩).message
    m ← (std.coap.Decode (std.coap.Encode r).bytes).message
    "ack" ≡ m.type
    21 = (⊃ (std.formats.senml.ParseJson m.payload).records[0]).v
```

`Option` reports known names, length bounds, repeatability and processing bits. Unknown numbers remain available to the caller. Check critical options against your handler's actual capabilities. `ContentFormat` returns a selected media type or an empty name plus the [allocation policy](https://www.rfc-editor.org/rfc/rfc9876.html) for any 16-bit ID. IDs 64998 and 64999 are for documentation. IDs from 65000 are experimental. The allocation ranges apply to Content-Format identifiers.

* `Start` takes `message`, monotonic `now` in milliseconds and an initial `timeout` in 2000 to 3000 ms. Supply a randomized timeout in production. Drive `state std.coap.Advance event` with `now` and an optional received `message` from the same peer. Handle `resend`, `wait`, `ignore`, `reset`, `timeout` and `complete`. Send the returned `ack` for a separate confirmable response. The application owns deduplication, congestion control and scheduling.
* [Observe](https://www.rfc-editor.org/rfc/rfc7641.html) uses `Register`, `state Notify event` and `state Cancel newId` in `std.coap.observe`. Notifications use seconds for `now` and `expires`. Serial numbers wrap at 24 bits.
* [Block1 and Block2](https://www.rfc-editor.org/rfc/rfc7959.html) share `std.coap.block`. Use `spec Split bytes` with `num` and `szx`, then `state Append part` starting with `⟨data: b""⟩`. Match representation identity with `part.tag`. The default assembly limit is 16 MiB. For negotiated BERT set `reliable` to true and use SZX 7. The sender's `capacity` controls batching in 1024-byte units.
* [Group requests](https://www.rfc-editor.org/rfc/rfc10020.html) use `std.coap.group.Start` with a NON message, `now` and optional `maxDelay` in seconds. Only reuse the token **after** `reuseAfter` and after all observations end. `Collect` takes `message`, `endpoint` and `now`. Each responder has its own Observe sequence. `Reply` applies suppression and checks the caller's randomized delay against Leisure. The application owns multicast membership, endpoint authorization, and socket delivery.
* [Echo and Request-Tag](https://www.rfc-editor.org/rfc/rfc9175.html) live in `std.coap.freshness`. `Challenge` and `Retry` construct messages. `Check` compares a stored challenge against the endpoint, lifetime and echo bytes. Generate unpredictable challenges and consume them according to your freshness policy. `Tag` adds a repeatable request-body identifier.

## Connections and tokens

`std.coap.client.OverUdp` performs one round trip. `OverTcp` and `OverTls` exchange capabilities then run a single request on a scoped connection. They handle Ping and enforce a 1 MiB local receive limit.

See the [executable fixture](../../../../library/tests/fixtures/network/coap.hap) and [loopback test](../../../../compiler/tests/app/coap_test.go) for grants. <!-- checkout -->

[Stream framing](https://www.rfc-editor.org/rfc/rfc8323.html) uses `std.coap.reliable.Frame` and `Read`. A partial frame reports the number of additional bytes needed for the next step. A complete frame retains the unread tail. Frame bodies are limited to 16 MiB. `Start` constructs the local CSM and `Receive` consumes signaling and peer capabilities. `WebSocket` and `UnwebSocket` operate on a single complete binary message under subprotocol `coap`. The caller owns the WebSocket handshake and reassembly.

Use `std.web.websocket` after negotiating the `coap` subprotocol. Deliver only complete binary messages to the CoAP reader. The fixed client mask here is a test vector. Supply a fresh unpredictable mask for each outgoing client frame.

```hapanta
"Pass a CoAP CSM through the WebSocket framing layer" ⊨
    csm ← (std.coap.reliable.Start ⟨maximum: 4096⟩).state.csm
    data ← (std.coap.reliable.WebSocket csm).bytes
    mask ← (std.bytes.Unhex "37fa213d").bytes
    wire ← (std.web.websocket.Frame ⟨opcode: 2, fin: true, payload: data, mask: mask, compressed: false⟩).bytes
    frame ← (true std.web.websocket.Read wire).frame
    state ← std.web.websocket.Start ⟨limit: 4096, compression: false⟩
    result ← state std.web.websocket.Receive frame
    "message" ≡ result.event
    2 = result.opcode
    csm ≡ (std.coap.reliable.UnwebSocket result.bytes).message
```

[Extended tokens](https://www.rfc-editor.org/rfc/rfc8974.html) can contain up to 65804 bytes. Discover support statefully before exceeding eight bytes. `std.coap.token.Seal` uses a local transparent format with a key of at least 32 bytes, canonical peer `endpoint` bytes, a fresh eight-byte `nonce`, unsigned 32-bit `expires` and opaque `data`. `spec Open token` takes the same key and endpoint and a `now` in the expiration clock's units. The truncated HMAC authenticates the binding. **Contents remain visible.** Keep secrets out of tokens and provide replay protection for non-idempotent work.

## Pairwise object security

[OSCORE](https://www.rfc-editor.org/rfc/rfc8613.html) uses HKDF-SHA-256 and AES-CCM-16-64-128. `std.coap.oscore.Context` takes a random `secret` of at least 16 bytes, distinct byte strings `sender` and `recipient`, and optional `salt`, ID `context` and initial sender `sequence`. `ctx Protect ⟨message: m⟩` and `ctx Unprotect message` return `protected` or `unprotected` with a new context and message. A responder can set `fresh` to choose a new Partial IV.

The [RFC vectors](../../../../library/tests/cases/network/oscore.hap) exercise both directions. <!-- checkout -->

Persist sequence reservations before sending, retain authenticated replay state across restarts, and serialize updates to the context. Never reuse an earlier sender state. Retransmit the exact protected bytes. A context carries one outstanding binding in each direction and a 32-position replay window. This profile covers direct pairwise requests with a single response. Observe, Proxy-Uri decomposition, outer block processing, group keys and key establishment are outside the profile. No independent security audit has been performed.

## Discovery and errors

[CoRE Link Format](https://www.rfc-editor.org/rfc/rfc6690.html) uses `std.coap.link.Parse` and `Write`. Each boxed link contains `href` and ordered attributes with `name`, `value` and `hasValue`. Use `links Filter ⟨name: "rt", value: "temp*"⟩` for prefix matching. Quoted delimiters and flags survive serialization.

[Resource Directory](https://www.rfc-editor.org/rfc/rfc9176.html) operations `Register`, `Update`, `Remove` and `Lookup` return CoAP messages. Supply the discovered `path` as decoded segments. Initial registration defaults to `rd`. Updates and deletions require the returned Location-Path. `entries Apply event` accepts register, update and remove events with caller-authorized `owner`, `handle` and `now` in seconds. The default lifetime is 90000 seconds. `Find` filters live registrations and pages them. The application supplies the base URI when it needs absolute resolution and owns storage and access decisions.

See [directory cases](../../../../library/tests/cases/network/core.hap). <!-- checkout -->

[Concise problem details](https://www.rfc-editor.org/rfc/rfc9290.html) use `std.cbor.problem.Encode` and `Decode` with Content-Format 257. Known attributes are `title`, `detail`, `instance`, `code`, `baseUri`, `language` and `rtl`. Tagged strings, null direction and extension entries survive as boxed `key` and `value` byte strings containing encoded CBOR items. The decoder compares the decoded keys, so alternate CBOR widths cannot hide a duplicate. Language tags use the same syntax checks as `std.text.locale.Parse`. Extension URIs identify entries and are never fetched.
