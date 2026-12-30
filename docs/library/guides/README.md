# Library guides by task

[Library](../README.md) · [Module index](../modules.md) · [Package index](../packages.md)

Choose a task below. Each folder matches a group in the package index. For example, [web/http.md](web/http.md) covers HTTP messages and links to the [web packages](../packages.md#web) that implement them.

[Values and data](#values-and-data) · [Applications and storage](#applications-and-storage) · [Communication and identity](#communication-and-identity)

## Values and data

| Task | Guide or module family |
| --- | --- |
| Join batches, sum windows or restore missing values | [Arrays](core/arrays.md) |
| Search, select, enumerate or compare sequences | [Algorithms](../modules.md#algorithm) |
| Store keys, counts, ordered values or bounded histories | [Collections](core/collections.md) |
| Index ranges and text, branch snapshots or summarize streams | [Indexes and streaming summaries](core/indexes.md) |
| Solve systems, analyze samples or transform signals | [Scientific computing](math/scientific.md) |
| Differentiate a graph, push tangents or pull weights back | [Automatic differentiation](math/autodiff.md) |
| Split data, fit transformations and evaluate a classifier | [Preparing and evaluating data](ml/evaluation.md) |
| Fit regressors, classify observations or find structure | [Fitting models](ml/models.md) |
| Train parameters and apply spatial filters | [Training and tensors](ml/training.md) |
| Exchange model graphs, numeric arrays and quantized blocks | [ONNX, SafeTensors and GGUF](formats/models.md) |
| Find routes, schedule dependencies, optimize networks or search points | [Graphs and spatial indexes](math/graphs.md) |
| Align tables, exchange columns or scan datasets | [Data engineering](data/engineering.md) |
| Exchange documents, typeset text or query markup | [Publishing and markup](formats/publishing.md) |
| Read JSON, CSV, XML, YAML, CBOR, XDR or GeoJSON | [Data interchange](formats/interchange.md) |
| Read Java properties and combine configuration layers | [Properties](formats/properties.md) |
| Parse source, search documents or convert legacy encodings | [Language tools](text/languages.md) |
| Match patterns, compare strings or wrap terminal text | [Text processing](text/processing.md) |
| Convert bytes, construct UUIDs and expand URI templates | [Encodings and identifiers](formats/encodings.md) |
| Parse timestamps and zone files or exchange calendars | [Dates, calendars and network time](time/calendars.md) |
| Compress and expand byte vectors | [Compression](compression/codecs.md) |
| Process named image arrays, draw shapes and exchange textures | [Pixels and image processing](media/pixels.md) |
| Inspect or convert images, audio and media containers | [Media formats](media/formats.md) |
| Process PCM, read video tracks, shape text and draw meshes | [Audio, video and graphics](media/audiovisual.md) |

## Applications and storage

| Task | Guide or module family |
| --- | --- |
| Supply a clock, directory, listener, window or process handle | [Launch profiles and grants](application/host.md) |
| Run unit, integration and system tests or publish JUnit results | [Testing](development/testing.md) |
| Fuzz a target, replay state transitions and measure work | [Developer tools](development/tools.md) |
| Pack or extract ZIP, TAR, CPIO and 7z files | [Archive operations](system/operations.md#stdioarchive) |
| Work with files, child processes and shutdown | [System operations](system/operations.md) |
| Read registers, inspect building automation devices or browse UA nodes | [Modbus, BACnet/IP and OPC UA](system/industrial.md) |
| Assemble API modules, probes and paginated responses | [Web services](web/backend.md) |
| Create routes, forms and pages | [Web applications](../modules.md#web) |
| Build and theme a desktop window or browser page | [User interfaces](ui/interfaces.md) |
| Create a keyboard-driven terminal app and test it without a display | [Terminal interfaces](ui/terminal.md) |
| Plan a schema, inspect a queue or recover a store | [Storage and recovery](storage/recovery.md) |
| Select a database, broker or RPC provider | [Provider contracts](messaging/brokers.md#provider-contracts) |
| Transport Syslog messages, export flows or sample packets | [Telemetry and observability](network/telemetry.md) |
| Serve a metrics scrape or export traces, logs and measurements | [Prometheus and OTLP](application/observability.md) |
| Inspect installed bindings and reference data | [Source, platform and data](../sources.md) |

## Communication and identity

| Task | Guide |
| --- | --- |
| Encode packets, use DNS or connect to a proxy | [Internet protocols](network/protocols.md) |
| Bind UDP, join multicast groups, discover services or prepare DHCP leases | [Local networking, DNS-SD, SSDP and DHCP](network/local.md) |
| Run a remote command or transfer files | [SSH, SFTP, FTP, FTPS and TFTP](network/remote.md) |
| Work with remote file handles and shares | [NFS and SMB](network/filesystems.md) |
| Inspect variables and configure managed devices | [SNMP, NETCONF and RESTCONF](network/management.md) |
| Replicate a log, probe peers or detect failures | [Raft and membership](network/coordination.md) |
| Exchange structured calls and streaming replies | [Thrift, Cap’n Proto and Connect RPC](messaging/rpc.md) |
| Read HTTP messages, manage cookies and caches or upgrade to WebSocket | [Web protocols](web/http.md) |
| Sign requests, retire API versions or exchange encrypted messages | [Advanced HTTP](web/advanced-http.md) |
| Manage remote resources, versions and access controls | [Advanced WebDAV](web/webdav.md) |
| Send mail, parse MIME or route IRC events | [Email and messaging](messaging/mail.md) |
| Deliver chat messages and resume an event stream | [XMPP and Matrix](messaging/chat.md) |
| Exchange sensor readings over CoAP | [CoAP and SenML](network/iot.md) |
| Prepare ICE connectivity checks and negotiate WebRTC sessions | [Real-time communication](network/realtime.md) |
| Drive a call transaction and protect media packets | [SIP and SRTP](network/telephony.md) |
| Work with HLS playlists, RTSP sessions, SDP and RTP | [Audio and video streaming](media/streaming.md) |
| Verify tokens, encrypt messages or check one-time passwords | [Authentication and authorization](security/authorization.md) |
| Discover OAuth endpoints, register clients and use device grants or DPoP | [Advanced OAuth](security/advanced-oauth.md) |
| Inspect PEM and PKCS #8 or validate a certificate path | [Certificates and key formats](security/certificates.md) |
| Search directories and exchange LDIF | [LDAP directory services](directory/ldap.md) |
| Provision users and groups or verify change events | [Enterprise identity with SCIM](directory/scim.md) |
| Exchange contacts, calendars and DAV changes | [Contacts and synchronization](formats/contacts.md) |
