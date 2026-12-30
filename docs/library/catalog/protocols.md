# Internet protocol contracts

[Library](../README.md) · [Catalog](README.md) · [Network modules](../modules.md#net) · [Transport grants](services.md) · [Network sources](../../../library/packages/network)

Read the Access column for the boundary between constructing a message and sending it. A parser can return an address or endpoint without granting access to that destination.

| Application | Wire profiles and examples |
| --- | --- |
| Packet processing, DNS, printing or proxying | [Networking](../guides/network/protocols.md) and [time synchronization](../guides/time/calendars.md) |
| Socket scopes, DHCP and service discovery | [Local networking](../guides/network/local.md) |
| Remote commands, file transfer and shares | [SSH, SFTP and FTP](../guides/network/remote.md) and [NFS and SMB](../guides/network/filesystems.md) |
| Network management | [SNMP, NETCONF and RESTCONF](../guides/network/management.md) |
| Coordinating peers | [Raft and membership](../guides/network/coordination.md) |
| Devices and flow collection | [CoAP and SenML](../guides/network/iot.md) and [telemetry](../guides/network/telemetry.md) |
| Directories and resource synchronization | [LDAP](../guides/directory/ldap.md), [contact synchronization](../guides/formats/contacts.md) and [WebDAV](../guides/web/webdav.md) |
| Session negotiation and media delivery | [Real-time communication](../guides/network/realtime.md) and [streaming](../guides/media/streaming.md) |
| Call transactions and packet protection | [SIP and SRTP](../guides/network/telephony.md) |

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| coap.wire | network/coap/wire | C | bytes.fixed text.units | pure | Encode Decode Options Option Uint Number ContentFormat Respond Start Advance |
| coap.block.transfer | network/coap/wire | C | coap.wire | pure | Encode Decode Split Append |
| coap.observe.subscription | network/coap/wire | C | coap.wire | pure | Register Notify Cancel |
| coap.group.multicast | network/coap/wire | C | coap.wire coap.observe.subscription | pure | Start Collect Reply |
| coap.freshness.options | network/coap/wire | C | coap.wire | pure | Challenge Retry Check Tag |
| coap.reliable.stream | network/coap/wire | C | coap.wire bytes.fixed text.units | pure | Frame Read WebSocket UnwebSocket Start Receive |
| coap.link.description | network/coap/discovery | C | text.fields text.join text.search text.words uri.reference | pure | Parse Write Filter |
| coap.directory.registration | network/coap/discovery | C | coap.wire coap.link.description uri.reference text.show | pure | Register Update Remove Lookup |
| coap.directory.entries | network/coap/discovery | C | coap.link.description uri.reference | pure | Apply Find |
| coap.oscore.pairwise | network/coap/security | D | coap.wire cbor.codec bytes.fixed crypto.mac crypto.compare | pure | Context Protect Unprotect |
| coap.token.state | network/coap/security | D | bytes.fixed crypto.mac crypto.compare | pure | Seal Open |
| coap.client.udp | network/coap/client | D | coap.wire net.udp.socket | network | OverUdp |
| coap.client.tcp | network/coap/client | D | coap.wire coap.reliable.stream io.reader io.bytes net.client | network | OverTcp |
| coap.client.tls | network/coap/client | D | coap.wire coap.reliable.stream io.reader io.bytes net.tls.session | secure | OverTls |
| ldap.wire | directory/ldap/protocol | B | bytes.base ldap.dn.wire ldap.filter.wire math.number.convert text.fields text.search text.unicode text.units | pure | Encode Decode Page ReadPage NextPage PasswordModify ReadPassword PasswordResponse StartTLS |
| ldap.dn.wire | directory/ldap/syntax | B | bytes.base math.number.convert text.fields text.join text.search text.unicode text.units | pure | Parse Format Escape Unescape Parent |
| ldap.filter.wire | directory/ldap/syntax | B | bytes.base math.number.convert text.fields text.join text.search text.unicode text.units | pure | Parse Format Escape Encode Decode |
| ldap.url.wire | directory/ldap/url | B | bytes.base ldap.dn.wire ldap.filter.wire math.number.convert text.fields text.join text.search text.unicode text.units uri.parts uri.reference | pure | Parse Format Search |
| ldap.schema.wire | directory/ldap/schema | D | bytes.base calendar.days ldap.dn.wire math.number.convert math.number.parse text.fields text.join text.search text.unicode text.units text.words | pure | Description Attribute ObjectClass Definitions Validate |
| ldap.match.wire | directory/ldap/schema | D | bytes.base calendar.days ldap.dn.wire math.number.convert math.number.parse text.fields text.join text.search text.unicode text.units text.words | pure | Prepare Valid Compare Evaluate |
| ldap.ldif.wire | directory/ldap/ldif | B | bytes.base ldap.dn.wire math.number.convert text.fields text.search text.unicode text.units ldap.wire | pure | Parse Format |
| ldap.auth.wire | directory/ldap/protocol | B | bytes.base ldap.wire text.fields text.search text.unicode text.units | pure | Start Send Receive Secured |
| ldap.client.tls | directory/ldap/client | D | bytes.base io.bytes io.reader ldap.wire ldap.auth.wire text.fields text.search text.unicode text.units net.tls.session | secure | OverTls |
| dav.carddav.wire | web/dav/contacts | D | contacts.vcard.wire dav.codec uri.reference formats.xml.query formats.xml.write text.fields text.show text.unicode text.units | pure | Create Query Multiget Put |
| dav.caldav.wire | web/dav/calendar | D | calendar.icalendar.wire dav.codec uri.reference formats.xml.query formats.xml.write text.fields text.show text.unicode text.units | pure | Create Query Multiget Put FreeBusy Schedule Responses Timezones |
| dav.sync.wire | web/dav/core | D | dav.codec uri.reference formats.xml.query formats.xml.write text.fields text.show text.unicode text.units | pure | Report Parse Apply |
| dav.discovery.wire | web/dav/core | D | dav.codec uri.reference formats.xml.query formats.xml.write text.fields text.show text.unicode text.units | pure | Lookup Resolve Principal Home |
| realtime.stun.wire | network/realtime/traversal | D | text.units text.join net.address bytes.fixed crypto.compare | pure | Attribute Values Encode Decode XorAddress Address LongTerm Binding Mapped |
| realtime.stun.random | network/realtime/traversal | D | crypto.entropy.bytes | entropy | Transaction |
| realtime.stun.socket | network/realtime/traversal | D | realtime.stun.wire | network | Transact |
| realtime.turn.relay | network/realtime/traversal | D | realtime.stun.wire text.units | pure | Request Response Channel Unchannel Indication Start Apply Send Receive |
| realtime.ice.agent | network/realtime/traversal | D | realtime.stun.wire text.units bytes.fixed | pure | Priority PairPriority Start Next Update Check Accept Validate |
| realtime.ice.random | network/realtime/traversal | D | crypto.entropy.bytes bytes.base | entropy | Credentials |
| realtime.icesdp.attributes | network/realtime/signaling | D | net.address media.sdp.wire math.number.convert text.units text.fields text.join text.search text.show | pure | Candidate Format Read Write Restart |
| realtime.dcep.control | network/realtime/channels | D | text.units | pure | Open Ack Parse |
| realtime.datachannel.messages | network/realtime/channels | D | realtime.dcep.control media.sdp.wire bytes.base text.units text.fields text.show text.join | pure | Start Receive Send Close Map ParseMap Negotiate |
| realtime.jsep.signaling | network/realtime/signaling | D | realtime.icesdp.attributes realtime.datachannel.messages media.sdp.wire bytes.base text.fields text.join text.search text.show text.units | pure | Start Offer Answer SetLocal SetRemote AddCandidate Close |
| realtime.webrtc.transport | network/realtime/signaling | D | - | pure | Classify State |
| realtime.sipws.transport | network/realtime/sip | D | web.websocket.handshake web.websocket.frames text.units text.unicode text.search text.join text.words text.fields | pure | Upgrade Verify Frame Receive |
| realtime.sip.wire | network/realtime/sip | D | net.address text.units text.search text.join text.unicode text.words text.show text.fields uri.reference uri.parts math.number.convert | pure | ParseUri Parse Read Write Respond Match Registration Bindings Cancel Dialog Acknowledge InDialog Start Advance |
| realtime.sip.authentication | network/realtime/sip | D | realtime.sip.wire http.auth.codec | pure | Authorize |
| realtime.sip.udp | network/realtime/sip | D | realtime.sip.wire net.udp.request | network | OverUdp |
| realtime.sip.tcp | network/realtime/sip | D | realtime.sip.wire net.client io.bytes io.delimiter io.exact | network | OverTcp |
| realtime.sip.tls | network/realtime/sip | D | realtime.sip.wire net.tls.client io.bytes io.delimiter io.exact | secure | OverTls |
| media.hls.wire | media/streaming/hls | B | text.fields text.join text.unicode text.units uri.reference | pure | Parse Write Attributes Select Resolve Reload |
| media.rtp.wire | media/streaming/rtp | B | media.opus.codec bytes.fixed | pure | Encode Decode Opus H264 ReadH264 H265 ReadH265 Packetize Reassemble |
| media.srtp.keys | media/streaming/rtp | B | - | pure | Derive Start |
| media.srtp.protection | media/streaming/rtp | B | bytes.fixed crypto.compare | pure | Protect Unprotect |
| media.rtsp.wire | media/streaming/rtsp | B | text.fields text.join text.show text.unicode text.units text.words uri.reference | pure | Read Write Interleave Transport Session Range Start Transition |
| media.sdp.wire | media/streaming/sdp | D | text.fields text.join text.show text.unicode text.units | pure | Parse Write Attributes Formats |
| net.ipp.wire | network/printing/ipp | D | bytes.fixed text.units | pure | Attribute Value Encode Decode |
| net.ipp.model | network/printing/ipp | D | net.ipp.wire uri.reference text.search text.fields text.join text.show | pure | Operation Values Request Respond Check Printer Jobs Advance Endpoint Plan |
| net.ipp.client | network/printing/ipp | D | net.ipp.model http.exchange http.semantics io.read text.search text.words text.unicode | exchange | Exchange |
| net.printermib.columns | network/printing/mib | D | - | pure | Object Instance Resolve |
| net.printermib.monitor | network/printing/mib | D | net.printermib.columns bytes.fixed | pure | Errors Subunit Supply Alert Changes |
| net.ntp.wire | network/time | D | bytes.fixed crypto.compare | pure | Timestamp Instant Encode Decode Request Sample Authenticate Verify Interleave InterleavedSample |
| net.ntp.client | network/time | D | net.ntp.wire net.udp.socket | network | Exchange |
| net.nts.session | network/time | D | net.nts.wire text.units | secure | Establish |
| net.nts.wire | network/time | D | net.ntp.wire bytes.fixed crypto.compare | pure | KeyRequest KeyResponse Exporter Protect Open |
| net.dtls.records | network/dtls | D | bytes.fixed crypto.mac crypto.compare bytes.hash.operations | pure | Finish Protect |
| net.dtls.handshake | network/dtls | D | net.dtls.records crypto.entropy.bytes | entropy | Client Server Receive |
| net.ip.packet | network/packets | B | bytes.fixed | pure | Checksum Encode Decode |
| net.tcp.segment | network/packets | C | bytes.fixed | pure | Encode Decode |
| net.ipfix.flow | network/telemetry/flow | C | bytes.fixed | pure | Element Field Unsigned Number Template Options Withdraw Data Session Encode Decode Unframe Flows Aggregate |
| net.psamp.reports | network/telemetry/flow | C | net.ipfix.flow | pure | Select Cascade Report Inspect |
| net.cdns.blocks | network/telemetry/dns | C | cbor.codec bytes.fixed | pure | Encode Decode |
| net.udp.packet | network/packets | B | bytes.fixed | pure | Encode Decode |
| net.udp.request | network/packets | D | - | network | Exchange WithPeer |
| net.udp.socket | network/packets | D | net.udp.request | network | Send WithListener |
| net.udp.listener | network/packets | D | - | scope | Join Leave Receive Reply |
| net.dhcpv4.wire | network/configuration | C | bytes.fixed | pure | Encode Decode Discover Request Lease Renew Decline Release Inform Parameters |
| net.dhcpv6.wire | network/configuration | C | bytes.fixed | pure | Encode Decode Unwrap Association ParseAssociation Solicit Match Select Request Lease Confirm Renew Rebind Release Decline InformationRequest Parameters Transmission |
| net.icmp.packet | network/packets | C | bytes.fixed | pure | Encode Decode Echo |
| net.icmp.echo | network/packets | C | - | network | Ping |
| net.dns.wire | network/dns | C | bytes.fixed text.units | pure | Query Decode Frame Unframe |
| net.dns.udp | network/dns | D | net.dns.wire net.udp.socket | network | OverUdp |
| net.dns.tcp | network/dns | D | net.dns.wire io.reader io.bytes net.client | network | OverTcp |
| net.dns.tls | network/dns | D | net.dns.wire io.reader io.bytes net.tls.session | secure | OverTls |
| net.dns.https | network/dns | D | net.dns.wire text.unicode text.words text.search io.read http.exchange | exchange | OverHttps |
| net.mdns.wire | network/dns | C | bytes.fixed text.units | pure | Query Decode |
| net.mdns.lookup | network/dns | C | net.mdns.wire | network | Lookup |
| net.dnssd.wire | network/dns | C | net.dns.wire net.mdns.wire bytes.fixed text.units text.fields | pure | Browse Announce Attributes Resolve |
| net.dnssd.client | network/dns | D | net.dnssd.wire net.udp.socket net.udp.listener | network | Discover |
| net.ssdp.wire | network/discovery | C | uri.reference text.join text.units text.show text.fields text.words text.unicode | pure | Search Announce Decode |
| net.ssdp.client | network/discovery | D | net.ssdp.wire net.udp.socket net.udp.listener | network | Discover |
| net.snmp.keys | network/management/snmp | D | bytes.hash.operations | pure | Localize |
| net.snmp.wire | network/management/snmp | D | crypto.mac text.units bytes.fixed crypto.compare | pure | Encode Decode Reply Notification Accept |
| net.snmp.listener | network/management/snmp | D | net.snmp.wire net.udp.listener | scope | Receive |
| net.snmp.agent | network/management/snmp | D | net.snmp.wire net.udp.socket | network | Exchange Discover Synchronize Walk |
| net.netconf.wire | network/management/netconf | D | bytes.fixed formats.xml.document formats.xml.query formats.xml.write text.show text.units text.words | pure | Frame Unframe Negotiate Hello Request Reply |
| net.netconf.events | network/management/netconf | D | net.netconf.wire time.timestamp.wire | pure | Subscription Notification |
| net.netconf.channel | network/management/netconf | D | net.netconf.wire | scope | Call Receive |
| net.netconf.session | network/management/netconf | D | net.netconf.channel net.netconf.events net.ssh.channel net.ssh.stream io.reader | network | WithClient |
| net.restconf.wire | network/management/restconf | D | formats.json.document formats.json.interchange formats.xml.document formats.xml.query uri.parts uri.fields text.join text.search text.units text.words text.unicode | pure | Path Request Reply |
| net.restconf.exchange | network/management/restconf | D | net.restconf.wire io.read http.exchange | exchange | Call |
| net.tftp.wire | network/transfer/tftp | C | text.units text.fields text.join | pure | Encode Decode Netascii Local Negotiate |
| net.tftp.client | network/transfer/tftp | C | net.tftp.wire | network | Download Upload |
| net.ftp.wire | network/transfer/ftp | D | text.units text.fields text.search text.join | pure | Command Reply Passive Features Listing Entry |
| net.ftp.plain | network/transfer/ftp | D | net.ftp.wire io.bytes io.reader io.read task.using | network | Transfer WithClient |
| net.ftp.tls | network/transfer/ftp | D | net.ftp.wire io.bytes io.reader io.read task.using | secure | TransferTls WithTls |
| net.ftp.session | network/transfer/ftp | D | - | scope | Call |
| net.nfs.wire | network/filesystems/nfs | D | text.units bytes.fixed | pure | Request Frame Unframe Reply |
| net.nfs.tcp | network/filesystems/nfs | D | net.nfs.wire net.client io.bytes io.reader | network | OverTcp |
| net.nfs.udp | network/filesystems/nfs | D | net.nfs.wire net.udp.socket | network | OverUdp |
| net.nfs.session | network/filesystems/nfs | D | net.nfs.tcp task.using | network | WithConnection |
| net.nfs.channel | network/filesystems/nfs | D | - | scope | Call Read Write List |
| net.smb.wire | network/filesystems/smb | D | crypto.mac text.units text.search text.utf16.codec crypto.compare | pure | Request Frame Unframe Reply |
| net.smb.session | network/filesystems/smb | D | net.client io.reader | network | WithConnection |
| net.smb.channel | network/filesystems/smb | D | net.smb.wire io.bytes io.reader | scope | Call |
| net.smb.share | network/filesystems/smb | D | net.smb.session net.smb.channel task.using | network | WithShare |
| net.ssh.wire | network/remote/ssh | D | - | pure | Proposal CheckProposal |
| net.ssh.channel | network/remote/ssh | D | net.client io.bytes io.reader io.read crypto.signatures crypto.entropy.bytes task.using net.ssh.wire text.units crypto.compare bytes.hash.operations | network | Execute WithSubsystem WithShell |
| net.raft.consensus | network/coordination/raft | D | bytes.fixed | pure | Start Tick Receive Propose ReadIndex Reconfigure Compact Encode Decode |
| net.membership.probes | network/coordination/membership | D | bytes.fixed | pure | Start Admit Leave Probe Tick Receive Encode Decode |
| net.membership.schedule | network/coordination/membership | D | net.membership.probes math.random.sampling | pure | Schedule |
| net.ssh.stream | network/remote/ssh | D | net.ssh.channel | scope | Send Receive EndInput Resize |
| net.sftp.wire | network/remote/sftp | D | net.ssh.wire text.units | pure | Request Reply |
| net.sftp.session | network/remote/sftp | D | net.ssh.channel net.ssh.stream net.sftp.wire io.reader | network | WithClient |
| net.sftp.file | network/remote/sftp | D | net.sftp.wire net.ssh.stream io.reader | scope | Call Get Put |
| net.quic.integer | network/quic | D | bytes.fixed | pure | EncodeInteger DecodeInteger |
| net.quic.wire | network/quic | D | net.quic.integer bytes.fixed | pure | Inspect |
| net.quic.stream | network/quic | C | - | network | Exchange |
| net.proxy.wire | network/proxy | C | net.address text.units bytes.fixed math.number.convert | pure | Greeting Request Reply Datagram DecodeDatagram Login |
| net.proxy.http | network/proxy | D | http.auth.codec http.v1.codec net.address text.show text.units | pure | HttpRequest |
| net.proxy.tunnel | network/proxy | D | net.proxy.wire net.proxy.http net.client io.reader io.bytes http.v1.codec | network | WithTunnel |
| net.proxy.association | network/proxy | D | net.proxy.wire io.reader io.bytes | network | WithRelay |
| net.proxy.relay | network/proxy | D | net.proxy.wire net.udp.listener | scope | Send Receive |

## Real-time protocol limits

The [realtime guide](../guides/network/realtime.md) and [telephony guide](../guides/network/telephony.md) describe how to compose these profiles. Stage D covers the listed operations. Applications supply the transport, trust decisions and clock readings.

- `std.realtime.stun` accepts up to 256 ordinary attributes. The aligned body including integrity and fingerprint trailers fits in 65,532 bytes. [RFC 8489](https://www.rfc-editor.org/rfc/rfc8489.html) defines the framing. `Transact` correlates a reply. Call `Decode` with the required credentials before using it.
- `std.realtime.turn` uses the [RFC 8656](https://www.rfc-editor.org/rfc/rfc8656.html) channel range 0x4000–0x4fff. An active channel binding still needs a live IP permission and allocation.
- `std.realtime.ice` retains at most 100 compatible pairs from up to 4,096 combinations. Triggered checks also respect the 256 remote candidate limit. See [RFC 8445](https://www.rfc-editor.org/rfc/rfc8445.html).
- `std.realtime.icesdp` checks numeric addresses against any declared family and bounds the selected remote list at 256 entries. See [RFC 8839](https://www.rfc-editor.org/rfc/rfc8839.html).
- `std.realtime.jsep` applies a candidate to the indicated media section and checks the supplied generation. An exact replay before the end marker leaves SDP unchanged. See [RFC 9429](https://www.rfc-editor.org/rfc/rfc9429.html).
- `std.realtime.webrtc` implements [RFC 7983](https://www.rfc-editor.org/rfc/rfc7983.html) first-byte dispatch. Readiness depends on verified fingerprints and the active data and media transports.
- `std.realtime.dcep` uses two independent unsigned 16-bit UTF-8 byte lengths in [RFC 8832](https://www.rfc-editor.org/rfc/rfc8832.html) OPEN messages. The decoder rejects unknown channel types and extra bytes.
- `std.realtime.datachannel` requires reliable ordered delivery for DCEP. Out-of-band negotiation skips OPEN. See [RFC 8831](https://www.rfc-editor.org/rfc/rfc8831.html) and [RFC 8864](https://www.rfc-editor.org/rfc/rfc8864.html).
- `std.realtime.sip` emits at most 16 MiB including headers. Datagram parsing consumes the entire input. Stream reading preserves the remainder. See [RFC 3261](https://www.rfc-editor.org/rfc/rfc3261.html) and [RFC 6026](https://www.rfc-editor.org/rfc/rfc6026.html).
- `std.realtime.sipws` requires an offered and selected `sip` subprotocol and one complete SIP message per WebSocket message. See [RFC 7118](https://www.rfc-editor.org/rfc/rfc7118.html).

Run the [boundary cases](../../../library/tests/cases/network/realtime-contracts.hap), [SIP transactions](../../../library/tests/cases/network/sip.hap), [wire fixtures](../../../library/tests/fixtures/network/realtime.hap) and [byte enumeration tests](../../../compiler/tests/app/realtime_contracts_test.go). <!-- checkout -->

## Correlation and authority

Datagram replies use a sender-specific borrowed operation. An optional fixed send address is independent of every received message. A passive transfer may select a port only within the configured range on the control peer. TFTP pins the first same-host transfer ID. Neither service discovery nor a decoded file handle opens a connection. SSH requires an explicit host pin and entropy. SFTP and NETCONF retain their readers only for the authenticated subsystem scope.

Raft and membership accept a clock value and return messages to send. Persist Raft state before issuing dependent replies. A liveness observation never changes the consensus electorate.

## Example · Leave a partial frame buffered

```hapanta
"Wait for the rest of a TCP DNS message" ⊨
    prefix ← 0u8‿12u8‿0u8‿1u8
    ⟨need: n⟩ ↞ std.net.dns.Unframe prefix
    n = 10
```
