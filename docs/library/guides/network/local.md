# Use local sockets, discover services and select leases

[Library](../../README.md) · [Guides](../README.md) · [std.net](../../modules.md#net) · [Network packages](../../packages.md#network)

These interfaces let a program receive datagrams, browse services and build DHCP messages. Packet codecs are pure. Only a granted network operation can bind a socket or transmit a packet. [Internet protocols](protocols.md) covers individual UDP exchanges and DNS transports.

## Receive on one bound socket

Use `⎕ env.network std.net.udp.WithListener ⟨run: Serve, bytes: 8192, ms: 5000⟩`. The callback receives `port`, `group`, `interface` and borrowed operations. A bind port of zero asks the host to choose a port. Use the actual `listener.port` when publishing the endpoint. The callback result becomes the result of `WithListener`.

| Example network grant | What the callback can do |
| --- | --- |
| `network=udp-listen:127.0.0.1:0` | Receive from different IPv4 senders and reply to each individually. |
| `network=udp-listen:[::1]:8080;send=[::1]:8081` | Send a query to the fixed IPv6 destination and collect replies on port 8080. |
| `network=udp-listen:0.0.0.0:5353;group=224.0.0.251;interface=7;send=224.0.0.251:5353` | Join the mDNS group on adapter 7, send on that adapter and receive until the scope ends. |
| `network=udp-listen:[::]:5353;group=ff02::fb;interface=7` | Join an IPv6 group without permission to initiate a query. |
| `network=udp-listen:0.0.0.0:68;send=255.255.255.255:67;broadcast=1` | Send a DHCPv4 broadcast from the client port. Reserve such a grant for a controlled network. |
| `network=udp:192.0.2.255:9000;broadcast=1` | Allow a one-shot IPv4 broadcast on a network where this is the broadcast address. |

Replace the adapter index and addresses with local choices. The listener joins the group at bind time and drops any active membership on close. `⎕ std.net.udp.Leave listener` and `⎕ std.net.udp.Join listener` suspend and resume that membership. The result is `⟨changed: true⟩` for a transition, `⟨changed: false⟩` if the socket was already in that state, or `denied` on a listener without a group. Changing a displayed group or interface cannot redirect the operation. Leaving does not flush packets already queued.

For two local subscribers to one multicast group and port, add `;share=1` to each group grant. On macOS this opts every subscriber into [duplicate port binding](https://developer.apple.com/library/archive/documentation/System/Conceptual/ManPages_iPhoneOS/man2/setsockopt.2.html) before it binds. Reserve the port for multicast traffic. [Windows address reuse](https://learn.microsoft.com/en-us/windows/win32/winsock/using-so-reuseaddr-and-so-exclusiveaddruse) can deliver unicast traffic unpredictably on shared ports. A fixed multicast send can set `;hops=1` through `;hops=255` to limit routing. A unicast or broadcast destination rejects that option. Omit it for the host default or the library's mDNS default of 255.
 The bind address, multicast group and optional numeric destination must use one address family. `group` authorizes membership, while `send` fixes the destination for `⎕ listener std.net.udp.Send bytes`. Broadcast sends require explicit permission. An ordinary multicast send can select `interface` with a fixed `udp:` grant. A multicast or broadcast exchange can have several responders. Use a listener when you need more than the first reply.

1. Call `⎕ listener std.net.udp.Receive ⟨bytes: 1200, timeoutMs: 200⟩`. An empty option record inherits the remaining limits. A receive timeout can only shorten the enclosing deadline. Zero polls immediately.
2. On `datagram`, inspect `payload`, `address.family`, `address.bytes`, `port` and IPv6 `scopeId`. A zero-length payload is valid. Even on a multicast listener the socket can receive unrelated traffic. Validate identifiers and the sender before using a message.
3. Call `⎕ datagram std.net.udp.Reply bytes`. The destination is captured by the received datagram. Reading another packet or editing the visible address fields cannot retarget the reply. Both listener and reply expire on callback return.
4. Handle `timeout`, `limit` and transport failures separately. A short receive buffer discards the oversized packet without returning a prefix. A listener counts delivered payload bytes and transmitted bytes against separate cumulative allowances. Replies and fixed sends share the transmit allowance.

The next test shows the callback independently of any host. It checks the destination choice by providing a separate operation on the received message.

```hapanta
"Return only a validated response to the datagram sender" ⊨
    ⎕ Respond data ← ⟨sent: ≢ data⟩
    ⎕ Next _ ← ⟨datagram: ⟨payload: b"ping", reply: Respond⟩⟩
    ⎕ Serve listener ←
        ⟨datagram: msg⟩ ↞ ⎕ listener std.net.udp.Receive ⟨bytes: 128⟩
        msg.payload ≢ b"ping" : ⟨ignored: ⟨⟩⟩
        ⎕ msg std.net.udp.Reply b"pong"
    answer ← ⎕ Serve ⟨receive: Next⟩
    answer ≡ ⟨sent: 4⟩
```

For the port and membership semantics see the Windows [IPv4 socket options](https://learn.microsoft.com/en-us/windows/win32/winsock/ipproto-ip-socket-options), [IPv6 socket options](https://learn.microsoft.com/en-us/windows/win32/winsock/ipproto-ipv6-socket-options) and [sendto](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-sendto).

## Connect local processes

`std.net.unix.WithListener` accepts `network=unix-listen:C:\app\worker.sock`. Call the borrowed `accept` with a handler for a peer. On the other side, grant `network=unix-connect:C:\app\worker.sock` to `std.net.unix.WithConnection`. Both use a scoped `source` and `sink` just like TCP. Frame application messages with `std.io.WithReader`, `ReadExactly` or `ReadUntil`. The stream can split or coalesce writes.

On Linux and macOS, use an absolute path such as `network=unix-listen:/tmp/my-app/worker.sock` and `network=unix-connect:/tmp/my-app/worker.sock`. Create the parent directory privately before starting the listener. The path must fit in the host's socket address, including a terminating zero. Keep the UTF-8 name to 103 bytes or fewer for portability between these systems. Empty path components, `.` and `..` are rejected.

The Windows [AF_UNIX provider](https://devblogs.microsoft.com/commandline/af_unix-comes-to-windows/) uses a drive-absolute socket path of at most 107 UTF-8 bytes. Choose a directory whose access policy you control. A pre-existing path can cause `bindFailed`. The listener does not unlink that path to retry. It cleans up the socket it opened on normal scope exit. These grants confer no general filesystem or TCP access.

## Browse and advertise services

For [DNS-SD](https://www.rfc-editor.org/rfc/rfc6763.html), supply a service label, `_tcp` or `_udp`, and optionally a domain without a trailing dot. The default domain is `local`. `Browse` builds a PTR question. Use `recursive: true` with ordinary DNS or set `unicast: true` to request a unicast mDNS response. `Announce` writes a PTR with SRV, TXT and one address. Set `ttl: 0` to withdraw it. An instance label is a single UTF-8 label even when its text includes a dot.

```hapanta
"Resolve a printer instance and keep binary attributes intact" ⊨
    kind ← ⟨service: "_ipp", protocol: "_tcp"⟩
    ip ← ⟨family: "ipv4", bytes: 192u8‿0u8‿2u8‿8u8⟩
    offer ← ⟨instance: "A.2", target: "lab.local", address: ip, port: 631, strings: [⊂ b"duplex" ⋄ ⊂ b"note="]⟩
    ⟨bytes: data⟩ ↞ std.net.dnssd.Announce kind ∪ offer
    ⟨message: message⟩ ↞ std.net.mdns.Decode data
    ⟨services: entries⟩ ↞ kind std.net.dnssd.Resolve message
    printer ← ⊃ entries[0]
    printer.name ≡ "A\\.2._ipp._tcp.local"
    ¬ (⊃ printer.attributes[0]).hasValue
    (⊃ printer.attributes[1]).hasValue
    (⊃ printer.addresses[0]) ≡ ip
```

`Attributes` folds ASCII keys and keeps the first occurrence. `Resolve` needs one unambiguous SRV and TXT pair for each live PTR. The address list may be empty. `⎕ env.network std.net.dnssd.Discover kind` collects an mDNS snapshot using the listener grant above. It correlates records across datagrams, removes matching goodbye records and defaults to source port 5353. `sourcePort` can select a local relay. Persistent TTL tracking, conflict resolution, probing and re-announcement belong to a long-running responder.

For [UPnP discovery](https://openconnectivity.org/developer/specifications/upnp-resources/upnp/), `std.net.ssdp.Search` builds M-SEARCH, `Announce` encodes `ssdp:alive`, `ssdp:byebye` or `response`, and `Decode` reads one datagram of up to 8192 bytes. Use `network=udp-listen:0.0.0.0:0;send=239.255.255.250:1900;interface=7` for an active IPv4 search.

```hapanta
"Ask for root devices with a two-second reply window" ⊨
    query ← ⟨target: "upnp:rootdevice", mx: 2⟩
    ⟨bytes: data⟩ ↞ std.net.ssdp.Search query
    ⟨message: message⟩ ↞ std.net.ssdp.Decode data
    message.kind ≡ "search"
    message.host ≡ "239.255.255.250:1900"
    query.mx = message.mx
```

`⎕ env.network std.net.ssdp.Discover query` returns `discovery.devices` with peer information. It filters by target, deduplicates USN and location pairs, and never opens an advertised URL. Both discovery clients report `received` and `capped`. `maxDatagrams` defaults to 32 and accepts 1–128. All packets count, including malformed ones. The per-read `idleMs` defaults to 1000 for mDNS and `mx × 1000` for SSDP. The grant's `ms` sets the hard upper bound.

## Build a lease exchange

Neither address family changes the machine's interfaces. Use a controlled peer, choose transaction identifiers with sufficient entropy, track retries and validate the offered network before applying any setting.

For [DHCPv4](https://www.rfc-editor.org/rfc/rfc2131.html) start with a six-byte Ethernet `mac` and a 32-bit `xid`. Decode the offer, send `client std.net.dhcpv4.Request offer`, then pass the decoded request and ACK to `Lease`. A NAK returns `nak`. Renew or rebind with `client std.net.dhcpv4.Renew lease`, using the appropriate unicast or broadcast destination. `Decline` reports a conflict and `Release` returns a lease. An echoed [client identifier](https://www.rfc-editor.org/rfc/rfc6842.html) must match. The codec also reassembles [option fragments](https://www.rfc-editor.org/rfc/rfc3396.html) across overloaded fields.

```hapanta
"Derive DHCPv4 renewal and rebinding times from a lease" ⊨
    client ← ⟨mac: 0u8‿1u8‿2u8‿3u8‿4u8‿5u8, xid: 42⟩
    fields ← [⟨code: 54, data: 192u8‿0u8‿2u8‿1u8⟩ ⋄ ⟨code: 51, data: 0u8‿0u8‿14u8‿16u8⟩]
    reply ← client ∪ ⟨op: 2, kind: 2, offered: 192u8‿0u8‿2u8‿9u8, options: fields⟩
    ⟨message: offer⟩ ↞ std.net.dhcpv4.Decode (std.net.dhcpv4.Encode reply).bytes
    ⟨bytes: data⟩ ↞ client std.net.dhcpv4.Request offer
    ⟨message: selected⟩ ↞ std.net.dhcpv4.Decode data
    ⟨lease: lease⟩ ↞ selected std.net.dhcpv4.Lease {5}⌾_.kind offer
    lease.renew = 1800
    lease.rebind = 3150
```

For an existing IPv4 address, use `std.net.dhcpv4.Inform ⟨mac, xid, address⟩`. Decode the query and ACK and call `query std.net.dhcpv4.Parameters ack`. The result contains the server ID and options. A lease time in that ACK is invalid.

### DHCPv6 addresses and prefixes

[DHCPv6](https://www.rfc-editor.org/rfc/rfc9915.html) uses a 24-bit transaction identifier, a client DUID and an association ID. Use `network=udp-listen:[::]:546;send=[ff02::1:2]:547;interface=7` for a multicast client on the selected link. Pass `prefix: true` to solicit prefix delegation or `rapid: true` to permit Rapid Commit. The packet codec preserves options as boxed `⟨code, data⟩` records and accepts a relay hop count through eight. `Association` and `ParseAssociation` handle IA_NA and IA_PD. `Unwrap` removes exactly one relay layer.

```hapanta
"Build a delegated-prefix solicitation" ⊨
    client ← ⟨xid: 42, id: 8, prefix: true, duid: (std.bytes.Unhex "00030001001122334455").bytes⟩
    ⟨bytes: data⟩ ↞ std.net.dhcpv6.Solicit client
    ⟨message: solicit⟩ ↞ std.net.dhcpv6.Decode data
    ⟨association: ia⟩ ↞ std.net.dhcpv6.ParseAssociation ⊃ solicit.options[1]
    ia.code = 25
    ia.id = 8
```

Collect advertisements over the first retransmission interval, allowing early selection for preference 255. `solicit std.net.dhcpv6.Select offers` ranks up to 256 decoded advertisements. It reports agreed retransmission overrides and retains arrival order for ties. Supply a fresh `nextXid` in the client record when calling `client std.net.dhcpv6.Request selected.offer`. `request std.net.dhcpv6.Lease reply` checks the transaction, server, client, association and positive lifetimes. The lease helpers select one association per request. `Match` checks message correlation and reports top-level failure codes. Valid responses to Release and Decline complete the exchange regardless of status.

Keep the lease and its receipt time. To prepare another exchange, pass `⟨duid, xid, age⟩` on the left and the lease on the right. Use a fresh `xid` and measure `age` in whole seconds since receipt. The client owns the clock, persistent lease state, duplicate-address detection and any interface changes.

| Operation | When to use it |
| --- | --- |
| `Confirm` | Check an address after a link change. For delegated prefixes use `Rebind` with `probe: true` in the timing options. |
| `Renew` | At T1, request more time from the assigning server. |
| `Rebind` | At T2, accept a reply from any matching server. Both operations omit expired bindings. |
| `Release` | Remove selected bindings from use before sending this message. Supply `indices` for a subset of the lease's entries. The default releases all live entries. |
| `Decline` | Supply explicit zero-based `indices` of addresses in use. Delegated prefixes cannot be declined. |

For a client without a lease, `InformationRequest` asks for name servers, a search list, refresh and retransmission settings. The DUID is optional. `Parameters` checks the Reply and returns `refresh` and `infMaxRt` in seconds. Refresh defaults to 86400 with a minimum of 600. The value 4294967295 means no scheduled refresh.

### Schedule one attempt

Use `message std.net.dhcpv6.Transmission timing` to encode a client transmission. After the required initial randomized delay, start with `sent: 0` and `elapsedMs: 0`. Supply a freshly sampled integer `jitter` from -100 through 100 per attempt. Pass the previous `timeoutMs` as `previousMs` on retries and measure `elapsedMs` from the first transmission. The elapsed-time option saturates at 65535 hundredths of a second. Set `solMaxRt` and `infMaxRt` in seconds when applying negotiated overrides. For Renew and Rebind supply `remainingMs` until T2 or expiry. Use `waitMs` for the deadline, which may be shorter than the calculated interval. Stop on `exhausted`.

```hapanta
"Prepare a stateless query and its first retry" ⊨
    ⟨bytes: data⟩ ↞ std.net.dhcpv6.InformationRequest ⟨xid: 42⟩
    ⟨message: query⟩ ↞ std.net.dhcpv6.Decode data
    ⟨transmission: first⟩ ↞ query std.net.dhcpv6.Transmission ⟨sent: 0, elapsedMs: 0, jitter: 50⟩
    first.waitMs = 1050
    retry ← ⟨sent: 1, elapsedMs: 1050, previousMs: first.timeoutMs, jitter: 0⟩
    ⟨transmission: second⟩ ↞ query std.net.dhcpv6.Transmission retry
    second.waitMs = 2100
    ⟨message: resent⟩ ↞ std.net.dhcpv6.Decode second.bytes
    resent.xid = query.xid
```

[UDP and Unix fixture](../../../../library/tests/fixtures/network/scoped-sockets.hap) · [Discovery and DHCP fixture](../../../../library/tests/fixtures/network/discovery.hap) · [Loopback peers](../../../../compiler/tests/app/network_discovery_test.go) <!-- checkout -->
