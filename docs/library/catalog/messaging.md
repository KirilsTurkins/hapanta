# Messaging and RPC contracts

[Library](../README.md) · [Catalog](README.md) · [Message formats and sessions](../guides/messaging/mail.md) · [Brokers and RPC](../guides/messaging/brokers.md#provider-contracts) · [Syslog](../guides/network/telemetry.md#syslog)

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| jmap.session | messaging/jmap/core | D | formats.json.interchange uri.reference uri.template.expand text.join text.search text.units | pure | Session Endpoint |
| jmap.methods | messaging/jmap/core | B | formats.json.interchange formats.json.write text.fields text.search text.units | pure | Call Request Parse Response Reply Resolve |
| jmap.sync | messaging/jmap/core | B | jmap.methods text.fields | pure | Patch QueryChanges Changes StateChange |
| jmap.mail.codec | messaging/mail/clients | D | jmap.methods mail.codec | pure | Call Draft Submit Import Mailbox Email |
| jmap.blob.codec | messaging/jmap/blob | D | jmap.methods bytes.base http.digest.codec | pure | Call Source Assemble Read Lookup Receipt |
| jmap.sharing.codec | messaging/jmap/sharing | D | jmap.sync time.timestamp.wire text.fields | pure | Call Principal Owner Notification Share |
| jmap.client.requests | messaging/jmap/client | D | jmap.session jmap.methods jmap.sync web.sse.events | pure | Discover Plan Events |
| jmap.client.exchange | messaging/jmap/client | D | jmap.client.requests http.exchange http.semantics io.read text.words text.unicode | exchange | Exchange |
| mail.imap.codec | messaging/mail/clients | B | text.fields text.join text.units text.words text.show | pure | Command Read Start Send Receive Sequence Mailbox |
| net.irc.codec | messaging/irc | B | text.fields text.join text.search text.units text.words | pure | Read Write Fold Channel Start Receive Route |
| net.matrix.wire | messaging/matrix | D | formats.json.document formats.json.interchange formats.json.write text.fields text.join text.show text.units text.words uri.parts http.semantics net.address | pure | Request Event Reply |
| net.matrix.client | messaging/matrix | D | net.matrix.wire io.read http.exchange uri.reference | exchange | Call |
| net.xmpp.stanzas | messaging/xmpp | B | formats.xml.document formats.xml.query formats.xml.write text.fields text.join text.search text.show text.units text.unicode text.words net.address encoding.punycode.codec | pure | Jid Open Read Message Presence Iq |
| net.xmpp.management | messaging/xmpp | B | net.xmpp.stanzas formats.xml.document formats.xml.query formats.xml.write text.show | pure | Manage Advance |
| net.xmpp.session | messaging/xmpp | D | net.xmpp.stanzas bytes.base bytes.hash.operations crypto.entropy.bytes crypto.mac io.bytes net.tls.client task.using task.stream.pull crypto.compare | secure | WithClient |
| net.xmpp.stream | messaging/xmpp | C | net.xmpp.stanzas io.bytes task.stream.pull | scope | Send Receive |
| net.nats.wire | messaging/nats | B | bytes.fixed text.words text.fields text.units formats.json.write formats.json.interchange | pure | Connect Subscribe Publish Read |
| net.zmq.wire | messaging/zmq | B | bytes.fixed text.units | pure | Greeting Handshake Ready Write Publish Read |
| rpc.client | messaging/rpc/client | D | http.exchange io.read | exchange | Call |
| rpc.jsonrpc.wire | messaging/rpc/json | B | text.fields formats.json.interchange formats.json.write formats.json.document formats.json.null | pure | Request Parse Reply |
| rpc.xmlrpc.wire | messaging/rpc/xml | B | bytes.base math.number.parse formats.xml.document formats.xml.query formats.xml.write text.show text.units | pure | Request Reply |
| rpc.grpc.wire | messaging/rpc/grpc | B | bytes.fixed text.fields text.join text.unicode text.words compress.gzip.codec text.show text.search text.edges uri.parts bytes.base formats.protobuf.fields | pure | Write Read Request Reply Start Accept Send Receive Finish |
| rpc.grpc.client | messaging/rpc/grpc | D | rpc.grpc.wire http.v2.client http.v2.stream compress.gzip.codec text.show text.search text.edges uri.parts bytes.base task.using | secure | Call WithStream |
| rpc.connect.wire | messaging/rpc/connect | D | rpc.grpc.wire formats.json.interchange formats.json.write text.edges text.fields text.words bytes.base bytes.url compress.gzip.codec uri.parts uri.fields text.show | pure | Write Read End ParseEnd Request Parse Response Reply |
| rpc.connect.client | messaging/rpc/connect | D | rpc.connect.wire http.exchange io.read | exchange | Call |
| rpc.connect.duplex | messaging/rpc/connect | D | rpc.connect.wire http.v2.client http.v2.stream task.using | secure | WithStream |
| rpc.connect.stream | messaging/rpc/connect | C | - | scope | Send Receive |
| rpc.thrift.wire | messaging/rpc/thrift | B | formats.thrift.document bytes.fixed text.units text.words text.search | pure | Write Read Reply |
| rpc.thrift.tcp | messaging/rpc/thrift | D | rpc.thrift.wire net.client io.bytes io.reader | network | OverTcp |
| rpc.thrift.tls | messaging/rpc/thrift | D | rpc.thrift.wire net.tls.session io.bytes io.reader | secure | OverTls |
| rpc.capnp.wire | messaging/rpc/capnp | B | formats.capnp.document | pure | Write Read Reply |
| rpc.capnp.client | messaging/rpc/capnp | D | rpc.capnp.wire io.bytes io.reader | scope | Call |
| rpc.capnp.tcp | messaging/rpc/capnp | D | rpc.capnp.client net.client | network | WithConnection |
| rpc.capnp.tls | messaging/rpc/capnp | D | rpc.capnp.client net.tls.session | secure | WithTls |
| net.amqp.wire | messaging/amqp/v1 | B | text.units bytes.fixed | pure | Header Protocol Encode Decode Write Read Data Message Publish |
| net.amqp091.wire | messaging/amqp/v091 | B | text.units | pure | Header Write Read Table Fields Method Content Assemble |
| net.kafka.wire | messaging/kafka | B | text.units bytes.fixed | pure | Request Read Response Reply Versions Metadata Fetch Offsets Commit Join Assign Sync Heartbeat Results |
| net.kafka.records | messaging/kafka | B | net.kafka.wire compress.gzip.codec compress.zstd.codec compress.lz4.frame compress.snappy.block | pure | Batch Records Produce Publish |
| net.mqtt.wire | messaging/mqtt | B | text.units text.join text.search text.fields | pure | Write Read Matches Start Advance Publish |
| net.stomp.wire | messaging/stomp | B | text.fields text.join text.search text.show text.units | pure | Write Read Heartbeats Publish |
| mail.codec | messaging/mail/message | D | text.fields text.units time.maildate.wire | pure | Fields WriteFields Values Address Addresses Parse Write |
| mail.mediatype.codec | messaging/mail/mime | B | text.fields text.join text.search text.units text.words bytes.base text.show text.encoding.operations | pure | Parse Write Lookup Register Parameters FormatParameters |
| mail.mime.codec | messaging/mail/mime | D | mail.codec mail.mediatype.codec bytes.base text.encoding.operations text.fields text.join text.search text.units | pure | Encode Decode EncodeWord DecodeWords Parse Write Multipart Parts Text Flowed Unflow Fragment Disposition Check |
| mail.pop3.codec | messaging/mail/clients | B | text.fields text.join text.search text.units mail.submission.codec | pure | Command Read Start Send Receive Discover |
| mail.smtp.codec | messaging/mail/clients | D | mail.codec bytes.base encoding.punycode.codec math.number.convert text.fields text.join text.show text.units | pure | Reply Command Data Unstuff Start Send Receive Secured |
| mail.submission.codec | messaging/mail/clients | B | text.units | pure | Plan |
| mail.aggregate.codec | messaging/mail/reports | D | formats.xml.document formats.xml.query formats.xml.write compress.gzip.codec encoding.punycode.codec mail.codec text.words text.show text.units | pure | Write Parse Compress Read |
| mail.aggregate.transport | messaging/mail/reports | D | mail.aggregate.codec mail.mime.codec text.units | pure | Attachment |
| mail.authresults.codec | messaging/mail/authentication | B | text.fields text.join text.units | pure | Parse Write Remove |
| mail.dkim.codec | messaging/mail/authentication | D | text.fields text.join text.search text.units text.words text.show bytes.base crypto.signatures mail.codec crypto.compare bytes.hash.operations encoding.punycode.codec | pure | Query Key Body Sign Verify |
| mail.dmarc.codec | messaging/mail/authentication | D | text.fields text.join text.search text.units text.words uri.reference uri.parts mail.codec encoding.punycode.codec | pure | Parse Queries Discover Evaluate Authorize Destinations |
| mail.failure.codec | messaging/mail/reports | D | mail.codec mail.mime.codec mail.authresults.codec text.search text.words text.join text.units | pure | Requested Write Parse |
| mail.mtasts.codec | messaging/mail/clients | B | text.fields text.join text.search text.units text.words encoding.punycode.codec | pure | Discover Parse Apply Refresh |
| mail.smtp.status | messaging/mail/clients | B | text.units text.show | pure | AuthStatus |
| mail.spf.codec | messaging/mail/authentication | B | text.fields text.join text.search text.units text.words text.show bytes.base uri.parts encoding.punycode.codec | pure | Parse Evaluate |
| mail.tlsrpt.codec | messaging/mail/reports | D | formats.json.interchange formats.json.write formats.json.document time.timestamp.wire encoding.punycode.codec mail.codec uri.reference text.fields text.search text.units | pure | Record Write Parse |
| mail.unsubscribe.codec | messaging/mail/authentication | D | mail.codec uri.reference text.fields text.search text.units | pure | Fields Request |
| net.syslog.codec | network/telemetry/syslog | D | text.fields text.join text.search text.units text.words text.show time.timestamp.wire | pure | Parse Write Priority Frame Unframe Datagram FromEvent |
| net.syslog.reader | network/telemetry/syslog | D | net.syslog.codec io.reader | source | ReadFrame |
| net.syslog.writer | network/telemetry/syslog | D | net.syslog.codec io.bytes | sink | WriteFrame |
| net.syslog.secure | network/telemetry/syslog | D | net.syslog.codec | secure | WithClient WithServer |
| net.syslog.udp | network/telemetry/syslog | D | net.syslog.codec net.udp.socket net.udp.request | network | SendUdp ReceiveUdp |

## Choosing a boundary

[XMPP and Matrix](../guides/messaging/chat.md) keep stream state and sync tokens separate from grants. The XMPP session binds a resource on a verified TLS channel. Matrix binds access credentials to the exact HTTPS authority. Neither client repeats a write implicitly.

[Thrift, Cap’n Proto and Connect](../guides/messaging/rpc.md) separate wire codecs from TCP, TLS or HTTP calls. Match replies to the supplied method, question or stream descriptor before accepting results. Borrowed Cap’n Proto calls end with their connection. The buffered Connect client rejects live duplex requests.

Use the pure rows for packet construction, parsing and state transitions. JMAP and unary RPC exchanges borrow an HTTP client. Syslog transport needs a secure or network grant. Supply the grant at the caller so an offline decoder can use the same packet rules.

The [message tests](../../../library/tests/cases/messaging/mime.hap) cover syntax and MIME. The [session tests](../../../library/tests/cases/messaging/clients.hap) cover transitions. The [provider cases](../../../library/tests/cases/messaging/providers.hap) compare publication and RPC envelopes.

## Example · Separate two deliveries

```hapanta
"Keep the control line after a NATS message" ⊨
    input ← b"MSG news 4 2\r\nhi\r\nPING\r\n"
    ⟨frame: delivery⟩ ↞ std.net.nats.Read input
    delivery.payload ≡ b"hi"
    ⟨frame: control⟩ ↞ std.net.nats.Read delivery.rest
    control.command ≡ "PING"
    0 = ≢ control.rest
```
