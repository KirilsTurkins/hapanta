# Real-time communication and WebRTC

[Library](../../README.md) · [Guides](../README.md) · [std.realtime](../../modules.md#realtime) · [Network packages](../../packages.md#network)

The stage D modules in `std.realtime` cover signaling, connectivity and data channel messages in the [WebRTC architecture](https://www.rfc-editor.org/rfc/rfc8825.html). A complete browser peer also needs a signaling service, certificate-authenticated DTLS, SRTP, an SCTP association with stream reset and partial reliability, media devices and codecs. The external-PSK DTLS profile does not authenticate WebRTC certificate fingerprints.

[Traversal](../../../../library/packages/network/realtime/traversal) · [Data channels](../../../../library/packages/network/realtime/channels) · [Signaling](../../../../library/packages/network/realtime/signaling) · [SIP](../../../../library/packages/network/realtime/sip) · [Media](../media/streaming.md) · [Network](protocols.md)

The [wire tests](../../../../library/tests/fixtures/network/realtime.hap) and [UDP example](../../../../library/tests/fixtures/network/realtime-udp.hap) use an [independent test peer](../../../../compiler/tests/app/realtime_test.go). <!-- checkout -->

Use tagged success results and keep the returned state for the next operation. The examples below use synthetic credentials and IDs.

## STUN and UDP

Use `⎕ env.entropy std.realtime.stun.Transaction ⟨⟩` for fresh transaction bytes. Binding takes an id of 12 bytes. The general encoder also takes a numeric method and a class of request, indication, success or error. Pass attributes as a vector of boxed values constructed by Attribute. Use Values to obtain matching boxed byte vectors in wire order.

```hapanta
"Encode a STUN binding and recover its XOR address" ⊨
    id ← (std.bytes.Unhex "0102030405060708090a0b0c").bytes
    peer ← ⟨host: "192.0.2.1", port: 40000⟩
    addr ← (id std.realtime.stun.XorAddress peer).bytes
    spec ← ⟨id: id, fingerprint: true⟩
    fields ← [32 std.realtime.stun.Attribute addr]
    ack ← std.realtime.stun.Encode spec ∪ ⟨method: 1, class: "success", attributes: fields⟩
    peer ≡ (spec std.realtime.stun.Mapped ack.bytes).peer
```

For [RFC 8489](https://www.rfc-editor.org/rfc/rfc8489.html), supply the shared key separately to the encoder and decoder. Set hash to SHA1 or SHA256. The strict profile accepts one full-length integrity attribute and an optional final fingerprint. A supplied fingerprint is always checked. Set fingerprint to true to require one. A CRC detects accidental damage and does not authenticate a sender. LongTerm takes username, realm, password and algorithm. Prepare and normalize the strings before use. Choose SHA256 when negotiated. MD5 supports legacy STUN password derivation only.

Use a fixed UDP grant with `⎕ env.network std.net.udp.WithPeer Run`. Inside the callback, use `⎕ peer std.realtime.stun.Transact ⟨bytes⟩` for requests or `⎕ peer std.net.udp.Exchange bytes` for a single send and receive. The callback also has send and receive operations for indications. The socket and source port remain live only in that scope. Transact matches the reply header and transaction, discards unrelated datagrams and retransmits the identical request with exponential backoff. Defaults are 500 ms and seven attempts. Each attempt stops with `limit` after 16 unrelated datagrams. Only a timeout triggers retransmission. The network grant deadline and byte budgets bound the whole operation. Authenticate the returned bytes with the appropriate protocol verifier. Multiplexed users should dispatch unsolicited messages themselves.

## TURN

[TURN](https://www.rfc-editor.org/rfc/rfc8656.html) uses the same UDP peer for the lifetime of an allocation. Request accepts id and method plus the fields below.

| Method | Fields |
| --- | --- |
| 3 Allocate | Optional auth after the server challenge |
| 4 Refresh | lifetime in seconds, zero to release |
| 6 Send indication | peer and data |
| 8 CreatePermission | peer |
| 9 ChannelBind | peer and channel from 16384 through 20479 |

Verify the reply with `request std.realtime.turn.Response bytes`. A 401 or 438 challenge supplies realm and nonce. Check the realm and password algorithms against trusted server configuration, then add username, password, algorithm and hash to the challenge to construct auth. Retry using a new transaction ID. Relay authentication does not encrypt media.

Start with `(std.realtime.turn.Start now).state` using monotonic seconds. Apply successful responses with `state std.realtime.turn.Apply ⟨now, request, bytes⟩`. Schedule refreshes before the returned expiry. A permission lasts 300 seconds, a channel binding lasts 600, and rebinding renews both. After a binding expires, reserve the number and endpoint for each other for another 300 seconds. During that interval the binding cannot carry data. Use canonical numeric addresses. Send takes now, peer, data and a fresh id for fallback to a Send indication. Receive takes now and bytes. Both require a live permission. Channel, Unchannel and Indication also expose the underlying wire formats.

## ICE checks and SDP

`⎕ env.entropy std.realtime.ice.Credentials ⟨⟩` generates ufrag, pwd and tie. Use Priority with kind, component and localPreference. PairPriority takes the controlling candidate priority on the left. Supply one checklist per transport with boxed local and remote candidate vectors, a controlling flag, nowMs and optional components. The default component is 1. Limit each side to 256 candidates, including late arrivals. Start retains up to 100 compatible pairs from a cross product of up to 4096 entries.

```hapanta
"Wait for late peer-reflexive candidates" ⊨
    c ← (std.realtime.icesdp.Candidate "1 1 UDP 2130706431 192.0.2.1 5000 typ host").candidate
    start ← std.realtime.ice.Start ⟨local: [⊂ c], remote: 0 ↑ [⊂ c], nowMs: 0, controlling: true⟩
    "running" ≡ (start.state std.realtime.ice.Next 39499).step.state.status
    "failed" ≡ (start.state std.realtime.ice.Next 39500).step.state.status
```

Next takes monotonic milliseconds and returns a step with state and a pair index, or ¯1 when idle. Observe the 50 ms default pacing interval. The [RFC 8863 PAC timer](https://www.rfc-editor.org/rfc/rfc8863.html) starts with ICE processing, even on an empty checklist. Default pacMs is 39500. Select a value matching your check transaction timeout. Expiry permits failure when a required component has no remaining pair. Successful nomination can finish earlier.

Use Check with local and remote credentials, controlling, id, the peer-reflexive priority and the step's nominate flag. Send on the chosen pair's connected socket. Use Validate on responses, and Accept with the actual observed source peer on inbound checks. Return the resulting reply to that peer. The application supplies the socket endpoints and clock.

Drive Update with kind, nowMs and index. Use success after validation, failure after final timeout or conflict after a verified role conflict. The controlling side uses nominate on an already successful pair, followed by another check. For a triggered check, supply kind trigger, local index, remote candidate and the authenticated nomination flag nominated. Include newly discovered peer-reflexive candidates this way. See [RFC 8445](https://www.rfc-editor.org/rfc/rfc8445.html).

[ICE SDP](https://www.rfc-editor.org/rfc/rfc8839.html) Candidate and Format use attribute values without the prefix. Read accepts a parsed SDP session and section. Write replaces the section's ICE attributes and preserves other fields. Restart compares credential generations. This profile handles numeric UDP addresses, related addresses, extension pairs, remote candidates and trickle completion. DNS and mDNS resolution, interface enumeration and candidate gathering policy belong to the caller.

## JSEP

Use [RFC 9429](https://www.rfc-editor.org/rfc/rfc9429.html) signaling with a separate state per peer. Offer accepts sessionId, version, ice credentials, a 32-byte SHA-256 certificate fingerprint and up to 32 boxed tracks with distinct MIDs. RTP tracks supply mid, kind, payloadType, codec and optional direction. Application tracks supply mid, kind application and optional sctpPort, maxMessageSize and boxed channels. Answer takes the offer description on the left and selected local parameters on the right. Match media positions and MIDs, select compatible codecs and directions, and set port to zero to reject a section.

```hapanta
"Make and roll back a pending data channel offer" ⊨
    ice ← ⟨ufrag: "user", pwd: "abcdefghijklmnopqrstuv"⟩
    tracks ← [⊂ ⟨mid: "data", kind: "application"⟩]
    spec ← ⟨sessionId: 7, version: 1, ice: ice, tracks: tracks, fingerprint: [32] ▽ [1u8]⟩
    offer ← (std.realtime.jsep.Offer spec).description
    initial ← std.realtime.jsep.Start ⟨⟩
    pending ← (initial std.realtime.jsep.SetLocal offer).state
    pending.status ≡ "have-local-offer"
    initial ≡ (pending std.realtime.jsep.SetLocal ⟨type: "rollback", sdp: b""⟩).state
```

SetLocal and SetRemote accept type and sdp bytes. They maintain pending and current descriptions through offer, pranswer, answer and rollback. AddCandidate takes mid, ufrag and value for a remote generation. An empty value ends trickling for that section. Close ends signaling. The generator uses bundled UDP audio, video and data, one selected codec per RTP section, RTCP multiplexing and SHA-256 fingerprints. Verify the signaled fingerprint against the actual DTLS certificate before releasing any data. Session version allocation, codecs, transceivers, simulcast and signaling delivery are application responsibilities.

Apply trickle candidates before the end marker for their media section. Repeating an identical candidate leaves the description unchanged. Reject candidates for unknown media IDs or stale credentials.

## Data channels

For [DCEP](https://www.rfc-editor.org/rfc/rfc8832.html), Open, Ack and Parse operate on complete SCTP user messages. For [WebRTC data channels](https://www.rfc-editor.org/rfc/rfc8831.html), start each stream with role client or server, stream ID and action open, accept or negotiated. Supply a channel record for open or negotiated. The DTLS client opens even stream IDs and the server opens odd ones. Negotiated channels skip OPEN. Send DCEP control messages reliably and in order, even when application messages use partial reliability. Deliver any started packet to SCTP and feed incoming messages to Receive. Send any returned reply before delivering the open event. Use the updated channel state after every event.

```hapanta
"Preserve a zero-length binary message" ⊨
    channel ← ⟨label: "positions", ordered: false, mode: "rexmit", limit: 0⟩
    start ← std.realtime.datachannel.Start ⟨stream: 2, role: "client", action: "negotiated", channel: channel⟩
    ¬ ("packet" ⍙ start.started).exists
    packet ← (start.started.state std.realtime.datachannel.Send b"").packet
    packet.ppid = 57
    packet.bytes ≡ [0u8]
```

Modes are reliable, rexmit with a retransmission limit, or timed with a lifetime in milliseconds. Use SCTP PPID 50 for control, 51 and 53 for text and binary, and 56 and 57 for empty messages. Close requests a stream reset. The caller implements SCTP transport, congestion control, message fragmentation and stream allocation. For [RFC 8864](https://www.rfc-editor.org/rfc/rfc8864.html), Map and ParseMap handle dcmap values. Negotiate matches up to 256 channel definitions by stream ID and associates up to 1024 dcsa attributes per section. The result follows the order of the answer, and rejected IDs follow the offer. Subprotocol-specific interpretation is left to that subprotocol.

Classify in the webrtc module routes datagrams by the first byte. State summarizes supplied ice and dtls phases, fingerprintVerified, data and media flags, sctpReady and srtpReady. It reports caller-observed readiness and performs no handshake.

## SIP over WebSocket

After authorizing the HTTP origin, use Upgrade to select sip and Verify to check the selected subprotocol. Frame takes bytes and mask. Use a fresh random four-byte mask for each client frame and an empty mask for a server frame. Receive consumes a complete reassembled WebSocket message event, checks the SIP start line, top Via transport and optional Content-Length, and preserves binary bodies. Pass one SIP message per WebSocket message as specified by [RFC 7118](https://www.rfc-editor.org/rfc/rfc7118.html). Use [SIP dialogs, routing and client transaction timers](telephony.md) to process the message. The application owns registration, authentication and carrier selection.
