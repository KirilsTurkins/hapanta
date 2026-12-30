# Exchange messages over XMPP and Matrix

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Messaging packages](../../packages.md#messaging)

XMPP keeps an XML stream open. Matrix pages through JSON events using a sync token. In both cases the application chooses the service, authenticates to it and determines when an event is durably handled.

## Prepare a stanza

`std.net.xmpp.Jid` prepares an IDNA domain or bracketed IPv6 address, an optional ASCII localpart and a resource normalized to NFC. The localpart is case folded. The resource preserves case and can contain additional slashes. The current profile does not implement the full Unicode username repertoire. `Open` requires a domain alone.

```hapanta
"Escape a message and request a delivery receipt" ⊨
    ⟨jid: contact⟩ ↞ std.net.xmpp.Jid "Alice@EXAMPLE.org/Desk"
    contact.bare ≡ "alice@example.org"
    spec ← ⟨to: contact.full, type: "chat", id: "m1", body: "A & B", state: "active", receipt: true, origin: "o1"⟩
    ⟨bytes: data⟩ ↞ std.net.xmpp.Message spec
    ⟨frame: frame⟩ ↞ std.net.xmpp.Read data , b"<presence/>"
    frame.body ≡ spec.body
    frame.receipt
    frame.origin ≡ "o1"
    frame.rest ≡ b"<presence/>"
```

`Read` consumes a complete stream opening, closing tag, stanza or extension element. Append further bytes after `incomplete` and preserve `rest` after success. The parser handles quoted attributes, CDATA and stanza namespaces. It rejects document type declarations and comments. Use the retained XML node for extensions you understand. For localized text the first value is returned. Duplicate languages are invalid. Presence includes a signed `priority` from −128 through 127 with zero as the default.

| Task | Builder and input |
| --- | --- |
| [Delivery receipts](https://xmpp.org/extensions/xep-0184.html) | Request with `receipt: true` and a nonempty `id`. Send a separate `Message` with `received` set to the original message ID. A delivery receipt says nothing about whether a human read the message. |
| [Chat states](https://xmpp.org/extensions/xep-0085.html) and [stable IDs](https://xmpp.org/extensions/xep-0359.html) | `Message` accepts `state` and `origin`. Keep the same origin ID for the same logical message. |
| [Room joins](https://xmpp.org/extensions/xep-0045.html) | `Presence` with `join: true` addressed to `room@conference.example.org/Nick`. Wait for room presence before sending group chat. |
| [Service discovery](https://xmpp.org/extensions/xep-0030.html), roster and [ping](https://xmpp.org/extensions/xep-0199.html) | `Iq` with `operation` set to `discoInfo`, `discoItems`, `roster` or `ping`. Match reply ID and sender. |

```hapanta
"Construct a room join and an IQ ping" ⊨
    room ← "room@conference.example.org/Nick"
    ⟨bytes: join⟩ ↞ std.net.xmpp.Presence ⟨to: room, join: true⟩
    (std.net.xmpp.Read join).frame.to ≡ room
    ⟨bytes: ping⟩ ↞ std.net.xmpp.Iq ⟨operation: "ping", type: "get", id: "q"⟩
    ⟨frame: query⟩ ↞ std.net.xmpp.Read ping
    query.id ≡ "q"
    query.kind ≡ "iq"
```

### Authenticate and keep the stream open

Use a verified direct TLS endpoint such as `secure=connect:chat.example.org:5223`. Configure the service name and trust policy independently of the JID. `⎕ env.secure std.net.xmpp.WithClient spec` requires `jid`, `password`, an explicit `mechanism` and a `run` callback. It checks server features, authenticates over TLS, reopens the stream and binds a resource.

For [mandatory STARTTLS](https://www.rfc-editor.org/rfc/rfc6120.html#section-5.4) use `secure=connect:chat.example.org:5222;upgrade=1` with `⎕ env.secure std.net.xmpp.WithClient spec ∪ ⟨starttls: true⟩`. A grant mismatch returns `denied` before connecting. Only the initial domain and upgrade negotiation go over plaintext. A missing offer returns `unsupported` and refusal returns `upgradeRejected`. The client discards the original feature list, verifies TLS and begins a fresh XML stream before sending credentials. Both phases share the grant's timeout and byte limits. Neither mode falls back to plaintext authentication.

Prefer `mechanism: "SCRAM-SHA-256"` with `entropy: env.entropy` and an `entropy` grant. The [SCRAM exchange](https://www.rfc-editor.org/rfc/rfc7677.html) verifies that the server extends a fresh client nonce and proves knowledge of the salted credential. This profile uses a printable ASCII password of 1 through 255 bytes and accepts 4,096 through 262,144 iterations. It rejects a missing or incorrect server proof before resource binding. It does not negotiate channel binding or fall back to another mechanism. Select `mechanism: "PLAIN"` explicitly only when willing to disclose the password to the authenticated TLS endpoint.

Within the callback inspect `session.jid`, use `⎕ session std.net.xmpp.Send data` and `⎕ session std.net.xmpp.Receive ⟨⟩`. The borrowed operations expire on return.

[Stream management](https://xmpp.org/extensions/xep-0198.html) is a separate state machine. Feed `incoming` control elements and local `send`, `handled`, `request`, `ack` or `resume` events to `Advance`. Handled counts wrap at 32 bits. On a failed resume, `failed.pending` excludes messages already acknowledged by the server’s `h`. Mark an incoming stanza handled only after the application has processed it.

```hapanta
"Keep only the unacknowledged stanzas" ⊨
    ⟨step: initial⟩ ↞ std.net.xmpp.Manage ⟨resume: true, limit: 2⟩
    Incoming bytes ← ⟨operation: "incoming", bytes: bytes⟩
    enabled ← b"<enabled xmlns='urn:xmpp:sm:3' id='token' resume='true'/>"
    ⟨step: live⟩ ↞ initial.state std.net.xmpp.Advance Incoming enabled
    ⟨step: sent⟩ ↞ live.state std.net.xmpp.Advance ⟨operation: "send", bytes: b"<presence/>"⟩
    1 = ≢ sent.state.pending
    ⟨step: done⟩ ↞ sent.state std.net.xmpp.Advance Incoming b"<a xmlns='urn:xmpp:sm:3' h='1'/>"
    0 = ≢ done.state.pending
```

Use `step.send` for the next control message or stanza and `step.replay` after a successful resume. The default pending queue holds 256 stanzas. Set `limit` from 1 through 4096. Pending payloads are capped at 8 MiB. Reconnection, feature negotiation for resumption, retention of the resume token and retries are explicit application decisions.

## Use the Matrix client-server API

Set `exchange=https://matrix.example.org` and pass the same root HTTPS origin as `homeserver` to `⎕ env.exchange std.net.matrix.Call spec`. The exact authority is checked before transmission. Obtain supported flows with `loginFlows`. `passwordLogin` takes `user` and `password`, and `tokenLogin` takes `loginToken`. Store `reply.result.token` securely and supply it as `token` for authenticated requests. Avoid logging login bodies and response documents. The client also supports `versions`, `whoami`, `refresh` and `logout`.

```hapanta
"Send a Matrix room event with a stable transaction ID" ⊨
    spec ← ⟨operation: "message", room: "!room:example.org", transaction: "txn-1", body: "hello"⟩
    ⟨request: req⟩ ↞ std.net.matrix.Request spec
    req.method ≡ "PUT"
    req.path ≡ "/_matrix/client/v3/rooms/%21room%3Aexample.org/send/m.room.message/txn-1"
    headers ← [⟨name: "content-type", value: "application/json"⟩]
    response ← ⟨status: 200, headers: headers, body: b"{\"event_id\":\"$event\"}"⟩
    ⟨reply: reply⟩ ↞ spec std.net.matrix.Reply response
    reply.result.event ≡ "$event"
```

Use `resolve`, `create`, `join`, `invite`, `members`, `joinedRooms`, `leave` and `forget` for rooms. `message` sends text, notices or emotes. Use `send` for a custom event type with `content` or an encoded JSON object in `raw`. Other operations include `event`, `redact`, `state`, `setState`, `typing` and `receipt`. Keep transaction IDs stable across retries of the same logical operation.

For `sync`, set `timeoutMs` up to 300000 and allow extra time in the grant. Persist `reply.result.next` as `since` only after processing all joined-room events. Check `limited` and `previous` to fill gaps using `messages`. Use `std.net.matrix.Event` with a JSON cursor to inspect an event without discarding unknown fields. Request bodies are bounded to 4 MiB and responses to 16 MiB. A Matrix `error` exposes `code`, `message`, `status` and `retryMs`. A single valid `Retry-After` delay in seconds takes precedence over the body delay. For event content use either a `content` record or a `raw` JSON object. Preserve opaque event and room IDs even when they lack a domain. Respect rate limits. The client leaves retry policy, room-state persistence, federation and end-to-end encryption to the application. See the [Matrix client-server specification](https://spec.matrix.org/latest/client-server-api/).

[XMPP session](../../../../library/tests/fixtures/network/xmpp.hap) · [Matrix login, sync and send](../../../../library/tests/fixtures/network/matrix.hap) · [Matrix TLS peer](../../../../compiler/tests/app/network_matrix_test.go) <!-- checkout -->
