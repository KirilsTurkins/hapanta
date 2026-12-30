# Audio and video streaming

[Library](../../README.md) · [Guides](../README.md) · [std.media](../../modules.md#media) · [Media packages](../../packages.md#media)

The streaming modules process byte vectors in memory. They have no socket or file permissions. An application can retrieve a playlist with its HTTP client, send control messages over TCP, and carry RTP over UDP or interleaved TCP. The application owns the network connections, playback clock and buffering. See [Internet protocols](../network/protocols.md) for transport APIs.

[Media formats](formats.md) · [Playlists](../../../../library/packages/media/streaming/hls) · [RTP](../../../../library/packages/media/streaming/rtp) · [RTSP](../../../../library/packages/media/streaming/rtsp) · [SDP](../../../../library/packages/media/streaming/sdp)

[Regression tests](../../../../library/tests/cases/media/streaming.hap) <!-- checkout -->

Parsers return a tagged result. Check the tag before reading its fields. Invalid input returns `⟨invalid: ⟨⟩⟩`. Variable-length byte sequences and media records are vectors of boxes. Use `⊃` to open an item. Header fields are ordered records with `name` and `value`.

## HLS playlists

`std.media.hls.Parse` reads an [RFC 8216](https://www.rfc-editor.org/rfc/rfc8216) UTF-8 master or media playlist. The `playlist` result includes `kind`, `version` and the ordered text vector `lines`. To produce a playlist, supply a record with `lines` to `Write`. It validates the lines and emits UTF-8 with LF endings. Edit the lines to change the output. Parsed segment and variant records are derived views. Keeping the lines preserves comments and unfamiliar tags. The parser leaves URI references unresolved. A byte range without an offset continues the previous range on the same resource.

```hapanta
"Choose a variant and resolve its URL" ⊨
    lines ← "#EXTM3U"‿"#EXT-X-STREAM-INF:BANDWIDTH=400000"‿"low/index.m3u8"
    data ← (std.media.hls.Write ⟨lines: lines⟩).bytes
    playlist ← (std.media.hls.Parse data).playlist
    variant ← (500000 std.media.hls.Select playlist).variant
    location ← "https://example.com/v/main.m3u8" std.media.hls.Resolve variant.uri
    "https://example.com/v/low/index.m3u8" ≡ location.uri
```

- Singleton tags such as `EXT-X-VERSION`, `EXT-X-START` and `EXT-X-INDEPENDENT-SEGMENTS` may occur at most once. A repeated value still counts as a duplicate.
- A master playlist has boxed `variants` and `renditions`. `Attributes` parses a comma-separated attribute list and preserves quoted values. `Select` chooses the highest advertised bandwidth within the supplied bits per second, excluding I-frame-only streams. No match returns `absent`.
- A media playlist has `target`, `sequence`, `discontinuitySequence`, `style`, `iframe`, `ended` and boxed `segments`. Segment durations are exact seconds. A zero byte length denotes a whole resource. The reader resolves implicit byte offsets within a playlist and tracks the latest key, initialization map, discontinuity number and explicit program date.
- `old std.media.hls.Reload latest` checks the sequence window and overlapping segments. The `update` gives new segments, the count skipped between windows and the end flag. Resolve references against the URL of the playlist that contains them.
- Encryption tags are metadata. Applications supply key handling and media decryption. The parser preserves date ranges and session metadata as lines. It does not evaluate every tag interaction or implement a playback or adaptation loop.

## RTSP 2.0

`std.media.rtsp.Read` consumes one [RFC 7826](https://www.rfc-editor.org/rfc/rfc7826) message or dollar-prefixed frame. Append more bytes and retry the entire buffer on `incomplete`. On success, feed the returned `rest` into the next call. The control header limit is 64 KiB and the message body limit is 16 MiB. An oversized message returns `limit`.

```hapanta
"Read an RTSP control request followed by a binary frame" ⊨
    request ← ⟨kind: "request", method: "OPTIONS", target: "*", cseq: 0⟩
    control ← (std.media.rtsp.Write request).bytes
    binary ← (1 std.media.rtsp.Interleave b"abc").bytes
    first ← (std.media.rtsp.Read control , binary).message
    "OPTIONS" ≡ first.method
    second ← (std.media.rtsp.Read first.rest).frame
    1 = second.channel
    b"abc" ≡ second.data
```

`Write` takes a request with `method` and `target`, or a response with `kind: "response"`, `status` and `reason`. Supply `cseq` and optional `fields` and `body`. The writer owns CSeq and Content-Length. Include Content-Type for a nonempty body. For an SDP response, pass the body to `std.media.sdp.Parse`.

`Transport` separates alternative transport specifications and decodes interleaved channels. `Session` extracts the identifier and timeout. `Range` accepts NPT, clock and SMPTE ranges. NPT endpoints are exact seconds, `"now"` or empty text. Clock and SMPTE endpoints retain their labels.

`Start` takes the initial CSeq. Apply `state std.media.rtsp.Transition ⟨request: req, response: res⟩` to matched parsed messages in order. The returned state tracks the next CSeq, session identifier and timeout, configured targets, chosen transports and playback phase. The client tracks SETUP, PLAY, PAUSE and TEARDOWN, including partial teardown in the ready phase. Authentication, redirects, out-of-order response correlation, connection management and server policy belong to the application.

## SDP

`std.media.sdp.Parse` reads an [RFC 8866](https://www.rfc-editor.org/rfc/rfc8866) session. The `session` has ordered session `fields` and boxed `media` sections. Each section contains `kind`, `port`, `count`, `protocol`, a text vector of `formats`, and its own ordered `fields`. `Write` serializes this structure with CRLF line breaks. It checks the resulting session. The parser checks field order and required connection scope and preserves extension attributes. Use `t=0 0` for a permanent session. A nonzero start or stop is an NTP timestamp with at least ten decimal digits.

```hapanta
"Read the RTP mapping of an audio track" ⊨
    head ← b"v=0\r\no=- 1 1 IN IP4 192.0.2.1\r\ns=Demo\r\nt=0 0\r\n"
    body ← b"m=audio 5004 RTP/AVP 111\r\nc=IN IP4 192.0.2.1\r\na=rtpmap:111 opus/48000/2\r\n"
    session ← (std.media.sdp.Parse head , body).session
    section ← ⊃ session.media[0]
    ["111 opus/48000/2"] ≡ "rtpmap" std.media.sdp.Attributes section
    format ← ⊃ (std.media.sdp.Formats section).formats[0]
    111 = format.payloadType
    48000 = format.clock
```

`Attributes` returns the values in one scope. `Formats` matches payload numbers with rtpmap and fmtp, checks the clock rates of the three supported codecs and returns the raw format parameters. Missing mappings have empty codec names and zero clocks. Applications decide which formats and parameters to negotiate.

## RTP

`std.media.rtp.Encode` and `Decode` handle [RTP version 2](https://www.rfc-editor.org/rfc/rfc3550) datagrams. Supply `payloadType`, `marker`, `sequence`, `timestamp`, `ssrc` and `payload`. Optional fields are a `csrc` vector, `padding` byte count and `extension` with numeric `profile` and word-aligned `data`.

For encrypted streams, [protect outgoing packets and verify incoming packets with SRTP](../network/telephony.md#protect-media-and-control-separately) before exposing any payload to a decoder.

```hapanta
"Split and restore one video access unit" ⊨
    spec ← ⟨codec: "H264", payloadType: 96, ssrc: 3, sequence: 65535, timestamp: 90000, mtu: 17⟩
    units ← [⊂ 101u8‿1u8‿2u8‿3u8‿4u8‿5u8‿6u8‿7u8]
    stream ← (spec std.media.rtp.Packetize units).stream
    3 = ≢ stream.packets
    2 = stream.sequence
    units ≡ ("H264" std.media.rtp.Reassemble stream.packets).units
```

`Packetize` takes a maximum RTP datagram size including the 12-byte fixed header. Reserve space separately for lower-layer headers. It returns boxed datagrams and the next sequence number and timestamp. `Reassemble` expects an ordered run from one SSRC and payload type. It rejects missing packets and unclosed video access units. Reorder packets before calling it.

| Codec | Payload API and scope |
| --- | --- |
| `"opus"` | [RFC 7587](https://www.rfc-editor.org/rfc/rfc7587). `Opus` validates one complete Opus packet and reports its sample count. Pass boxed Opus packets to `Packetize`. The 48 kHz timestamp advances by the duration of each packet. Set `marker` for the first packet of a talkspurt. Identical encoded payloads at successive sequence numbers still represent separate packets. The receiver suppresses duplicates and accepts timestamp gaps for discontinuous transmission. |
| `"H264"` | [RFC 6184](https://www.rfc-editor.org/rfc/rfc6184). `H264` and `ReadH264` handle single NAL units, STAP-A aggregation and FU-A fragmentation in non-interleaved mode. |
| `"H265"` | [RFC 7798](https://www.rfc-editor.org/rfc/rfc7798). `H265` and `ReadH265` handle single NAL units, AP and FU with no decoding order numbers. |

For video, supply one access unit as boxed NAL units including their headers, without start codes or length prefixes. The sender sets the final marker. Choose the next access unit's timestamp on the 90 kHz clock. The payload-only writers take a byte budget on the left and return boxed `payloads`. The payload-only readers return boxed `units`. These APIs do not include video compression, H.264 interleaved mode, HEVC DONL or PACI, RTCP, retransmission or a jitter buffer.
