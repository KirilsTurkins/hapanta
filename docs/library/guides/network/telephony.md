# Establish SIP dialogs and protect media packets

[Library](../../README.md) · [Guides](../README.md) · [std.realtime](../../modules.md#realtime) · [Network packages](../../packages.md#network)

`std.realtime.sip` owns general [SIP](https://www.rfc-editor.org/rfc/rfc3261.html) messages, routing and client and server transactions. `std.realtime.sipws` handles [WebSocket transport](realtime.md#sip-over-websocket). `std.media.srtp` protects and verifies packets produced by the [RTP and RTCP codecs](../media/streaming.md). The two SIP modules have stage D contracts. See the [media index](../../modules.md#media) for SRTP status.

## Choose a transport and parse a request

`ParseUri` separates user information, host, port, URI parameters and headers. An IPv6 literal uses brackets on the wire. Escaped user input stays escaped. Keep credentials and address policy outside the URI. `Write` validates the mandatory request fields and writes a body length in bytes. Use unique, unpredictable branch IDs and tags for live calls.

```hapanta
"Keep pipelined SIP messages separate" ⊨
    target ← "sips:a@[2001:db8::1]:5061;transport=tcp"
    ⟨uri: uri⟩ ↞ std.realtime.sip.ParseUri target
    uri.host ≡ "2001:db8::1"
    via ← "SIP/2.0/TLS pc.example.net;branch=z9hG4bK-1"
    who ← ⟨from: "<sip:b@example.org>;tag=a", to: "<sips:a@example.net>"⟩
    spec ← who ∪ ⟨method: "OPTIONS", uri: target, via: via, callId: "q@pc", cseq: 7⟩
    ⟨bytes: data⟩ ↞ std.realtime.sip.Write spec
    ⟨message: msg⟩ ↞ std.realtime.sip.Read data , data
    msg.rest ≡ data
    msg.method ≡ "OPTIONS"
    ⟨invalid: ⟨⟩⟩ ≡ std.realtime.sip.Parse data , data
```

`Parse` accepts a complete datagram. `Read` consumes one framed message with a required Content-Length and preserves the remaining bytes. It can return `need`. Both handle compact field names, folded fields and binary bodies. A duplicate length or a body extending past the specified datagram boundary is invalid.

| Operation | Example grant | Behavior |
| --- | --- | --- |
| `⎕ env.network std.realtime.sip.OverUdp spec` | `network=udp:192.0.2.7:5060` | One request and one correlated response, possibly provisional |
| `⎕ env.network std.realtime.sip.OverTcp spec` | `network=connect:server.example:5060` | Read through up to 32 provisional responses to the final one |
| `⎕ env.secure std.realtime.sip.OverTls spec` | `secure=connect:server.example:5061` | The same exchange over a verified TLS connection |

The request's Via transport must agree with the operation. Only `OverTls` accepts SIPS among these three. Choose the next hop separately. A SIP URI or Record-Route value grants no connection. These one-shot calls do not act as a registrar, proxy or long-running user agent.

The writer limits the entire message to 16 MiB. On a stream, retain `rest` for the next read. On a datagram, trailing bytes make the message invalid.

## Register a contact and answer a challenge

`std.realtime.sip.Registration` creates a request descriptor accepted by `Write`, `OverUdp`, `OverTcp` and `OverTls`. The registrar URI names a server without a user. The address of record identifies the user and the contact says where to reach that user. In this example the registrar grants 300 seconds, even though the client asked for an hour.

```hapanta
"Schedule a refresh using the lifetime granted by the registrar" ⊨
    identity ← ⟨registrar: "sips:example.org", address: "sips:alice@example.org", tag: "client"⟩
    via ← "SIP/2.0/TLS pc.example.org;branch=z9hG4bK-1"
    options ← ⟨callId: "123@pc.example.org", cseq: 20, via: via, contact: "sips:alice@pc.example.org", expires: 3600⟩
    ⟨request: add⟩ ↞ std.realtime.sip.Registration identity ∪ options
    ⟨bytes: data⟩ ↞ std.realtime.sip.Write add
    ⟨message: inbound⟩ ↞ std.realtime.sip.Parse data
    contact ← "<sips:alice@pc.example.org>;expires=300"
    ⟨bytes: bytes⟩ ↞ inbound std.realtime.sip.Respond ⟨status: 200, reason: "OK", tag: "r", contact: contact⟩
    ⟨message: reply⟩ ↞ std.realtime.sip.Parse bytes
    ⟨bindings: rows⟩ ↞ add std.realtime.sip.Bindings reply
    (rows[0].uri ≡ options.contact) ∧ rows[0].expires = 300
```

Omit both `contact` and `expires` to query bindings. Set `expires: 0` to remove one contact. Use `contact: "*"` with zero seconds only when explicitly removing every binding. For a SIPS identity use a SIPS registrar, a SIPS contact and TLS. Preserve the Call-ID across refreshes and advance CSeq by one on each new request.

`descriptor std.realtime.sip.Bindings response` verifies the transaction. A successful response lists up to 256 contacts. Each contact's `expires` parameter takes precedence over the shared Expires field. Look up your own binding before scheduling a refresh. A 423 with a valid Min-Expires produces `minimum`. Other failures preserve the numeric `status`.

For a matched 401 call `descriptor std.realtime.sip.Authorize login`. Pass the original outbound descriptor on the left and include the parsed `response`, expected `realm`, `username`, `password`, `cnonce`, `nc` and a fresh `via` in `login`. A 407 requires an explicit `proxy: true` and credentials for the proxy. Use a fresh unpredictable client nonce, count uses of the server nonce in eight lowercase hex digits starting at `"00000001"`, and generate a new Via branch beginning with `z9hG4bK`. Send the returned `request` on the same trusted route. The helper increments CSeq and preserves the original body.

This [SIP Digest](https://www.rfc-editor.org/rfc/rfc8760.html) profile chooses the first supported SHA-256 or SHA-256-sess challenge for the pinned realm with `qop: "auth"` or an explicitly requested `"auth-int"`. Basic, MD5, SHA-512-256, missing qop and automatic retries of requests already carrying credentials are excluded. Use a verified TLS connection.

The [telephony fixture](../../../../library/tests/fixtures/network/telephony.hap) uses fixed data only for its local peer. <!-- checkout -->

For a challenged INVITE, let the transaction send the acknowledgement before submitting a fresh request. Both acknowledgement paths copy the INVITE's authorization fields and original CSeq. Treat the dialog as sensitive. CANCEL and unrelated in-dialog requests do not copy those proofs.

## Drive a client transaction

For a multi-packet transaction, retain the transport and pass events to `Start` and `Advance`. `now` is monotonic milliseconds. The default T1 is 500 ms. A step contains updated `state`, bytes to `send` (possibly empty) and a `deliver` flag. Pass only parsed responses. `Match` checks transaction identity, including Via branch and CSeq.

```hapanta
"Acknowledge a refused INVITE without delivering a duplicate" ⊨
    via ← "SIP/2.0/UDP pc.example.net;branch=z9hG4bK-demo"
    pair ← ⟨from: "<sip:a@example.net>;tag=local", to: "<sip:b@example.org>"⟩
    spec ← pair ∪ ⟨method: "INVITE", uri: "sip:b@example.org", via: via, callId: "invite@pc", cseq: 42⟩
    ⟨message: request⟩ ↞ std.realtime.sip.Parse (std.realtime.sip.Write spec).bytes
    ⟨step: pending⟩ ↞ request std.realtime.sip.Start ⟨now: 10⟩
    ⟨bytes: busy⟩ ↞ request std.realtime.sip.Respond ⟨status: 486, reason: "Busy Here", tag: "remote"⟩
    ⟨message: final⟩ ↞ std.realtime.sip.Parse busy
    ⟨step: first⟩ ↞ pending.state std.realtime.sip.Advance ⟨now: 20, response: final⟩
    first.deliver
    (std.realtime.sip.Parse first.send).message.method ≡ "ACK"
    ⟨step: again⟩ ↞ first.state std.realtime.sip.Advance ⟨now: 21, response: final⟩
    ¬ again.deliver
    again.send ≡ first.send
```

Cancel an outstanding INVITE after a provisional response with `Cancel`. A final failure uses an ACK on the original branch. A successful INVITE follows the [corrected INVITE transaction](https://www.rfc-editor.org/rfc/rfc6026.html). For each confirmed dialog use `request std.realtime.sip.Dialog response` with the peer's tag and Contact. `dialog std.realtime.sip.Acknowledge ⟨via: freshVia⟩` uses a fresh branch and the INVITE sequence number. `dialog std.realtime.sip.InDialog ⟨method: "BYE", via: nextVia⟩` returns `sent.bytes` and an updated `sent.dialog`. The route set accounts for strict and loose routing. The application owns forking, authorization, registration refresh, DNS routing, SDP negotiation and timeouts beyond the transaction.

## Accept an incoming request

A server uses the same `Start` and `Advance` operations. Pass the parsed request and `⟨role: "server", now: milliseconds, peer: datagram⟩` to `Start`. The optional `peer` provides the source IP address and port for the top Via's [symmetric response parameters](https://www.rfc-editor.org/rfc/rfc3581.html). The state keeps only these values. Reply through the received datagram's scoped operation. Never grant a destination based on a header supplied by a caller.

| Input to `Advance` | Result |
| --- | --- |
| `⟨now: t, reply: ⟨status: 486, reason: "Busy Here", tag: localTag⟩⟩` | Serialize a response, retaining the chosen local tag across responses |
| `⟨now: t, request: msg⟩` | Match a repeated request or ACK. A duplicate request never starts the application operation again |
| `⟨now: t⟩` | Process the retry or expiry timer. Schedule the next tick at the earliest nonzero `state.retry` or `state.expires` |

`Start` delivers an INVITE and emits 100 Trying immediately. For [other transactions](https://www.rfc-editor.org/rfc/rfc4320.html), tick at the scheduled Trying time if work is still outstanding. With the default timers this is 3,500 ms. Supply only final responses for these requests. A 408 reply to a non-INVITE is rejected.

For INVITE success the server repeats its reply until a dialog ACK arrives or 64 × T1 elapses, even over a reliable transport. Supply a Contact and any required session description. Route a success ACK by dialog identifiers and CSeq because its Via branch changes. Deliver the ACK to the dialog user when `deliver` is true. A timeout without this ACK requires dialog cleanup by the user. For an error reply the transaction absorbs the ACK itself. A CANCEL uses a separate transaction. The application still decides whether the original INVITE is pending and whether to send 487.

See the [server and client fixture](../../../../library/tests/fixtures/network/telephony.hap) for a UDP exchange using the [scoped listener](local.md#receive-on-one-bound-socket). <!-- checkout -->

## Protect media and control separately

Negotiate master secrets through an authenticated key exchange. By default, `Derive` accepts one direction's 16- or 32-byte master key and a 12-byte master salt. It returns separate RTP and RTCP session keys and salts for the [AES-GCM profiles](https://www.rfc-editor.org/rfc/rfc7714.html) with a zero key derivation rate. Keep a distinct context for each direction, SSRC and packet kind. The following example uses deterministic test material and models the two ends of one direction.

```hapanta
"Release plaintext once and reject a replay" ⊨
    master ← ⟨key: b"0123456789abcdef", salt: b"abcdefghijkl"⟩
    ⟨keys: keys⟩ ↞ std.media.srtp.Derive master
    config ← keys.rtp ∪ ⟨kind: "rtp", ssrc: 65537⟩
    ⟨state: tx⟩ ↞ std.media.srtp.Start config ∪ ⟨direction: "send"⟩
    ⟨state: rx⟩ ↞ std.media.srtp.Start config ∪ ⟨direction: "receive"⟩
    plain ← (std.bytes.Unhex "806011220000002300010001").bytes , b"abc"
    ⟨protected: packet⟩ ↞ tx std.media.srtp.Protect plain
    ⟨plain: clear⟩ ↞ rx std.media.srtp.Unprotect packet.bytes
    clear.bytes ≡ plain
    ⟨replay: ⟨⟩⟩ ≡ clear.state std.media.srtp.Unprotect packet.bytes
```

For equipment that negotiates [AES-CM with HMAC-SHA1-80](https://www.rfc-editor.org/rfc/rfc3711.html), set `profile: "AES_CM_128_HMAC_SHA1_80"` on the master record. Supply exactly 16 key bytes and 14 salt bytes. The two returned records also contain separate 20-byte `authKey` values. Keep each complete record when calling `Start`. The library requires encryption and 80-bit tags for this profile. It does not choose a fallback based on packet contents.

```hapanta
"Compare the media session key against RFC 3711 appendix B.3" ⊨
    key ← (std.bytes.Unhex "e1f97a0d3e018be0d64fa32c06de4139").bytes
    salt ← (std.bytes.Unhex "0ec675ad498afeebb6960b3aabe6").bytes
    ⟨keys: keys⟩ ↞ std.media.srtp.Derive ⟨profile: "AES_CM_128_HMAC_SHA1_80", key: key, salt: salt⟩
    keys.rtp.key ≡ (std.bytes.Unhex "c61e7a93744f39ee10734afe3ff7a087").bytes
    keys.rtp.authKey ≢ keys.rtcp.authKey
```

Keep the returned state after **every** successful operation. Resending a packet means sending the original sealed bytes. Never reuse a packet index to seal a new payload under the same key. If the sending state is lost, negotiate new keys. For RTP, `roc` tracks sequence rollover. For RTCP use `kind: "rtcp"`, `keys.rtcp` and a 31-bit `index`. Both start at zero by default. Advance to fresh key material on `rekeyRequired`.

The receiver checks a 128-packet replay window, authenticates the packet and validates padding before returning plaintext. Drop `unauthenticated`, `mismatch` and `replay` without changing receiver state. For GCM, `encrypt: false` explicitly selects authentication only. The profile does not negotiate keys or encrypt individual RTP header extensions.

[Signaling and media fixture](../../../../library/tests/fixtures/network/telephony.hap) · [UDP, TCP and TLS peer](../../../../compiler/tests/app/network_telephony_test.go) · [SRTP wire vectors](../../../../library/tests/cases/media/srtp.hap) <!-- checkout -->
