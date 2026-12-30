# Standard library reference

[Library](README.md) · [All modules](modules.md) · [Guides by task](guides/README.md)

Follow a name under **Examples** to see a call in the checkout. The third field of each member in the package’s `public.def` gives its [stage](catalog/README.md#stages). <!-- checkout -->

Search for a fully qualified name or a word in its description. Each module links to its installed equations. Quoted values in a call select a particular equation. Other argument names stand for values you supply. For example, in `width std.array.Windows xs`, replace `width` with `2` and `xs` with `10‿11‿12`.

`⎕` performs a request. Leave it off to build the request for later. Direct access describes the operation itself. A callback may need additional capabilities. The stage groups related contracts by dependency order.

[Stage definitions and contract dependencies](catalog/README.md#stages) <!-- checkout -->

<!-- stdlib:reference -->

Browse **2785 names in 559 modules**.

[std.algorithm.alignment](#stdalgorithmalignment) · [std.algorithm.combinatorics](#stdalgorithmcombinatorics) · [std.algorithm.diff](#stdalgorithmdiff) · [std.algorithm.search](#stdalgorithmsearch)

[std.algorithm.select](#stdalgorithmselect) · [std.app](#stdapp) · [std.app.cache](#stdappcache) · [std.app.cli](#stdappcli)

[std.app.config](#stdappconfig) · [std.app.deployment](#stdappdeployment) · [std.app.discovery](#stdappdiscovery) · [std.app.feature](#stdappfeature)

[std.app.idempotency](#stdappidempotency) · [std.app.jobs](#stdappjobs) · [std.app.outbox](#stdappoutbox) · [std.app.pool](#stdapppool)

[std.app.process](#stdappprocess) · [std.app.ratelimit](#stdappratelimit) · [std.app.resilience](#stdappresilience) · [std.app.schedule](#stdappschedule)

[std.app.workflow](#stdappworkflow) · [std.array](#stdarray) · [std.array.mask](#stdarraymask) · [std.auth](#stdauth)

[std.auth.access](#stdauthaccess) · [std.auth.dpop](#stdauthdpop) · [std.auth.hotp](#stdauthhotp) · [std.auth.kerberos](#stdauthkerberos)

[std.auth.oauth](#stdauthoauth) · [std.auth.oidc](#stdauthoidc) · [std.auth.saml](#stdauthsaml) · [std.auth.totp](#stdauthtotp)

[std.auth.webauthn](#stdauthwebauthn) · [std.bytes](#stdbytes) · [std.bytes.hash](#stdbyteshash) · [std.calendar](#stdcalendar)

[std.calendar.icalendar](#stdcalendaricalendar) · [std.calendar.jcal](#stdcalendarjcal) · [std.calendar.jscalendar](#stdcalendarjscalendar) · [std.calendar.xcal](#stdcalendarxcal)

[std.cbor](#stdcbor) · [std.cbor.array](#stdcborarray) · [std.cbor.cddl](#stdcborcddl) · [std.cbor.date](#stdcbordate)

[std.cbor.ip](#stdcborip) · [std.cbor.oid](#stdcboroid) · [std.cbor.problem](#stdcborproblem) · [std.cbor.storage](#stdcborstorage)

[std.cbor.time](#stdcbortime) · [std.coap](#stdcoap) · [std.coap.block](#stdcoapblock) · [std.coap.client](#stdcoapclient)

[std.coap.directory](#stdcoapdirectory) · [std.coap.freshness](#stdcoapfreshness) · [std.coap.group](#stdcoapgroup) · [std.coap.link](#stdcoaplink)

[std.coap.observe](#stdcoapobserve) · [std.coap.oscore](#stdcoaposcore) · [std.coap.reliable](#stdcoapreliable) · [std.coap.token](#stdcoaptoken)

[std.collections.bimap](#stdcollectionsbimap) · [std.collections.bitset](#stdcollectionsbitset) · [std.collections.bloom](#stdcollectionsbloom) · [std.collections.cache](#stdcollectionscache)

[std.collections.deque](#stdcollectionsdeque) · [std.collections.fenwick](#stdcollectionsfenwick) · [std.collections.heap](#stdcollectionsheap) · [std.collections.hyperloglog](#stdcollectionshyperloglog)

[std.collections.intervaltree](#stdcollectionsintervaltree) · [std.collections.map](#stdcollectionsmap) · [std.collections.multimap](#stdcollectionsmultimap) · [std.collections.multiset](#stdcollectionsmultiset)

[std.collections.ordered](#stdcollectionsordered) · [std.collections.persistent](#stdcollectionspersistent) · [std.collections.quantile](#stdcollectionsquantile) · [std.collections.ring](#stdcollectionsring)

[std.collections.rope](#stdcollectionsrope) · [std.collections.segmenttree](#stdcollectionssegmenttree) · [std.collections.set](#stdcollectionsset) · [std.collections.sketch](#stdcollectionssketch)

[std.collections.spatial](#stdcollectionsspatial) · [std.collections.suffix](#stdcollectionssuffix) · [std.collections.trie](#stdcollectionstrie) · [std.collections.unionfind](#stdcollectionsunionfind)

[std.compress](#stdcompress) · [std.compress.brotli](#stdcompressbrotli) · [std.compress.bzip2](#stdcompressbzip2) · [std.compress.deflate](#stdcompressdeflate)

[std.compress.gzip](#stdcompressgzip) · [std.compress.lz4](#stdcompresslz4) · [std.compress.lzma](#stdcompresslzma) · [std.compress.sharedbrotli](#stdcompresssharedbrotli)

[std.compress.snappy](#stdcompresssnappy) · [std.compress.xz](#stdcompressxz) · [std.compress.zlib](#stdcompresszlib) · [std.compress.zstd](#stdcompresszstd)

[std.contacts.jcard](#stdcontactsjcard) · [std.contacts.jscontact](#stdcontactsjscontact) · [std.contacts.vcard](#stdcontactsvcard) · [std.contacts.xcard](#stdcontactsxcard)

[std.crypto](#stdcrypto) · [std.crypto.entropy](#stdcryptoentropy) · [std.crypto.est](#stdcryptoest) · [std.crypto.pem](#stdcryptopem)

[std.crypto.pkcs8](#stdcryptopkcs8) · [std.crypto.secret](#stdcryptosecret) · [std.crypto.x509](#stdcryptox509) · [std.data.dataset](#stddatadataset)

[std.data.missing](#stddatamissing) · [std.data.pipeline](#stddatapipeline) · [std.data.query](#stddataquery) · [std.data.schema](#stddataschema)

[std.data.table](#stddatatable) · [std.data.uuid](#stddatauuid) · [std.data.window](#stddatawindow) · [std.dav](#stddav)

[std.dav.acl](#stddavacl) · [std.dav.caldav](#stddavcaldav) · [std.dav.carddav](#stddavcarddav) · [std.dav.discovery](#stddavdiscovery)

[std.dav.order](#stddavorder) · [std.dav.sync](#stddavsync) · [std.dav.version](#stddavversion) · [std.dev.analysis](#stddevanalysis)

[std.dev.bench](#stddevbench) · [std.dev.contract](#stddevcontract) · [std.dev.coordinates](#stddevcoordinates) · [std.dev.coverage](#stddevcoverage)

[std.dev.debug](#stddevdebug) · [std.dev.expect](#stddevexpect) · [std.dev.fixture](#stddevfixture) · [std.dev.frames](#stddevframes)

[std.dev.fuzz](#stddevfuzz) · [std.dev.lint](#stddevlint) · [std.dev.memory](#stddevmemory) · [std.dev.message](#stddevmessage)

[std.dev.mutation](#stddevmutation) · [std.dev.peer](#stddevpeer) · [std.dev.profile](#stddevprofile) · [std.dev.replay](#stddevreplay)

[std.dev.sbom](#stddevsbom) · [std.dev.semver](#stddevsemver) · [std.dev.sources](#stddevsources) · [std.dev.spdx](#stddevspdx)

[std.dev.test](#stddevtest) · [std.encoding.base32](#stdencodingbase32) · [std.encoding.punycode](#stdencodingpunycode) · [std.formats.arrow](#stdformatsarrow)

[std.formats.asn1](#stdformatsasn1) · [std.formats.avro](#stdformatsavro) · [std.formats.bson](#stdformatsbson) · [std.formats.capnp](#stdformatscapnp)

[std.formats.css](#stdformatscss) · [std.formats.csv](#stdformatscsv) · [std.formats.docx](#stdformatsdocx) · [std.formats.dotenv](#stdformatsdotenv)

[std.formats.edn](#stdformatsedn) · [std.formats.epub](#stdformatsepub) · [std.formats.flatbuffers](#stdformatsflatbuffers) · [std.formats.gguf](#stdformatsgguf)

[std.formats.hcl](#stdformatshcl) · [std.formats.hdf5](#stdformatshdf5) · [std.formats.html](#stdformatshtml) · [std.formats.ini](#stdformatsini)

[std.formats.ion](#stdformatsion) · [std.formats.json](#stdformatsjson) · [std.formats.json5](#stdformatsjson5) · [std.formats.jsonc](#stdformatsjsonc)

[std.formats.jsonschema](#stdformatsjsonschema) · [std.formats.latex](#stdformatslatex) · [std.formats.markdown](#stdformatsmarkdown) · [std.formats.mat](#stdformatsmat)

[std.formats.msgpack](#stdformatsmsgpack) · [std.formats.ndjson](#stdformatsndjson) · [std.formats.netcdf](#stdformatsnetcdf) · [std.formats.npy](#stdformatsnpy)

[std.formats.npz](#stdformatsnpz) · [std.formats.odp](#stdformatsodp) · [std.formats.ods](#stdformatsods) · [std.formats.odt](#stdformatsodt)

[std.formats.onnx](#stdformatsonnx) · [std.formats.orc](#stdformatsorc) · [std.formats.parquet](#stdformatsparquet) · [std.formats.pdf](#stdformatspdf)

[std.formats.plist](#stdformatsplist) · [std.formats.pptx](#stdformatspptx) · [std.formats.properties](#stdformatsproperties) · [std.formats.protobuf](#stdformatsprotobuf)

[std.formats.rtf](#stdformatsrtf) · [std.formats.safetensors](#stdformatssafetensors) · [std.formats.sbe](#stdformatssbe) · [std.formats.senml](#stdformatssenml)

[std.formats.thrift](#stdformatsthrift) · [std.formats.toml](#stdformatstoml) · [std.formats.xdr](#stdformatsxdr) · [std.formats.xlsx](#stdformatsxlsx)

[std.formats.xml](#stdformatsxml) · [std.formats.yaml](#stdformatsyaml) · [std.geo.json](#stdgeojson) · [std.geo.sequence](#stdgeosequence)

[std.geo.uri](#stdgeouri) · [std.graph](#stdgraph) · [std.graph.centrality](#stdgraphcentrality) · [std.graph.components](#stdgraphcomponents)

[std.graph.dag](#stdgraphdag) · [std.graph.flow](#stdgraphflow) · [std.graph.matching](#stdgraphmatching) · [std.graph.path](#stdgraphpath)

[std.graph.spatial](#stdgraphspatial) · [std.graph.traversal](#stdgraphtraversal) · [std.graph.tree](#stdgraphtree) · [std.graphics.camera](#stdgraphicscamera)

[std.graphics.canvas](#stdgraphicscanvas) · [std.graphics.font](#stdgraphicsfont) · [std.graphics.layout](#stdgraphicslayout) · [std.graphics.mesh](#stdgraphicsmesh)

[std.graphics.render](#stdgraphicsrender) · [std.graphics.shader](#stdgraphicsshader) · [std.graphics.texture](#stdgraphicstexture) · [std.graphics.vector](#stdgraphicsvector)

[std.hardware.bacnet](#stdhardwarebacnet) · [std.hardware.bluetooth](#stdhardwarebluetooth) · [std.hardware.can](#stdhardwarecan) · [std.hardware.gpio](#stdhardwaregpio)

[std.hardware.hid](#stdhardwarehid) · [std.hardware.i2c](#stdhardwarei2c) · [std.hardware.modbus](#stdhardwaremodbus) · [std.hardware.opcua](#stdhardwareopcua)

[std.hardware.serial](#stdhardwareserial) · [std.hardware.spi](#stdhardwarespi) · [std.hardware.usb](#stdhardwareusb) · [std.http](#stdhttp)

[std.http.altsvc](#stdhttpaltsvc) · [std.http.auth](#stdhttpauth) · [std.http.bhttp](#stdhttpbhttp) · [std.http.cache](#stdhttpcache)

[std.http.cookie](#stdhttpcookie) · [std.http.digest](#stdhttpdigest) · [std.http.hpack](#stdhttphpack) · [std.http.link](#stdhttplink)

[std.http.linktemplate](#stdhttplinktemplate) · [std.http.metadata](#stdhttpmetadata) · [std.http.multipart](#stdhttpmultipart) · [std.http.ohttp](#stdhttpohttp)

[std.http.prefer](#stdhttpprefer) · [std.http.priority](#stdhttppriority) · [std.http.problem](#stdhttpproblem) · [std.http.qpack](#stdhttpqpack)

[std.http.signature](#stdhttpsignature) · [std.http.status](#stdhttpstatus) · [std.http.structured](#stdhttpstructured) · [std.http.v1](#stdhttpv1)

[std.http.v2](#stdhttpv2) · [std.http.v3](#stdhttpv3) · [std.image](#stdimage) · [std.image.color](#stdimagecolor)

[std.image.compose](#stdimagecompose) · [std.image.features](#stdimagefeatures) · [std.image.filter](#stdimagefilter) · [std.image.histogram](#stdimagehistogram)

[std.image.morphology](#stdimagemorphology) · [std.image.transform](#stdimagetransform) · [std.io](#stdio) · [std.io.archive](#stdioarchive)

[std.io.console](#stdioconsole) · [std.io.cpio](#stdiocpio) · [std.io.fs](#stdiofs) · [std.io.path](#stdiopath)

[std.io.sevenzip](#stdiosevenzip) · [std.io.tar](#stdiotar) · [std.ipc.bus](#stdipcbus) · [std.ipc.local](#stdipclocal)

[std.ipc.pipe](#stdipcpipe) · [std.ipc.queue](#stdipcqueue) · [std.ipc.rpc](#stdipcrpc) · [std.ipc.semaphore](#stdipcsemaphore)

[std.ipc.shared](#stdipcshared) · [std.jmap](#stdjmap) · [std.jmap.blob](#stdjmapblob) · [std.jmap.client](#stdjmapclient)

[std.jmap.mail](#stdjmapmail) · [std.jmap.sharing](#stdjmapsharing) · [std.jose.jwa](#stdjosejwa) · [std.jose.jwe](#stdjosejwe)

[std.jose.jwk](#stdjosejwk) · [std.jose.jws](#stdjosejws) · [std.jose.jwt](#stdjosejwt) · [std.ldap](#stdldap)

[std.ldap.auth](#stdldapauth) · [std.ldap.client](#stdldapclient) · [std.ldap.dn](#stdldapdn) · [std.ldap.filter](#stdldapfilter)

[std.ldap.ldif](#stdldapldif) · [std.ldap.match](#stdldapmatch) · [std.ldap.schema](#stdldapschema) · [std.ldap.url](#stdldapurl)

[std.mail](#stdmail) · [std.mail.aggregate](#stdmailaggregate) · [std.mail.authresults](#stdmailauthresults) · [std.mail.dkim](#stdmaildkim)

[std.mail.dmarc](#stdmaildmarc) · [std.mail.failure](#stdmailfailure) · [std.mail.imap](#stdmailimap) · [std.mail.mediatype](#stdmailmediatype)

[std.mail.mime](#stdmailmime) · [std.mail.mtasts](#stdmailmtasts) · [std.mail.pop3](#stdmailpop3) · [std.mail.smtp](#stdmailsmtp)

[std.mail.spf](#stdmailspf) · [std.mail.submission](#stdmailsubmission) · [std.mail.tlsrpt](#stdmailtlsrpt) · [std.mail.unsubscribe](#stdmailunsubscribe)

[std.math](#stdmath) · [std.math.autodiff](#stdmathautodiff) · [std.math.combinatorics](#stdmathcombinatorics) · [std.math.complex](#stdmathcomplex)

[std.math.constraint](#stdmathconstraint) · [std.math.decimal](#stdmathdecimal) · [std.math.differentiate](#stdmathdifferentiate) · [std.math.distribution](#stdmathdistribution)

[std.math.fft](#stdmathfft) · [std.math.finiteelement](#stdmathfiniteelement) · [std.math.geometry](#stdmathgeometry) · [std.math.integrate](#stdmathintegrate)

[std.math.interpolate](#stdmathinterpolate) · [std.math.interval](#stdmathinterval) · [std.math.linalg](#stdmathlinalg) · [std.math.linearprogram](#stdmathlinearprogram)

[std.math.montecarlo](#stdmathmontecarlo) · [std.math.number](#stdmathnumber) · [std.math.numbertheory](#stdmathnumbertheory) · [std.math.ode](#stdmathode)

[std.math.optimize](#stdmathoptimize) · [std.math.pde](#stdmathpde) · [std.math.polynomial](#stdmathpolynomial) · [std.math.precision](#stdmathprecision)

[std.math.quaternion](#stdmathquaternion) · [std.math.random](#stdmathrandom) · [std.math.sequence](#stdmathsequence) · [std.math.signal](#stdmathsignal)

[std.math.sparse](#stdmathsparse) · [std.math.special](#stdmathspecial) · [std.math.stats](#stdmathstats) · [std.math.symbolic](#stdmathsymbolic)

[std.math.timeseries](#stdmathtimeseries) · [std.math.units](#stdmathunits) · [std.math.wavelet](#stdmathwavelet) · [std.media.aac](#stdmediaaac)

[std.media.aiff](#stdmediaaiff) · [std.media.ambisonics](#stdmediaambisonics) · [std.media.audio](#stdmediaaudio) · [std.media.avi](#stdmediaavi)

[std.media.avif](#stdmediaavif) · [std.media.bmp](#stdmediabmp) · [std.media.capture](#stdmediacapture) · [std.media.cur](#stdmediacur)

[std.media.dds](#stdmediadds) · [std.media.devices](#stdmediadevices) · [std.media.ebml](#stdmediaebml) · [std.media.exif](#stdmediaexif)

[std.media.exr](#stdmediaexr) · [std.media.fits](#stdmediafits) · [std.media.flac](#stdmediaflac) · [std.media.gif](#stdmediagif)

[std.media.gltf](#stdmediagltf) · [std.media.hdr](#stdmediahdr) · [std.media.heif](#stdmediaheif) · [std.media.hls](#stdmediahls)

[std.media.ico](#stdmediaico) · [std.media.id3](#stdmediaid3) · [std.media.jpeg](#stdmediajpeg) · [std.media.jxl](#stdmediajxl)

[std.media.ktx](#stdmediaktx) · [std.media.ktx2](#stdmediaktx2) · [std.media.matroska](#stdmediamatroska) · [std.media.movie](#stdmediamovie)

[std.media.mp3](#stdmediamp3) · [std.media.mpegts](#stdmediampegts) · [std.media.obj](#stdmediaobj) · [std.media.ogg](#stdmediaogg)

[std.media.opus](#stdmediaopus) · [std.media.pbm](#stdmediapbm) · [std.media.pgm](#stdmediapgm) · [std.media.png](#stdmediapng)

[std.media.ppm](#stdmediappm) · [std.media.qoi](#stdmediaqoi) · [std.media.rtp](#stdmediartp) · [std.media.rtsp](#stdmediartsp)

[std.media.sdp](#stdmediasdp) · [std.media.srtp](#stdmediasrtp) · [std.media.svg](#stdmediasvg) · [std.media.tiff](#stdmediatiff)

[std.media.video](#stdmediavideo) · [std.media.vorbis](#stdmediavorbis) · [std.media.wav](#stdmediawav) · [std.media.webp](#stdmediawebp)

[std.media.xmp](#stdmediaxmp) · [std.ml.activation](#stdmlactivation) · [std.ml.classification](#stdmlclassification) · [std.ml.clustering](#stdmlclustering)

[std.ml.decomposition](#stdmldecomposition) · [std.ml.loss](#stdmlloss) · [std.ml.metrics](#stdmlmetrics) · [std.ml.optimizer](#stdmloptimizer)

[std.ml.preprocessing](#stdmlpreprocessing) · [std.ml.regression](#stdmlregression) · [std.ml.tensor](#stdmltensor) · [std.ml.validation](#stdmlvalidation)

[std.net](#stdnet) · [std.net.amqp](#stdnetamqp) · [std.net.amqp091](#stdnetamqp091) · [std.net.cdns](#stdnetcdns)

[std.net.dhcpv4](#stdnetdhcpv4) · [std.net.dhcpv6](#stdnetdhcpv6) · [std.net.dns](#stdnetdns) · [std.net.dnssd](#stdnetdnssd)

[std.net.dtls](#stdnetdtls) · [std.net.ftp](#stdnetftp) · [std.net.icmp](#stdneticmp) · [std.net.ip](#stdnetip)

[std.net.ipfix](#stdnetipfix) · [std.net.ipp](#stdnetipp) · [std.net.irc](#stdnetirc) · [std.net.kafka](#stdnetkafka)

[std.net.matrix](#stdnetmatrix) · [std.net.mdns](#stdnetmdns) · [std.net.membership](#stdnetmembership) · [std.net.mqtt](#stdnetmqtt)

[std.net.nats](#stdnetnats) · [std.net.netconf](#stdnetnetconf) · [std.net.nfs](#stdnetnfs) · [std.net.ntp](#stdnetntp)

[std.net.nts](#stdnetnts) · [std.net.printermib](#stdnetprintermib) · [std.net.proxy](#stdnetproxy) · [std.net.psamp](#stdnetpsamp)

[std.net.quic](#stdnetquic) · [std.net.raft](#stdnetraft) · [std.net.restconf](#stdnetrestconf) · [std.net.sftp](#stdnetsftp)

[std.net.smb](#stdnetsmb) · [std.net.snmp](#stdnetsnmp) · [std.net.ssdp](#stdnetssdp) · [std.net.ssh](#stdnetssh)

[std.net.stomp](#stdnetstomp) · [std.net.syslog](#stdnetsyslog) · [std.net.tcp](#stdnettcp) · [std.net.tftp](#stdnettftp)

[std.net.tls](#stdnettls) · [std.net.udp](#stdnetudp) · [std.net.unix](#stdnetunix) · [std.net.xmpp](#stdnetxmpp)

[std.net.zmq](#stdnetzmq) · [std.os](#stdos) · [std.os.device](#stdosdevice) · [std.os.directory](#stdosdirectory)

[std.os.environment](#stdosenvironment) · [std.os.mount](#stdosmount) · [std.os.permission](#stdospermission) · [std.os.power](#stdospower)

[std.os.process](#stdosprocess) · [std.os.resource](#stdosresource) · [std.os.service](#stdosservice) · [std.os.signal](#stdossignal)

[std.os.user](#stdosuser) · [std.parse.ast](#stdparseast) · [std.parse.combinator](#stdparsecombinator) · [std.parse.diagnostic](#stdparsediagnostic)

[std.parse.grammar](#stdparsegrammar) · [std.parse.lexer](#stdparselexer) · [std.parse.peg](#stdparsepeg) · [std.realtime.datachannel](#stdrealtimedatachannel)

[std.realtime.dcep](#stdrealtimedcep) · [std.realtime.ice](#stdrealtimeice) · [std.realtime.icesdp](#stdrealtimeicesdp) · [std.realtime.jsep](#stdrealtimejsep)

[std.realtime.sip](#stdrealtimesip) · [std.realtime.sipws](#stdrealtimesipws) · [std.realtime.stun](#stdrealtimestun) · [std.realtime.turn](#stdrealtimeturn)

[std.realtime.webrtc](#stdrealtimewebrtc) · [std.rpc](#stdrpc) · [std.rpc.capnp](#stdrpccapnp) · [std.rpc.connect](#stdrpcconnect)

[std.rpc.grpc](#stdrpcgrpc) · [std.rpc.jsonrpc](#stdrpcjsonrpc) · [std.rpc.thrift](#stdrpcthrift) · [std.rpc.xmlrpc](#stdrpcxmlrpc)

[std.scim](#stdscim) · [std.scim.events](#stdscimevents) · [std.storage.cassandra](#stdstoragecassandra) · [std.storage.clickhouse](#stdstorageclickhouse)

[std.storage.db](#stdstoragedb) · [std.storage.duckdb](#stdstorageduckdb) · [std.storage.embedded](#stdstorageembedded) · [std.storage.kv](#stdstoragekv)

[std.storage.mongodb](#stdstoragemongodb) · [std.storage.mssql](#stdstoragemssql) · [std.storage.mysql](#stdstoragemysql) · [std.storage.redis](#stdstorageredis)

[std.storage.s3](#stdstorages3) · [std.storage.sql](#stdstoragesql) · [std.storage.sqlite](#stdstoragesqlite) · [std.task](#stdtask)

[std.task.channel](#stdtaskchannel) · [std.task.stream](#stdtaskstream) · [std.telemetry.log](#stdtelemetrylog) · [std.telemetry.metric](#stdtelemetrymetric)

[std.telemetry.otlp](#stdtelemetryotlp) · [std.telemetry.prometheus](#stdtelemetryprometheus) · [std.telemetry.trace](#stdtelemetrytrace) · [std.text](#stdtext)

[std.text.bidi](#stdtextbidi) · [std.text.collation](#stdtextcollation) · [std.text.distance](#stdtextdistance) · [std.text.encoding](#stdtextencoding)

[std.text.format](#stdtextformat) · [std.text.fuzzy](#stdtextfuzzy) · [std.text.glob](#stdtextglob) · [std.text.iregexp](#stdtextiregexp)

[std.text.layout](#stdtextlayout) · [std.text.locale](#stdtextlocale) · [std.text.markup](#stdtextmarkup) · [std.text.regex](#stdtextregex)

[std.text.search](#stdtextsearch) · [std.text.segment](#stdtextsegment) · [std.text.stem](#stdtextstem) · [std.text.template](#stdtexttemplate)

[std.text.transliterate](#stdtexttransliterate) · [std.text.utf16](#stdtextutf16) · [std.text.utf8](#stdtextutf8) · [std.text.width](#stdtextwidth)

[std.time](#stdtime) · [std.time.maildate](#stdtimemaildate) · [std.time.timestamp](#stdtimetimestamp) · [std.time.tzif](#stdtimetzif)

[std.tui](#stdtui) · [std.ui](#stdui) · [std.ui.chart](#stduichart) · [std.ui.desktop](#stduidesktop)

[std.ui.history](#stduihistory) · [std.uri](#stduri) · [std.uri.iri](#stduriiri) · [std.uri.template](#stduritemplate)

[std.uri.urn](#stduriurn) · [std.web.api](#stdwebapi) · [std.web.backend](#stdwebbackend) · [std.web.dom](#stdwebdom)

[std.web.form](#stdwebform) · [std.web.graphql](#stdwebgraphql) · [std.web.middleware](#stdwebmiddleware) · [std.web.openapi](#stdwebopenapi)

[std.web.resource](#stdwebresource) · [std.web.securitytxt](#stdwebsecuritytxt) · [std.web.server](#stdwebserver) · [std.web.session](#stdwebsession)

[std.web.site](#stdwebsite) · [std.web.sse](#stdwebsse) · [std.web.websocket](#stdwebwebsocket)

## std.algorithm.alignment

[Source](../../library/packages/core/algorithms/alignment.hap)

Examples · [Global](../../library/tests/cases/core/alignment.hap#L28) · [Local](../../library/tests/cases/core/alignment.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `pair std.algorithm.alignment.Global options` | B | `pure` | Align complete left and right vectors using exact match, mismatch and nonpositive gap scores. Return alignment with score and paired indices (¯1 means gap), invalid for bad options or limit with the cell count if the grid including its borders exceeds options.limit. |
| `pair std.algorithm.alignment.Local options` | B | `pure` | Align the best contiguous regions with the same options, cell limit and results as Global. The first optimal end in row-major order wins. Score zero gives empty left and right indices. |

## std.algorithm.combinatorics

[Source](../../library/packages/core/algorithms/combinatorics.hap)

Examples · [Combinations](../../library/tests/cases/core/algorithms.hap#L32) · [Permutations](../../library/tests/cases/core/algorithms.hap#L42) · [Product](../../library/tests/cases/core/algorithms.hap#L51) · [At](../../library/tests/cases/core/algorithms.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `k std.algorithm.combinatorics.Combinations xs` | B | `pure` | Return a space with an exact count for k increasing positions of xs, or invalid unless 0 ≤ k ≤ ≢ xs. At selects a zero-based lexicographic row without materializing earlier choices. Equal items keep their positions. |
| `k std.algorithm.combinatorics.Permutations xs` | B | `pure` | Return k-position permutations as a space for At, or invalid if k falls outside 0 through ≢ xs. Positions cannot repeat within a row. Equal items at distinct positions still count as distinct choices. |
| `std.algorithm.combinatorics.Product axes` | B | `pure` | A Cartesian product of boxed vectors, rightmost axis fastest. Skip singleton axes during radix conversion. Each result cell is boxed. |
| `space std.algorithm.combinatorics.At rank` | B | `pure` | Bounds are checked before unranking. A space of size one can have an empty row, for example when choosing zero items. |

## std.algorithm.diff

[Source](../../library/packages/core/algorithms/diff.hap)

Examples · [LCS](../../library/tests/cases/core/alignment.hap#L6) · [Changes](../../library/tests/cases/core/algorithms.hap#L67) · [Apply](../../library/tests/cases/core/algorithms.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `before std.algorithm.diff.LCS after` | B | `pure` | Return one longest common subsequence using the same Hirschberg splits as Changes. Preserve the left vector's element form. |
| `before std.algorithm.diff.Changes after` | B | `pure` | Return a shortest insertion and deletion script for two vectors of the same element form. Each boxed splice gives at (an original index), remove (the expected cells) and insert. Apply checks them in order. |
| `before std.algorithm.diff.Apply edits` | B | `pure` | Apply atomically. Check order, bounds and expected removals before returning the new vector. A conflict names the first failing splice. |

## std.algorithm.search

[Source](../../library/packages/core/algorithms/keysearch.hap)

Examples · [Binary](../../library/tests/cases/core/algorithms.hap#L8) · [UpperBound](../../library/tests/cases/core/algorithms.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `keys std.algorithm.search.Binary probe` | B | `pure` | Return found with the first zero-based ordering tie in ascending keys, or absent. Uses grade order, including signed zeros and NaNs. |
| `keys std.algorithm.search.UpperBound probe` | B | `pure` | Return the insertion index after ties in ascending keys. The result ranges from zero to ≢ keys. Sorting is the caller's responsibility. Use keys ⍋ probe for the lower bound. Signed zeros tie and NaNs sort last. |

## std.algorithm.select

[Source](../../library/packages/core/algorithms/select.hap)

Examples · [Partition](../../library/tests/cases/core/algorithms.hap#L18) · [Nth](../../library/tests/cases/core/algorithms.hap#L22) · [TopK](../../library/tests/cases/core/algorithms.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `keys std.algorithm.select.Partition pivot` | B | `pure` | Return less, equal and greater as zero-based positions in input order. NaNs form a single final group. The source remains in its original order. |
| `rank std.algorithm.select.Nth keys` | B | `pure` | Return found with the value at a zero-based stable ascending rank, or absent outside the vector. Tied values occupy separate ranks. |
| `k std.algorithm.select.TopK keys` | B | `pure` | Return indices for the k greatest keys in stable descending order, or invalid unless 0 ≤ k ≤ ≢ keys. Earlier ties win and NaNs sort last. |

## std.app

[Source](../../library/packages/application/startup/app.hap)

Examples · [Supervise](../../library/tests/cases/application/jobs.hap#L148) · [Healthy](../../tools/starters/templates/backend/repositories/users.hap#L10) · [Unready](../../tools/starters/templates/backend/repositories/users.hap#L11) · [AwaitStop](../../library/tests/cases/application/startup.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.app.Supervise spec` | D | `scope` | Run named application parts together under one lifecycle and a positive drain duration. |
| `std.app.Healthy summary` | D | `pure` | Report a healthy component. Supply only the summary that readiness checks may expose. |
| `std.app.Unready reason` | D | `pure` | Report an unready application component with the reason to expose to readiness checks. |
| `⎕ lifecycle std.app.AwaitStop input` | D | `lifecycle` | Pass unit to wait for a shutdown request on the lifecycle capability. |

## std.app.cache

[Source](../../library/packages/application/caching/appcache.hap)

Examples · [Aside](../../library/tests/cases/application/admission.hap#L82) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ cache std.app.cache.Aside spec` | D | `scope` | Consult the caller's LRU or LFU snapshot. Cache only successful loads. |

## std.app.cli

[Source](../../library/packages/application/startup/cli.hap)

Examples · [Parse](../../library/tests/cases/application/cli.hap#L7) · [Usage](../../library/tests/cases/application/cli.hap#L18) · [Version](../../library/tests/cases/application/cli.hap#L81) · [Command](../../tools/starters/templates/cli/commands/root.hap#L10) · [Group](../../library/tests/cases/application/cli.hap#L24) · [Run](../../tools/starters/templates/cli/commands/root.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `spec std.app.cli.Parse args` | B | `pure` | Parse --name and --name=value tokens up to the first bare --. Keep later tokens as positionals. Report the first option error by its zero-based argument position. |
| `std.app.cli.Usage spec` | B | `pure` | Render the command summary and option spellings for a usage message. |
| `spec std.app.cli.Version env` | D | `pure` | Format --version from a named UTF-8 resource. Return the trimmed version and a help line on success or a diagnostic when the resource is missing or invalid. |
| `std.app.cli.Command spec` | D | `pure` | Declare a named command with its option definitions and request builder. |
| `std.app.cli.Group spec` | D | `pure` | Declare a named command group with its child commands and summary. |
| `⎕ tree std.app.cli.Run args` | D | `scope` | Select the named command, parse its arguments, and perform the selected request. |

## std.app.config

[Source](../../library/packages/application/startup/config.hap)

Examples · [Merge](../../library/tests/cases/application/cli.hap#L37) · [Validate](../../library/tests/cases/application/cli.hap#L39) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `policy std.app.config.Merge layers` | D | `pure` | Merge ordered configuration layers under a first-wins, last-wins, or reject policy and retain source provenance. |
| `schema std.app.config.Validate snapshot` | D | `pure` | Check field presence, forms and layer conflicts before running any cross-field rules. A form alone needs no rules. |

## std.app.deployment

[Source](../../library/packages/system/process/deployment.hap)

Examples · [Locations](../../tools/installer/core/install.hap#L103) · [Stage](../../tools/installer/core/install.hap#L81) · [Place](../../tools/installer/core/install.hap#L19) · [Run](../../tools/installer/core/install.hap#L36) · [Publish](../../tools/installer/core/install.hap#L71) · [Discard](../../tools/installer/core/install.hap#L86) · [AddPath](../../tools/installer/core/install.hap#L75) · [Scan](../../tools/installer/builder.hap#L52) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ deploy std.app.deployment.Locations input` | C | `deploy` | Read the per-user programs directory and the native executable suffix. |
| `⎕ deploy std.app.deployment.Stage input` | C | `deploy` | Create a private sibling stage for a new destination. Return staged with token and absolute directory. |
| `⎕ deploy std.app.deployment.Place input` | C | `deploy` | Write a new relative file under a stage. Supply path, bytes and executable. |
| `⎕ deploy std.app.deployment.Run input` | C | `deploy` | Run an executable placed at the stage root with args and a bounded deadline. |
| `⎕ deploy std.app.deployment.Publish input` | C | `deploy` | Commit the staged tree without replacing an existing entry. |
| `⎕ deploy std.app.deployment.Discard input` | C | `deploy` | Discard an unpublished stage. Successful publication releases it automatically. |
| `⎕ deploy std.app.deployment.AddPath input` | C | `deploy` | Prepend a published directory to the current user search path. |
| `⎕ deploy std.app.deployment.Scan input` | C | `deploy` | Check executable bytes with the host antimalware service on Windows. |

## std.app.discovery

[Source](../../library/packages/application/registry/discovery.hap)

Examples · [Create](../../library/tests/cases/application/admission.hap#L99) · [Register](../../library/tests/cases/application/admission.hap#L101) · [Remove](../../library/tests/cases/application/admission.hap#L104) · [Resolve](../../library/tests/cases/application/admission.hap#L102) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.app.discovery.Create now` | D | `pure` | Maintain separate service and instance names, pruning leases at the deadline. |
| `registry std.app.discovery.Register spec` | D | `pure` | Replace an instance lease and endpoint atomically in the returned snapshot. |
| `registry std.app.discovery.Remove query` | D | `pure` | Withdraw one instance without disturbing another service with the same id. |
| `registry std.app.discovery.Resolve query` | D | `pure` | Supply ⟨service,now⟩ with a nondecreasing integer clock. Return the pruned registry and matching instances in registration order. A lease expires at its deadline. Invalid time or an empty service returns invalid. |

## std.app.feature

[Source](../../library/packages/application/registry/feature.hap)

Examples · [Enabled](../../library/tests/cases/application/admission.hap#L108) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `spec std.app.feature.Enabled subject` | D | `pure` | A disabled flag or explicit exclusion wins. Pin a stable cohort per flag. |

## std.app.idempotency

[Source](../../library/packages/storage/relational/idempotency.hap)

Examples · [Request](../../library/tests/cases/application/transactions.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ db std.app.idempotency.Request spec` | D | `database` | Scope a receipt to a verified actor and operation. Require exactly one nonempty request key, keeping admitted input distinct from the key. |

## std.app.jobs

[Source](../../library/packages/application/jobs/jobs.hap)

Examples · [Task](../../library/tests/cases/application/jobs.hap#L7) · [Every](../../library/tests/cases/application/jobs.hap#L111) · [Enqueue](../../library/tests/cases/application/jobs.hap#L12) · [EnqueueIn](../../library/tests/cases/application/jobs.hap#L55) · [Run](../../library/tests/cases/application/jobs.hap#L15) · [Inspect](../../library/tests/cases/application/jobs.hap#L16) · [Replay](../../library/tests/cases/application/jobs.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.app.jobs.Task spec` | D | `pure` | Describe a job with a nonempty name, positive version, payload form, and request builder. |
| `task std.app.jobs.Every spec` | D | `pure` | Describe a periodic task using period, anchor and missed. The period must be positive in nanoseconds. |
| `⎕ queue std.app.jobs.Enqueue item` | D | `queue` | Persist a versioned job under its task and business key and report the queue result. |
| `⎕ tx std.app.jobs.EnqueueIn item` | D | `database` | Stage a versioned job in the transaction's outbox for publication after commit. |
| `⎕ queue std.app.jobs.Run spec` | D | `queue` | Claim and run due jobs under the configured concurrency and lease limits. Return the worker request itself so a supervisor can preflight it. |
| `⎕ operator std.app.jobs.Inspect filter` | D | `operator` | Read a bounded page of queue states and failed attempts through an operator capability. The extra row proves that a next page exists. Resume after the last visible id. |
| `⎕ operator std.app.jobs.Replay selection` | D | `operator` | Retry a quarantined job through an operator capability and record the required reason. |

## std.app.outbox

[Source](../../library/packages/application/jobs/outbox.hap)

Examples · [Publish](../../library/tests/cases/application/transactions.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ tx std.app.outbox.Publish events` | D | `database` | Stage an ordered batch inside the caller's transaction. Propagate abort to the enclosing transaction if any event cannot be staged. |

## std.app.pool

[Source](../../library/packages/application/admission/pool.hap)

Examples · [With](../../library/tests/cases/application/admission.hap#L88) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ resources std.app.pool.With spec` | D | `scope` | Lend a bounded pool of caller-owned resources. The borrower gets only a scoped operation. No resource handle crosses the lease. |

## std.app.process

[Source](../../library/packages/system/process/process.hap)

Examples · [Arguments](../../tools/starters/templates/cli/terminal/input.hap#L11) · [Run](../../library/tests/fixtures/system/pipes.hap#L43) · [WithPipes](../../library/tests/fixtures/system/connected.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.app.process.Arguments input` | B | `argv` | Pass unit to read arguments in encounter order, excluding the executable and driver flags. |
| `⎕ program std.app.process.Run spec` | C | `spawn` | Run the granted executable once with optional args, environment and stdin bytes. Return captured with exit status, stdout and stderr even on nonzero exit. The default limit is 65,536 bytes per stream and timeoutMs is 10,000. Invalid budgets return range. Launch, deadline and output limit failures return childFailed. A short write is reported. |
| `⎕ program std.app.process.WithPipes spec` | C | `spawn` | Lend read, write, closeInput, wait and terminate to run. Set portVersion to 2 for usage and connect. Supply optional args, environment, processor, limit per stream (0–1 MiB) or streamLimit (0–64 MiB), and timeoutMs (1–3,600,000). Drain output during writes and waits. Revoke on every exit. |

## std.app.ratelimit

[Source](../../library/packages/application/admission/ratelimit.hap)

Examples · [Create](../../library/tests/cases/application/admission.hap#L27) · [Take](../../library/tests/cases/application/admission.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.app.ratelimit.Create spec` | D | `pure` | Choose token, leaky or sliding. Capacity and period are positive integers in requests and caller-defined clock ticks respectively. |
| `s std.app.ratelimit.Take now` | D | `pure` | Take one request at a nondecreasing tick. A denial advances the clock and returns the wait until admission. An accepted leaky request reports the delay before it can be served. |

## std.app.resilience

[Source](../../library/packages/application/admission/resilience.hap)

Examples · [Create](../../library/tests/cases/application/admission.hap#L2) · [Enter](../../library/tests/cases/application/admission.hap#L3) · [Leave](../../library/tests/cases/application/admission.hap#L6) · [Retry](../../library/tests/cases/application/admission.hap#L91) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.app.resilience.Create spec` | D | `pure` | A breaker has a separate bulkhead limit. Epochs fence late completions. |
| `s std.app.resilience.Enter now` | D | `pure` | Admit only one half-open probe. Retain every outstanding bulkhead slot. |
| `s std.app.resilience.Leave result` | D | `pure` | Release exactly once. Only a completion from this epoch affects health. |
| `⎕ std.app.resilience.Retry spec` | D | `scope` | Count the first call in attempts. Retry only an explicit retry result. |

## std.app.schedule

[Source](../../library/packages/application/scheduling/schedule.hap)

Examples · [Cron](../../library/tests/cases/application/admission.hap#L51) · [Next](../../library/tests/cases/application/admission.hap#L53) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.app.schedule.Cron expression` | D | `pure` | Parse five cron fields with English three-letter month and day names. A star in either day field, including a stepped star, requires both days. |
| `rule std.app.schedule.Next spec` | D | `pure` | Search civil minutes strictly after the start, up to 3660 calendar days. |

## std.app.workflow

[Source](../../library/packages/application/workflows/workflow.hap)

Examples · [Run](../../library/tests/cases/application/transactions.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ database std.app.workflow.Run spec` | D | `database` | Replay a bounded sequence from the first step. A committed step's receipt supplies its output on restart. Only the current transaction receives the previous result. A failed step stops the sequence. |

## std.array

[Source](../../library/packages/core/arrays/array.hap)

Examples · [At](../../library/tests/cases/core/arrays.hap#L25) · [Fill](../../library/tests/cases/application/jobs.hap#L160) · [Windows](../../library/tests/cases/core/array_laws.hap#L82) · [Axes](../../library/tests/cases/core/arrays.hap#L16) · [Rename](../../library/tests/cases/core/arrays.hap#L17) · [Permute](../../library/tests/cases/core/arrays.hap#L18) · [Unlabel](../../library/tests/cases/core/arrays.hap#L19) · [Pad](../../library/tests/cases/core/arrays.hap#L30) · [Chunks](../../library/tests/cases/core/array_laws.hap#L10) · [Concat](../../library/tests/cases/core/array_laws.hap#L6) · [Gather](../../library/tests/cases/core/arrays.hap#L12) · [Scatter](../../library/tests/cases/core/arrays.hap#L10) · [RollingSum](../../library/tests/cases/core/array_laws.hap#L22) · [SegmentedSum](../../library/tests/cases/core/array_laws.hap#L25) · [Neighborhoods](../../library/tests/cases/core/array_laws.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `xs std.array.At i` | A | `pure` | Return found with the element at i or absent outside a positional vector. Positions start at zero. Negative indices count from the end. |
| `dims std.array.Fill value` | A | `pure` | Repeat the scalar value to fill a positional shape. Empty dims gives the scalar. Zero extents preserve the form. Negative extents fail. |
| `width std.array.Windows xs` | A | `pure` | Return all contiguous rows of the given width. Width zero gives one empty row per boundary. An oversized width keeps the column count without building indices. |
| `std.array.Axes xs` | A | `pure` | Read the axis labels in dimension order. A positional array has no labels. |
| `names std.array.Rename xs` | A | `pure` | Set one text label per axis without reordering the array cells. |
| `order std.array.Permute xs` | A | `pure` | Reorder axes using a complete permutation of axis labels or positional indices. |
| `std.array.Unlabel xs` | A | `pure` | Remove axis labels while preserving the array shape and data. |
| `std.array.Pad spec` | B | `pure` | Pad items with before and after copies of the scalar fill. Both counts must be nonnegative. |
| `width std.array.Chunks xs` | B | `pure` | Split a vector into boxed chunks of a positive width. The last chunk may be shorter. |
| `std.array.Concat parts` | B | `pure` | Join a vector of boxed arrays along their leading axis, preserving fragment order and trailing axes. No fragments gives an untyped empty. |
| `xs std.array.Gather indices` | B | `pure` | Read a vector in index order and return the first out-of-bounds index if any index is invalid. |
| `xs std.array.Scatter edit` | B | `pure` | Apply indexed replacements to a vector. Reject invalid or duplicate positions before updating any values. |
| `width std.array.RollingSum xs` | B | `pure` | Sum every complete window in linear time. Widen fixed integers before the first addition. |
| `starts std.array.SegmentedSum xs` | B | `pure` | Start a fresh inclusive sum at the first item and at every true flag on the same axis. |
| `std.array.Neighborhoods spec` | B | `pure` | Take one centered, positional window per vector item using clamp, wrap or reflect boundaries. |

## std.array.mask

[Source](../../library/packages/core/arrays/mask.hap)

Examples · [WithMask](../../library/tests/cases/core/array_laws.hap#L59) · [Valid](../../library/tests/cases/core/array_laws.hap#L60) · [Coalesce](../../library/tests/cases/core/array_laws.hap#L62) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.array.mask.WithMask spec` | B | `pure` | Keep only observed items in ravel order. The validity flags must match the item shape and axis labels. Discarded payloads do not affect equality. |
| `std.array.mask.Valid masked` | B | `pure` | Return the original validity flags and axes without unpacking any items. |
| `masked std.array.mask.Coalesce replacement` | B | `pure` | Restore the source shape and labels, filling every invalid position with the supplied value. |

## std.auth

[Source](../../library/packages/security/identity/auth.hap)

Examples · [public](../../tools/starters/templates/backend/service.hap#L12) · [signedIn](../../tools/starters/templates/backend/service.hap#L8) · [Require](../../tools/starters/templates/backend/security/access.hap#L2) · [For](../../library/tests/cases/web/backend.hap#L13) · [All](../../tools/starters/templates/backend/security/access.hap#L6) · [Any](../../library/tests/cases/web/backend.hap#L173) · [SignIn](../../library/tests/cases/web/backend.hap#L57) · [SignOut](../../library/tests/cases/web/backend.hap#L60) · [Current](../../tools/starters/templates/backend/security/access.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.auth.public` | D | `pure` | Allow access without a signed-in principal. Use signedIn to require authentication. |
| `std.auth.signedIn` | D | `pure` | An access policy that admits any authenticated principal. |
| `std.auth.Require right` | D | `pure` | Build a policy requiring a signed-in principal with the exact right. Use 1 to 96 ASCII letters, digits, dots, underscores or hyphens. |
| `std.auth.For spec` | D | `pure` | Require a right on one tenant resource. Supply right and resource, with a path field selector or ⟨fixed: name⟩ of 1 to 512 UTF-8 bytes. The server checks selectors against the route. |
| `std.auth.All policies` | D | `pure` | Require all policies in a nonempty vector. Server policies permit at most 64 items per group and 16 levels including the leaves. |
| `std.auth.Any policies` | D | `pure` | Admit a request when at least one policy in a nonempty vector allows it. Server groups permit up to 64 policies and 16 levels including the leaves. |
| `⎕ identity std.auth.SignIn input` | D | `identity` | Exchange a short-lived proof using the identity grant. Keep the returned session in its request scope. A consumed proof cannot start another session. |
| `⎕ identity std.auth.SignOut input` | D | `identity` | Revoke the supplied live session through its issuing authority. Only signedOut confirms revocation. Handle unavailable explicitly. |
| `⎕ identity std.auth.Current input` | D | `identity` | Inspect a live binding issued by this identity provider. Return signedIn with tenant and subject, anonymous for a missing principal or unavailable on lookup failure. |

## std.auth.access

[Source](../../library/packages/security/identity/access.hap)

Examples · [Roles](../../library/tests/cases/security/identity.hap#L4) · [Attributes](../../library/tests/cases/security/identity.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `grants std.auth.access.Roles request` | B | `pure` | Return true when a grant matches a nonempty role in request.roles and the exact nonempty right and resource. Empty grants deny the request. |
| `rules std.auth.access.Attributes facts` | B | `pure` | Compare each boxed rule's nonempty when record with facts by exact field equality. Require a matching allow. A matching deny, unknown effect or empty condition denies access. |

## std.auth.dpop

[Source](../../library/packages/security/oauth/proofs/dpop.hap)

Examples · [Id](../../library/tests/fixtures/security/oauth-endpoints.hap#L17) · [Thumbprint](../../library/tests/fixtures/security/oauth-endpoints.hap#L40) · [Proof](../../library/tests/fixtures/security/oauth-proofs.hap#L84) · [Verify](../../library/tests/fixtures/security/oauth-proofs.hap#L95) · [Authorize](../../library/tests/fixtures/security/oauth-proofs.hap#L85) · [WithResource](../../library/tests/fixtures/security/oauth-endpoints.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.auth.dpop.Id _` | D | `entropy` | Draw 16 bytes from the granted entropy source for a new Base64url proof or JWT assertion identifier. Use a fresh value for every request. |
| `std.auth.dpop.Thumbprint key` | D | `pure` | Compute the SHA-256 JWK thumbprint over the required public members of a checked Ed25519, EC or RSA key. Return jkt or invalid. |
| `std.auth.dpop.Proof spec` | D | `pure` | Sign a fresh Ed25519 proof for method and HTTPS uri using key, now and id. Optional nonce and accessToken bind the proof. The signed target excludes query and fragment. |
| `policy std.auth.dpop.Verify proof` | D | `pure` | Authenticate the method, target, key, time, optional nonce and token hash. Supply seen IDs and a jkt pin for access-token use. Atomically reserve the verified ID until expires before granting access. |
| `spec std.auth.dpop.Authorize request` | D | `pure` | Prepare one HTTPS resource request with a fresh proof and accessToken. Check a supplied jkt pin. Return authorization, proof, authority and path. Reject fragment targets. |
| `⎕ port std.auth.dpop.WithResource spec` | D | `exchange` | Use the granted port to submit a proof-bound credential only to its HTTPS authority. Supply dpop, method, uri and run. Reject caller-supplied Authorization or DPoP headers. |

## std.auth.hotp

[Source](../../library/packages/security/otp/hotp.hap)

Examples · [Generate](../../library/tests/cases/security/identity.hap#L189) · [Verify](../../library/tests/cases/security/identity.hap#L190) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `spec std.auth.hotp.Generate counter` | D | `pure` | Supply a key of at least 16 bytes and an unsigned 64-bit counter. Return code with 6, 7 or 8 decimal digits, default 6, using HMAC-SHA-1. Invalid settings return invalid. |
| `spec std.auth.hotp.Verify code` | D | `pure` | Check text against counter through counter + lookAhead, inclusive. Use 0 to 10 steps, default 0. Return invalid or verified with the last matching counter and next. Persist next atomically. |

## std.auth.kerberos

[Source](../../library/packages/security/kerberos/kerberos.hap)

Examples · [Acquire](../../library/tests/cases/security/identity.hap#L94) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ klist std.auth.kerberos.Acquire spn` | C | `spawn` | Ask a granted Windows klist.exe for a service/host ticket, up to 512 ASCII bytes. Return acquired with the principal, failed with the exit status or invalid before launch. The logon session owns the ticket. |

## std.auth.oauth

[Source](../../library/packages/security/oauth/client/oauth.hap)

Examples · [Challenge](../../library/tests/fixtures/security/authorization.hap#L78) · [VerifyPkce](../../library/tests/fixtures/security/authorization.hap#L79) · [Begin](../../library/tests/fixtures/security/oauth-endpoints.hap#L22) · [Callback](../../library/tests/fixtures/security/oauth-endpoints.hap#L31) · [TokenRequest](../../library/tests/fixtures/security/oauth-endpoints.hap#L32) · [RefreshRequest](../../library/tests/fixtures/security/authorization.hap#L99) · [ClientCredentials](../../library/tests/fixtures/security/authorization.hap#L93) · [TokenResponse](../../library/tests/fixtures/security/authorization.hap#L101) · [Exchange](../../library/tests/fixtures/security/oauth-endpoints.hap#L9) · [Bearer](../../library/tests/fixtures/security/authorization.hap#L82) · [ParseBearer](../../library/tests/cases/security/identity.hap#L210) · [Allows](../../library/tests/fixtures/security/authorization.hap#L86) · [MetadataRequest](../../library/tests/cases/security/identity.hap#L18) · [Metadata](../../library/tests/fixtures/security/oauth-proofs.hap#L13) · [DeviceRequest](../../library/tests/fixtures/security/oauth-endpoints.hap#L52) · [DeviceResponse](../../library/tests/fixtures/security/oauth-proofs.hap#L26) · [Poll](../../library/tests/fixtures/security/oauth-endpoints.hap#L54) · [DeviceResult](../../library/tests/cases/security/identity.hap#L224) · [Revoke](../../library/tests/fixtures/security/oauth-endpoints.hap#L60) · [Introspect](../../library/tests/fixtures/security/oauth-endpoints.hap#L58) · [Introspection](../../library/tests/fixtures/security/oauth-proofs.hap#L43) · [TokenExchange](../../library/tests/fixtures/security/oauth-endpoints.hap#L67) · [ExchangeResponse](../../library/tests/fixtures/security/oauth-proofs.hap#L59) · [Resources](../../library/tests/fixtures/security/oauth-proofs.hap#L51) · [Push](../../library/tests/fixtures/security/oauth-endpoints.hap#L25) · [Pushed](../../library/tests/fixtures/security/oauth-endpoints.hap#L26) · [Issuer](../../library/tests/fixtures/security/oauth-proofs.hap#L17) · [ClientAssertion](../../library/tests/fixtures/security/oauth-proofs.hap#L64) · [VerifyClient](../../library/tests/fixtures/security/oauth-proofs.hap#L65) · [GrantAssertion](../../library/tests/fixtures/security/oauth-proofs.hap#L75) · [VerifyGrant](../../library/tests/fixtures/security/oauth-proofs.hap#L76) · [JwtGrant](../../library/tests/fixtures/security/oauth-proofs.hap#L78) · [Register](../../library/tests/fixtures/security/oauth-endpoints.hap#L63) · [Registration](../../library/tests/fixtures/security/oauth-proofs.hap#L121) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.auth.oauth.Challenge verifier` | D | `pure` | Turn a 43 to 128 byte unreserved ASCII verifier into its S256 Base64url challenge. Reject invalid syntax. No plain PKCE method is available. |
| `challenge std.auth.oauth.VerifyPkce verifier` | D | `pure` | Recompute the S256 challenge for the supplied verifier. Compare against the saved challenge with FixedEqual. Return false on invalid syntax or mismatch. |
| `⎕ source std.auth.oauth.Begin spec` | D | `entropy` | Start a code flow using independent 256-bit state and verifier values. Supply HTTPS endpoints, issuer, clientId, redirectUri, scope and now. Keep the returned session private. With requirePar, use Push before redirecting. |
| `session std.auth.oauth.Callback response` | D | `pure` | Supply the saved session and ⟨uri, now⟩ within 600 seconds. Check the exact redirect, issuer, state and unique decoded fields. Return grant, denied or invalid. Consume the session once. |
| `std.auth.oauth.TokenRequest grant` | D | `pure` | Prepare the HTTPS code redemption request from the callback grant, including its original redirect URI and verifier. Pass the resulting request to Exchange. |
| `std.auth.oauth.RefreshRequest spec` | D | `pure` | Build a refresh grant for tokenEndpoint from clientId and refreshToken. Optional scope and resources must match the client's authorization. Keep the returned form private. |
| `std.auth.oauth.ClientCredentials spec` | D | `pure` | Prepare a token request for a confidential client with either clientSecret or clientAuth. Include optional scope and resource targets. Return request or invalid. |
| `std.auth.oauth.TokenResponse data` | D | `pure` | Parse an unbound success response of up to 65536 UTF-8 bytes. Require a Bearer access token. Return tokens with refreshToken, scope and expiresIn (−1 if absent) or invalid. |
| `⎕ port std.auth.oauth.Exchange request` | D | `exchange` | Submit a prepared request to its exact HTTPS authority through the granted port. Bound JSON to 65536 bytes. Check status and media type, propagate transport errors and retain a returned DPoP nonce. |
| `std.auth.oauth.Bearer token` | D | `pure` | Validate a nonempty ASCII bearer credential of at most 8185 bytes, with padding only at the end. Return header or invalid. Send credentials only over an authenticated secure channel. |
| `std.auth.oauth.ParseBearer header` | D | `pure` | Read an Authorization field with a case-insensitive Bearer scheme and one or more spaces. Return the original token without decoding. Reject extra fields, tabs and trailing spaces. |
| `granted std.auth.oauth.Allows requested` | D | `pure` | Check whether a nonempty requested scope is a subset of the granted scope. Names are case-sensitive. Duplicate names, empty components or invalid scope bytes return false. |
| `std.auth.oauth.MetadataRequest issuer` | D | `pure` | Build an HTTPS GET using the issuer's authority. Insert the OAuth well-known path before the issuer path. Keep the original issuer for response validation. |
| `issuer std.auth.oauth.Metadata data` | D | `pure` | Check a UTF-8 authorization server document against the exact configured issuer. Validate advertised endpoints and supported choices before returning metadata. |
| `std.auth.oauth.DeviceRequest spec` | D | `pure` | Prepare a device authorization POST from deviceEndpoint, tokenEndpoint, clientId and now. Include optional scope and keep the returned request context for DeviceResponse. |
| `spec std.auth.oauth.DeviceResponse data` | D | `pure` | Validate the device code, user code, verification URI and lifetime using the saved context. Return device with absolute next and expires times. The polling interval defaults to five seconds. |
| `device std.auth.oauth.Poll spec` | D | `pure` | Supply device state and a spec containing now. Return expired at the deadline, wait with seconds before next, or a token request. Give each proof or assertion a fresh ID. |
| `request std.auth.oauth.DeviceResult result` | D | `pure` | Interpret a polling request and ⟨bytes⟩ or ⟨timeout⟩. Return tokens, denied, expired, invalid or pending with updated state. Slow-down adds five seconds. A timeout doubles the interval. |
| `std.auth.oauth.Revoke spec` | D | `pure` | Prepare a revocation POST for revocationEndpoint, clientId and token. An optional hint selects the token type. A public client can revoke its own token. |
| `std.auth.oauth.Introspect spec` | D | `pure` | Prepare a confidential client POST to introspectionEndpoint for a token and optional hint. Supply exactly one client authentication mechanism. |
| `std.auth.oauth.Introspection data` | D | `pure` | Parse an authenticated UTF-8 introspection response. Return inactive without its other fields, or active with audiences, scope, times, confirmation and claims. Apply local authorization separately. |
| `std.auth.oauth.TokenExchange spec` | D | `pure` | Prepare a grant with subjectToken and subjectTokenType. Supply actor token and type together. Preserve multiple audience and resource targets. Optionally require a requestedTokenType. |
| `std.auth.oauth.ExchangeResponse data` | D | `pure` | Read an unbound token exchange success with issued_token_type and token_type. Use Exchange to retain the original request's proof binding and requested token type. |
| `std.auth.oauth.Resources words` | D | `pure` | Convert 1 to 32 distinct absolute resource URIs into separate form pairs in input order. Reject fragments and empty targets. |
| `std.auth.oauth.Push spec` | D | `pure` | Bind the original authorization parameters in started.session to a POST to pushedEndpoint. Supply fresh client authentication or proof material as required. Use Pushed for the reply. |
| `request std.auth.oauth.Pushed data` | D | `pure` | Validate request_uri and a positive expires_in against the saved PAR request. Return started with the original session, lifetime and a browser URL containing client_id and request_uri. |
| `issuer std.auth.oauth.Issuer uri` | D | `pure` | Require exactly one decoded iss parameter equal to the expected HTTPS issuer on a fragment-free callback URI. Callback also verifies redirect, state and grant lifetime. |
| `std.auth.oauth.ClientAssertion spec` | D | `pure` | Sign a client authentication JWT using clientId as issuer and subject and the authorization server issuer as sole audience. Supply key, now, fresh id and optional lifetime of 1 to 300 seconds. |
| `policy std.auth.oauth.VerifyClient token` | D | `pure` | Authenticate the client assertion with a pinned key, clientId, issuer, now and seen IDs. Return verified with id and expires. Atomically reserve the ID before accepting the assertion. |
| `std.auth.oauth.GrantAssertion spec` | D | `pure` | Sign a JWT authorization grant for signer and subject. The audience defaults to issuer and may be the configured tokenEndpoint. Supply key, now, fresh id and optional lifetime up to 300 seconds. |
| `policy std.auth.oauth.VerifyGrant token` | D | `pure` | Check the configured signer, subject, audience, freshness, key and replay set for a grant assertion. Reserve the verified ID through its expiration before issuing credentials. |
| `std.auth.oauth.JwtGrant spec` | D | `pure` | Prepare a JWT bearer grant POST with the supplied assertion. Client authentication, scope and resource fields are independent of the grant assertion. |
| `std.auth.oauth.Register spec` | D | `pure` | Encode client metadata for registrationEndpoint. Reject already assigned credentials and optionally attach an initial access token. Return a prepared HTTPS request. |
| `std.auth.oauth.Registration data` | D | `pure` | Read the server's assigned clientId, optional clientSecret, issue and expiry times and registered metadata. Protect returned credentials and use the registered values. |

## std.auth.oidc

[Source](../../library/packages/security/oauth/client/oidc.hap)

Examples · [MetadataRequest](../../library/tests/cases/security/identity.hap#L14) · [Metadata](../../library/tests/cases/security/identity.hap#L21) · [Verify](../../library/tests/cases/security/identity.hap#L42) · [Begin](../../library/tests/fixtures/security/enrollment.hap#L3) · [TokenResponse](../../library/tests/cases/security/identity.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.auth.oidc.MetadataRequest issuer` | D | `pure` | Prepare an HTTPS GET for the configured OpenID issuer. Exchange it with the OAuth client or pass the authenticated body to Metadata. |
| `issuer std.auth.oidc.Metadata data` | D | `pure` | Require the exact issuer, supported subject types, code flow and signed ID token metadata. Use the issuer's OpenID discovery URL for the input document. |
| `policy std.auth.oidc.Verify token` | D | `pure` | Verify a signed code-flow ID token against pinned issuer, client, nonce and time policy. Accept only the configured client as audience. |
| `⎕ source std.auth.oidc.Begin spec` | D | `entropy` | Start an authorization code flow with the openid scope. Keep the returned session, which binds independent random state, verifier and nonce. Use the OAuth callback checks before redemption. |
| `spec std.auth.oidc.TokenResponse bytes` | D | `pure` | Supply grant, trusted key and now with the successful token endpoint bytes. Check ID token, nonce and any at_hash. Return authenticated identity and tokens or invalid. |

## std.auth.saml

[Source](../../library/packages/security/saml/saml.hap)

Examples · [Redirect](../../library/tests/cases/security/identity.hap#L89) · [Bearer](../../library/tests/cases/security/identity.hap#L110) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.auth.saml.Redirect spec` | D | `pure` | Construct an unsigned SAML 2.0 AuthnRequest for configured HTTPS destination and consumer URLs. Supply issuer, now, 16 to 64 random ID bytes and up to 80 UTF-8 bytes of relay state. Return redirect with id and url. |
| `policy std.auth.saml.Bearer envelope` | D | `pure` | Use exactly one pinned RS256 or ES256 key or trusted verifier. Check the authenticated assertion's issuer, audience, consumer, request ID and time bounds. Reserve bearer.id until bearer.expires before granting access. |

## std.auth.totp

[Source](../../library/packages/security/otp/totp.hap)

Examples · [Generate](../../library/tests/cases/security/identity.hap#L199) · [Verify](../../library/tests/cases/security/identity.hap#L202) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `spec std.auth.totp.Generate now` | D | `pure` | Generate a code at an exact Unix second from key, optional hash (SHA1, SHA256 or SHA512), digits (6 to 8), period (default 30) and epoch (default 0). Require at least 16 key bytes. |
| `spec std.auth.totp.Verify code` | D | `pure` | Supply now and the first unused counter in next. Check up to window steps each way (0 to 2, default 0) without going below next. Persist verified.next atomically. Reject invalid or reused codes. |

## std.auth.webauthn

[Source](../../library/packages/security/passkeys/webauthn.hap)

Examples · [Register](../../library/tests/cases/security/identity.hap#L72) · [Verify](../../library/tests/cases/security/identity.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `policy std.auth.webauthn.Register response` | D | `pure` | Check a none attestation for the exact HTTPS rp host and a fresh challenge of at least 16 bytes. Set algorithms to the COSE identifiers offered. Store the returned credential, including algorithm, and consume the challenge once. |
| `policy std.auth.webauthn.Verify assertion` | D | `pure` | Verify the original client bytes, authenticator and signature against the saved credential, exact origin, RP and challenge. Require user presence and verification. Consume the challenge and atomically update verified.counter on success. |

## std.bytes

[Source](../../library/packages/core/bytes/bytes.hap)

Examples · [ReadBig](../../library/tests/cases/math/numbers.hap#L62) · [ReadLittle](../../library/tests/cases/math/numbers.hap#L63) · [UnpackBig](../../library/tests/cases/math/numbers.hap#L64) · [UnpackLittle](../../library/tests/cases/math/numbers.hap#L65) · [PackBig](../../library/tests/cases/formats/mat.hap#L33) · [PackLittle](../../library/tests/cases/formats/columnar.hap#L79) · [ReadBig16](../../library/tests/cases/math/numbers.hap#L74) · [ReadLittle16](../../library/tests/cases/math/numbers.hap#L75) · [WriteBig16](../../library/tests/cases/graphics/fonts.hap#L3) · [WriteLittle16](../../library/tests/cases/math/numbers.hap#L77) · [Hex](../../tools/benchmarker/suites/giga/hapanta/src/desk/security/credentials.hap#L3) · [HexUpper](../../library/tests/cases/formats/encodings.hap#L28) · [Unhex](../../library/tests/cases/application/otlp.hap#L5) · [Base64](../../library/tests/cases/directory/ldap.hap#L272) · [Unbase64](../../library/tests/cases/formats/encodings.hap#L34) · [Base64Url](../../tools/benchmarker/suites/giga/hapanta/src/desk/security/tokens.hap#L2) · [Unbase64Url](../../tools/benchmarker/suites/giga/hapanta/src/desk/security/tokens.hap#L25) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `target std.bytes.ReadBig octets` | A | `pure` | Decode one big-endian fixed-width number. The byte count must equal the target form's width. |
| `target std.bytes.ReadLittle octets` | A | `pure` | Decode one little-endian fixed-width number. The byte count must equal the target form's width. |
| `target std.bytes.UnpackBig octets` | A | `pure` | Decode consecutive big-endian values into a positional vector. Return the byte count if it is not a whole multiple of the target width. |
| `target std.bytes.UnpackLittle octets` | A | `pure` | Decode consecutive little-endian values into a positional vector. Return the byte count if it is not a whole multiple of the target width. |
| `std.bytes.PackBig values` | A | `pure` | Encode numeric cells in ravel order as a byte vector, using big-endian order within each cell. |
| `std.bytes.PackLittle values` | A | `pure` | Encode numeric cells in ravel order as a byte vector, using little-endian order within each cell. |
| `std.bytes.ReadBig16 octets` | A | `pure` | Read exactly two big-endian bytes as an unsigned integer. Return the widened value under read or the actual byte count under wrongSize. |
| `std.bytes.ReadLittle16 octets` | A | `pure` | Read exactly two little-endian bytes as an unsigned integer. Return the widened value under read or the actual byte count under wrongSize. |
| `std.bytes.WriteBig16 n` | A | `pure` | Encode an exact integer in the unsigned 16-bit range as two big-endian bytes. |
| `std.bytes.WriteLittle16 n` | A | `pure` | Encode an exact integer in the unsigned 16-bit range as two little-endian bytes. |
| `std.bytes.Hex octets` | B | `pure` | Encode each octet as two lowercase ASCII hex digits without separators. |
| `std.bytes.HexUpper octets` | B | `pure` | Encode each octet as two uppercase ASCII hex digits without separators. |
| `std.bytes.Unhex s` | B | `pure` | Decode pairs of hexadecimal digits in either letter case. Return bytes or invalid for odd lengths, separators or non-hexadecimal characters. |
| `std.bytes.Base64 octets` | B | `pure` | Encode bytes using the standard Base64 alphabet and required trailing padding. |
| `std.bytes.Unbase64 s` | B | `pure` | Decode canonical standard Base64. Require complete quartets, correct padding and zero unused bits. Reject whitespace and URL alphabet characters. |
| `std.bytes.Base64Url octets` | B | `pure` | Encode bytes using the URL alphabet without trailing padding. |
| `std.bytes.Unbase64Url s` | B | `pure` | Decode only the unpadded URL alphabet. Check unused bits in the last sextet. |

## std.bytes.hash

[Source](../../library/packages/core/hashing/bytehash.hap)

Examples · [Start](../../library/tests/cases/core/hashing.hap#L5) · [Feed](../../library/tests/cases/core/hashing.hap#L7) · [Finish](../../library/tests/cases/core/hashing.hap#L6) · [Sum](../../library/tests/cases/core/hashing.hap#L1) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.bytes.hash.Start name` | B | `pure` | Return an immutable state for a supported lowercase digest name, or invalid. SHA-2, SHA-3 and BLAKE here are unkeyed. CRC64 uses XZ. Use Feed for byte chunks and Finish for the digest in network order. |
| `s std.bytes.hash.Feed bytes` | B | `pure` | Return the state after appending a byte vector. Empty input leaves the state unchanged. At most one unfinished or final block is held. |
| `std.bytes.hash.Finish s` | B | `pure` | Finalization leaves the input usable for a second branch of the stream. |
| `name std.bytes.hash.Sum bytes` | B | `pure` | Hash a byte vector with the same lowercase names as Start. Return digest bytes or invalid. Checksums and xxHash suit accidental changes, never authentication. |

## std.calendar

[Source](../../library/packages/time/civil/calendar.hap)

Examples · [date](../../library/tests/cases/formats/typed-csv.hap#L1) · [dateTime](../../library/tests/cases/time/calendar.hap#L10) · [AtOffset](../../library/tests/cases/time/calendar.hap#L6) · [InZone](../../library/tests/cases/time/calendar.hap#L31) · [Resolve](../../library/tests/cases/time/calendar.hap#L16) · [ParseDate](../../library/tests/cases/time/dates.hap#L1) · [FormatDate](../../library/tests/cases/time/dates.hap#L2) · [AddDays](../../library/tests/cases/time/dates.hap#L20) · [AddMonths](../../library/tests/cases/time/dates.hap#L34) · [DaysBetween](../../library/tests/cases/time/dates.hap#L23) · [Weekday](../../library/tests/cases/time/dates.hap#L26) · [MonthLength](../../library/tests/cases/time/dates.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.calendar.date` | D | `pure` | Proleptic Gregorian dates in years 1 through 9999. |
| `std.calendar.dateTime` | D | `pure` | Civil date and time with a Gregorian date, hour, minute, second and nanosecond. Leap seconds and zone offsets belong to the wire formats. |
| `t std.calendar.AtOffset seconds` | D | `pure` | Apply a signed offset in seconds to an instant. Return local fields, invalidOffset for a magnitude of at least one day, or range outside years 1 through 9999. |
| `t std.calendar.InZone zone` | D | `pure` | Apply the last offset in force at this instant. Supply a zone name, a name with a required version or a frozen transition table. Return local time, offset seconds, name and version under zoned. Report invalidZone, versionMismatch or range without consulting the host. |
| `c std.calendar.Resolve zone` | D | `pure` | Map a civil date and time to every instant consistent with the named or frozen zone. Return gap, unique or ambiguous with candidates sorted from earliest to latest. |
| `std.calendar.ParseDate word` | D | `pure` | Parse exactly YYYY-MM-DD in the Gregorian calendar. A date has no implicit zone. |
| `std.calendar.FormatDate d` | D | `pure` | Format a valid Gregorian date in ten characters. Reject impossible dates. |
| `d std.calendar.AddDays days` | D | `pure` | Add a signed number of calendar days without referring to a time zone. |
| `d std.calendar.AddMonths months` | D | `pure` | Move directly to the target month. Clamp the original day to its last valid day. |
| `start std.calendar.DaysBetween finish` | D | `pure` | Count signed calendar days from the first date up to the second. |
| `std.calendar.Weekday d` | D | `pure` | Return the weekday from Monday (1) through Sunday (7). |
| `std.calendar.MonthLength d` | D | `pure` | Return the length of the month containing this date. |

## std.calendar.icalendar

[Source](../../library/packages/formats/organizer/calendar/icalendar.hap)

Examples · [ParseLine](../../library/tests/cases/formats/calendar.hap#L83) · [FormatLine](../../library/tests/cases/formats/calendar.hap#L85) · [Parse](../../library/tests/cases/formats/calendar.hap#L26) · [Format](../../library/tests/cases/formats/calendar.hap#L30) · [Escape](../../library/tests/cases/formats/calendar.hap#L7) · [Unescape](../../library/tests/cases/formats/calendar.hap#L7) · [ParseDateTime](../../library/tests/cases/formats/calendar.hap#L12) · [EncodeParameter](../../library/tests/cases/formats/calendar.hap#L9) · [DecodeParameter](../../library/tests/cases/formats/calendar.hap#L10) · [Recurrence](../../library/tests/cases/formats/calendar.hap#L14) · [Schedule](../../library/tests/cases/formats/calendar.hap#L27) · [Availability](../../library/tests/cases/formats/calendar.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.calendar.icalendar.ParseLine word` | D | `pure` | Read an unfolded name, parameters and value without a group prefix or line terminator. Keep the value escaped until its type is known. |
| `std.calendar.icalendar.FormatLine line` | D | `pure` | Fold a content line record (name, boxed parameters and value) at UTF-8 scalar boundaries within 75 octets. Include the final CRLF. |
| `std.calendar.icalendar.Parse word` | D | `pure` | Parse an object into ordered content lines. The stack tracks each component's own properties independently of nested alarms and locations. |
| `std.calendar.icalendar.Format calendar` | D | `pure` | Fold at UTF-8 scalar boundaries within 75 octets, including continuation whitespace. |
| `std.calendar.icalendar.Escape word` | D | `pure` | Escape a TEXT value, including commas, semicolons, newlines and backslashes. |
| `std.calendar.icalendar.Unescape word` | D | `pure` | Decode a TEXT value, rejecting invalid or dangling backslash escapes. |
| `std.calendar.icalendar.ParseDateTime word` | D | `pure` | Distinguish basic DATE, floating DATE-TIME and UTC DATE-TIME values. |
| `std.calendar.icalendar.EncodeParameter word` | D | `pure` | Escape a single unquoted RFC 6868 parameter. Caret, newline and double quote have distinct encodings from TEXT property escapes. |
| `std.calendar.icalendar.DecodeParameter word` | D | `pure` | Decode RFC 6868 escapes in one pass, leaving unknown caret sequences alone. |
| `std.calendar.icalendar.Recurrence word` | D | `pure` | Parse one RRULE value. Preserve BY lists, RSCALE and SKIP for subsequent evaluation. This operation does not expand occurrences. |
| `std.calendar.icalendar.Schedule calendar` | D | `pure` | Extract an iTIP transaction from validated calendar lines. Return method, component kind, UIDs, organizers and attendees under schedule, or invalid for inconsistent scheduling envelopes. |
| `std.calendar.icalendar.Availability calendar` | D | `pure` | Select whole VAVAILABILITY components and their nested AVAILABLE windows from parsed calendar lines. Retain the recurrence rules in each slice. |

## std.calendar.jcal

[Source](../../library/packages/formats/organizer/json/jcal.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L29) · [Write](../../library/tests/cases/formats/contacts.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.calendar.jcal.Parse data` | D | `pure` | Read a UTF-8 jCal component tree and return the validated iCalendar lines under calendar. Retain nested components and typed values. |
| `std.calendar.jcal.Write calendar` | D | `pure` | Serialize one validated calendar into a UTF-8 jCal byte vector. Check the generated component tree before returning bytes. |

## std.calendar.jscalendar

[Source](../../library/packages/formats/organizer/scheduling/jscalendar.hap)

Examples · [Parse](../../library/tests/cases/formats/calendar.hap#L65) · [Write](../../library/tests/cases/formats/calendar.hap#L66) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.calendar.jscalendar.Parse data` | D | `pure` | Validate UTF-8 JSCalendar data and return its JSON cursor under calendar. The cursor preserves optional properties and fractional timestamps. |
| `std.calendar.jscalendar.Write node` | D | `pure` | Validate the calendar cursor and return its original JSON value bytes without reformatting timestamps or extension properties. |

## std.calendar.xcal

[Source](../../library/packages/formats/organizer/xml/xcal.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L41) · [Write](../../library/tests/cases/formats/contacts.hap#L40) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.calendar.xcal.Parse data` | D | `pure` | Read one namespaced xCal calendar from UTF-8 XML. Validate the reconstructed content lines, including component boundaries. |
| `std.calendar.xcal.Write calendar` | D | `pure` | Serialize iCalendar lines in the xCal namespace and return bytes. Nested components retain their place in the component tree. |

## std.cbor

[Source](../../library/packages/formats/cbor/codec/cbor.hap)

Examples · [Parse](../../library/tests/cases/formats/cbor-tags.hap#L53) · [ParseWithin](../../library/tests/cases/formats/cbor-tags.hap#L142) · [Kind](../../library/tests/cases/formats/interchange.hap#L84) · [Raw](../../library/tests/cases/formats/cbor-tags.hap#L200) · [Value](../../library/tests/cases/formats/cbor-tags.hap#L137) · [Elements](../../library/tests/cases/formats/interchange.hap#L75) · [Entries](../../library/tests/cases/formats/cbor-tags.hap#L201) · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L190) · [Write](../../library/tests/cases/formats/cbor-tags.hap#L127) · [ParseSequence](../../library/tests/cases/formats/cbor-tags.hap#L144) · [WriteSequence](../../library/tests/cases/formats/cbor-tags.hap#L146) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.Parse bytes` | B | `pure` | Validate exactly one CBOR item. Return a parsed cursor, malformed with the byte offset, or limit. Defaults are 16 MiB, depth 128 including the root and 100000 items. |
| `std.cbor.ParseWithin spec` | B | `pure` | Supply bytes and limits for bytes, depth and items. The hard depth ceiling is 128. Charge each indefinite string chunk against the item budget and reject trailing input. |
| `std.cbor.Kind node` | B | `pure` | Inspect the major type or the specific simple value. |
| `std.cbor.Raw node` | B | `pure` | Return the original encoding, including any indefinite delimiters. |
| `std.cbor.Value node` | B | `pure` | Extract a scalar, a simple code, a tag number or the logical container size. |
| `std.cbor.Elements node` | B | `pure` | Return array elements or the single tagged child. |
| `std.cbor.Entries node` | B | `pure` | Preserve key types and order, including repeated keys for validation. |
| `std.cbor.Encode value` | B | `pure` | Encode scalars, records, arrays and boxed values. A u8 vector is a byte string. Use exact integers within the CBOR unsigned or negative 64-bit argument range and unit for null. |
| `std.cbor.Write node` | B | `pure` | Rewrite a cursor with definite lengths and shortest integer arguments. Preserve map order and the original floating representation. |
| `std.cbor.ParseSequence bytes` | B | `pure` | Parse consecutive items with one shared byte and item budget. Return items in encounter order. Reject a partial final item and accept an empty sequence. |
| `std.cbor.WriteSequence nodes` | B | `pure` | Emit one complete CBOR item per cursor with no outer array. |

## std.cbor.array

[Source](../../library/packages/formats/cbor/tags/cborarray.hap)

Examples · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L6) · [EncodeWith](../../library/tests/cases/formats/cbor-tags.hap#L11) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L7) · [Write](../../library/tests/cases/formats/cbor-tags.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.array.Encode values` | B | `pure` | Encode a non-scalar array of supported fixed-width numbers into RFC 8746 bytes. Use big-endian cells and row-major storage. Only one-dimensional values can have a zero axis. |
| `options std.cbor.array.EncodeWith values` | B | `pure` | Set little for little-endian cells and column for column-major multidimensional storage. Set clamped only for u8. Dimensions always follow logical axis order. |
| `std.cbor.array.Decode bytes` | B | `pure` | Decode typed arrays and tagged shapes into an array record with tag, layout and values. Preserve binary16 as u16 bits and binary128 as boxed 16-byte cells. Reject a wrong byte width or cell count. |
| `std.cbor.array.Write spec` | B | `pure` | Write a decoded array, including clamping, byte order and ordinary CBOR cursors. |

## std.cbor.cddl

[Source](../../library/packages/formats/cbor/schema/cddl.hap)

Examples · [ValidateWith](../../library/tests/cases/formats/cddl-controls.hap#L45) · [Parse](../../library/tests/cases/formats/cddl-controls.hap#L3) · [Validate](../../library/tests/cases/formats/cddl-controls.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.cbor.cddl.ValidateWith node` | B | `pure` | Pass schema and features to restrict .feature alternatives to the named text labels. Return a flag for the entry rule, using the same recursion and occurrence limits as Validate. |
| `std.cbor.cddl.Parse source` | B | `pure` | Compile CDDL type rules to a schema with the first rule as the entry point. Return invalid for a malformed or unsupported grammar. |
| `model std.cbor.cddl.Validate node` | B | `pure` | Test a parsed CBOR cursor against the compiled entry rule with all feature labels enabled. Array occurrence ranges consider every valid split. Cycles without progress and paths beyond 96 steps fail. |

## std.cbor.date

[Source](../../library/packages/formats/cbor/tags/cbordate.hap)

Examples · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L43) · [Text](../../library/tests/cases/formats/cbor-tags.hap#L45) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L44) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.date.Encode date` | D | `pure` | Encode a Gregorian date as tag 100, counting signed whole days from 1970-01-01. Calendar validation is independent of time zones. |
| `std.cbor.date.Text date` | D | `pure` | Encode a valid Gregorian date as RFC 8943 tag 1004 with a full-date text string. Propagate the calendar formatter's failure for an invalid day. |
| `std.cbor.date.Decode bytes` | D | `pure` | Either date encoding yields the same Gregorian date record. |

## std.cbor.ip

[Source](../../library/packages/formats/cbor/tags/cborip.hap)

Examples · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L82) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L84) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.ip.Encode spec` | B | `pure` | Supply address with family and bytes from std.net.ip. Optional prefix and zone describe an interface. Set network with a prefix to mask host bits and omit trailing zero octets. Networks cannot carry a zone. |
| `std.cbor.ip.Decode bytes` | B | `pure` | Decode IPv4 or IPv6. Reject padded network prefixes and nonzero host bits. |

## std.cbor.oid

[Source](../../library/packages/formats/cbor/tags/cboroid.hap)

Examples · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L96) · [Relative](../../library/tests/cases/formats/cbor-tags.hap#L101) · [Enterprise](../../library/tests/cases/formats/cbor-tags.hap#L99) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L98) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.oid.Encode arcs` | B | `pure` | Encode an absolute identifier as tag 111. Supply at least two nonnegative arcs. The first is 0 through 2 and the second must be below 40 for roots 0 and 1. |
| `std.cbor.oid.Relative arcs` | B | `pure` | Encode nonnegative relative arcs using minimal base-128 groups under tag 110. An empty vector produces an empty byte string. |
| `std.cbor.oid.Enterprise arcs` | B | `pure` | Require the absolute prefix 1.3.6.1.4.1 and omit those six arcs from tag 112. Decode restores them before returning the identifier. |
| `std.cbor.oid.Decode bytes` | B | `pure` | Decode tags 110, 111 or 112, expanding enterprise arcs. |

## std.cbor.problem

[Source](../../library/packages/network/coap/problem/cborproblem.hap)

Examples · [Encode](../../library/tests/cases/network/problem.hap#L4) · [Decode](../../library/tests/cases/network/problem.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.problem.Encode problem` | D | `pure` | Emit the common fields in registry order followed by raw CBOR extension pairs. Return invalid for unknown names, empty maps or duplicate keys. Extension keys and values must each contain exactly one complete item. |
| `std.cbor.problem.Decode bytes` | D | `pure` | Parse one nonempty RFC 9290 map. Resolve common keys by name and preserve original CBOR bytes for extensions, tagged text and null directions. Reject repeated keys even across integer and text widths. |

## std.cbor.storage

[Source](../../library/packages/formats/cbor/tags/cborstorage.hap)

Examples · [Wrap](../../library/tests/cases/formats/cbor-tags.hap#L114) · [Label](../../library/tests/cases/formats/cbor-tags.hap#L117) · [Envelope](../../library/tests/cases/formats/cbor-tags.hap#L120) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L116) · [ContentTag](../../library/tests/cases/formats/cbor-tags.hap#L110) · [ContentFormat](../../library/tests/cases/formats/cbor-tags.hap#L111) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `tag std.cbor.storage.Wrap bytes` | B | `pure` | Wrap one complete, unmodified CBOR item under a protocol tag. |
| `tag std.cbor.storage.Label bytes` | B | `pure` | Validate a complete CBOR sequence, including an empty one, then prefix the supplied protocol tag and the sequence marker under tag 55800. |
| `tag std.cbor.storage.Envelope bytes` | B | `pure` | Label arbitrary payload bytes with a protocol tag and the opaque-data marker under 55801. Do not interpret the payload as CBOR. |
| `std.cbor.storage.Decode bytes` | B | `pure` | Parse just the label first. Opaque bytes need not be CBOR. |
| `std.cbor.storage.ContentTag ct` | B | `pure` | Map a Content-Format in 0 through 65024 to its RFC 9277 tag. Skip forbidden zero octets and return invalid for an out-of-range value. |
| `std.cbor.storage.ContentFormat tag` | B | `pure` | Recover a Content-Format from a tag produced by ContentTag. Reject gaps at carry boundaries and values outside the registered range. |

## std.cbor.time

[Source](../../library/packages/formats/cbor/tags/cbortime.hap)

Examples · [Encode](../../library/tests/cases/formats/cbor-tags.hap#L51) · [Duration](../../library/tests/cases/formats/cbor-tags.hap#L54) · [Period](../../library/tests/cases/formats/cbor-tags.hap#L71) · [Decode](../../library/tests/cases/formats/cbor-tags.hap#L52) · [Write](../../library/tests/cases/formats/cbor-tags.hap#L53) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.cbor.time.Encode t` | D | `pure` | Emit an instant under tag 1001. Decompose signed Unix nanoseconds into whole seconds and a nonnegative remainder. Return range if the seconds exceed the CBOR integer domain. |
| `std.cbor.time.Duration d` | D | `pure` | Encode signed nanoseconds as a tag 1002 duration. Keep the fractional part exact, including durations shorter than a second before zero. |
| `std.cbor.time.Period spec` | D | `pure` | Supply exactly two of start, end and duration. Emit a tag 1003 array of untagged endpoint maps and use null for an omitted endpoint. |
| `std.cbor.time.Decode bytes` | D | `pure` | Return exact seconds, timescale and the map cursor for each endpoint. |
| `std.cbor.time.Write node` | D | `pure` | Validate an extended time, duration or period cursor and return its original bytes. Preserve optional fields and propagate unsupported critical labels. |

## std.coap

[Source](../../library/packages/network/coap/wire/coap.hap)

Examples · [Encode](../../library/tests/cases/network/coap.hap#L5) · [Decode](../../library/tests/cases/network/coap.hap#L7) · [Options](../../library/tests/cases/network/coap.hap#L14) · [Option](../../library/tests/cases/network/coap.hap#L9) · [Uint](../../library/tests/cases/network/coap.hap#L13) · [Number](../../library/tests/cases/network/coap.hap#L13) · [ContentFormat](../../library/tests/cases/network/coap.hap#L11) · [Respond](../../library/tests/cases/network/coap.hap#L27) · [Start](../../library/tests/cases/network/coap.hap#L25) · [Advance](../../library/tests/cases/network/coap.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.Encode message` | C | `pure` | Encode one datagram with type, code and 16-bit id. The optional token, ordered boxed options and payload use byte vectors. Require negotiated support for tokens longer than eight bytes. Return bytes or invalid. |
| `std.coap.Decode raw` | C | `pure` | Parse a whole RFC 7252 datagram including RFC 8974 tokens. Return message or invalid for malformed options, a bare payload marker or any truncation. Unknown option processing remains with the application. |
| `std.coap.Options query` | C | `pure` | Return every boxed option matching query.number in query.message, preserving the original order. Missing options give an empty vector. |
| `std.coap.Option number` | C | `pure` | Return metadata for a 16-bit option number. Unknown options retain their processing bits with an empty name and an opaque repeatable value. |
| `std.coap.Uint n` | C | `pure` | Encode an integer from zero through 4294967295 as the shortest big-endian byte string. Zero occupies no octets. Return bytes or invalid. |
| `std.coap.Number raw` | C | `pure` | Decode up to four octets, accepting leading zeros and an empty representation of zero. Return number or invalid. |
| `std.coap.ContentFormat id` | C | `pure` | Classify an exact 16-bit identifier by allocation range. A missing label means this table has no selected media type for the number. |
| `request std.coap.Respond spec` | C | `pure` | Build a reply carrying the request token. A CON uses its id for a piggybacked ACK. Supply a fresh id for a NON response. Return message or invalid. |
| `std.coap.Start spec` | C | `pure` | Start a CON or NON exchange with message and monotonic now in milliseconds. Use a randomized timeout in 2000 to 3000 ms for CON. Return state with the first datagram bytes and absolute due time. |
| `state std.coap.Advance event` | C | `pure` | Supply monotonic now in milliseconds and an optional message from the same peer. Handle wait, resend, ignore, timeout, reset or complete. Send any ack returned for a separate CON response. |

## std.coap.block

[Source](../../library/packages/network/coap/wire/coapblock.hap)

Examples · [Encode](../../library/tests/cases/network/coap.hap#L47) · [Decode](../../library/tests/cases/network/coap.hap#L46) · [Split](../../library/tests/cases/network/coap.hap#L44) · [Append](../../library/tests/cases/network/coap.hap#L49) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.block.Encode b` | C | `pure` | Encode a 20-bit num, Boolean more flag and szx from 0 to 7 as a canonical option value. Return bytes or invalid. |
| `std.coap.block.Decode raw` | C | `pure` | Decode the block and its absolute byte offset. BERT uses 1024-byte units. |
| `spec std.coap.block.Split data` | C | `pure` | Extract part from a byte vector at the requested num and szx. For negotiated BERT set reliable to true and use capacity to batch complete 1024-byte units before the final block. |
| `state std.coap.block.Append part` | C | `pure` | Append the next part only at the expected offset and with matching representation tag. Return state, complete, invalid or limit. The default assembly limit is 16 MiB. |

## std.coap.client

[Source](../../library/packages/network/coap/client/coapclient.hap)

Examples · [OverUdp](../../library/tests/fixtures/network/coap.hap#L5) · [OverTcp](../../library/tests/fixtures/network/coap.hap#L3) · [OverTls](../../library/tests/fixtures/network/coap.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.coap.client.OverUdp request` | D | `network` | Send one datagram to the peer fixed by the UDP grant. Decode and correlate the first response. For retransmissions or separate replies use Start and Advance with an application clock. |
| `⎕ port std.coap.client.OverTcp request` | D | `network` | Check one request before opening a scoped TCP connection. Negotiate peer limits and handle at most 32 intervening signals. Return complete on a token-matched response and propagate port failures. |
| `⎕ port std.coap.client.OverTls request` | D | `secure` | Check one request before borrowing a verified TLS client. Exchange CSMs, enforce negotiated limits and correlate the reply by token. Return complete or propagate signaling and port errors. |

## std.coap.directory

[Source](../../library/packages/network/coap/discovery/corerd.hap)

Examples · [Register](../../library/tests/cases/network/core.hap#L16) · [Update](../../library/tests/cases/network/core.hap#L22) · [Remove](../../library/tests/cases/network/core.hap#L23) · [Lookup](../../library/tests/cases/network/core.hap#L24) · [Apply](../../library/tests/cases/network/core.hap#L28) · [Find](../../library/tests/cases/network/core.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.directory.Register spec` | C | `pure` | Build a resource-directory POST with endpoint name ep and link description. Supply id and optional lifetime lt in seconds, domain d or absolute base URI. Return message or invalid. |
| `std.coap.directory.Update spec` | C | `pure` | Build a POST to the registration's decoded Location-Path segments. Use a fresh id and optional links or lifetime to replace or refresh the entry. |
| `std.coap.directory.Remove spec` | C | `pure` | Build a DELETE with a fresh id and the registration's decoded Location-Path segments. Return message or invalid. |
| `std.coap.directory.Lookup spec` | C | `pure` | Build a GET for kind ep or res. Supply id and optional filters. Zero-based page requires a positive count, both fitting unsigned 32 bits. |
| `entries std.coap.directory.Apply event` | C | `pure` | Apply a register, update or remove event to live entries using owner, handle and now in seconds. Enforce ownership and endpoint uniqueness. Return entries, conflict, missing, denied or invalid. |
| `entries std.coap.directory.Find spec` | C | `pure` | Select live entries in registration order. Page numbers start at zero and require a positive count. Filter links before counting matches. Stop link filtering once the page is full. Return entries or invalid. |

## std.coap.freshness

[Source](../../library/packages/network/coap/wire/coapfresh.hap)

Examples · [Challenge](../../library/tests/cases/network/coap.hap#L79) · [Retry](../../library/tests/cases/network/coap.hap#L81) · [Check](../../library/tests/cases/network/coap.hap#L82) · [Tag](../../library/tests/cases/network/coap.hap#L80) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `request std.coap.freshness.Challenge spec` | C | `pure` | Build an Unauthorized response carrying 1 to 40 opaque server-provided Echo octets. For a NON request supply a fresh response id. |
| `request std.coap.freshness.Retry spec` | C | `pure` | Replace Echo after a matching Unauthorized response, preserving the body and Request-Tag. Supply a new id and token. |
| `challenge std.coap.freshness.Check spec` | C | `pure` | Match exactly one Echo against the stored endpoint and challenge. Accept times from issued up to but excluding expires, in the caller's clock units. |
| `request std.coap.freshness.Tag tag` | C | `pure` | Add a repeatable Request-Tag of zero to eight octets, retaining ordered options. Return the updated message or invalid. |

## std.coap.group

[Source](../../library/packages/network/coap/wire/coapgroup.hap)

Examples · [Start](../../library/tests/cases/network/coap.hap#L71) · [Collect](../../library/tests/cases/network/coap.hap#L75) · [Reply](../../library/tests/cases/network/coap.hap#L73) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.group.Start spec` | C | `pure` | Start multicast with a NON message, now and optional maxDelay in seconds. The returned state includes the encoded bytes and the earliest safe token reuse time. |
| `state std.coap.group.Collect event` | C | `pure` | Collect an event with endpoint, message and now in seconds. Suppress duplicate message ids per responder. Keep separate Observe state for each endpoint. |
| `request std.coap.group.Reply spec` | C | `pure` | Schedule a NON response after the caller-sampled delay within the leisure interval. Honor No-Response and default multicast error suppression. Return scheduled, suppress or invalid. |

## std.coap.link

[Source](../../library/packages/network/coap/discovery/corelink.hap)

Examples · [Parse](../../library/tests/cases/network/coap.hap#L152) · [Write](../../library/tests/cases/network/coap.hap#L153) · [Filter](../../library/tests/cases/network/core.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.link.Parse word` | C | `pure` | Parse RFC 6690 link text into ordered boxed links with href and attributes. Keep repeated attributes and distinguish flags from empty values. Return links or invalid. |
| `std.coap.link.Write links` | C | `pure` | Serialize checked links in input order. Escape quoted titles and URI attributes and reject control characters. Return formatted or invalid. |
| `links std.coap.link.Filter query` | C | `pure` | Select links by query.name and optional value. Support href, implicit hosts relations and a single trailing prefix wildcard. Preserve input order. |

## std.coap.observe

[Source](../../library/packages/network/coap/wire/coapobserve.hap)

Examples · [Register](../../library/tests/cases/network/coap.hap#L33) · [Notify](../../library/tests/cases/network/coap.hap#L35) · [Cancel](../../library/tests/cases/network/coap.hap#L39) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.observe.Register request` | C | `pure` | Turn a GET or FETCH without an Observe option into a subscription. Send the returned state's request before processing notifications. |
| `state std.coap.observe.Notify event` | C | `pure` | Supply a message and monotonic now in seconds. Use 24-bit serial arithmetic with the 128-second exception. Return the updated subscription, ignore, stale, ended or invalid. |
| `state std.coap.observe.Cancel id` | C | `pure` | Return a deregistration message retaining the subscription token and options. Supply a fresh 16-bit message id. |

## std.coap.oscore

[Source](../../library/packages/network/coap/security/oscore.hap)

Examples · [Context](../../library/tests/cases/network/oscore.hap#L3) · [Protect](../../library/tests/cases/network/oscore.hap#L14) · [Unprotect](../../library/tests/cases/network/oscore.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.oscore.Context spec` | D | `pure` | Derive a pairwise HKDF-SHA-256 and AES-CCM context. Use distinct sender and recipient byte strings of up to seven octets, a secret of at least 16 octets and a durable next sequence number. |
| `ctx std.coap.oscore.Protect spec` | D | `pure` | Seal a request or its single correlated response. Keep the returned context and persist the next sequence before sending. Observe, nested OSCORE and Proxy-Uri are unsupported in this profile. |
| `ctx std.coap.oscore.Unprotect message` | D | `pure` | Check the peer, partial IV, replay window and authentication tag before returning unprotected with message and next context. Retain the old context on failure. |

## std.coap.reliable

[Source](../../library/packages/network/coap/wire/coapstream.hap)

Examples · [Frame](../../library/tests/cases/network/coap.hap#L53) · [Read](../../library/tests/cases/network/coap.hap#L20) · [WebSocket](../../library/tests/cases/network/coap.hap#L57) · [UnwebSocket](../../library/tests/cases/network/coap.hap#L58) · [Start](../../library/tests/cases/network/coap.hap#L60) · [Receive](../../library/tests/cases/network/coap.hap#L61) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.reliable.Frame message` | C | `pure` | Return one RFC 8323 stream frame with a body of at most 16 MiB. Check the peer's advertised message and token limits before sending. |
| `std.coap.reliable.Read raw` | C | `pure` | Parse one stream frame. Return frame containing message and unconsumed rest, need for the next partial field, limit for an oversized body or invalid for malformed input. |
| `std.coap.reliable.WebSocket message` | C | `pure` | Encode a single binary message for WebSocket subprotocol coap. The WebSocket transport supplies message boundaries. |
| `std.coap.reliable.UnwebSocket raw` | C | `pure` | Decode one complete reassembled binary WebSocket payload. A stream length nibble or partial frame is invalid. |
| `std.coap.reliable.Start spec` | C | `pure` | Initialize the local CSM and default peer limits. Supply optional maximum in octets, block support and tokenLimit from 8 to 65804. |
| `state std.coap.reliable.Receive message` | C | `pure` | Apply peer capability updates to the state. Require the initial CSM before ordinary messages. Return state, pong, message, closed or invalid. |

## std.coap.token

[Source](../../library/packages/network/coap/security/coaptoken.hap)

Examples · [Seal](../../library/tests/cases/network/oscore.hap#L33) · [Open](../../library/tests/cases/network/oscore.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.coap.token.Seal spec` | D | `pure` | Authenticate visible client data with a key of at least 32 bytes, endpoint bytes, a fresh eight-byte nonce and unsigned 32-bit expires. The token does not hide the data. |
| `spec std.coap.token.Open token` | D | `pure` | Verify the endpoint binding and authenticator before reading state. Supply now in the same units as expires. Return state, expired or invalid. Replay tracking remains with the client. |

## std.collections.bimap

[Source](../../library/packages/core/collections/bimap.hap)

Examples · [Build](../../library/tests/cases/core/disjoint-bimap.hap#L30) · [Lookup](../../library/tests/cases/core/disjoint-bimap.hap#L33) · [Reverse](../../library/tests/cases/core/disjoint-bimap.hap#L34) · [Entries](../../library/tests/cases/core/disjoint-bimap.hap#L36) · [Put](../../library/tests/cases/core/disjoint-bimap.hap#L32) · [Remove](../../library/tests/cases/core/disjoint-bimap.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.bimap.Build rows` | B | `pure` | Check keys first, then values. Retain the two offending positions. |
| `index std.collections.bimap.Lookup key` | B | `pure` | Look up the value assigned to a key. |
| `index std.collections.bimap.Reverse value` | B | `pure` | Look up the unique key assigned to a value. |
| `std.collections.bimap.Entries index` | B | `pure` | Return the current pairs in forward insertion order. |
| `index std.collections.bimap.Put pair` | B | `pure` | Insert or replace a pair atomically. A value already assigned to a different key reports its owner and leaves both directions unchanged. |
| `index std.collections.bimap.Remove key` | B | `pure` | Remove a key and release its value. Missing keys preserve the index. |

## std.collections.bitset

[Source](../../library/packages/core/collections/bitset.hap)

Examples · [Empty](../../library/tests/cases/core/collection_laws.hap#L5) · [Test](../../library/tests/cases/core/collection_laws.hap#L14) · [Put](../../library/tests/cases/core/collection_laws.hap#L10) · [Count](../../library/tests/cases/core/collection_laws.hap#L12) · [Union](../../library/tests/cases/core/indexes.hap#L51) · [Intersect](../../library/tests/cases/core/collection_laws.hap#L15) · [Except](../../library/tests/cases/core/collection_laws.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.bitset.Empty n` | B | `pure` | Allocate exactly ceiling(size / 8) bytes. Zero is a valid bit count. |
| `set std.collections.bitset.Test i` | B | `pure` | Read one checked, zero-based position. |
| `set std.collections.bitset.Put change` | B | `pure` | Set or clear one flag and preserve the original snapshot. |
| `std.collections.bitset.Count set` | B | `pure` | Count set flags with a single lookup per byte. Padding is always zero. |
| `a std.collections.bitset.Union b` | B | `pure` | Combine equal-size sets without unpacking the bytes. |
| `a std.collections.bitset.Intersect b` | B | `pure` | Retain only flags present in both equal-size sets. |
| `a std.collections.bitset.Except b` | B | `pure` | Remove the right flags from the left set. |

## std.collections.bloom

[Source](../../library/packages/core/collections/bloom.hap)

Examples · [Create](../../library/tests/cases/core/collection_laws.hap#L20) · [Add](../../library/tests/cases/core/collection_laws.hap#L21) · [MayContain](../../library/tests/cases/core/collection_laws.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.bloom.Create spec` | B | `pure` | Create a byte-key membership filter with a power-of-two bit count and one to 64 probes, at most one per bit. Invalid counts return invalid. |
| `filter std.collections.bloom.Add data` | B | `pure` | Set every probe for one byte string. There is deliberately no deletion. |
| `filter std.collections.bloom.MayContain data` | B | `pure` | False rules out membership. True requires confirmation by the caller. |

## std.collections.cache

[Source](../../library/packages/core/collections/policycache.hap)

Examples · [Create](../../library/tests/cases/application/admission.hap#L80) · [Put](../../library/tests/cases/core/collection_laws.hap#L62) · [Get](../../library/tests/cases/core/collection_laws.hap#L63) · [Prune](../../library/tests/cases/core/collection_laws.hap#L78) · [Invalidate](../../library/tests/cases/application/admission.hap#L86) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.cache.Create spec` | B | `pure` | Snapshots are ordered from least to most recent. All time comes from the caller. An optional positive TTL runs from the last write. |
| `cache std.collections.cache.Put entry` | B | `pure` | A replacement counts as another use. LFU breaks frequency ties by least recent use. New entries start at one use. |
| `cache std.collections.cache.Get probe` | B | `pure` | Hits promote to most recent and increase frequency. Even a miss returns the snapshot after expiry. Reads never extend a deadline. |
| `cache std.collections.cache.Prune now` | B | `pure` | Expiration is inclusive at the deadline, before lookup or eviction. |
| `cache std.collections.cache.Invalidate probe` | B | `pure` | Remove a key after expiring stale entries, without promoting a hit. |

## std.collections.deque

[Source](../../library/packages/core/collections/deque.hap)

Examples · [Empty](../../library/tests/cases/core/collection_laws.hap#L57) · [PushFront](../../library/tests/cases/core/editor.hap#L15) · [PushBack](../../library/tests/cases/core/collection_laws.hap#L57) · [PopFront](../../library/tests/cases/core/collection_laws.hap#L58) · [PopBack](../../library/tests/cases/core/editor.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.deque.Empty _` | B | `pure` | Create an empty double-ended queue. Read the front half in storage order and the back half in reverse. |
| `q std.collections.deque.PushFront x` | B | `pure` | Return a deque with the new value added at the front. |
| `q std.collections.deque.PushBack x` | B | `pure` | Return a deque with the new value added at the back. |
| `std.collections.deque.PopFront q` | B | `pure` | Return the front value and the remaining deque, or the empty alternative. |
| `std.collections.deque.PopBack q` | B | `pure` | Return the back value and the remaining deque, or the empty alternative. |

## std.collections.fenwick

[Source](../../library/packages/core/collections/fenwick.hap)

Examples · [From](../../library/tests/cases/core/range-indexes.hap#L5) · [Add](../../library/tests/cases/core/range-indexes.hap#L6) · [Prefix](../../library/tests/cases/core/range-indexes.hap#L8) · [Range](../../library/tests/cases/core/range-indexes.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.fenwick.From values` | B | `pure` | Build a binary indexed tree in one scan. Exact integer and rational totals allow a range to be computed by subtracting two prefixes. |
| `tree std.collections.fenwick.Add update` | B | `pure` | Increment one zero-based position. Gather the affected ancestors first so that a single scatter installs the entire update. |
| `tree std.collections.fenwick.Prefix stop` | B | `pure` | Sum positions strictly below stop, including the empty prefix. |
| `tree std.collections.fenwick.Range span` | B | `pure` | Sum a half-open range [start, stop). |

## std.collections.heap

[Source](../../library/packages/core/collections/heap.hap)

Examples · [Empty](../../library/tests/cases/core/editor.hap#L21) · [Push](../../library/tests/cases/core/editor.hap#L21) · [Pop](../../library/tests/cases/core/editor.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.heap.Empty before` | B | `pure` | Create an empty priority queue using a strict weak ordering on priorities. Items tied under that order retain their insertion order. |
| `q std.collections.heap.Push item` | B | `pure` | Insert an item into the priority queue and return the new queue value. |
| `std.collections.heap.Pop q` | B | `pure` | Return the first item by priority along with the remaining queue, or the empty alternative. |

## std.collections.hyperloglog

[Source](../../library/packages/core/sketches/hyperloglog.hap)

Examples · [Create](../../library/tests/cases/core/collection_laws.hap#L144) · [Add](../../library/tests/cases/core/collection_laws.hap#L145) · [Estimate](../../library/tests/cases/core/streaming-summaries.hap#L45) · [Merge](../../library/tests/cases/core/collection_laws.hap#L147) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.hyperloglog.Create precision` | B | `pure` | Allocate 2^p six-bit ranks as bytes. The precision bounds make the memory cost explicit and keep both small- and large-range corrections. |
| `counter std.collections.hyperloglog.Add key` | B | `pure` | Index by the high bits and count leading zeros of the remaining hash. The all-zero tail has rank one greater than its bit length. |
| `std.collections.hyperloglog.Estimate counter` | B | `pure` | Estimate distinct keys from the harmonic mean of register weights. Use linear counting for small sets and a finite hash-space correction at the upper end. A saturated counter has no finite estimate. |
| `a std.collections.hyperloglog.Merge b` | B | `pure` | Register-wise maxima estimate the union, even with overlapping inputs. |

## std.collections.intervaltree

[Source](../../library/packages/core/collections/intervaltree.hap)

Examples · [Build](../../library/tests/cases/core/range-indexes.hap#L58) · [Overlaps](../../library/tests/cases/core/range-indexes.hap#L59) · [At](../../library/tests/cases/core/range-indexes.hap#L60) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.intervaltree.Build intervals` | B | `pure` | Build from rows with exact start and stop fields. Other fields remain with the caller. All replies index the original rows, including ties. |
| `tree std.collections.intervaltree.Overlaps span` | B | `pure` | Report the input positions intersecting [start, stop) in input order. |
| `tree std.collections.intervaltree.At x` | B | `pure` | Find intervals whose start is at or before x and whose stop exceeds x. |

## std.collections.map

[Source](../../library/packages/core/collections/map.hap)

Examples · [Build](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap#L2) · [Lookup](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap#L8) · [Entries](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap#L18) · [Put](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap#L21) · [Remove](../../tools/benchmarker/suites/giga/hapanta/src/desk/service/subscriptions.hap#L12) · [Merge](../../library/tests/cases/core/collection_laws.hap#L104) · [Diff](../../library/tests/cases/core/collection_laws.hap#L105) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.map.Build entries` | A | `pure` | Build an immutable map from key-value entries. Report the first duplicate key and its two positions. |
| `map std.collections.map.Lookup key` | A | `pure` | Return found with the stored value, including unit, or absent when the whole key is missing. |
| `std.collections.map.Entries map` | A | `pure` | Return the map's key-value entries in insertion order, including replacements in their original positions. |
| `map std.collections.map.Put entry` | B | `pure` | Return a new map with the entry inserted or replaced. A new key appends and a replacement keeps its position. |
| `map std.collections.map.Remove key` | B | `pure` | Return a map with the key removed. An absent key preserves the input map. |
| `map std.collections.map.Merge spec` | B | `pure` | Merge two snapshots. By default report the first duplicate. A pure resolve callback receives key, left and right and returns the new value for that key. |
| `before std.collections.map.Diff after` | B | `pure` | Compare snapshots by key and whole-value equality. Keep before-order for removals and changes and after-order for additions. |

## std.collections.multimap

[Source](../../library/packages/core/collections/multimap.hap)

Examples · [From](../../library/tests/cases/core/collection_laws.hap#L53) · [Lookup](../../library/tests/cases/core/collection_laws.hap#L55) · [Add](../../library/tests/cases/core/collection_laws.hap#L54) · [Remove](../../library/tests/cases/core/collection_laws.hap#L54) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.multimap.From rows` | B | `pure` | Each map value seals one vector. Preserve duplicates and insertion order within a key even when the groups have different lengths. |
| `index std.collections.multimap.Lookup key` | B | `pure` | Distinguish an absent key from a group containing unit. |
| `index std.collections.multimap.Add entry` | B | `pure` | Append one scalar value to its group, creating the key if needed. |
| `index std.collections.multimap.Remove entry` | B | `pure` | Delete only the first matching pair, dropping a group that becomes empty. |

## std.collections.multiset

[Source](../../library/packages/core/collections/multiset.hap)

Examples · [From](../../library/tests/cases/core/collection_laws.hap#L40) · [Count](../../library/tests/cases/core/collection_laws.hap#L44) · [Adjust](../../library/tests/cases/core/collection_laws.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.multiset.From xs` | B | `pure` | A frequency map stores only positive counts. Group once in encounter order. |
| `bag std.collections.multiset.Count key` | B | `pure` | Absent keys have multiplicity zero. |
| `bag std.collections.multiset.Adjust change` | B | `pure` | Apply a signed count change without expanding the bag. Report the available multiplicity on underflow and remove the final occurrence. |

## std.collections.ordered

[Source](../../library/packages/core/collections/keyorder.hap)

Examples · [From](../../library/tests/cases/core/collection_laws.hap#L84) · [Build](../../library/tests/cases/core/collection_laws.hap#L83) · [Lookup](../../library/tests/cases/core/collection_laws.hap#L85) · [Put](../../library/tests/cases/core/collection_laws.hap#L84) · [Remove](../../library/tests/cases/core/collection_laws.hap#L86) · [Range](../../library/tests/cases/core/collection_laws.hap#L87) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.ordered.From xs` | B | `pure` | Build a sorted set from scalar keys. Keep the first representative of each ordering tie, including opposite signs of floating zero. |
| `std.collections.ordered.Build rows` | B | `pure` | Build an ordered map, rejecting ordering ties and naming original positions. |
| `index std.collections.ordered.Lookup key` | B | `pure` | Return the matching key for a set or its associated value for a map. |
| `index std.collections.ordered.Put item` | B | `pure` | Replace an equal key or insert in sorted position. |
| `index std.collections.ordered.Remove key` | B | `pure` | Deleting an absent key leaves the ordered snapshot unchanged. |
| `index std.collections.ordered.Range bounds` | B | `pure` | Half-open range [start, stop). Reversed endpoints yield no rows. |

## std.collections.persistent

[Source](../../library/packages/core/collections/persistent.hap)

Examples · [From](../../library/tests/cases/core/branching.hap#L2) · [At](../../library/tests/cases/core/branching.hap#L7) · [Put](../../library/tests/cases/core/branching.hap#L3) · [Append](../../library/tests/cases/core/branching.hap#L4) · [Pop](../../library/tests/cases/core/branching.hap#L9) · [Split](../../library/tests/cases/core/branching.hap#L51) · [Concat](../../library/tests/cases/core/branching.hap#L21) · [Items](../../library/tests/cases/core/branching.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.persistent.From xs` | B | `pure` | Freeze a vector as a balanced tree of immutable leaves. |
| `vector std.collections.persistent.At i` | B | `pure` | Read one zero-based position. |
| `vector std.collections.persistent.Put item` | B | `pure` | Replace one cell. Preserve the old root and every untouched branch. |
| `vector std.collections.persistent.Append x` | B | `pure` | Append one cell, rebalancing along the right spine as needed. |
| `std.collections.persistent.Pop vector` | B | `pure` | Remove the last cell and return both it and the shorter vector. |
| `vector std.collections.persistent.Split i` | B | `pure` | Split before a position or at the end. Both halves keep the axis. |
| `a std.collections.persistent.Concat b` | B | `pure` | Join compatible snapshots by rebalancing along their adjoining spines. |
| `std.collections.persistent.Items vector` | B | `pure` | Materialize the cells with the original vector axis. |

## std.collections.quantile

[Source](../../library/packages/core/sketches/quantile.hap)

Examples · [Create](../../library/tests/cases/core/streaming-summaries.hap#L79) · [Feed](../../library/tests/cases/core/streaming-summaries.hap#L81) · [Estimate](../../library/tests/cases/core/streaming-summaries.hap#L86) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.quantile.Create tolerance` | B | `pure` | Start a deterministic Greenwald–Khanna rank summary with 0 < ε < 1/2. |
| `summary std.collections.quantile.Feed samples` | B | `pure` | Ingest a vector atomically. Compression depends on the global count so a change of batch boundaries cannot affect the summary. |
| `summary std.collections.quantile.Estimate probability` | B | `pure` | Return an observed value within ε times the count of the requested nearest rank. Probabilities zero and one select the exact extrema. |

## std.collections.ring

[Source](../../library/packages/core/collections/ring.hap)

Examples · [Empty](../../library/tests/cases/core/collection_laws.hap#L59) · [Push](../../library/tests/cases/core/collection_laws.hap#L59) · [Pop](../../library/tests/cases/core/collection_laws.hap#L60) · [Items](../../library/tests/cases/core/editor.hap#L59) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.ring.Empty capacity` | B | `pure` | Fixed storage. The next write after filling the buffer overwrites its oldest item. A sealed slot can hold any value, including unit. |
| `ring std.collections.ring.Push item` | B | `pure` | Write one slot, moving the head only when full. |
| `std.collections.ring.Pop ring` | B | `pure` | Release the oldest slot and return its value with the remaining buffer. |
| `std.collections.ring.Items ring` | B | `pure` | Return boxed items in chronological order across a wrap. |

## std.collections.rope

[Source](../../library/packages/core/collections/rope.hap)

Examples · [From](../../library/tests/cases/core/branching.hap#L82) · [Concat](../../library/tests/cases/core/branching.hap#L87) · [At](../../library/tests/cases/core/branching.hap#L83) · [Slice](../../library/tests/cases/core/branching.hap#L84) · [Replace](../../library/tests/cases/core/branching.hap#L90) · [Text](../../library/tests/cases/core/branching.hap#L85) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.rope.From source` | B | `pure` | Divide text into a balanced rope. The root length counts scalars. |
| `a std.collections.rope.Concat b` | B | `pure` | Join ropes, sharing subtrees away from the join. |
| `rope std.collections.rope.At i` | B | `pure` | Look up a single character without constructing a substring. |
| `rope std.collections.rope.Slice span` | B | `pure` | Return the subrope covering [start, stop). |
| `rope std.collections.rope.Replace edit` | B | `pure` | Replace [start, stop) with text. Empty spans insert, empty text deletes. |
| `std.collections.rope.Text rope` | B | `pure` | Materialize all leaves as a single text value. |

## std.collections.segmenttree

[Source](../../library/packages/core/collections/segmenttree.hap)

Examples · [Build](../../library/tests/cases/core/range-indexes.hap#L32) · [Query](../../library/tests/cases/core/range-indexes.hap#L38) · [Put](../../library/tests/cases/core/range-indexes.hap#L37) · [Update](../../library/tests/cases/core/range-indexes.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.segmenttree.Build spec` | B | `pure` | Build an associative fold with an identity. Lazy range updates need apply and compose together. All callbacks must be pure. |
| `tree std.collections.segmenttree.Query span` | B | `pure` | Fold a half-open interval. Empty intervals return the identity. |
| `tree std.collections.segmenttree.Put item` | B | `pure` | Replace one position, honoring earlier deferred changes on its path. |
| `tree std.collections.segmenttree.Update edit` | B | `pure` | Apply a change over [start, stop). Compose receives older then newer. |

## std.collections.set

[Source](../../library/packages/core/collections/set.hap)

Examples · [From](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/identity.hap#L15) · [Contains](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/ticketController.hap#L28) · [Union](../../library/tests/cases/core/collections.hap#L42) · [Intersect](../../library/tests/cases/core/collections.hap#L43) · [Except](../../library/tests/cases/core/collections.hap#L44) · [Items](../../library/tests/cases/core/collections.hap#L42) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.set.From xs` | B | `pure` | Keep one copy of each whole item in first-occurrence order. Use Items to retrieve that sequence. |
| `s std.collections.set.Contains item` | B | `pure` | Test whether the item belongs to the set. |
| `s std.collections.set.Union t` | B | `pure` | Return the union, preserving left order and appending unseen items from the right. |
| `s std.collections.set.Intersect t` | B | `pure` | Keep items found in both sets, in the left set's order. |
| `s std.collections.set.Except t` | B | `pure` | Keep left-set items that are absent from the right set, in left order. |
| `std.collections.set.Items s` | B | `pure` | Return the distinct items in first-occurrence order. |

## std.collections.sketch

[Source](../../library/packages/core/sketches/sketch.hap)

Examples · [Create](../../library/tests/cases/core/collection_laws.hap#L149) · [Add](../../library/tests/cases/core/collection_laws.hap#L151) · [Estimate](../../library/tests/cases/core/collection_laws.hap#L154) · [Merge](../../library/tests/cases/core/collection_laws.hap#L153) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.sketch.Create spec` | B | `pure` | Allocate a Count-Min table after checking the product against the caller's cell budget. A row has one 32-bit hash address space. |
| `sketch std.collections.sketch.Add entry` | B | `pure` | Add an exact nonnegative count to one bucket in each row. |
| `sketch std.collections.sketch.Estimate key` | B | `pure` | Collisions can only increase the minimum, never decrease it. |
| `a std.collections.sketch.Merge b` | B | `pure` | Add counts for equally shaped sketches of two stream partitions. |

## std.collections.spatial

[Source](../../library/packages/math/spatial/rtree.hap)

Examples · [RTree](../../library/tests/cases/math/rtree.hap#L4) · [Overlaps](../../library/tests/cases/math/rtree.hap#L8) · [Containing](../../library/tests/cases/math/rtree.hap#L5) · [Insert](../../library/tests/cases/math/rtree.hap#L63) · [Update](../../library/tests/cases/math/rtree.hap#L65) · [Remove](../../library/tests/cases/math/rtree.hap#L67) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.spatial.RTree spec` | B | `pure` | Bulk-load closed boxes from matching low and high matrices with capacity at least two. Each row gives the initial index. Return inverted with the first bad row if any lower bound exceeds its upper bound. |
| `tree std.collections.spatial.Overlaps bounds` | B | `pure` | Return stable indices of boxes touching or intersecting the closed query box in ascending order, pruning disjoint parent boxes. |
| `tree std.collections.spatial.Containing point` | B | `pure` | Locate all boxes containing a point, including their boundaries. |
| `tree std.collections.spatial.Insert bounds` | B | `pure` | Insert a closed box and return its new index and tree. Removed indices stay retired in later versions of this tree. |
| `tree std.collections.spatial.Update edit` | B | `pure` | Change one box without changing its index or any other row number. |
| `tree std.collections.spatial.Remove index` | B | `pure` | Remove one box by stable index, or report its absence. |

## std.collections.suffix

[Source](../../library/packages/core/collections/suffix.hap)

Examples · [Build](../../library/tests/cases/core/substring-indexes.hap#L2) · [Find](../../library/tests/cases/core/substring-indexes.hap#L6) · [LongestRepeated](../../library/tests/cases/core/substring-indexes.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.suffix.Build source` | B | `pure` | Prefix doubling grades integer rank pairs without constructing the suffix strings. Keep one packed rank vector per unfinished level. |
| `index std.collections.suffix.Find pattern` | B | `pure` | Find all overlapping occurrences in scalar position order. The empty pattern occurs at every boundary, including the end of the text. |
| `std.collections.suffix.LongestRepeated index` | B | `pure` | Return the lexically first longest substring occurring at least twice. Its two suffixes may overlap. |

## std.collections.trie

[Source](../../library/packages/core/collections/trie.hap)

Examples · [Empty](../../library/tests/cases/core/collection_laws.hap#L90) · [Add](../../library/tests/cases/core/collection_laws.hap#L90) · [Remove](../../library/tests/cases/core/collection_laws.hap#L92) · [Contains](../../library/tests/cases/core/collection_laws.hap#L95) · [Complete](../../library/tests/cases/core/collection_laws.hap#L93) · [Compile](../../library/tests/cases/core/substring-indexes.hap#L30) · [FindAll](../../library/tests/cases/core/substring-indexes.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.trie.Empty _` | B | `pure` | Create an empty prefix tree with Unicode scalar edges. Its root can store the empty string independently of every nonempty key. |
| `root std.collections.trie.Add word` | B | `pure` | Insert a word without changing other branches or duplicating a terminal. |
| `root std.collections.trie.Remove word` | B | `pure` | Delete only the named word and prune any newly empty branches. |
| `root std.collections.trie.Contains word` | B | `pure` | A prefix alone is not a stored word. |
| `root std.collections.trie.Complete spec` | B | `pure` | Visit the matching subtree in lexical order, stopping at the limit. |
| `std.collections.trie.Compile patterns` | B | `pure` | Compile Unicode patterns into an Aho–Corasick matcher. Repeated patterns retain distinct positions. Empty patterns are rejected. |
| `machine std.collections.trie.FindAll source` | B | `pure` | Emit every overlapping match in ending position order, then by decreasing length and input position. Offsets count Unicode scalars. |

## std.collections.unionfind

[Source](../../library/packages/core/collections/unionfind.hap)

Examples · [Create](../../library/tests/cases/core/disjoint-bimap.hap#L5) · [Find](../../library/tests/cases/core/disjoint-bimap.hap#L9) · [Connected](../../library/tests/cases/core/disjoint-bimap.hap#L12) · [Union](../../library/tests/cases/core/disjoint-bimap.hap#L6) · [Groups](../../library/tests/cases/core/disjoint-bimap.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.collections.unionfind.Create count` | B | `pure` | Create a singleton partition of the positions 0 through count-1. |
| `sets std.collections.unionfind.Find i` | B | `pure` | Find a representative and its component size without modifying the partition. |
| `sets std.collections.unionfind.Connected pair` | B | `pure` | Test whether two positions belong to the same set. |
| `sets std.collections.unionfind.Union pair` | B | `pure` | Attach the smaller tree to the larger one. Ties favor the lesser root. Each time the depth of a node increases its set at least doubles. |
| `std.collections.unionfind.Groups sets` | B | `pure` | Enumerate groups in order of their first position. Pointer doubling obtains every root together, leaving earlier snapshots intact. |

## std.compress

[Source](../../library/packages/compression/streams/compress.hap)

Examples · [Start](../../library/tests/cases/compression/streams.hap#L4) · [Feed](../../library/tests/cases/compression/streams.hap#L6) · [Finish](../../library/tests/cases/compression/streams.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.Start options` | B | `pure` | Create an encoder or decoder state from codec, mode, block (1–65536 bytes) and cumulative uncompressed limit. Optional wire selects records or native segments. Only sharedbrotli accepts a nonempty dictionary up to 65536 bytes. Reports invalid, limit or unsupported. |
| `s std.compress.Feed input` | B | `pure` | Process at most one block or segment. On step, keep state and resubmit the suffix starting at used even when bytes is empty. The decoder buffers incomplete input and charges decoded bytes against the original limit. |
| `std.compress.Finish s` | B | `pure` | Return the encoder's final wire bytes, or validate the decoder boundary and return empty bytes. A truncated segment or missing record terminator reports invalid. |

## std.compress.brotli

[Source](../../library/packages/compression/brotli/brotli.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L100) · [Decode](../../library/tests/cases/compression/codecs.hap#L42) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L102) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.brotli.Encode data` | B | `pure` | Encode a byte vector as one RFC 7932 stream. Very small inputs use stored blocks. No dictionary or outer length prefix is added. |
| `std.compress.brotli.Decode data` | B | `pure` | Decode one ordinary Brotli stream to bytes using a 16 MiB output budget. Use DecodeWithin to set the budget explicitly. |
| `limit std.compress.brotli.DecodeWithin data` | B | `pure` | Decode one ordinary Brotli stream with the left output byte budget. Return bytes on success, limit on excess output or invalid for malformed input. |

## std.compress.bzip2

[Source](../../library/packages/compression/bzip2/bzip2.hap)

Examples · [Encode](../../library/tests/cases/compression/bzip2.hap#L7) · [DecodeWithin](../../library/tests/cases/compression/bzip2.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.bzip2.Encode data` | B | `pure` | Encode bytes in one BZh1 stream with independent blocks and a combined CRC. The result includes its stream header and end marker. |
| `budget std.compress.bzip2.DecodeWithin data` | B | `pure` | Decode one BZh1 through BZh9 stream within the left byte budget. Check both block and combined CRCs. Randomized blocks report unsupported. |

## std.compress.deflate

[Source](../../library/packages/compression/deflate/deflate.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L56) · [Decode](../../library/tests/cases/compression/codecs.hap#L8) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L58) · [EncodeWith](../../library/tests/cases/compression/codecs.hap#L121) · [DecodeWith](../../library/tests/cases/compression/codecs.hap#L122) · [DecodeWithWithin](../../library/tests/cases/compression/codecs.hap#L123) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.deflate.Encode data` | B | `pure` | Return one complete raw RFC 1951 stream without a dictionary, outer checksum or container header. |
| `std.compress.deflate.Decode data` | B | `pure` | Return bytes for one raw DEFLATE stream under 16 MiB. Reject trailing input. Use DecodeWith if the stream needs preset history. |
| `limit std.compress.deflate.DecodeWithin data` | B | `pure` | Decode exactly one raw DEFLATE stream without a dictionary. The left integer bounds output in bytes. Surplus input reports invalid. |
| `dictionary std.compress.deflate.EncodeWith data` | B | `pure` | Encode raw DEFLATE using at most the last 32 KiB of the left byte vector as preset history. Supply the same history when decoding. |
| `dictionary std.compress.deflate.DecodeWith data` | B | `pure` | Decode exactly one raw stream with the left preset history and a 16 MiB output budget. History bytes do not count as output. |
| `options std.compress.deflate.DecodeWithWithin data` | B | `pure` | Decode one raw stream using the left record's dictionary bytes and output limit. Require exact input consumption. Return bytes, invalid or limit. |

## std.compress.gzip

[Source](../../library/packages/compression/deflate/gzip.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L78) · [Decode](../../library/tests/cases/application/otlp.hap#L37) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.gzip.Encode data` | B | `pure` | Return one gzip member for the byte vector. Write a zero timestamp, no optional fields, a CRC32 and the input length modulo 2³². |
| `std.compress.gzip.Decode data` | B | `pure` | Check all gzip members and concatenate their bytes within a combined 16 MiB budget. A malformed later member invalidates the entire result. |
| `limit std.compress.gzip.DecodeWithin data` | B | `pure` | Decode concatenated gzip members with the left total output byte budget. Check optional header fields, CRCs and sizes before returning bytes. |

## std.compress.lz4

[Source](../../library/packages/compression/blocks/lz4.hap)

Examples · [Encode](../../library/tests/cases/compression/blocks.hap#L7) · [DecodeWithin](../../library/tests/cases/compression/blocks.hap#L8) · [EncodeFrame](../../library/tests/cases/compression/lz4-frames.hap#L15) · [DecodeFrameWithin](../../library/tests/cases/compression/lz4-frames.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.lz4.Encode data` | B | `pure` | Emit literal and match sequences with a final literal-only token. |
| `budget std.compress.lz4.DecodeWithin data` | B | `pure` | Expand a raw LZ4 block without a dictionary under the left output byte budget. Use DecodeFrameWithin when input has frame headers. |
| `std.compress.lz4.EncodeFrame data` | B | `pure` | Encode independent 64 KiB blocks, announcing the original size and protecting the complete uncompressed content with XXH32. |
| `budget std.compress.lz4.DecodeFrameWithin input` | B | `pure` | Decode one frame. Linked blocks see only the preceding 64 KiB. Dictionaries, skippable frames and trailing bytes are rejected. |

## std.compress.lzma

[Source](../../library/packages/compression/lzma/lzma.hap)

Examples · [Encode](../../library/tests/cases/compression/lzma.hap#L7) · [DecodeWithin](../../library/tests/cases/compression/lzma.hap#L8) · [EncodeChunks](../../library/tests/cases/compression/lzma.hap#L15) · [DecodeChunksWithin](../../library/tests/cases/compression/lzma.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.lzma.Encode data` | B | `pure` | Encode a byte vector with a .lzma header, known uncompressed length and 4 KiB dictionary. For raw LZMA2 use EncodeChunks. |
| `budget std.compress.lzma.DecodeWithin data` | B | `pure` | Decode a .lzma stream within the left output budget. Accept a known length or an all-ones unknown length with an end marker. |
| `std.compress.lzma.EncodeChunks data` | B | `pure` | Emit a complete raw LZMA2 sequence with independent chunks and a terminator. Store incompressible chunks verbatim. |
| `budget std.compress.lzma.DecodeChunksWithin data` | B | `pure` | Decode one complete raw LZMA2 sequence with no external history. Enforce the caller's byte budget across compressed and stored chunks. |

## std.compress.sharedbrotli

[Source](../../library/packages/compression/brotli/sharedbrotli.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L49) · [Decode](../../library/tests/cases/compression/codecs.hap#L48) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L52) · [EncodeDictionary](../../library/tests/cases/compression/codecs.hap#L111) · [DecodeDictionary](../../library/tests/cases/compression/codecs.hap#L112) · [Frame](../../library/tests/cases/compression/codecs.hap#L114) · [Unframe](../../library/tests/cases/compression/codecs.hap#L115) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `dictionary std.compress.sharedbrotli.Encode data` | B | `pure` | Use the left byte vector as LZ77 history outside the window. An empty prefix selects ordinary Brotli. The raw stream omits the prefix. |
| `dictionary std.compress.sharedbrotli.Decode data` | B | `pure` | Decode an unframed stream under 16 MiB using the left prefix as shared history. The caller must supply the encoder's prefix. |
| `options std.compress.sharedbrotli.DecodeWithin data` | B | `pure` | Supply a record with dictionary prefix bytes and output limit. Decode one unframed stream with shared history and large-window support. |
| `std.compress.sharedbrotli.EncodeDictionary dictionary` | B | `pure` | Serialize one LZ77 prefix with the built-in word and transform lists. |
| `std.compress.sharedbrotli.DecodeDictionary data` | B | `pure` | Extract the prefix bytes from an RFC 9841 dictionary using the built-in lists. Reject missing, overlong or trailing fields as invalid. |
| `std.compress.sharedbrotli.Frame data` | B | `pure` | Frame one byte vector as an RFC 9841 resource. Select stored or compressed data by size and omit optional metadata and external references. |
| `limit std.compress.sharedbrotli.Unframe data` | B | `pure` | Decode one resource within the left byte budget. Accumulate continuation chunks before decoding and accept zero-filled padding. |

## std.compress.snappy

[Source](../../library/packages/compression/blocks/snappy.hap)

Examples · [Encode](../../library/tests/cases/compression/blocks.hap#L14) · [DecodeWithin](../../library/tests/cases/compression/blocks.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.snappy.Encode data` | B | `pure` | Emit a raw length-prefixed Snappy block, splitting long copies at 64 bytes. |
| `budget std.compress.snappy.DecodeWithin data` | B | `pure` | Decode a raw length-prefixed Snappy block under the left output budget. Check all three copy forms and reject references before the output. |

## std.compress.xz

[Source](../../library/packages/compression/lzma/xz.hap)

Examples · [Encode](../../library/tests/cases/compression/lzma.hap#L23) · [DecodeWithin](../../library/tests/cases/compression/lzma.hap#L24) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.xz.Encode data` | B | `pure` | Emit one LZMA2 block with the CRC32 check and a matching stream index. |
| `budget std.compress.xz.DecodeWithin data` | B | `pure` | Decode one XZ stream with LZMA2 blocks up to the left output budget. Verify sizes, padding, index and footer. Support no check, CRC32 and CRC64. |

## std.compress.zlib

[Source](../../library/packages/compression/deflate/zlib.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L67) · [Decode](../../library/tests/cases/compression/codecs.hap#L15) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L69) · [EncodeWith](../../library/tests/cases/compression/codecs.hap#L18) · [DecodeWith](../../library/tests/cases/compression/codecs.hap#L19) · [DecodeWithWithin](../../library/tests/cases/compression/codecs.hap#L128) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.zlib.Encode data` | B | `pure` | Wrap one DEFLATE stream in a zlib header advertising a 32 KiB window and append the Adler-32 of the original bytes. |
| `std.compress.zlib.Decode data` | B | `pure` | Decode and verify exactly one stream with a 16 MiB budget. |
| `limit std.compress.zlib.DecodeWithin data` | B | `pure` | Decode one zlib stream with no preset history. Limit uncompressed bytes with the left integer and verify Adler-32 before returning bytes. |
| `dictionary std.compress.zlib.EncodeWith data` | B | `pure` | Encode a zlib stream. For nonempty left dictionary bytes, include the ID of the full dictionary and use its suffix as DEFLATE history. |
| `dictionary std.compress.zlib.DecodeWith data` | B | `pure` | Decode one stream with a 16 MiB output budget. If the header requests preset history, check the entire left dictionary against its ID. |
| `options std.compress.zlib.DecodeWithWithin data` | B | `pure` | Use the dictionary and output limit in the left record. Validate the window, requested dictionary ID, body length and Adler-32. Return bytes, limit or invalid. |

## std.compress.zstd

[Source](../../library/packages/compression/zstandard/zstd.hap)

Examples · [Encode](../../library/tests/cases/compression/codecs.hap#L89) · [Decode](../../library/tests/cases/compression/codecs.hap#L34) · [DecodeWithin](../../library/tests/cases/compression/codecs.hap#L91) · [EncodeWith](../../library/tests/cases/compression/codecs.hap#L131) · [DecodeWith](../../library/tests/cases/compression/codecs.hap#L132) · [DecodeWithWithin](../../library/tests/cases/compression/codecs.hap#L133) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.compress.zstd.Encode data` | B | `pure` | Encode one checksummed Zstandard frame without a dictionary. Choose raw, repeated-byte or compressed blocks of at most 128 KiB. |
| `std.compress.zstd.Decode data` | B | `pure` | Decode concatenated Zstandard frames with a 16 MiB total output budget. Skip metadata frames and check content sizes and optional checksums. |
| `limit std.compress.zstd.DecodeWithin data` | B | `pure` | Decode concatenated frames without a dictionary. The left byte budget covers all output. A window above 8 MiB reports limit. |
| `dictionary std.compress.zstd.EncodeWith data` | B | `pure` | Use raw history for the first block. Subsequent blocks stand alone. |
| `dictionary std.compress.zstd.DecodeWith data` | B | `pure` | Use the left dictionary for the input frames under a combined 16 MiB output budget. Reject mismatched nonzero dictionary IDs. |
| `options std.compress.zstd.DecodeWithWithin data` | B | `pure` | Use the left record's dictionary and cumulative byte limit. Check announced frame sizes, dictionary IDs, the 8 MiB window cap and any frame checksums. |

## std.contacts.jcard

[Source](../../library/packages/formats/organizer/json/jcard.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L21) · [Write](../../library/tests/cases/formats/contacts.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.contacts.jcard.Parse data` | D | `pure` | Read one UTF-8 jCard array and check its required version property. Return the corresponding ordered vCard properties under card. |
| `std.contacts.jcard.Write card` | D | `pure` | Convert one validated vCard property vector into UTF-8 jCard bytes. Reparse the result to reject unsupported property representations. |

## std.contacts.jscontact

[Source](../../library/packages/formats/organizer/contacts/jscontact.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L57) · [Write](../../library/tests/cases/formats/contacts.hap#L61) · [FromVCard](../../library/tests/cases/formats/contacts.hap#L46) · [ToVCard](../../library/tests/cases/formats/contacts.hap#L50) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.contacts.jscontact.Parse data` | D | `pure` | Validate a JSContact card from UTF-8 JSON. Return the original JSON cursor under card to preserve extension properties. |
| `std.contacts.jscontact.Write node` | D | `pure` | Validate the card cursor and emit version 2.0 JSON under bytes. Reuse its original JSON bytes if the version is already present. |
| `std.contacts.jscontact.FromVCard props` | D | `pure` | Convert vCard properties to JSContact 2.0 without synthesizing an identifier. |
| `std.contacts.jscontact.ToVCard node` | D | `pure` | Convert a JSContact cursor into properties ready for vCard formatting. |

## std.contacts.vcard

[Source](../../library/packages/formats/organizer/cards/vcard.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L3) · [Format](../../library/tests/cases/formats/contacts.hap#L8) · [ParseAll](../../library/tests/cases/formats/contacts.hap#L11) · [FormatAll](../../library/tests/cases/formats/contacts.hap#L13) · [Values](../../library/tests/cases/formats/contacts.hap#L7) · [Components](../../library/tests/cases/formats/contacts.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.contacts.vcard.Parse word` | D | `pure` | Read one vCard 4.0 envelope. Return ordered properties between VERSION and END under card, retaining groups, parameters and escaped values. |
| `std.contacts.vcard.Format props` | D | `pure` | Validate the property vector and produce a vCard 4.0 envelope under formatted. Fold lines on scalar boundaries and terminate them with CRLF. |
| `std.contacts.vcard.ParseAll word` | D | `pure` | Read a nonempty stream of consecutive cards. |
| `std.contacts.vcard.FormatAll cards` | D | `pure` | Format a vector of boxed cards in order. A malformed card rejects the entire stream instead of returning a partial document. |
| `name std.contacts.vcard.Values card` | D | `pure` | Return the raw values for all occurrences of a property. |
| `std.contacts.vcard.Components line` | D | `pure` | Split structured text before unescaping individual component lists. |

## std.contacts.xcard

[Source](../../library/packages/formats/organizer/xml/xcard.hap)

Examples · [Parse](../../library/tests/cases/formats/contacts.hap#L36) · [Write](../../library/tests/cases/formats/contacts.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.contacts.xcard.Parse data` | D | `pure` | Read the ordered cards in a namespaced xCard document from XML bytes. The result uses the same boxed card vectors as vCard.ParseAll. |
| `std.contacts.xcard.Write contacts` | D | `pure` | Serialize a nonempty vector of boxed vCard property vectors into an xCard document. Return UTF-8 bytes with the vCard XML namespace. |

## std.crypto

[Source](../../library/packages/security/cryptography/crypto.hap)

Examples · [HmacSha256](../../tools/benchmarker/suites/giga/hapanta/src/desk/security/credentials.hap#L3) · [FixedEqual](../../tools/benchmarker/suites/giga/hapanta/src/desk/security/credentials.hap#L4) · [HkdfSha256](../../library/tests/cases/security/crypto.hap#L23) · [Argon2id](../../library/tests/cases/security/crypto.hap#L36) · [Argon2i](../../library/tests/cases/security/crypto.hap#L35) · [Argon2d](../../library/tests/cases/security/crypto.hap#L34) · [ChaCha20Poly1305Seal](../../library/tests/cases/security/crypto.hap#L52) · [ChaCha20Poly1305Open](../../library/tests/cases/security/crypto.hap#L53) · [Ed25519PublicKey](../../library/tests/cases/messaging/mailauth.hap#L36) · [Ed25519Sign](../../library/tests/cases/security/crypto.hap#L71) · [Ed25519Verify](../../library/tests/cases/security/crypto.hap#L72) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `key std.crypto.HmacSha256 message` | D | `pure` | Compute the 32-byte HMAC-SHA-256 of a positional u8 message. The positional key may be empty or longer than the 64-byte block size. Use FixedEqual to compare a received tag. Keep the key confidential. |
| `pure std.crypto.FixedEqual input` | B | `pure` | Compare byte vectors, inspecting every pair when their lengths agree. |
| `options std.crypto.HkdfSha256 material` | D | `pure` | Derive length bytes from input key material using ⟨salt, info, length⟩. Use empty bytes for absent salt or info. The maximum length is 8160. |
| `options std.crypto.Argon2id password` | B | `pure` | Derive a password tag with Argon2id v1.3. Supply salt (at least 8 bytes), memoryKiB (8 per lane through 2097152), passes (1 to 1024), lanes and length (4 to 65536). Optional secret and aad bind additional bytes. Invalid bounds raise an error. |
| `options std.crypto.Argon2i password` | B | `pure` | Derive a password tag with the Argon2id argument record and Argon2i data-independent addressing. The caller supplies salt, memoryKiB, passes, lanes and tag length. |
| `options std.crypto.Argon2d password` | B | `pure` | Use Argon2d data-dependent addressing with the Argon2id argument record and bounds. Prefer Argon2id for password storage. |
| `params std.crypto.ChaCha20Poly1305Seal message` | B | `pure` | Seal plaintext with ⟨key, nonce, aad⟩ and append the 16-byte tag. Never reuse a 12-byte nonce with the same 32-byte key. |
| `params std.crypto.ChaCha20Poly1305Open sealed` | B | `pure` | Open ciphertext and appended tag with ⟨key, nonce, aad⟩. Return ⟨bytes: plaintext⟩ on success or ⟨invalid: ⟨⟩⟩ on authentication failure. |
| `std.crypto.Ed25519PublicKey seed` | D | `pure` | Derive the 32-byte Ed25519 public key from a private 32-byte random seed. |
| `seed std.crypto.Ed25519Sign message` | D | `pure` | Sign the message on the right with the private 32-byte seed on the left. |
| `key std.crypto.Ed25519Verify signed` | D | `pure` | Verify ⟨message, signature⟩ against a 32-byte public key. Require a 64-byte signature and a non-identity prime-order public key. Variable-time arithmetic operates only on public inputs. |

## std.crypto.entropy

[Source](../../library/packages/security/host/entropy.hap)

Examples · [Bytes](../../library/tests/cases/application/telemetry.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.crypto.entropy.Bytes request` | D | `entropy` | Request 0 through 65536 random bytes from the entropy grant. Return bytes, limit for an out-of-range count or unavailable on provider failure. |

## std.crypto.est

[Source](../../library/packages/security/certificates/est.hap)

Examples · [Request](../../library/tests/cases/security/identity.hap#L88) · [Prepare](../../library/tests/cases/security/identity.hap#L90) · [Renewal](../../library/tests/cases/security/identity.hap#L93) · [Response](../../library/tests/cases/security/identity.hap#L92) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `seed std.crypto.est.Request commonName` | D | `pure` | Sign a PKCS #10 request for a single common name using a 32-byte Ed25519 seed. Return request with csr and publicKey, or invalid for a wrong seed length, control bytes or a name outside 1–64 UTF-8 bytes. |
| `std.crypto.est.Prepare spec` | D | `pure` | Build an EST POST description from seed, name and a renew flag. Return post containing the relative path, media type, accept, method, Base64 body and publicKey. Use a separately authenticated TLS transport. |
| `cert std.crypto.est.Renewal spec` | D | `pure` | Inspect a previously validated DER certificate at Unix second now. Return renewal with at, due and expired. A negative lead time before, fractional seconds or a time before validity returns invalid. |
| `publicKey std.crypto.est.Response body` | D | `pure` | Extract candidate DER from a Base64 certs-only response of at most 1,500,000 bytes. Require exactly one signed non-CA certificate with the requested 32-byte Ed25519 public key. Authenticate its path separately with std.crypto.x509.Validate. |

## std.crypto.pem

[Source](../../library/packages/security/encoding/pem.hap)

Examples · [Encode](../../library/tests/cases/security/envelopes.hap#L26) · [Decode](../../library/tests/cases/security/envelopes.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `label std.crypto.pem.Encode data` | B | `pure` | Encode 1 to 1,048,576 bytes under a 1–128 byte ASCII label. Use 64 columns and terminate even the closing boundary with LF. Return invalid for an empty body, an oversized body or a bad label. |
| `std.crypto.pem.Decode source` | B | `pure` | Decode the first block in at most 4 MiB of UTF-8. Match labels case-sensitively and ignore ASCII whitespace in the Base64 body. Return block with label, bytes and LF-normalized rest, or invalid on malformed boundaries, noncanonical Base64 or over 1 MiB decoded. |

## std.crypto.pkcs8

[Source](../../library/packages/security/keys/pkcs8.hap)

Examples · [Encode](../../library/tests/cases/security/envelopes.hap#L55) · [Decode](../../library/tests/cases/security/envelopes.hap#L57) · [Pack](../../library/tests/cases/security/envelopes.hap#L68) · [Unpack](../../library/tests/cases/security/envelopes.hap#L86) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.crypto.pkcs8.Encode spec` | B | `pure` | Encode one DER envelope of at most 1 MiB. Supply a DER algorithm identifier and either nonempty privateKey bytes or encryptedData. Only plaintext records accept DER attributes and publicKey bytes. A public key requires version 1. Its absence requires version 0. Return invalid for conflicting fields, empty material or excess size. |
| `std.crypto.pkcs8.Decode data` | B | `pure` | Inspect one BER or DER envelope up to 1 MiB. Return key with version, algorithm, oid and privateKey, encrypted with opaque encryptedData, or invalid. A version 1 key must contain nonempty byte-aligned publicKey bits. Constructed BER input has at most 16 nested levels. |
| `std.crypto.pkcs8.Pack keys` | B | `pure` | Pack 1–64 boxed plaintext key records in order. Return invalid for an encrypted or malformed entry or a package exceeding 1 MiB. |
| `std.crypto.pkcs8.Unpack data` | B | `pure` | Decode a single BER or DER AsymmetricKeyPackage of at most 1 MiB. Return 1–64 boxed plaintext keys in order. Any invalid or encrypted member rejects the entire package. |

## std.crypto.secret

[Source](../../library/packages/security/host/secret.hap)

Examples · [WithSecret](../../library/tests/cases/application/telemetry.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ vault std.crypto.secret.WithSecret input` | D | `vault` | Supply name and run to the granted vault. The callback borrows a scoped reference only for the matching name. Return its result or unavailable when the credential cannot be opened. |

## std.crypto.x509

[Source](../../library/packages/security/certificates/x509.hap)

Examples · [Certificate](../../library/tests/fixtures/security/certificates.hap#L7) · [Crl](../../library/tests/fixtures/security/certificates.hap#L25) · [Validate](../../library/tests/fixtures/security/certificates.hap#L40) · [CheckCrl](../../library/tests/fixtures/security/certificates.hap#L32) · [Policies](../../library/tests/fixtures/security/certificates.hap#L61) · [Domain](../../library/tests/fixtures/security/certificates.hap#L131) · [Mailbox](../../library/tests/fixtures/security/certificates.hap#L162) · [Unsigned](../../library/tests/fixtures/security/certificates.hap#L85) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.crypto.x509.Certificate data` | C | `pure` | Inspect one complete DER certificate up to 1 MiB. Return certificate including the original signed bytes, algorithms, names, extensions and policy. Parsing alone cannot establish trust. |
| `std.crypto.x509.Crl data` | C | `pure` | Read one complete direct DER revocation list up to 1 MiB into crl. Preserve issuer, dates, serials and entry reasons. Use CheckCrl to authenticate a list against a trusted issuer. |
| `std.crypto.x509.Validate spec` | C | `pure` | Authenticate a separately supplied DER root and an issuer-first chain of 1–16 boxed DER certificates at Unix second now. Match crls by path index. Pin a purpose OID or accept the serverAuth default. Supply dns or email to require an exact identity. Only valid carries an authenticated certificate and policies. |
| `std.crypto.x509.CheckCrl spec` | C | `pure` | Check a complete direct DER crl against a separately trusted issuer, certificate and current Unix second now. Return clear, revoked with the serial, stale or invalid. Version 3 issuers require cRLSign key usage. |
| `std.crypto.x509.Policies spec` | C | `pure` | Evaluate policy intersections for 1–16 boxed DER certificates, issuer first. Set initial, explicit, inhibitMapping and inhibitAny to constrain the accepted policies. The result carries no trust or signature decision. |
| `std.crypto.x509.Domain name` | C | `pure` | Convert a DNS name to at most 253 lowercase ASCII bytes. Reject empty labels, wildcards, malformed ACE labels and lossy IDNA conversions. Supply a complete name without a trailing dot. |
| `std.crypto.x509.Mailbox address` | C | `pure` | Convert a dot-atom address into a mailbox with address, kind and DER GeneralName. Preserve local bytes and convert the domain to ASCII. Limit the local part to 64 bytes and the complete address to 254. |
| `std.crypto.x509.Unsigned spec` | C | `pure` | Form a subject-only unsigned certificate from a DER subject Name and spki. Return bytes or invalid. The result can carry a public key and cannot establish a trusted path. |

## std.data.dataset

[Source](../../library/packages/data/pipeline/dataset.hap)

Examples · [Partition](../../library/tests/cases/data/engineering.hap#L82) · [Scan](../../library/tests/cases/data/engineering.hap#L85) · [Next](../../library/tests/cases/data/engineering.hap#L86) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.dataset.Partition spec` | B | `pure` | Group a vector of rows by key and return boxed descriptors in first-occurrence order. Each source retains its rows and axis in encounter order. |
| `std.data.dataset.Scan spec` | B | `pure` | Apply keep to each partition key in encounter order and return an opaque replayable cursor. The load callback receives only selected sources when Next advances the cursor. |
| `std.data.dataset.Next cursor` | B | `pure` | Return end, the original loader failure or a batch containing key, rows and rest. Rows must be a vector. Reuse a cursor to repeat a load or pass rest to advance without copying the remaining partition list. |

## std.data.missing

[Source](../../library/packages/data/tables/missing.hap)

Examples · [ForwardFill](../../library/tests/cases/data/engineering.hap#L72) · [BackwardFill](../../library/tests/cases/data/engineering.hap#L73) · [Interpolate](../../library/tests/cases/data/engineering.hap#L74) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.missing.ForwardFill masked` | B | `pure` | Fill gaps from the closest observation to the left. Retain the mask axis and any leading missing cells. The compact item count must match. |
| `std.data.missing.BackwardFill masked` | B | `pure` | Fill gaps from the closest observation to the right. Trailing missing cells remain missing. Reject inconsistent compact masks. |
| `std.data.missing.Interpolate masked` | B | `pure` | Linearly interpolate exact measurements between observations on a unit-spaced axis. Leave leading and trailing gaps missing, retain the validity axis and leave fewer than two observations unchanged. |

## std.data.pipeline

[Source](../../library/packages/data/pipeline/pipeline.hap)

Examples · [Stage](../../library/tests/cases/data/engineering.hap#L83) · [Csv](../../library/tests/cases/data/pipeline.hap#L1) · [Run](../../library/tests/cases/data/pipeline.hap#L15) · [Load](../../library/tests/cases/data/pipeline.hap#L103) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.pipeline.Stage spec` | D | `pure` | Box a named stage with an apply verb and optional input and output forms. Run checks the contracts, preserves batch length and attributes rejection offsets to this stage. |
| `std.data.pipeline.Csv spec` | D | `pure` | Build the first stage of a CSV pipeline. Supply column names, parser limits and a batch size of 1–65536. Run caps parser limits to its memory budget and tracks input positions. |
| `⎕ std.data.pipeline.Run spec` | D | `scope` | Schedule source batches with 1–64 slots and an optional byte budget from 4096 through 1073741824 (default 32 MiB). Validate stages before pulling input. Deliver batches in order until exhaustion, rejection or interruption. |
| `⎕ db std.data.pipeline.Load input` | D | `database` | Commit a batch through the database capability using the stream name, source, schema and transform as its checkpoint identity. Keep these stable across retries. |

## std.data.query

[Source](../../library/packages/data/pipeline/query.hap)

Examples · [Plan](../../library/tests/cases/data/engineering.hap#L87) · [Execute](../../library/tests/cases/data/engineering.hap#L89) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.query.Plan spec` | B | `pure` | Validate the optional nonnegative offset, required limit and stage verbs before pruning parts with keep. Return a replayable plan and selected partition count. Load runs only during Execute. |
| `std.data.query.Execute plan` | B | `pure` | Return ordered boxed batches after applying each stage, skipping offset rows and clipping to limit. Stop before loading another partition once full. Propagate loader failures and reject nonvector transformations. |

## std.data.schema

[Source](../../library/packages/data/tables/dataschema.hap)

Examples · [Infer](../../library/tests/cases/data/engineering.hap#L50) · [Validate](../../library/tests/cases/data/engineering.hap#L51) · [Evolve](../../library/tests/cases/data/engineering.hap#L52) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.schema.Infer columns` | B | `pure` | Infer ordered names, physical kinds and nullability. An empty column list, duplicate or empty names, unequal heights and malformed masks return invalid. |
| `schema std.data.schema.Validate columns` | B | `pure` | Check column names in order, physical kinds and nullability. Report valid, mismatch with the inferred schema or invalid for malformed column data. |
| `defaults std.data.schema.Evolve columns` | B | `pure` | Project onto the left default columns in order. Keep matching columns, fill absent ones from the defaults and reject unequal heights. A type or nullability change reports mismatch. |

## std.data.table

[Source](../../library/packages/data/tables/table.hap)

Examples · [GroupBy](../../library/tests/cases/core/collections.hap#L47) · [Join](../../library/tests/cases/core/collections.hap#L55) · [ExpandJoin](../../library/tests/cases/core/collections.hap#L96) · [FromColumns](../../library/tests/cases/core/collections.hap#L51) · [ToColumns](../../library/tests/cases/core/collections.hap#L51) · [DistinctBy](../../library/tests/cases/data/meters.hap#L17) · [OrderBy](../../library/tests/cases/data/meters.hap#L16) · [CountBy](../../library/tests/cases/data/meters.hap#L18) · [Summarize](../../library/tests/cases/data/meters.hap#L19) · [GroupJoin](../../library/tests/cases/data/meters.hap#L21) · [PartitionJoin](../../library/tests/cases/data/meters.hap#L20) · [InnerJoin](../../library/tests/cases/data/meters.hap#L24) · [LeftJoin](../../library/tests/cases/data/engineering.hap#L12) · [RightJoin](../../library/tests/cases/data/engineering.hap#L15) · [FullJoin](../../library/tests/cases/data/engineering.hap#L17) · [CrossJoin](../../library/tests/cases/data/engineering.hap#L20) · [AsOfJoin](../../library/tests/cases/data/engineering.hap#L31) · [Pivot](../../library/tests/cases/data/engineering.hap#L37) · [Unpivot](../../library/tests/cases/data/engineering.hap#L36) · [Explode](../../library/tests/cases/data/engineering.hap#L47) · [Flatten](../../library/tests/cases/data/engineering.hap#L46) · [Nest](../../library/tests/cases/data/engineering.hap#L45) · [Rename](../../library/tests/cases/data/engineering.hap#L41) · [Drop](../../library/tests/cases/data/engineering.hap#L39) · [SelectColumns](../../library/tests/cases/data/engineering.hap#L40) · [Reorder](../../library/tests/cases/data/engineering.hap#L42) · [Concat](../../library/tests/cases/data/engineering.hap#L43) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.table.GroupBy spec` | B | `pure` | Group rows by key in first-occurrence order. Each group contains its key and the original rows in input order. The result uses the group axis. |
| `std.data.table.Join spec` | B | `pure` | Join against a unique lookup with duplicates set to "reject". By default the first missing key is an error. Use missing "skip" to keep only matches in left row order. |
| `std.data.table.ExpandJoin spec` | B | `pure` | Expand every matching pair in input order. Report the first miss before checking an optional nonnegative output limit. Never truncate a group. |
| `std.data.table.FromColumns columns` | B | `pure` | Convert a record of aligned column vectors to row records. Preserve the common row axis and reject incompatible lengths. |
| `std.data.table.ToColumns rows` | B | `pure` | Transpose a vector of row records into a record of columns, preserving its row axis and field forms. |
| `std.data.table.DistinctBy spec` | B | `pure` | Keep the first row for each key, without changing the table's row label. |
| `std.data.table.OrderBy spec` | B | `pure` | Sort rows stably by an ordered scalar key. Descending order is optional. |
| `std.data.table.CountBy spec` | B | `pure` | Use occurrence counts in reverse order at the first occurrence in each group. This avoids materializing a copy of every column just to count the rows. Count rows per key in first-occurrence order on the group axis. |
| `std.data.table.Summarize spec` | B | `pure` | Apply a pure reduction to each group's rows, producing one key and value per group. |
| `std.data.table.GroupJoin spec` | B | `pure` | Keep one record per left row. Its right field contains all matching rows in lookup order. |
| `std.data.table.PartitionJoin spec` | B | `pure` | Split the input into rows with and without a match. Right duplicates never multiply rows. |
| `std.data.table.InnerJoin spec` | B | `pure` | Expand all matching pairs in encounter order, omitting misses. Check the maximum pair count before constructing either expanded column. |
| `std.data.table.LeftJoin spec` | B | `pure` | Expand every match in left order and keep unmatched left rows. Return two compact masked columns. If the count exceeds limit, report required and maximum before expansion. |
| `std.data.table.RightJoin spec` | B | `pure` | Expand every match in lookup order and keep unmatched right rows. Return compact masked columns, or limit with the required count before expansion. |
| `std.data.table.FullJoin spec` | B | `pure` | Expand matching rows in left order, retain left misses and append unmatched right rows in lookup order. Return compact masked columns, or limit with the required count before materializing pairs. |
| `std.data.table.CrossJoin spec` | B | `pure` | Form every pair in left-major order. Check the product against limit before expanding either side. An empty side produces an empty joined vector. |
| `std.data.table.AsOfJoin spec` | B | `pure` | For each input key, select the last lookup tick at or before it within tolerance. The right result is compact and masked. Reject negative tolerance or out-of-order lookup ticks. |
| `std.data.table.Pivot rows` | B | `pure` | Pivot a complete long frame. Reject duplicate or missing coordinates. |
| `std.data.table.Unpivot cols` | B | `pure` | Stack heterogeneous measurement columns in column-major encounter order. Row numbers and boxed cells make the transformation reversible. |
| `std.data.table.Explode groups` | B | `pure` | Flatten boxed groups and return values with one zero-based parent index per value. Empty groups still count toward subsequent parent indices. |
| `std.data.table.Flatten groups` | B | `pure` | Concatenate boxed groups in encounter order. An empty group vector yields an empty vector. |
| `std.data.table.Nest spec` | B | `pure` | Split values into boxed groups with the supplied nonnegative lengths. Preserve empty groups and return invalid if the lengths do not cover the vector exactly. |
| `change std.data.table.Rename cols` | B | `pure` | Replace one name without rebuilding the value vector. |
| `names std.data.table.Drop cols` | B | `pure` | Reject unknown names, keeping the remaining order. |
| `names std.data.table.SelectColumns cols` | B | `pure` | Select a distinct list of named columns in the requested order. |
| `names std.data.table.Reorder cols` | B | `pure` | Require a complete permutation. |
| `left std.data.table.Concat right` | B | `pure` | Align the right schema by name before appending rows. |

## std.data.uuid

[Source](../../library/packages/data/identifiers/uuid.hap)

Examples · [Parse](../../library/tests/cases/data/archive.hap#L6) · [Format](../../library/tests/cases/data/archive.hap#L8) · [Version](../../library/tests/cases/data/archive.hap#L14) · [Variant](../../library/tests/cases/data/archive.hap#L10) · [V1](../../library/tests/cases/data/archive.hap#L33) · [V3](../../library/tests/cases/data/archive.hap#L27) · [V4](../../library/tests/cases/data/archive.hap#L20) · [V5](../../library/tests/cases/data/archive.hap#L28) · [V6](../../library/tests/cases/data/archive.hap#L34) · [V7](../../library/tests/cases/data/archive.hap#L29) · [V8](../../library/tests/cases/data/archive.hap#L26) · [Timestamp](../../library/tests/cases/data/archive.hap#L15) · [NewV4](../../library/tests/fixtures/data/uuid.hap#L5) · [NewV7](../../library/tests/fixtures/data/uuid.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.uuid.Parse word` | B | `pure` | Read exactly 8-4-4-4-12 ASCII hex digits in either case. Accept all variants including Nil and Max. Extra whitespace or delimiters are invalid. |
| `std.data.uuid.Format data` | B | `pure` | Render a 16-octet network-order UUID in lowercase hexadecimal with hyphens after digits 8, 12, 16 and 20. |
| `std.data.uuid.Version data` | B | `pure` | Extract the four version bits. Interpret them in the context of Variant. |
| `std.data.uuid.Variant data` | B | `pure` | Classify the leading bits of the ninth octet as ncs, ietf, microsoft or reserved. The version field is meaningful for the ietf layout. |
| `std.data.uuid.V1 spec` | B | `pure` | Place Gregorian 100 ns ticks, sequence and a supplied six-octet node in UUIDv1 order. |
| `space std.data.uuid.V3 name` | B | `pure` | Generate an interoperable UUIDv3 from namespace and canonical name bytes. |
| `std.data.uuid.V4 raw` | B | `pure` | Set version and variant in 16 caller-supplied random bytes. |
| `space std.data.uuid.V5 name` | B | `pure` | Generate an interoperable UUIDv5 from namespace and canonical name bytes. |
| `std.data.uuid.V6 spec` | B | `pure` | Place the same clock, sequence and node in sortable UUIDv6 order. |
| `milliseconds std.data.uuid.V7 random` | B | `pure` | Combine 48-bit Unix milliseconds with ten supplied random bytes. Set the version and variant bits. Return uuid or invalid for an out-of-range time or wrong byte count. |
| `std.data.uuid.V8 raw` | B | `pure` | Stamp the version and IETF variant in a caller-defined 16-byte layout, preserving 122 custom bits. Return invalid for any other length. |
| `std.data.uuid.Timestamp data` | B | `pure` | Recover Unix milliseconds from V7 or Gregorian 100 ns ticks from V1 and V6. Other versions and non-IETF variants return invalid. |
| `⎕ source std.data.uuid.NewV4 nothing` | D | `entropy` | Generate UUIDv4 using an explicit entropy grant. |
| `⎕ source std.data.uuid.NewV7 milliseconds` | D | `entropy` | Generate UUIDv7 at a supplied Unix millisecond using fresh entropy. |

## std.data.window

[Source](../../library/packages/data/tables/window.hap)

Examples · [Rank](../../library/tests/cases/data/engineering.hap#L61) · [DenseRank](../../library/tests/cases/data/engineering.hap#L62) · [Lag](../../library/tests/cases/data/engineering.hap#L63) · [Lead](../../library/tests/cases/data/engineering.hap#L64) · [Rolling](../../library/tests/cases/data/engineering.hap#L67) · [Expanding](../../library/tests/cases/data/engineering.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.data.window.Rank xs` | B | `pure` | Rank ordered scalar values from one, leaving gaps after ties. Keep the input axis. |
| `std.data.window.DenseRank xs` | B | `pure` | Return one-based positions in the sorted distinct values. Equal values share a rank and the next distinct value advances by one. Preserve the vector axis. |
| `count std.data.window.Lag xs` | B | `pure` | Shift a vector by count places toward the end. Return a compact masked column with count leading gaps, or invalid outside zero through the input length. |
| `count std.data.window.Lead xs` | B | `pure` | Shift a vector by count places toward the start. Return a compact masked column with count trailing gaps, or invalid outside zero through the input length. |
| `std.data.window.Rolling spec` | B | `pure` | Apply reduce to each full slice of values from left to right. Width must be 1 through the input length. Return values on the original axis or invalid. |
| `std.data.window.Expanding spec` | B | `pure` | Apply reduce to every nonempty prefix of values in order. A zero-length column keeps its axis and never invokes the reducer. |

## std.dav

[Source](../../library/packages/web/dav/core/webdav.hap)

Examples · [Request](../../library/tests/cases/web/dav.hap#L111) · [MultiStatus](../../library/tests/cases/web/advanced-dav.hap#L144) · [Reduce](../../library/tests/cases/web/advanced-dav.hap#L144) · [Propfind](../../library/tests/cases/web/dav.hap#L125) · [If](../../library/tests/cases/web/dav.hap#L88) · [Extended](../../library/tests/cases/web/http-state.hap#L76) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.Request spec` | D | `pure` | Frame a DAV request from method, authority, target and optional fields and body. Reject conflicting singleton fields, invalid conditions or a method-inappropriate Depth or Destination. |
| `std.dav.MultiStatus data` | D | `pure` | Parse XML bytes or a parsed root into ordered response records. Require a consistent resource reference form, unique references and either an HTTP status or per-property propstat outcomes. |
| `policy std.dav.Reduce spec` | B | `pure` | Apply the HTTP Prefer DAV policy to parsed responses. Keep resource failures. |
| `std.dav.Propfind names` | D | `pure` | Build UTF-8 propfind bytes from DAV local names. Use an empty vector for allprop or ["*"] for propname. Pass the resulting bytes as the request body. |
| `std.dav.If word` | D | `pure` | Parse tagged or untagged If alternatives into boxed lists of conjunctive terms. A missing resource tag uses the request URI. Each term records negation, entity tag versus state token, and the original value. |
| `std.dav.Extended spec` | D | `pure` | Construct extended MKCOL with DAV:collection and a namespaced resource type. |

## std.dav.acl

[Source](../../library/packages/web/dav/core/davacl.hap)

Examples · [Parse](../../library/tests/cases/web/advanced-dav.hap#L15) · [Set](../../library/tests/cases/web/advanced-dav.hap#L13) · [Privileges](../../library/tests/cases/web/advanced-dav.hap#L160) · [Restrictions](../../library/tests/cases/web/advanced-dav.hap#L169) · [ParseReport](../../library/tests/cases/web/advanced-dav.hap#L244) · [Allows](../../library/tests/cases/web/advanced-dav.hap#L18) · [Replace](../../library/tests/cases/web/advanced-dav.hap#L33) · [Report](../../library/tests/cases/web/advanced-dav.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.acl.Parse input` | B | `pure` | Parse a standalone ACL or a DAV:acl property node with its parent namespace scope. |
| `std.dav.acl.Set spec` | D | `pure` | Replace the editable ACL with a conditional ACL request, including an empty ACL. |
| `std.dav.acl.Privileges input` | B | `pure` | Read the current user rights or the server privilege tree, preserving aggregate membership. |
| `std.dav.acl.Restrictions input` | B | `pure` | Read DAV:acl-restrictions into the same inputs accepted by Set and Replace. |
| `std.dav.acl.ParseReport input` | B | `pure` | Read searchable property names and localized descriptions from the discovery report. |
| `entries std.dav.acl.Allows spec` | B | `pure` | Resolve requested privileges in ACE order with caller-supplied user and group URLs. Expand server privilege trees from Privileges into leaf rights. Fail if a matching denial or an undecided requirement remains. |
| `previous std.dav.acl.Replace spec` | B | `pure` | Insert replacement entries at the first editable slot. Retain protected and inherited entries. |
| `std.dav.acl.Report spec` | D | `pure` | Request a principal report. Property searches use one or more property/match pairs. |

## std.dav.caldav

[Source](../../library/packages/web/dav/calendar/caldav.hap)

Examples · [Create](../../library/tests/cases/web/advanced-dav.hap#L217) · [Query](../../library/tests/cases/web/dav.hap#L21) · [Multiget](../../library/tests/cases/web/dav.hap#L24) · [Put](../../library/tests/cases/web/dav.hap#L27) · [FreeBusy](../../library/tests/cases/web/dav.hap#L25) · [Schedule](../../library/tests/cases/web/dav.hap#L34) · [Responses](../../library/tests/cases/web/dav.hap#L36) · [Timezones](../../library/tests/cases/web/dav.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.caldav.Create spec` | D | `pure` | Create a calendar with an optional default time zone identifier. |
| `std.dav.caldav.Query spec` | D | `pure` | Construct a calendar-query REPORT for a single component kind. Optional UTC start and end restrict the half-open time window. Supply timezone for a zone reference and fields for request headers. |
| `std.dav.caldav.Multiget spec` | D | `pure` | Request named calendar objects and their entity tags. |
| `std.dav.caldav.Put spec` | D | `pure` | Stored calendar resources have no METHOD. All primary components describe one UID, including recurrence overrides. |
| `std.dav.caldav.FreeBusy spec` | D | `pure` | Request busy intervals over a UTC range. |
| `std.dav.caldav.Schedule spec` | D | `pure` | RFC 6638 explicit outbox POST is for free/busy requests. Other scheduling changes are implicit in calendar resource writes. |
| `std.dav.caldav.Responses data` | D | `pure` | Read a CalDAV schedule-response. Return one boxed record with the recipient URI, REQUEST-STATUS value and optional calendar data per recipient. Reject duplicate recipients or malformed status values. |
| `std.dav.caldav.Timezones include` | D | `pure` | Build a CalDAV-Timezones header with T or F for including time zone definitions. Pass it in the fields vector of a request. |

## std.dav.carddav

[Source](../../library/packages/web/dav/contacts/carddav.hap)

Examples · [Create](../../library/tests/cases/web/dav.hap#L8) · [Query](../../library/tests/cases/web/dav.hap#L9) · [Multiget](../../library/tests/cases/web/dav.hap#L11) · [Put](../../library/tests/cases/web/advanced-dav.hap#L213) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.carddav.Create spec` | D | `pure` | Create an address book with extended MKCOL. |
| `std.dav.carddav.Query spec` | D | `pure` | Construct an addressbook-query REPORT. Omit text to select all cards or supply a property name, match mode and nonempty search string. |
| `std.dav.carddav.Multiget spec` | D | `pure` | Fetch named vCard 4.0 resources and their entity tags. |
| `std.dav.carddav.Put spec` | D | `pure` | Format one vCard 4.0 resource with exactly one nonempty UID. Reject calendar schedule tags and return a conditional PUT request as bytes. |

## std.dav.discovery

[Source](../../library/packages/web/dav/core/davdiscovery.hap)

Examples · [Lookup](../../library/tests/cases/web/dav.hap#L41) · [Resolve](../../library/tests/cases/web/dav.hap#L42) · [Principal](../../library/tests/cases/web/dav.hap#L46) · [Home](../../library/tests/cases/web/dav.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.discovery.Lookup spec` | D | `pure` | Return the service owner, SRV and TXT types and well-known fallback for a carddav or caldav domain. Default to TLS, with no DNS or transport I/O. |
| `std.dav.discovery.Resolve spec` | D | `pure` | Select a CalDAV or CardDAV endpoint from decoded DNS answers or explicit SRV/TXT vectors. Supply a nonnegative random integer draw. Without SRV use the origin's well-known path and ignore TXT. |
| `std.dav.discovery.Principal spec` | D | `pure` | Request principal, home, scheduling, zone and synchronization properties. |
| `std.dav.discovery.Home data` | D | `pure` | Read one multistatus response into vectors of principal URLs, home collections, addresses, scheduling endpoints, zone data and tokens. Preserve repeated properties in document order and skip failed propstats. |

## std.dav.order

[Source](../../library/packages/web/dav/core/davorder.hap)

Examples · [Create](../../library/tests/cases/web/advanced-dav.hap#L61) · [Position](../../library/tests/cases/web/advanced-dav.hap#L65) · [ParsePosition](../../library/tests/cases/web/advanced-dav.hap#L64) · [Bind](../../library/tests/cases/web/advanced-dav.hap#L188) · [Unbind](../../library/tests/cases/web/advanced-dav.hap#L195) · [Patch](../../library/tests/cases/web/advanced-dav.hap#L66) · [Parse](../../library/tests/cases/web/advanced-dav.hap#L68) · [Apply](../../library/tests/cases/web/advanced-dav.hap#L69) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.order.Create spec` | D | `pure` | Send MKCOL with an absolute ordering URI, defaulting to manual order. |
| `std.dav.order.Position move` | B | `pure` | Construct the Position field for creating or moving one member. |
| `std.dav.order.ParsePosition word` | B | `pure` | Read an HTTP Position value with ASCII space or tab separators. Preserve the encoded URI segment, including a percent-encoded slash. |
| `state std.dav.order.Bind spec` | B | `pure` | Replacing an unpositioned binding preserves its place. Append new members by default. |
| `state std.dav.order.Unbind segment` | B | `pure` | Remove just the identified member while preserving the order of its neighbors. |
| `std.dav.order.Patch spec` | D | `pure` | Serialize one ordered sequence of instructions, preserving repeated moves. |
| `std.dav.order.Parse data` | B | `pure` | Parse an ORDERPATCH document by namespace, checking child order. |
| `state std.dav.order.Apply spec` | B | `pure` | Apply moves in sequence to an ordered snapshot. Return the new collection only when all referenced segments exist and each move is valid. A failed precondition reports the move index when applicable. |

## std.dav.sync

[Source](../../library/packages/web/dav/core/davsync.hap)

Examples · [Report](../../library/tests/cases/web/advanced-dav.hap#L153) · [Parse](../../library/tests/cases/web/advanced-dav.hap#L148) · [Apply](../../library/tests/cases/web/advanced-dav.hap#L205) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.sync.Report spec` | D | `pure` | An empty token starts enumeration. DAV:sync-level and HTTP Depth have distinct meanings, even for recursive synchronization. |
| `std.dav.sync.Parse data` | D | `pure` | Parse a multistatus page, a partial result or an expired token response. |
| `previous std.dav.sync.Apply page` | D | `pure` | Advance a collection with one page from Parse. Only a top-level 404 can delete a resource. Reject duplicate keys, inconsistent deletion flags and missing or repeated continuation tokens. |

## std.dav.version

[Source](../../library/packages/web/dav/core/davversion.hap)

Examples · [Request](../../library/tests/cases/web/advanced-dav.hap#L88) · [Report](../../library/tests/cases/web/advanced-dav.hap#L106) · [Label](../../library/tests/cases/web/advanced-dav.hap#L83) · [ParseLabel](../../library/tests/cases/web/advanced-dav.hap#L85) · [ParseReport](../../library/tests/cases/web/advanced-dav.hap#L178) · [Start](../../library/tests/cases/web/advanced-dav.hap#L116) · [Apply](../../library/tests/cases/web/advanced-dav.hap#L118) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dav.version.Request spec` | D | `pure` | Build a versioning method with its method-specific XML and optional Depth. |
| `std.dav.version.Report spec` | D | `pure` | Request a version tree, nested expansion, history lookup, merge preview, baseline or activity report. |
| `std.dav.version.Label s` | B | `pure` | Encode one case-sensitive label as a URL-escaped UTF-8 header value. |
| `std.dav.version.ParseLabel word` | B | `pure` | Decode a percent-escaped UTF-8 Label field once. Keep plus signs literal. Reject controls, malformed escapes and empty labels. |
| `std.dav.version.ParseReport data` | B | `pure` | Decode the three DeltaV reports with dedicated response bodies. Other reports use MultiStatus. |
| `std.dav.version.Start spec` | B | `pure` | Initialize a single resource history. A snapshot holds content and dead properties, including the ordering URI and member order when versioning a collection. |
| `state std.dav.version.Apply event` | B | `pure` | Apply checkout, checkin, rollback, update, labeling or a single-source merge to the append-only history from Start. On conflict supply a reconciled snapshot to retain both parents at the next checkin. |

## std.dev.analysis

[Source](../../library/packages/development/protocols/analysis.hap)

Examples · [Inspect](../../tools/linter/files.hap#L22) · [Receive](../../tools/lsp/main.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.dev.analysis.Inspect request` | D | `analysis` | Inspect paths against a vector of path and text overlays, returning the reports in one UTF-8 JSON array or a failure without partial results. |
| `⎕ analysis std.dev.analysis.Receive input` | D | `analysis` | Read the next input chunk or the end of the source client's input stream. |

## std.dev.bench

[Source](../../library/packages/development/benchmarks/bench.hap)

Examples · [Sample](../../library/tests/cases/time/clock.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ timer std.dev.bench.Sample options` | D | `timer` | Measure each repetition of the supplied work with the monotonic timer and return durations in call order. |

## std.dev.contract

[Source](../../library/packages/development/testing/contract.hap)

Examples · [Verify](../../library/tests/cases/development/exploration.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `provider std.dev.contract.Verify examples` | D | `pure` | Exercise the provider once per example, keeping the example name on failures. Inputs and expected replies may be boxed to mix protocols in one suite. |

## std.dev.coordinates

[Source](../../library/packages/development/protocols/devcoordinates.hap)

Examples · [Lines](../../library/tests/cases/development/protocols.hap#L44) · [BomWidth](../../tools/lsp/documents/buffer.hap#L20) · [OnFirst](../../tools/lsp/features/completion.hap#L32) · [Selection](../../tools/lsp/features/cursor.hap#L71) · [Statements](../../tools/lsp/features/hierarchy.hap#L11) · [Range](../../tools/lsp/documents/report.hap#L39) · [ToScalar](../../library/tests/cases/development/protocols.hap#L45) · [Apply](../../tools/lsp/documents/buffer.hap#L28) · [Key](../../tools/dap/locations/sites.hap#L15) · [Path](../../tools/dap/locations/sites.hap#L49) · [Uri](../../tools/dap/locations/client.hap#L4) · [Name](../../tools/builder/plan/commands.hap#L12) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.coordinates.Lines textValue` | B | `pure` | The compiler supplies UTF-16 ranges for resolved source items. Edits and synthetic ranges also need translation to or from Unicode scalars. |
| `line std.dev.coordinates.BomWidth word` | B | `pure` | Source lines can begin with a BOM. The compiler consumes it before counting the first column, while the client can include it in text. |
| `bom std.dev.coordinates.OnFirst line` | B | `pure` | A BOM belongs to the first line only. Use cached widths to avoid rescanning the source for every call site, highlight and declaration. |
| `bom std.dev.coordinates.Selection row` | B | `pure` | Map a compiler selection into the open document, including any initial BOM. |
| `bom std.dev.coordinates.Statements span` | B | `pure` | Span the full statements from the first declaration through the last. |
| `lines std.dev.coordinates.Range row` | B | `pure` | Build a client range from a single-line span measured in scalars. |
| `lines std.dev.coordinates.ToScalar position` | B | `pure` | Convert a UTF-16 position to a scalar boundary and reject split surrogate pairs. |
| `lines std.dev.coordinates.Apply edits` | B | `pure` | Apply full or incremental changes in order, failing the batch on an invalid edit. |
| `std.dev.coordinates.Key path` | B | `pure` | Preserve case and literal backslashes in absolute POSIX paths. Give equivalent Windows drive and share path spellings the same record key. |
| `std.dev.coordinates.Path uri` | B | `pure` | Decode a file URI into an absolute POSIX path, drive path or share path. |
| `std.dev.coordinates.Uri path` | B | `pure` | Encode an absolute path as a file URI, escaping each component. |
| `std.dev.coordinates.Name path` | B | `pure` | Extract the last component using the path's native separators. |

## std.dev.coverage

[Source](../../library/packages/development/instrumentation/coverage.hap)

Examples · [Report](../../library/tests/cases/development/instrumentation.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `sites std.dev.coverage.Report hits` | D | `pure` | Map a sequence of probe IDs onto an ordered source inventory. A branch site has a separate ID for each outcome, including fall-through. |

## std.dev.debug

[Source](../../library/packages/development/protocols/debug.hap)

Examples · [Prepare](../../tools/dap/protocol/execution.hap#L16) · [Control](../../tools/dap/protocol/events.hap#L8) · [Receive](../../tools/dap/main.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.dev.debug.Prepare spec` | D | `debug` | Prepare a program and return its executable source sites before launch. |
| `⎕ port std.dev.debug.Control command` | D | `debug` | Start execution, advance, request a snapshot or close the current session. |
| `⎕ debug std.dev.debug.Receive input` | D | `debug` | Read the next input chunk, program event or end of the input stream. |

## std.dev.expect

[Source](../../library/packages/development/testing/expect.hap)

Examples · [Check](../../library/tests/cases/compression/streams.hap#L109) · [Equal](../../tools/starters/templates/backend/tests.hap#L39) · [Near](../../library/tests/cases/development/expectations.hap#L49) · [Tag](../../tools/starters/templates/cli/commands/tests.hap#L4) · [Snapshot](../../library/tests/cases/application/cli.hap#L18) · [All](../../library/tests/cases/compression/streams.hap#L13) · [Property](../../library/tests/cases/development/property-tests.hap#L36) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `label std.dev.expect.Check value` | D | `pure` | Attach a caller's label to a flag or a failed check. |
| `expected std.dev.expect.Equal actual` | D | `pure` | Compare structurally. Report the first mismatching cell even when two large arrays start with identical values. Positions are in ravel order. |
| `spec std.dev.expect.Near actual` | D | `pure` | Compare finite scalars using exact differences so overflow cannot hide a mismatch. |
| `name std.dev.expect.Tag reply` | D | `pure` | Require exactly one tag. Omit the payload from diagnostics. |
| `expected std.dev.expect.Snapshot actual` | D | `pure` | Compare exact text by one-based line and Unicode scalar column. |
| `std.dev.expect.All items` | D | `pure` | Retain all failed labels in a record or all failing vector positions. |
| `std.dev.expect.Property spec` | D | `pure` | Count a property as one assertion. A failure includes enough data to replay the original example even if the reduction budget runs out. |

## std.dev.fixture

[Source](../../library/packages/development/generation/fixture.hap)

Examples · [Build](../../library/tests/cases/development/exploration.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.fixture.Build spec` | D | `pure` | Generate one independently reproducible, zero-based interval of data. A callback takes an index and its own random substream. |

## std.dev.frames

[Source](../../library/packages/development/protocols/devframes.hap)

Examples · [Extract](../../library/tests/cases/development/protocols.hap#L6) · [SendBytes](../../library/tests/fixtures/development/session-peer.hap#L11) · [Send](../../tools/dap/protocol/wire.hap#L12) · [Run](../../tools/dap/main.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.frames.Extract state` | B | `pure` | Read one LSP or DAP packet. Start with need set to ¯1. Preserve partial input under waiting and pipelined input under rest. Reject duplicate lengths, headers over 8192 bytes and bodies over 8 MiB. |
| `⎕ sink std.dev.frames.SendBytes body` | D | `sink` | Frame an encoded payload with its byte count and write it to the sink. |
| `⎕ sink std.dev.frames.Send object` | D | `sink` | Encode a protocol message as JSON and send it as a single frame. |
| `⎕ std.dev.frames.Run spec` | D | `local` | Deliver complete messages and port events to the session handler in order. |

## std.dev.fuzz

[Source](../../library/packages/development/generation/fuzz.hap)

Examples · [Run](../../library/tests/cases/development/exploration.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.fuzz.Run spec` | D | `pure` | Alternate independent generations with mutations of an interesting input. Only new probe IDs earn a corpus slot. Stop on the first failure. |

## std.dev.lint

[Source](../../library/packages/development/protocols/lint.hap)

Examples · [Check](../../library/tests/cases/development/exploration.hap#L60) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `rules std.dev.lint.Check snapshot` | D | `pure` | Pass a single immutable source or compiler snapshot to every enabled rule. Each callback returns zero or more scalar-offset diagnostics. |

## std.dev.memory

[Source](../../library/packages/development/instrumentation/memory.hap)

Examples · [Analyze](../../library/tests/cases/development/instrumentation.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.memory.Analyze events` | D | `pure` | Attribute explicit allocation and release events to their original sites. An ID can be reused only after release. Preserve allocation order. |

## std.dev.message

[Source](../../library/packages/development/protocols/devmessage.hap)

Examples · [empty](../../tools/dap/checks.hap#L26) · [Key](../../tools/dap/inspection/handles.hap#L8) · [Field](../../library/tests/cases/development/protocols.hap#L29) · [Default](../../tools/dap/locations/sites.hap#L45) · [Text](../../tools/dap/inspection/watch.hap#L16) · [Integer](../../library/tests/cases/development/protocols.hap#L29) · [Flag](../../tools/dap/locations/client.hap#L31) · [List](../../tools/dap/locations/breakpoints.hap#L23) · [Decode](../../library/tests/cases/development/protocols.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.message.empty` | B | `pure` | JSON-RPC and DAP accept open objects and mixed arrays. Keep array elements boxed so an empty or heterogeneous list retains its shape. |
| `std.dev.message.Key word` | B | `pure` | Map a literal JSON key to a record field. Escape empty keys and keys containing a dot, tilde or NUL as a tilde followed by UTF-8 hex digits. |
| `key std.dev.message.Field value` | B | `pure` | Look up a literal key, including a dotted name. Return exists and the original value when present, or exists false for missing keys and nonobjects. |
| `fallback std.dev.message.Default option` | B | `pure` | Return option.value when present, preserving false, zero and unit. Use the left argument only for an absent field. |
| `fallback std.dev.message.Text option` | B | `pure` | Read a text field or use the fallback if it is missing or has another type. |
| `fallback std.dev.message.Integer option` | B | `pure` | Read an integer field without coercing text or floating-point values. |
| `fallback std.dev.message.Flag option` | B | `pure` | Read a boolean field or use the fallback for a missing or mistyped field. |
| `std.dev.message.List option` | B | `pure` | Return a boxed array, defaulting to an empty list for other field types. |
| `std.dev.message.Decode data` | B | `pure` | Decode a single UTF-8 editor message up to 8 MiB, depth 40, 3500000 items and 64 digits per number. Return malformed on failure. Arrays stay boxed. Null maps to unit. Use Field for literal keys. |

## std.dev.mutation

[Source](../../library/packages/development/testing/mutation.hap)

Examples · [Run](../../library/tests/cases/development/exploration.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.mutation.Run spec` | D | `pure` | Only a falsified assertion kills a mutant. Reject a broken baseline and keep invalid test replies separate from survivors. |

## std.dev.peer

[Source](../../library/packages/development/testing/devpeer.hap)

Examples · [Width](../../library/tests/cases/development/protocols.hap#L49) · [Frame](../../library/tests/cases/development/protocols.hap#L3) · [Run](../../tools/dap/tests/peer/wire.hap#L53) · [Cli](../../tools/dap/tests/tests.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.peer.Width word` | B | `pure` | Expected offsets are computed independently of the servers' range conversion. |
| `std.dev.peer.Frame data` | B | `pure` | Frame raw payloads too, so tests can deliberately send malformed JSON. |
| `⎕ host std.dev.peer.Run spec` | D | `spawn` | Each case gets its own child and inbox. Keep compiler snapshots inside the integration profile's scratch directory even with a clean environment. |
| `⎕ env std.dev.peer.Cli spec` | D | `timer` | Share the runner's clock, selection, reporters and exit status. |

## std.dev.profile

[Source](../../library/packages/development/benchmarks/profile.hap)

Examples · [Measure](../../library/tests/fixtures/development/profile.hap#L4) · [Summarize](../../library/tests/cases/development/instrumentation.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.dev.profile.Measure options` | D | `system` | Measure process CPU and memory deltas for each execution. Keep signed byte changes separate from the allocation counts in instrumented samples. |
| `std.dev.profile.Summarize samples` | D | `pure` | Group non-overlapping instrumentation intervals by label. Times are ns. |

## std.dev.replay

[Source](../../library/packages/development/instrumentation/replay.hap)

Examples · [Record](../../library/tests/cases/development/instrumentation.hap#L44) · [Run](../../library/tests/cases/development/instrumentation.hap#L45) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `step std.dev.replay.Record spec` | D | `pure` | Capture the state after every recorded external input, including mixed input forms. The transition itself must be pure. |
| `step std.dev.replay.Run tape` | D | `pure` | Re-execute until the first divergence. Never substitute the recorded result for an observed transition. |

## std.dev.sbom

[Source](../../library/packages/development/release/inventory/sbom.hap)

Examples · [CycloneDX](../../library/tests/cases/development/releases.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.sbom.CycloneDX components` | D | `pure` | Validate all component references before writing any bytes. Use the JSON encoder for every caller string, even when a key contains punctuation. |

## std.dev.semver

[Source](../../library/packages/development/release/versions/semver.hap)

Examples · [Parse](../../library/tests/cases/development/releases.hap#L1) · [Compare](../../library/tests/cases/development/releases.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.semver.Parse word` | D | `pure` | Parse a complete SemVer 2.0.0 string, retaining both suffixes in order. |
| `left std.dev.semver.Compare right` | D | `pure` | Compare two parsed versions by precedence, ignoring build metadata. |

## std.dev.sources

[Source](../../library/packages/development/protocols/devsources.hap)

Examples · [Error](../../tools/formatter/main.hap#L8) · [Walk](../../tools/formatter/source/files.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ host std.dev.sources.Error message` | D | `sink` | Report a tool failure on the diagnostic sink. |
| `⎕ host std.dev.sources.Walk group` | D | `files` | Keep the path used by the file grant separate from the name shown to the user. |

## std.dev.spdx

[Source](../../library/packages/development/release/licenses/spdx.hap)

Examples · [Parse](../../library/tests/cases/development/releases.hap#L21) · [Package](../../library/tests/cases/development/releases.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.spdx.Parse word` | D | `pure` | Parse up to 4096 ASCII bytes, preserving attached '+' suffixes. |
| `std.dev.spdx.Package spec` | D | `pure` | Construct SPDX package metadata with a local SPDXRef and declared license. |

## std.dev.test

[Source](../../library/packages/development/testing/test.hap)

Examples · [Cases](../../library/tests/cases/core/arrays.hap#L37) · [WithSource](../../library/tests/cases/concurrency/cursors.hap#L77) · [WithSink](../../library/tests/cases/concurrency/streams.hap#L55) · [WithTime](../../library/tests/cases/concurrency/coordination.hap#L25) · [WithServer](../../library/tests/cases/development/integration.hap#L22) · [ForAll](../../library/tests/cases/development/property-tests.hap#L21) · [Shrink](../../library/tests/cases/development/property-tests.hap#L26) · [WithGateway](../../tools/starters/templates/backend/fixture.hap#L7) · [WithDatabase](../../tools/starters/templates/backend/tests.hap#L37) · [WithQueue](../../library/tests/cases/application/jobs.hap#L21) · [WithWindow](../../tools/starters/templates/desktop/tests.hap#L12) · [WithBrowser](../../library/tests/cases/ui/site-controls.hap#L40) · [Plan](../../library/tests/cases/development/lifecycle.hap#L59) · [Run](../../library/tests/cases/compression/streams.hap#L27) · [Require](../../tools/starters/templates/backend/tests.hap#L39) · [Summary](../../library/tests/cases/development/lifecycle.hap#L83) · [JUnit](../../library/tests/cases/development/lifecycle.hap#L84) · [Cli](../../library/tests/cases/development/selection.hap#L8) · [WithSpy](../../library/tests/cases/development/integration.hap#L51) · [Eventually](../../library/tests/cases/development/integration.hap#L63) · [Command](../../library/tests/cases/development/integration.hap#L108) · [WithSession](../../library/tests/fixtures/development/session.hap#L34) · [WithSteps](../../library/tests/cases/development/steps.hap#L12) · [Step](../../library/tests/cases/development/steps.hap#L7) · [Verify](../../library/tests/cases/development/steps.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.dev.test.Cases suite` | A | `pure` | Apply check to items and return every zero-based failing position in input order. Empty input gives an empty index vector. |
| `⎕ std.dev.test.WithSource options` | B | `local` | Lend a scoped scripted source to the test callback, with optional limits and deadlines. |
| `⎕ std.dev.test.WithSink options` | B | `local` | Lend a scoped test sink to capture or simulate writes during the callback. |
| `⎕ std.dev.test.WithTime options` | C | `local` | Lend a controllable test clock and timer to the callback. |
| `⎕ std.dev.test.WithServer spec` | C | `local` | Run the supplied server handler in a scoped test fixture. |
| `std.dev.test.ForAll spec` | D | `pure` | Generate deterministic indexed inputs and report the first failing example. |
| `std.dev.test.Shrink spec` | D | `pure` | Reduce one failing input using the caller's domain-specific candidates. |
| `⎕ std.dev.test.WithGateway spec` | D | `local` | Lend a test gateway for exercising service routes within the callback. |
| `⎕ std.dev.test.WithDatabase options` | D | `local` | Lend an isolated database fixture to a test callback. |
| `⎕ std.dev.test.WithQueue options` | D | `local` | Lend an isolated job queue fixture to a test callback. |
| `⎕ std.dev.test.WithWindow spec` | D | `local` | Lend a simulated window for testing views and events without a display. Each node reports its label, desktop caption and semantic typeface. A loaded row reports the same caption used for keyboard navigation. The face size is relative to a body size of 16, before device scaling. |
| `⎕ std.dev.test.WithBrowser spec` | D | `local` | Lend a simulated browser for testing page and submission flows. |
| `std.dev.test.Plan options` | D | `pure` | Expand named rows, validate settings and select cases without invoking them. |
| `⎕ std.dev.test.Run options` | D | `local` | Execute selected tests once, preserving order and bounding the entire suite. |
| `std.dev.test.Require result` | D | `pure` | Bridge a collected check or suite report to a named ⊨ test with diagnostics. |
| `std.dev.test.Summary report` | D | `pure` | Return a human-readable report in plan order. |
| `std.dev.test.JUnit report` | D | `pure` | Serialize one suite as JUnit XML bytes. The caller chooses where to publish it. |
| `⎕ suite std.dev.test.Cli args` | D | `local` | List or execute a suite using command-line options. The caller owns all output. |
| `⎕ std.dev.test.WithSpy spec` | D | `local` | Capture owned, ordered arguments and the client reply after revocation. |
| `⎕ std.dev.test.Eventually spec` | D | `local` | Repeat a bounded observation until it succeeds for the requested streak. |
| `⎕ program std.dev.test.Command spec` | D | `spawn` | Check a granted program's exit status and exact output after closing stdin. |
| `⎕ program std.dev.test.WithSession spec` | D | `spawn` | Launch a framed interactive peer, queue unmatched messages and check its exit. |
| `⎕ std.dev.test.WithSteps spec` | D | `local` | Collect independent assertions and nested steps, with optional timing. |
| `⎕ context std.dev.test.Step spec` | D | `local` | Run a named child step in the same assertion scope. |
| `⎕ context std.dev.test.Verify result` | D | `local` | Record a flag or check at the calling source location and return its success flag. |

## std.encoding.base32

[Source](../../library/packages/formats/encoding/base32.hap)

Examples · [Encode](../../library/tests/cases/formats/encodings.hap#L42) · [Decode](../../library/tests/cases/formats/encodings.hap#L42) · [EncodeHex](../../library/tests/cases/formats/encodings.hap#L44) · [DecodeHex](../../library/tests/cases/formats/encodings.hap#L45) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.encoding.base32.Encode bytes` | B | `pure` | Encode u8 octets using the uppercase RFC 4648 alphabet. Return text padded to a multiple of eight characters with "=". Empty input yields empty text. |
| `std.encoding.base32.Decode word` | B | `pure` | Decode canonical uppercase RFC 4648 Base32 to ⟨bytes⟩. Return ⟨invalid⟩ for whitespace, missing or misplaced padding, or nonzero pad bits. |
| `std.encoding.base32.EncodeHex bytes` | B | `pure` | Encode u8 octets with the RFC 4648 extended hex alphabet 0–9 and A–V, using "=" to pad the last block of eight digits. |
| `std.encoding.base32.DecodeHex word` | B | `pure` | Decode padded Base32hex to ⟨bytes⟩. Return ⟨invalid⟩ on characters outside 0–9 and A–V, misplaced or missing padding, or nonzero pad bits. |

## std.encoding.punycode

[Source](../../library/packages/formats/encoding/punycode.hap)

Examples · [Encode](../../library/tests/cases/formats/encodings.hap#L51) · [Decode](../../library/tests/cases/formats/encodings.hap#L52) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.encoding.punycode.Encode word` | B | `pure` | Encode up to 1024 Unicode scalars as ⟨encoded⟩ RFC 3492 Punycode, without IDNA mapping or the xn-- prefix. A basic-only nonempty input ends with "-". Return ⟨limit⟩ for longer text. |
| `std.encoding.punycode.Decode word` | B | `pure` | Decode raw RFC 3492 Punycode to ⟨decoded⟩, preserving basic case. Return ⟨invalid⟩ for malformed digits, overflow or invalid scalars and ⟨limit⟩ above 8192 input bytes or 1024 output scalars. |

## std.formats.arrow

[Source](../../library/packages/formats/columnar/arrow.hap)

Examples · [Encode](../../library/tests/cases/formats/arrow.hap#L13) · [Decode](../../library/tests/cases/formats/arrow.hap#L14) · [View](../../library/tests/cases/formats/arrow.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.arrow.Encode input` | B | `pure` | Encode named, typed columns into a V5 IPC stream as ⟨bytes⟩. Options include rowsPerBatch, dictionaries and buffer compression. Reject inconsistent row counts and invalid list spans. |
| `std.formats.arrow.Decode bytes` | B | `pure` | Read Arrow IPC stream or file bytes into ⟨columns⟩ in schema order. Resolve dictionary changes between batches and rebase list offsets. Reject bad field, buffer and validity ranges. |
| `std.formats.arrow.View bytes` | B | `pure` | Inspect an Arrow stream or file without inflating record or dictionary bodies. On success ⟨view⟩ reports row counts, batches and absolute byte ranges. This does not validate compressed payloads. |

## std.formats.asn1

[Source](../../library/packages/formats/asn1/asn1.hap)

Examples · [Encode](../../library/tests/cases/formats/wire-records.hap#L32) · [Decode](../../library/tests/cases/formats/wire-records.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.asn1.Encode value` | B | `pure` | Return DER bytes for tag and body or invalid. Supply primitive contents or concatenated child TLVs, with the same profile and limits as Decode. The tag is the complete identifier octet, including class and constructed bit. |
| `rule std.formats.asn1.Decode data` | B | `pure` | Read one complete low-tag value of at most 1 MiB and depth 48. "ber" normalizes lengths and boolean TRUE. "der" requires canonical bytes throughout. Return value with tag and content octets or invalid. Supports BOOLEAN, INTEGER, BIT STRING, OCTET STRING, NULL, OID, UTF8String, SEQUENCE and context-specific fields. The schema must validate the contents of implicitly tagged primitive fields. |

## std.formats.avro

[Source](../../library/packages/formats/serialization/avro.hap)

Examples · [Encode](../../library/tests/cases/formats/interoperability.hap#L17) · [Decode](../../library/tests/cases/formats/interoperability.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `schema std.formats.avro.Encode fields` | B | `pure` | Encode one binary record from boxed fields in schema order. The schema lists primitive Avro types. Return ⟨bytes⟩ without a container header or ⟨invalid⟩ on a count, type or range mismatch. |
| `schema std.formats.avro.Decode bytes` | B | `pure` | Read a complete binary record using an ordered vector of primitive type names. Return boxed ⟨fields⟩ or reject invalid widths, negative lengths, malformed UTF-8 and trailing bytes. |

## std.formats.bson

[Source](../../library/packages/formats/serialization/bson.hap)

Examples · [Encode](../../library/tests/cases/formats/interoperability.hap#L21) · [Decode](../../library/tests/cases/formats/interoperability.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.bson.Encode doc` | B | `pure` | Encode ordered boxed ⟨name, value⟩ entries as flat BSON ⟨bytes⟩. Use i32 or i64 for integer widths and unit for null. Reject duplicate names, embedded NUL in keys and unsupported values. |
| `std.formats.bson.Decode bytes` | B | `pure` | Return the boxed ⟨document⟩ entries in wire order, preserving integer widths. Reject bad sizes or terminators, duplicate names, invalid UTF-8 and unsupported element or binary types. |

## std.formats.capnp

[Source](../../library/packages/formats/serialization/capnp.hap)

Examples · [Encode](../../library/tests/cases/formats/capnp.hap#L7) · [Decode](../../library/tests/cases/formats/capnp.hap#L8) · [Read](../../library/tests/cases/formats/capnp.hap#L9) · [Text](../../library/tests/cases/formats/capnp.hap#L38) · [AsText](../../library/tests/cases/formats/capnp.hap#L39) · [Pack](../../library/tests/cases/formats/capnp.hap#L56) · [Unpack](../../library/tests/cases/formats/capnp.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.capnp.Encode data` | B | `pure` | Return a framed Cap'n Proto message as ⟨bytes⟩ from a pointer tree or word-aligned struct data. Raw data denotes a struct with no pointer fields. |
| `std.formats.capnp.Decode data` | B | `pure` | Require exactly one frame. Return ⟨data⟩ for a struct with no pointer fields or ⟨root⟩ for other decoded pointers. Reject truncated frames, invalid pointer ranges and trailing bytes. |
| `std.formats.capnp.Read bytes` | B | `pure` | Consume one framed message and expose its segments and untouched tail. |
| `std.formats.capnp.Text word` | B | `pure` | Construct a byte-list ⟨pointer⟩ from UTF-8 text including its terminating zero. Return ⟨invalid⟩ if the payload before the terminator is at least 16 MiB. |
| `std.formats.capnp.AsText pointer` | B | `pure` | Read a Cap'n Proto byte-list pointer as ⟨decoded⟩ UTF-8. Require the declared count to cover the full list and its final zero byte. Empty text occupies one byte. |
| `std.formats.capnp.Pack bytes` | B | `pure` | Pack word-aligned data, including the message table when present. |
| `std.formats.capnp.Unpack bytes` | B | `pure` | Expand packed words with a 16 MiB output limit. |

## std.formats.css

[Source](../../library/packages/formats/markup/css.hap)

Examples · [Parse](../../library/tests/cases/formats/interoperability.hap#L58) · [Select](../../library/tests/cases/formats/markup.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.css.Parse source` | D | `pure` | Read up to 256 KiB of CSS text. Return boxed rules with selector text and ordered name and value declarations. Ignore comments and keep separators inside quoted strings and nested calls. |
| `selector std.formats.css.Select root` | D | `pure` | Match at most 32 descendant selector parts against the root and element descendants in document order. Combine an ASCII tag or wildcard with an optional ID and class names. Unsupported syntax returns invalid. |

## std.formats.csv

[Source](../../library/packages/formats/csv/csv.hap)

Examples · [ParseStrict](../../library/tests/cases/formats/interchange.hap#L59) · [Fragment](../../library/tests/cases/formats/interchange.hap#L60) · [Parse](../../library/tests/cases/formats/json-csv.hap#L34) · [Write](../../library/tests/cases/formats/json-csv.hap#L36) · [Start](../../library/tests/cases/formats/json-csv.hap#L46) · [Feed](../../library/tests/cases/formats/json-csv.hap#L47) · [Finish](../../library/tests/cases/formats/json-csv.hap#L49) · [Records](../../library/tests/cases/formats/typed-csv.hap#L16) · [Decode](../../library/tests/cases/formats/typed-csv.hap#L5) · [Encode](../../library/tests/cases/formats/typed-csv.hap#L12) · [StartRecords](../../library/tests/cases/formats/typed-csv.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.csv.ParseStrict bytes` | B | `pure` | Enforce RFC 4180 ASCII field bytes and CRLF outside quotes. An empty input represents one empty field. Malformed input reports the offending byte position. |
| `matrix std.formats.csv.Fragment fragment` | B | `pure` | Select a union of one-based rows, columns or rectangles as a cell mask. |
| `std.formats.csv.Parse data` | B | `pure` | Decode UTF-8 bytes to a rectangular matrix of text fields. Accept LF or CRLF record boundaries, escaped quotes and embedded newlines. Empty input yields a zero-by-zero matrix. |
| `std.formats.csv.Write matrix` | B | `pure` | Encode a text matrix as UTF-8 CSV. Quote every field, double embedded quotes and terminate each row with CRLF. Only a zero-by-zero matrix encodes an empty file. |
| `std.formats.csv.Start options` | D | `pure` | Create an incremental CSV parser with size limits and optional source positions. |
| `parser std.formats.csv.Feed data` | D | `pure` | Advance a text or typed CSV parser with a byte chunk. Keep the returned state for the next chunk. |
| `std.formats.csv.Finish parser` | D | `pure` | Finish a CSV parser at end of input. An unterminated final record can still be complete. |
| `target std.formats.csv.Records spec` | D | `pure` | Convert a header vector and a rectangular text batch to typed row records. |
| `target std.formats.csv.Decode data` | D | `pure` | Decode a UTF-8 CSV table with an exact header into a typed record vector. |
| `std.formats.csv.Encode rows` | D | `pure` | Serialize scalar record fields with a canonical header and quoted UTF-8 cells. |
| `target std.formats.csv.StartRecords options` | D | `pure` | Read typed CSV incrementally with Feed and Finish. Learn the header once and keep byte positions. |

## std.formats.docx

[Source](../../library/packages/data/archives/docx.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L5) · [DecodeWithin](../../library/tests/cases/formats/publications.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.docx.Encode words` | B | `pure` | Create a DOCX byte vector with one paragraph per string. Supply 1–65536 XML-safe strings. Preserve literal spaces and escape markup. Invalid text returns invalid. |
| `budget std.formats.docx.DecodeWithin bytes` | B | `pure` | Limit expanded ZIP bytes with the left integer. Return paragraphs from the main Word document in order, joining adjacent text runs. No external relationships are opened. |

## std.formats.dotenv

[Source](../../library/packages/formats/properties/dotenv.hap)

Examples · [Parse](../../library/tests/cases/formats/literal-config.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.dotenv.Parse source` | B | `pure` | Parse assignments into ordered key and value entries without consulting the environment. Support optional export, single-quoted literals and JSON double quotes. Duplicate or malformed keys return the one-based invalid line. |

## std.formats.edn

[Source](../../library/packages/formats/literals/edn.hap)

Examples · [Parse](../../library/tests/cases/formats/literal-config.hap#L25) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.edn.Parse bytes` | B | `pure` | Read one UTF-8 EDN value up to 1 MiB. Keep maps, lists, vectors, symbols and keywords distinct. Reject duplicate map keys and containers over 65536 entries. A keyword and a same-named string are distinct keys. |

## std.formats.epub

[Source](../../library/packages/data/archives/epub.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L31) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.epub.Encode p` | B | `pure` | Supply title, identifier, language, paragraphs and a modified UTC timestamp ending in Z at whole-second precision. Return EPUB bytes with one local chapter or invalid for missing text or an impossible timestamp. |
| `budget std.formats.epub.DecodeWithin bytes` | B | `pure` | Check the MIME, container and local package under the left expanded byte budget. Return a book with title and paragraphs from EPUB/chapter.xhtml. No external references are opened. |

## std.formats.flatbuffers

[Source](../../library/packages/formats/columnar/flatbuffers.hap)

Examples · [Root](../../library/tests/cases/formats/columnar.hap#L22) · [Field](../../library/tests/cases/formats/columnar.hap#L21) · [Indirect](../../library/tests/cases/formats/columnar.hap#L23) · [String](../../library/tests/cases/formats/columnar.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.flatbuffers.Root data` | B | `pure` | Resolve the root table in a buffer without a size prefix. Return its absolute ⟨at⟩ offset. Reject a truncated or overlapping vtable, including a shared vtable after the object. |
| `data std.formats.flatbuffers.Field spec` | B | `pure` | Look up a zero-based slot in the table at spec.at with width 1, 2, 4 or 8. Return ⟨at: 0⟩ for an absent field and ⟨invalid⟩ for a malformed table or span. |
| `data std.formats.flatbuffers.Indirect i` | B | `pure` | Follow a relative uoffset at a zero-based byte index. Return ⟨at⟩ with its absolute target or ⟨invalid⟩ if the offset is shorter than its own word or outside the buffer. |
| `data std.formats.flatbuffers.String i` | B | `pure` | Read UTF-8 at an absolute string target. Check the four-byte length and trailing NUL before returning ⟨decoded⟩. A bad extent, terminator or UTF-8 sequence fails. |

## std.formats.gguf

[Source](../../library/packages/formats/gguf/gguf.hap)

Examples · [Encode](../../library/tests/cases/formats/gguf.hap#L5) · [Decode](../../library/tests/cases/formats/gguf.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.gguf.Encode model` | B | `pure` | Encode GGUF v3 ⟨bytes⟩ in little-endian order. Metadata values determine their stored widths. The writer computes relative tensor offsets and zero-fills alignment padding. |
| `std.formats.gguf.Decode data` | B | `pure` | Check GGUF tensor spans in storage order, then return a ⟨model⟩ with metadata and tensors in directory order. The last tensor may omit trailing alignment padding. |

## std.formats.hcl

[Source](../../library/packages/formats/properties/hcl.hap)

Examples · [Parse](../../library/tests/cases/formats/literal-config.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.hcl.Parse source` | B | `pure` | Read a literal HCL subset with JSON values, up to 48 nested blocks and at most two quoted labels per block. Return boxed path, key and value rows or a one-based invalid line. Template expressions are rejected. |

## std.formats.hdf5

[Source](../../library/packages/formats/scientific/hdf5.hap)

Examples · [Encode](../../library/tests/cases/formats/hdf5.hap#L2) · [Decode](../../library/tests/cases/formats/hdf5.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.hdf5.Encode spec` | B | `pure` | Write one numeric dataset or a file with boxed datasets and groups. Select a chunk shape and optional shuffle, zlib and Fletcher32 filters. Use imaginary for a paired f32 or f64 plane. Attributes can hold numeric scalars, arrays or UTF-8 strings. |
| `std.formats.hdf5.Decode file` | B | `pure` | Read fixed or growing numeric datasets under local hard links. Compact or indexed attributes and groups are preserved. A lone dataset without group metadata returns ⟨dataset⟩. Otherwise ⟨file⟩ holds boxed datasets and groups with attributes or no children. A power-of-two user block may precede the superblock. No external files are opened. |

## std.formats.html

[Source](../../library/packages/formats/markup/html.hap)

Examples · [Parse](../../library/tests/cases/formats/markup.hap#L3) · [Element](../../library/tests/cases/web/backend-extensions.hap#L27) · [Write](../../library/tests/cases/formats/markup.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.html.Parse data` | D | `pure` | Read a balanced UTF-8 HTML fragment with one root, up to 1 MiB. Normalize ASCII names and void tags, then return an XML cursor. Unsupported raw-text elements and malformed nesting fail. |
| `tag std.formats.html.Element spec` | D | `pure` | Construct a balanced HTML element from a tag, text and optional attributes. Reuse the parser for the same tag and void-element policy. |
| `std.formats.html.Write node` | D | `pure` | Serialize the element tree of an HTML fragment to UTF-8. Quote attributes, preserve comments and omit end tags for void elements. This writer assumes trusted names and attribute values. |

## std.formats.ini

[Source](../../library/packages/formats/properties/ini.hap)

Examples · [Parse](../../library/tests/cases/formats/interoperability.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.ini.Parse word` | B | `pure` | Read section headers and key=value lines into ordered settings. Preserve repeated keys. Ignore whole-line comments starting with # or a semicolon and report the first invalid line, counting from one. |

## std.formats.ion

[Source](../../library/packages/formats/literals/ion.hap)

Examples · [Parse](../../library/tests/cases/formats/literal-config.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.ion.Parse bytes` | B | `pure` | Read one UTF-8 Ion text value up to 1 MiB. Support integers, strings, symbols, flags, null, lists, S-expressions and ordered structs with repeated names. Each container has a 65536-entry limit. |

## std.formats.json

[Source](../../library/packages/formats/json/json.hap)

Examples · [Encode](../../tools/starters/templates/backend/change.hap#L6) · [Decode](../../tools/starters/templates/backend/change.hap#L26) · [DecodeWithin](../../library/tests/cases/formats/json-csv.hap#L2) · [DecodeCanonicalWithin](../../tools/benchmarker/suites/giga/hapanta/src/desk/codec/json.hap#L7) · [ProjectWithin](../../library/tests/cases/formats/json-projection.hap#L3) · [ParseWithin](../../library/tests/cases/formats/json.hap#L2) · [Kind](../../library/tests/cases/formats/interchange.hap#L6) · [Raw](../../library/tests/cases/directory/scim.hap#L53) · [At](../../library/tests/cases/directory/scim.hap#L5) · [Entries](../../library/tests/cases/formats/interoperability.hap#L51) · [Elements](../../library/tests/cases/directory/scim.hap#L42) · [As](../../library/tests/cases/application/otlp.hap#L25) · [null](../../library/tests/cases/formats/json-unpack.hap#L7) · [Unpack](../../library/tests/cases/formats/json-unpack.hap#L3) · [Parse](../../library/tests/cases/application/otlp.hap#L23) · [Pointer](../../library/tests/cases/application/otlp.hap#L24) · [Fragment](../../library/tests/cases/formats/interchange.hap#L7) · [Patch](../../library/tests/cases/formats/interchange.hap#L17) · [MergePatch](../../library/tests/cases/formats/interchange.hap#L26) · [Path](../../library/tests/cases/formats/interchange.hap#L32) · [Canonicalize](../../library/tests/cases/formats/interchange.hap#L27) · [ParseSequence](../../library/tests/cases/formats/interchange.hap#L52) · [WriteSequence](../../library/tests/cases/formats/interchange.hap#L56) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.json.Encode value` | B | `pure` | Encode a supported scalar, array, box or record as UTF-8 bytes. Use null for JSON null and unit for an empty object. Forms and nonfinite numbers are rejected. |
| `target std.formats.json.Decode bytes` | B | `pure` | Decode a positional byte vector as JSON matching the supplied target form, or return malformed. |
| `target std.formats.json.DecodeWithin spec` | B | `pure` | Decode to the target form under explicit budgets for bytes, nesting depth, item count and digits. Decode takes bytes alone and imposes no caller-supplied budgets. |
| `target std.formats.json.DecodeCanonicalWithin spec` | B | `pure` | Require the exact bytes that Encode would produce for the decoded value. FlatObject proves sorted keys, exact punctuation, unescaped UTF-8, ordinary booleans and shortest integers. Other paths compare the bytes. |
| `target std.formats.json.ProjectWithin spec` | B | `pure` | Read required fields and validate extra fields without retaining their values. Alternative tags and unit remain closed. Apply the same four budgets to the entire document. |
| `std.formats.json.ParseWithin spec` | B | `pure` | Validate a complete document under the four decoding limits. Build the navigation index only after every value and member name has passed. |
| `std.formats.json.Kind node` | B | `pure` | Inspect the JSON kind without forcing a scalar to a machine number or a record shape. |
| `std.formats.json.Raw node` | B | `pure` | Extract a value's exact UTF-8 bytes, excluding surrounding whitespace. |
| `node std.formats.json.At key` | B | `pure` | Select an object member by exact text or an array item by zero-based integer. Negative indices count from the end. Return found, absent or wrongKind. An explicit JSON null is found. |
| `std.formats.json.Entries node` | B | `pure` | List decoded object member names with their child cursors in encounter order. |
| `std.formats.json.Elements node` | B | `pure` | Return an array's positional vector of child cursors, including mixed kinds. |
| `target std.formats.json.As node` | B | `pure` | Decode a cursor to the target form using its original tokens. Check object fields strictly and report malformed on a type or field mismatch. |
| `std.formats.json.null` | B | `pure` | JSON null, distinct from an absent field and the empty object. |
| `std.formats.json.Unpack node` | B | `pure` | Materialize an indexed value without a schema. Keep mixed or nested array items boxed and collect uniform scalar items in ordinary vectors. |
| `std.formats.json.Parse bytes` | B | `pure` | Validate one complete UTF-8 document and return a parsed cursor, malformed or limit. Default limits are 16 MiB, depth 128, 100000 items and 1024 digits. Object names must be distinct after unescaping. |
| `node std.formats.json.Pointer pointer` | B | `pure` | Resolve an RFC 6901 pointer, without URI decoding. |
| `node std.formats.json.Fragment fragment` | B | `pure` | Resolve a percent-encoded URI fragment including the leading #. |
| `node std.formats.json.Patch patch` | B | `pure` | Apply an ordered list of RFC 6902 operations atomically. |
| `node std.formats.json.MergePatch patch` | B | `pure` | Apply RFC 7396 object merge and null deletion semantics. |
| `node std.formats.json.Path query` | B | `pure` | Evaluate a JSONPath query and retain order and repeated matches. |
| `std.formats.json.Canonicalize node` | B | `pure` | Return RFC 8785 bytes for a parsed value. Sort keys by UTF-16 code units, use short control escapes and convert numbers through binary64. A number outside the finite range yields nonfinite. |
| `std.formats.json.ParseSequence bytes` | B | `pure` | Read RS-delimited JSON bytes. Report bad records and retain later values so one truncated record need not discard the remainder. |
| `std.formats.json.WriteSequence nodes` | B | `pure` | Frame a vector of parsed values with RS and LF. |

## std.formats.json5

[Source](../../library/packages/formats/json/json5.hap)

Examples · [Parse](../../library/tests/cases/formats/json-variants.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.json5.Parse bytes` | B | `pure` | Read at most 1 MiB of UTF-8 using the finite JSON5 subset. Accept ASCII identifier keys, hexadecimal integers, trailing commas, comments and single quotes. Return a normalized JSON cursor. |

## std.formats.jsonc

[Source](../../library/packages/formats/json/jsonc.hap)

Examples · [Parse](../../library/tests/cases/formats/json-variants.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.jsonc.Parse bytes` | B | `pure` | Normalize UTF-8 JSON with line and block comments into a parsed cursor. The input limit is 1 MiB. Keep strict comma rules and separate adjacent tokens when removing comments. |

## std.formats.jsonschema

[Source](../../library/packages/formats/json/jsonschema.hap)

Examples · [Validate](../../library/tests/cases/formats/json-variants.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `schema std.formats.jsonschema.Validate node` | B | `pure` | Check two parsed JSON cursors as schema and instance. Return ⟨valid⟩ with a Boolean. Invalid or unsupported schemas return ⟨invalidSchema⟩ even for unused branches. Supports types and unions, allOf, anyOf, oneOf, not, enum, const, bounds, counts, required, properties, additionalProperties and items. Compares decimal values exactly. |

## std.formats.latex

[Source](../../library/packages/formats/publishing/latex.hap)

Examples · [Write](../../library/tests/cases/formats/typesetting.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.latex.Write lines` | B | `pure` | Produce a complete article source from 1 to 65536 literal text paragraphs. Escape TeX special characters without interpreting commands. Reject C0 controls. |

## std.formats.markdown

[Source](../../library/packages/formats/markup/markdown.hap)

Examples · [Parse](../../library/tests/cases/formats/markdown.hap#L10) · [Inline](../../library/tests/cases/formats/markdown.hap#L2) · [Write](../../library/tests/cases/formats/markdown.hap#L34) · [Headings](../../library/tests/cases/formats/markdown.hap#L25) · [Links](../../library/tests/cases/formats/markdown.hap#L27) · [Slug](../../library/tests/cases/formats/interoperability.hap#L57) · [Render](../../library/tests/cases/formats/markdown.hap#L73) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.markdown.Parse source` | D | `pure` | Parse up to 16 MiB of Markdown source into editable blocks and inline spans. Offsets count Unicode scalars. Keep the original text and line endings for Write. |
| `std.formats.markdown.Inline source` | D | `pure` | Parse inline spans in up to 16 MiB of UTF-8 text. Preserve source ranges and keep deeper formatting literal at nesting depth 12. |
| `std.formats.markdown.Write document` | D | `pure` | Check and serialize authored or edited blocks and spans. Preserve original delimiters, indentation and line endings around edits. |
| `std.formats.markdown.Headings document` | D | `pure` | Return headings in document order with parent indices and slugs. |
| `std.formats.markdown.Links document` | D | `pure` | Return direct, image and reference links with editable target ranges. |
| `std.formats.markdown.Slug title` | D | `pure` | Map a heading to its Unicode lowercase fragment without deduplication. |
| `std.formats.markdown.Render source` | B | `pure` | Render the supported Markdown subset to HTML. Escape literal markup and filter link destinations. Return limit above 256 KiB of UTF-8 or invalid for forbidden XML characters. |

## std.formats.mat

[Source](../../library/packages/formats/scientific/mat.hap)

Examples · [Encode](../../library/tests/cases/formats/mat.hap#L1) · [Decode](../../library/tests/cases/formats/mat.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.mat.Encode input` | B | `pure` | Write named dense arrays with optional imaginary planes. Select level 4, 5 or 7.3 and optional zlib compression in a matrices record. |
| `std.formats.mat.Decode bytes` | B | `pure` | Read dense MATLAB Level 4, 5 and HDF5-based 7.3 numeric arrays. Restore the declared numeric class and preserve complex planes. One variable returns matrix, multiple variables return boxed matrices. |

## std.formats.msgpack

[Source](../../library/packages/formats/serialization/msgpack.hap)

Examples · [Encode](../../library/tests/cases/formats/interoperability.hap#L23) · [Decode](../../library/tests/cases/formats/messagepack.hap#L12) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.msgpack.Encode x` | B | `pure` | Write one MessagePack value as ⟨bytes⟩. Arrays are boxed vectors, ordered maps use ⟨map⟩ with boxed key/value records and unit is nil. Return ⟨invalid⟩ for unsupported scalars or nesting beyond 64 levels. |
| `std.formats.msgpack.Decode bytes` | B | `pure` | Decode exactly one MessagePack value to ⟨value⟩. Preserve map order and distinguish UTF-8 strings from binary octets. Return ⟨invalid⟩ for extension tags, trailing bytes, malformed lengths or depth above 64. |

## std.formats.ndjson

[Source](../../library/packages/formats/json/ndjson.hap)

Examples · [Parse](../../library/tests/cases/formats/serialization.hap#L37) · [Write](../../library/tests/cases/formats/interoperability.hap#L44) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.ndjson.Parse bytes` | B | `pure` | Read UTF-8 LF or CRLF records into boxed JSON cursors. Accept an unterminated last record and report the first invalid line, counting from one. Empty input yields no records. |
| `std.formats.ndjson.Write records` | B | `pure` | Preserve original number and string tokens. Reject multiline documents. |

## std.formats.netcdf

[Source](../../library/packages/formats/scientific/netcdf.hap)

Examples · [Encode](../../library/tests/cases/formats/netcdf.hap#L1) · [Decode](../../library/tests/cases/formats/netcdf.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.netcdf.Encode spec` | B | `pure` | Encode a numeric or byte array or a full file with attributes and optional interleaved records. Choose version 1 (default), 2 or 5. |
| `std.formats.netcdf.Decode bytes` | B | `pure` | Decode to a simple classic variable or to a file with ordered dimensions, boxed variables and attributes. An unlimited dimension reports its current length. A streaming count requires whole records. |

## std.formats.npy

[Source](../../library/packages/formats/scientific/npy.hap)

Examples · [Encode](../../library/tests/cases/formats/npy.hap#L1) · [Decode](../../library/tests/cases/formats/npy.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.npy.Encode input` | B | `pure` | Write a dense array or a vector of named fields with optional subshapes, byte offsets and titles. A wrapper selects Fortran order. |
| `std.formats.npy.Decode data` | B | `pure` | Read numeric and nested structured NumPy data from versions 1–3. Object descriptors and expression syntax fail before data allocation. |

## std.formats.npz

[Source](../../library/packages/data/archives/npz.hap)

Examples · [Encode](../../library/tests/cases/formats/npy.hap#L29) · [DecodeWithin](../../library/tests/cases/formats/npy.hap#L30) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.npz.Encode arrays` | B | `pure` | Return a ZIP archive with one NPY member per boxed name and array. Require unique nonempty names and safe member paths. Report an invalid array or archive limit before returning bytes. |
| `budget std.formats.npz.DecodeWithin bytes` | B | `pure` | Apply the left budget to total expanded ZIP bytes before decoding any header. Return boxed name and array pairs in member order. Reject non-NPY members and empty array names. |

## std.formats.odp

[Source](../../library/packages/data/archives/odp.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L24) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L69) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.odp.Encode words` | B | `pure` | Write 1–65536 XML-safe strings as plain-text slides in order. Return the packaged bytes or invalid for malformed input. |
| `budget std.formats.odp.DecodeWithin bytes` | B | `pure` | Check the presentation MIME and body under the left ZIP expansion budget. Return slides in page order, joining paragraphs within each page with newlines. |

## std.formats.ods

[Source](../../library/packages/data/archives/ods.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L21) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.ods.Encode matrix` | B | `pure` | Write one rectangular text matrix of 1–65536 cells to a spreadsheet. Preserve leading equals signs as text. Reject empty dimensions and invalid XML characters. |
| `budget std.formats.ods.DecodeWithin bytes` | B | `pure` | Extract one rectangular matrix of string cells under the left byte budget. Reject repeated rows, repeated cells, formulas, missing paragraphs and ragged sheets. |

## std.formats.odt

[Source](../../library/packages/data/archives/odt.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L17) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L67) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.odt.Encode words` | B | `pure` | Write 1–65536 strings as text paragraphs in an OpenDocument package. Return bytes or invalid for an empty vector, excess paragraphs or forbidden XML characters. |
| `budget std.formats.odt.DecodeWithin bytes` | B | `pure` | Apply the left byte budget to ZIP expansion. Check the text MIME and office body, then return paragraphs in document order. Reject a missing body or empty paragraph list. |

## std.formats.onnx

[Source](../../library/packages/formats/onnx/onnx.hap)

Examples · [Encode](../../library/tests/cases/formats/onnx.hap#L9) · [Decode](../../library/tests/cases/formats/onnx.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.onnx.Encode model` | B | `pure` | Validate typed ports, graph order, initializer shapes and operator-set domains before writing ONNX ModelProto ⟨bytes⟩. Optional producer fields use Protobuf defaults. |
| `std.formats.onnx.Decode bytes` | B | `pure` | Read an inline inference graph as a ⟨model⟩. Reject unknown wire fields, unsupported tensor types, invalid graph references and external data without resolving a path. |

## std.formats.orc

[Source](../../library/packages/formats/columnar/orc.hap)

Examples · [Encode](../../library/tests/cases/formats/columnar.hap#L24) · [Decode](../../library/tests/cases/formats/columnar.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.orc.Encode input` | B | `pure` | Write named columns as ORC ⟨bytes⟩. Options select stripe size, row indexes, text dictionaries and stream compression. Each nullable column has an independent presence bitmap. |
| `std.formats.orc.Decode input` | B | `pure` | Read ORC ⟨columns⟩ from bytes or select a zero-based range with ⟨bytes, start, count, fields⟩ in requested order. Reject invalid directories. A projection leaves unselected data streams unchecked. |

## std.formats.parquet

[Source](../../library/packages/formats/columnar/parquet.hap)

Examples · [Encode](../../library/tests/cases/formats/arrow.hap#L26) · [Decode](../../library/tests/cases/formats/arrow.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.parquet.Encode input` | B | `pure` | Write named columns to Parquet ⟨bytes⟩. The options form controls row groups, integer and string dictionaries and page compression. Nested lists carry child offsets and optional masks. |
| `std.formats.parquet.Decode bytes` | B | `pure` | Read all row groups into ⟨columns⟩, restoring repeated child offsets and optional validity masks. Reject truncated pages, inconsistent level counts and invalid dictionary indices. |

## std.formats.pdf

[Source](../../library/packages/formats/publishing/pdf.hap)

Examples · [Encode](../../library/tests/cases/formats/typesetting.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.pdf.Encode document` | B | `pure` | Encode 1 to 48 lines of printable ASCII up to 84 characters each, or supply a structured pages record. Structured coordinates start at the top left and text y positions denote baselines. Return bytes or a validation error. |

## std.formats.plist

[Source](../../library/packages/formats/xml/plist.hap)

Examples · [Decode](../../library/tests/cases/formats/literal-config.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.plist.Decode bytes` | D | `pure` | Read an XML plist 1.0 of at most 16 MiB. Decode strings, integers, reals, flags, arrays and dictionaries with distinct keys. Accept the fixed Apple public declaration without fetching a DTD. |

## std.formats.pptx

[Source](../../library/packages/data/archives/pptx.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L11) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L70) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.pptx.Encode words` | B | `pure` | Write 1–256 plain-text slides in order with a shared blank layout and master. Return bytes or invalid for empty input, excess slides or forbidden XML characters. |
| `budget std.formats.pptx.DecodeWithin bytes` | B | `pure` | Read up to 256 slides in presentation order under the left ZIP expansion budget. Follow only internal slide relationships. Return slides with paragraphs separated by newlines. |

## std.formats.properties

[Source](../../library/packages/formats/properties/properties.hap)

Examples · [Parse](../../library/tests/cases/formats/interoperability.hap#L8) · [Decode](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/settings.hap#L6) · [DecodeLatin1](../../library/tests/cases/formats/properties.hap#L31) · [Format](../../library/tests/cases/formats/interoperability.hap#L8) · [Encode](../../library/tests/cases/formats/properties.hap#L28) · [EncodeLatin1](../../library/tests/cases/formats/properties.hap#L29) · [Lookup](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/settings.hap#L9) · [Merge](../../library/tests/cases/formats/properties.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.properties.Parse word` | B | `pure` | Read Java properties text into key and value rows in declaration order. Preserve empty keys and repeated keys. Errors identify the first physical line of the logical entry and its offending field. |
| `std.formats.properties.Decode data` | B | `pure` | Read UTF-8 bytes and distinguish encoding failures from syntax errors. |
| `std.formats.properties.DecodeLatin1 data` | B | `pure` | Decode ISO-8859-1 bytes using the Java properties stream rules. Apply Unicode escapes after decoding and retain all declarations in order. |
| `std.formats.properties.Format rows` | B | `pure` | Write stable key=value lines with LF endings and no generated timestamp. |
| `std.formats.properties.Encode rows` | B | `pure` | Serialize properties as UTF-8 without a signature. |
| `std.formats.properties.EncodeLatin1 rows` | B | `pure` | Serialize Java-compatible byte-stream properties with Unicode escapes. |
| `rows std.formats.properties.Lookup key` | B | `pure` | Look up the last definition of a literal key. Empty values are present. |
| `base std.formats.properties.Merge extra` | B | `pure` | Overlay two sets of properties, retaining the final definition of each key. |

## std.formats.protobuf

[Source](../../library/packages/formats/serialization/protobuf.hap)

Examples · [Encode](../../library/tests/cases/formats/interoperability.hap#L15) · [Decode](../../library/tests/cases/formats/interoperability.hap#L14) · [Descriptor](../../library/tests/cases/formats/protobuf.hap#L74) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.protobuf.Encode input` | B | `pure` | Encode boxed ⟨number, type, value⟩ occurrences in order. A message contains boxed child fields. A map carries keyType and valueType. Supply ⟨schema, fields⟩ to check types and pack numeric repetitions. |
| `schema std.formats.protobuf.Decode bytes` | B | `pure` | Decode boxed occurrences. Inline schemas reject unknown fields. A named descriptor graph resolves recursive types at payload depth. Unpack repeated numeric segments in encounter order and merge singular message fragments before checking required fields. |
| `name std.formats.protobuf.Descriptor bytes` | B | `pure` | Read a binary proto2 or proto3 FileDescriptorSet, including referenced imports. Select a message by fully qualified name without a leading dot. Return a reusable schema or invalid. No filesystem lookup is performed. |

## std.formats.rtf

[Source](../../library/packages/formats/publishing/rtf.hap)

Examples · [Encode](../../library/tests/cases/formats/typesetting.hap#L9) · [Decode](../../library/tests/cases/formats/typesetting.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.rtf.Encode lines` | B | `pure` | Encode 1 to 65536 paragraphs as flat RTF 1 bytes. Escape braces and backslashes and emit signed UTF-16 units with one fallback character each. |
| `std.formats.rtf.Decode data` | B | `pure` | Read up to 1 MiB of flat RTF 1 into paragraphs. Validate signed Unicode controls, surrogate pairs and one ASCII fallback byte per unit. Reject nested groups, destinations and unknown controls. |

## std.formats.safetensors

[Source](../../library/packages/formats/safetensors/safetensors.hap)

Examples · [Encode](../../library/tests/cases/formats/safetensors.hap#L12) · [Decode](../../library/tests/cases/formats/safetensors.hap#L1) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.safetensors.Encode model` | B | `pure` | Write model metadata and dense tensors to ⟨bytes⟩ with a UTF-8 header padded to eight bytes. Tensor intervals are half-open offsets relative to the data area and computed from the actual payloads. |
| `std.formats.safetensors.Decode data` | B | `pure` | Return a ⟨model⟩ with metadata and named tensors. Validate the entire directory before allocation. Reject duplicate names, overlaps, holes, truncated payloads and unindexed trailing bytes. |

## std.formats.sbe

[Source](../../library/packages/formats/serialization/sbe.hap)

Examples · [Encode](../../library/tests/cases/formats/wire-records.hap#L14) · [Decode](../../library/tests/cases/formats/wire-records.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.sbe.Encode p` | B | `pure` | Write the little-endian eight-byte SBE header and fixed block as ⟨bytes⟩. Block length, template, schema and version must be in 0 through 65534. No repeating groups or variable fields are inferred. |
| `std.formats.sbe.Decode data` | B | `pure` | Decode one fixed block to ⟨message⟩ with template, schema, version and raw block bytes. Return ⟨invalid⟩ for the reserved header value 65535, missing bytes or an unconsumed suffix. |

## std.formats.senml

[Source](../../library/packages/formats/senml/senml.hap)

Examples · [Resolve](../../library/tests/cases/formats/interoperability.hap#L42) · [Features](../../library/tests/cases/formats/senml.hap#L18) · [Columns](../../library/tests/cases/formats/senml.hap#L1) · [Pack](../../library/tests/cases/formats/senml.hap#L11) · [Json](../../library/tests/cases/formats/senml.hap#L24) · [ParseJson](../../library/tests/cases/formats/senml.hap#L24) · [Cbor](../../library/tests/cases/formats/senml.hap#L25) · [ParseCbor](../../library/tests/cases/formats/senml.hap#L25) · [Xml](../../library/tests/cases/formats/interoperability.hap#L40) · [ParseXml](../../library/tests/cases/formats/interoperability.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.senml.Resolve spec` | B | `pure` | Resolve base fields and relative times for 1 to 100000 boxed records. Supply now for relative times. Return resolved rows ordered by absolute timestamp, or relative when times remain unresolved. |
| `supported std.formats.senml.Features version` | B | `pure` | Check required SenML feature bits against the supported bitmap. Return enabled features, unsupported bit indices or invalid for an incompatible version encoding. |
| `std.formats.senml.Columns spec` | B | `pure` | Resolve a numeric SenML pack and return aligned names, units, times and readings. Reject nonNumeric packs that lack a numeric reading for any row. |
| `std.formats.senml.Pack data` | B | `pure` | Build a pack from equal-length measurement columns. |
| `std.formats.senml.Json pack` | B | `pure` | Write a validated JSON pack. Binary values use unpadded base64url. |
| `std.formats.senml.ParseJson bytes` | B | `pure` | Decode a UTF-8 JSON pack and validate the resolved records. |
| `std.formats.senml.Cbor pack` | B | `pure` | Write a definite-length CBOR pack using signed integer labels. |
| `std.formats.senml.ParseCbor bytes` | B | `pure` | Decode SenML CBOR, preserving byte strings and Boolean values. |
| `std.formats.senml.Xml pack` | B | `pure` | Write XML records using the SenML namespace. |
| `std.formats.senml.ParseXml bytes` | B | `pure` | Read namespace-qualified SenML XML records. Validate the pack and return records in source order. Reject unknown mandatory labels. |

## std.formats.thrift

[Source](../../library/packages/formats/serialization/thrift.hap)

Examples · [Encode](../../library/tests/cases/formats/wire-records.hap#L6) · [Decode](../../library/tests/cases/formats/wire-records.hap#L7) · [EncodeCompact](../../library/tests/cases/messaging/thrift.hap#L7) · [DecodeCompact](../../library/tests/cases/messaging/thrift.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.thrift.Encode fields` | B | `pure` | Write a STOP-terminated binary struct to bytes. Use unique signed 16-bit field IDs and declared types. Store text as UTF-8 binary. Limit each struct to 4096 fields, each collection to 65536 entries and output to 16 MiB. |
| `std.formats.thrift.Decode data` | B | `pure` | Read a complete binary struct of at most 16 MiB into boxed fields. Check signed ID uniqueness and set and map key uniqueness. Reject truncation, unknown types, trailing data and nesting past 32 levels. |
| `std.formats.thrift.EncodeCompact fields` | B | `pure` | Encode one struct using signed ID deltas, inline booleans and ZigZag integers. Declare each collection element type once. Apply the same size, depth and uniqueness checks as binary encoding. |
| `std.formats.thrift.DecodeCompact data` | B | `pure` | Read a complete compact struct into boxed fields. Empty maps have no wire type information. Reject nonminimal varints, overflow, duplicate keys and duplicate IDs. |

## std.formats.toml

[Source](../../library/packages/formats/properties/toml.hap)

Examples · [Parse](../../library/tests/cases/formats/interoperability.hap#L3) · [Format](../../library/tests/cases/formats/interoperability.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.toml.Parse word` | D | `pure` | Parse ordered TOML settings. Store a canonical dotted section and an unquoted key in each row. Group array elements by parent table. Report a one-based line number for malformed input. |
| `std.formats.toml.Format settings` | D | `pure` | Emit dotted assignments in encounter order and tables inside values as inline tables. Reparse to enforce key, range and shape invariants. |

## std.formats.xdr

[Source](../../library/packages/formats/xdr/xdr.hap)

Examples · [Encode](../../library/tests/cases/formats/xdr.hap#L4) · [Decode](../../library/tests/cases/formats/xdr.hap#L5) · [Read](../../library/tests/cases/formats/xdr.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `type std.formats.xdr.Encode value` | B | `pure` | Encode one schema-directed value with big-endian scalar fields and zero padding. |
| `type std.formats.xdr.Decode bytes` | B | `pure` | Decode one complete XDR value using the type descriptor. Return ⟨decoded⟩ on success. Reject trailing bytes and nonzero padding. Excessive depth or element count returns ⟨limit⟩. |
| `type std.formats.xdr.Read bytes` | B | `pure` | Read the first value, returning the remaining bytes for a following field. |

## std.formats.xlsx

[Source](../../library/packages/data/archives/xlsx.hap)

Examples · [Encode](../../library/tests/cases/formats/publications.hap#L48) · [ReadSheetWithin](../../library/tests/cases/formats/publications.hap#L49) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.xlsx.Encode input` | D | `pure` | Encode one matrix or 1–1024 named sheets. Select the shared string table with ⟨sheets, sharedStrings⟩. Keep formulas explicitly tagged even for text beginning with an equal sign. |
| `options std.formats.xlsx.ReadSheetWithin bytes` | D | `pure` | Pass a ZIP expansion budget or a record with budget, one-based sheet number or title, optional A1 range, cell bound and styles switch. Preserve formula text and cached data without evaluating expressions. |

## std.formats.xml

[Source](../../library/packages/formats/xml/xml.hap)

Examples · [Parse](../../library/tests/cases/development/lifecycle.hap#L84) · [ParseWithin](../../library/tests/cases/formats/xml.hap#L122) · [Document](../../library/tests/cases/formats/interoperability.hap#L61) · [Kind](../../library/tests/cases/formats/interoperability.hap#L63) · [Name](../../library/tests/cases/formats/xml.hap#L7) · [Position](../../library/tests/cases/formats/xml.hap#L41) · [Raw](../../library/tests/cases/formats/interoperability.hap#L61) · [Text](../../library/tests/cases/formats/markup.hap#L6) · [Attributes](../../library/tests/cases/formats/xml.hap#L9) · [Attribute](../../library/tests/cases/development/lifecycle.hap#L85) · [Namespaces](../../library/tests/cases/formats/interoperability.hap#L62) · [Children](../../library/tests/cases/formats/interoperability.hap#L63) · [Elements](../../library/tests/cases/development/lifecycle.hap#L86) · [Select](../../library/tests/cases/formats/xml.hap#L14) · [Descendants](../../library/tests/cases/formats/xml.hap#L25) · [Chars](../../library/tests/cases/formats/xml.hap#L69) · [CData](../../library/tests/cases/formats/xml.hap#L66) · [Comment](../../library/tests/cases/formats/xml.hap#L67) · [Instruction](../../library/tests/cases/formats/xml.hap#L68) · [Element](../../library/tests/cases/formats/xml.hap#L65) · [Write](../../library/tests/cases/formats/xml.hap#L72) · [Encode](../../library/tests/cases/formats/xml.hap#L82) · [Decode](../../library/tests/cases/formats/xml.hap#L83) · [DecodeWithin](../../library/tests/cases/formats/xml.hap#L153) · [As](../../library/tests/cases/formats/xml.hap#L98) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.xml.Parse bytes` | B | `pure` | Parse one UTF-8 XML document within 16 MiB, depth 128, 100000 nodes and 100000 attributes. Return the parsed root, a limit or a malformed location. External entities are unavailable. |
| `std.formats.xml.ParseWithin spec` | B | `pure` | Parse positional UTF-8 bytes under explicit nonnegative limits for bytes, depth, nodes and attributes. Return parsed, limit or malformed. Unknown options and invalid limit forms are programming errors. |
| `std.formats.xml.Document node` | B | `pure` | Get the owning document, including processing instructions and comments around the root. |
| `std.formats.xml.Kind node` | B | `pure` | Distinguish a document, element, text, CDATA, comment or processing instruction. |
| `std.formats.xml.Name node` | B | `pure` | Get an expanded name with its original prefix. An instruction uses its target as local name. |
| `std.formats.xml.Position node` | B | `pure` | Return start and stop as zero-based byte offsets into the original vector. Stop is exclusive. A document spans the entire input. |
| `std.formats.xml.Raw node` | B | `pure` | Extract exact input bytes. A document includes any byte order mark and XML declaration. |
| `std.formats.xml.Text node` | B | `pure` | Concatenate text and CDATA in document order or read the data of a single leaf. |
| `std.formats.xml.Attributes node` | B | `pure` | List expanded attribute names and decoded values in input order. |
| `node std.formats.xml.Attribute key` | B | `pure` | Look up an attribute by text for no namespace or by uri and local. Return found with the decoded value or absent. Default element namespaces do not apply to unprefixed attributes. |
| `std.formats.xml.Namespaces node` | B | `pure` | Return only the namespace declarations introduced by this element. |
| `std.formats.xml.Children node` | B | `pure` | Iterate immediate children in input order, including mixed content. |
| `std.formats.xml.Elements node` | B | `pure` | Return the direct child elements without text, comments or instructions. |
| `node std.formats.xml.Select key` | B | `pure` | Return immediate matching child elements in document order. A text key means no namespace. A record with uri and local matches the expanded name regardless of prefix. |
| `node std.formats.xml.Descendants key` | B | `pure` | Return matching elements below the node in document order, excluding the node itself. Use a text key for no namespace or a record with uri and local. |
| `std.formats.xml.Chars word` | B | `pure` | Construct escaped character data for a mixed-content element. |
| `std.formats.xml.CData word` | B | `pure` | Create a CDATA section, splitting any embedded terminator. |
| `std.formats.xml.Comment word` | B | `pure` | Create a comment and reject an invalid comment delimiter. |
| `std.formats.xml.Instruction spec` | B | `pure` | Create a processing instruction from a target and data. |
| `name std.formats.xml.Element content` | B | `pure` | Construct a named XML element from text or an ordered description of attributes and children. |
| `std.formats.xml.Write element` | B | `pure` | Check a constructed element with its namespace declarations and emit UTF-8 bytes. |
| `root std.formats.xml.Encode value` | D | `pure` | Serialize a typed value under a named document element. |
| `target std.formats.xml.Decode spec` | D | `pure` | Parse and bind a named document under the standard XML limits. |
| `target std.formats.xml.DecodeWithin spec` | D | `pure` | Parse and bind a named document under the caller's four limits. |
| `target std.formats.xml.As node` | D | `pure` | Bind the contents of an element to a scalar, a record or a vector form. |

## std.formats.yaml

[Source](../../library/packages/formats/yaml/yaml.hap)

Examples · [MediaType](../../library/tests/cases/formats/interchange.hap#L90) · [ParseStream](../../library/tests/cases/formats/interchange.hap#L94) · [Fragment](../../library/tests/cases/formats/interchange.hap#L95) · [Parse](../../library/tests/cases/formats/interchange.hap#L109) · [ParseWithin](../../library/tests/cases/formats/interoperability.hap#L50) · [Decode](../../library/tests/cases/formats/interchange.hap#L105) · [DecodeWithin](../../library/tests/cases/formats/interoperability.hap#L54) · [Write](../../library/tests/cases/formats/yaml.hap#L37) · [Encode](../../library/tests/cases/formats/interoperability.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.formats.yaml.MediaType value` | B | `pure` | Recognize application/yaml and structured +yaml suffixes. |
| `std.formats.yaml.ParseStream bytes` | B | `pure` | Read UTF-8 documents with independent anchor scopes. Each boxed result holds a root cursor, normalized bytes and the document's anchors. |
| `documents std.formats.yaml.Fragment fragment` | B | `pure` | Resolve an anchor or a JSON Pointer against a parsed stream. |
| `std.formats.yaml.Parse bytes` | B | `pure` | Read one UTF-8 YAML 1.2.2 data document. Navigate its parsed cursor with std.formats.json. Default limits are 16 MiB, depth 128, 100000 items and 1024 digits. |
| `std.formats.yaml.ParseWithin spec` | B | `pure` | Check byte, nesting, item and digit budgets before returning a document. |
| `target std.formats.yaml.Decode bytes` | B | `pure` | Decode UTF-8 YAML into a scalar, a record or an array. |
| `target std.formats.yaml.DecodeWithin spec` | B | `pure` | Bind one YAML document directly to a target form. Supply bytes and limits for bytes, depth, items and digits. Binding uses the same strict field and scalar checks as JSON. |
| `std.formats.yaml.Write node` | B | `pure` | Emit a parsed document or subtree as normalized block YAML. |
| `std.formats.yaml.Encode value` | B | `pure` | Serialize a supported value as UTF-8 block YAML. |

## std.geo.json

[Source](../../library/packages/formats/geo/geojson.hap)

Examples · [Parse](../../library/tests/cases/formats/geo.hap#L5) · [Valid](../../library/tests/cases/formats/geo.hap#L10) · [Write](../../library/tests/cases/formats/geo.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.geo.json.Parse bytes` | B | `pure` | Parse UTF-8 GeoJSON into a standard JSON cursor. |
| `std.geo.json.Valid node` | B | `pure` | Check a parsed JSON cursor for GeoJSON types, coordinate ranges, ring closure and bounding boxes. Accept either winding on input. |
| `std.geo.json.Write node` | B | `pure` | Return original UTF-8 bytes for a valid cursor. Require nonzero polygon area, counterclockwise exterior rings and clockwise holes before writing. |

## std.geo.sequence

[Source](../../library/packages/formats/geo/geosequence.hap)

Examples · [Parse](../../library/tests/cases/formats/geo.hap#L62) · [Read](../../library/tests/cases/formats/geo.hap#L70) · [Write](../../library/tests/cases/formats/geo.hap#L64) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.geo.sequence.Parse bytes` | B | `pure` | Require RS, one complete GeoJSON object and LF for every record. Return a vector of cursors. Use Read when recovery after errors is required. |
| `std.geo.sequence.Read bytes` | B | `pure` | Recover at each ASCII record separator. Return boxed results in encounter order, preserving JSON diagnostics and marking invalid GeoJSON independently of later records. |
| `std.geo.sequence.Write nodes` | B | `pure` | Check every cursor before writing any bytes, including polygon winding. |

## std.geo.uri

[Source](../../library/packages/formats/geo/geouri.hap)

Examples · [Parse](../../library/tests/cases/formats/geo.hap#L87) · [Format](../../library/tests/cases/formats/geo.hap#L92) · [Equivalent](../../library/tests/cases/formats/geo.hap#L106) · [Point](../../library/tests/cases/formats/geo.hap#L119) · [FromPoint](../../library/tests/cases/formats/geo.hap#L121) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.geo.uri.Parse word` | B | `pure` | Read exact latitude, longitude and optional altitude in a geo URI. The CRS precedes uncertainty and both precede extensions. Return location, unsupported CRS or invalid syntax. |
| `std.geo.uri.Format loc` | B | `pure` | Write a WGS-84 location. Only latitude and longitude are required. |
| `left std.geo.uri.Equivalent right` | B | `pure` | Compare two WGS-84 URIs as locations. Treat the two antimeridians as equal and ignore longitude at a pole. Compare unknown parameter sets by decoded octets and retain literal plus signs. |
| `std.geo.uri.Point loc` | B | `pure` | Convert a WGS-84 location to a GeoJSON Point, reversing latitude and longitude. |
| `std.geo.uri.FromPoint node` | B | `pure` | Extract a nonempty GeoJSON Point as a location with unknown uncertainty. |

## std.graph

[Source](../../library/packages/math/graphs/graph.hap)

Examples · [FromEdges](../../library/tests/cases/math/centrality.hap#L4) · [FromMatrix](../../library/tests/cases/math/graph-boundaries.hap#L4) · [FromAdjacency](../../library/tests/cases/math/graph-boundaries.hap#L137) · [Edges](../../library/tests/cases/math/graph-boundaries.hap#L131) · [Adjacency](../../library/tests/cases/math/graph-boundaries.hap#L136) · [Transpose](../../library/tests/cases/math/graph-boundaries.hap#L122) · [Neighbors](../../library/tests/cases/math/graph.hap#L6) · [Matrix](../../library/tests/cases/math/graph-boundaries.hap#L4) · [Sparse](../../library/tests/cases/math/graph-boundaries.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.FromEdges p` | B | `pure` | Construct from parallel endpoint columns. An absent weight column means unit cost. For undirected input list each unordered pair just once. |
| `std.graph.FromMatrix p` | B | `pure` | Read dense, masked, coordinate or compressed matrices. Sparse storage and validity masks distinguish free edges from absent ones. |
| `std.graph.FromAdjacency p` | B | `pure` | Reconstruct a graph with one outgoing list per vertex. |
| `std.graph.Edges g` | B | `pure` | Project the canonical edge columns. Emit each undirected edge once. |
| `std.graph.Adjacency g` | B | `pure` | One boxed adjacency list for each vertex in input order. |
| `std.graph.Transpose g` | B | `pure` | Reverse the arcs while keeping vertex order and edge weights. |
| `g std.graph.Neighbors key` | B | `pure` | Look up an outgoing adjacency list by key. |
| `g std.graph.Matrix limit` | B | `pure` | Expand within a caller-supplied cell budget. A separate presence mask and the original axes make the output suitable for FromMatrix. |
| `g std.graph.Sparse limit` | B | `pure` | Export coordinate entries, retaining explicit zeros and the given dense limit. |

## std.graph.centrality

[Source](../../library/packages/math/graphs/centrality.hap)

Examples · [Betweenness](../../library/tests/cases/math/centrality.hap#L5) · [Closeness](../../library/tests/cases/math/centrality.hap#L6) · [PageRank](../../library/tests/cases/math/centrality.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.centrality.Betweenness g` | B | `pure` | Count each vertex’s exact share of shortest paths between other vertices. Halve totals for undirected graphs. Return scores in vertex order or nonpositive with the first offending arc index. |
| `std.graph.centrality.Closeness g` | B | `pure` | Return outward closeness scores adjusted by the reachable fraction. Isolated vertices score zero. Weights must be positive or the first offending arc is reported under nonpositive. |
| `g std.graph.centrality.PageRank options` | B | `pure` | Weighted power iteration with uniform teleportation and a bounded L1 convergence test. Keep the final estimate on exhaustion. |

## std.graph.components

[Source](../../library/packages/math/graphs/graphparts.hap)

Examples · [Connected](../../library/tests/cases/math/graph-boundaries.hap#L5) · [Strong](../../library/tests/cases/math/graph-boundaries.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.components.Connected g` | B | `pure` | Group vertices by undirected connectivity, ignoring edge direction. Return count, labels in vertex order and boxed groups in first-occurrence order. Isolated vertices form singleton groups. |
| `std.graph.components.Strong g` | B | `pure` | Group mutually reachable vertices. Return count, labels in vertex order and boxed groups. For undirected graphs this agrees with Connected. |

## std.graph.dag

[Source](../../library/packages/math/graphs/graphdag.hap)

Examples · [Topological](../../library/tests/cases/math/graph-boundaries.hap#L6) · [Cycle](../../library/tests/cases/math/graph-boundaries.hap#L8) · [Resolve](../../library/tests/cases/math/graph-boundaries.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.dag.Topological g` | B | `pure` | Order a directed graph by layers of zero remaining indegree. Within a layer use vertex order. Return order, a closed cycle witness or undirected. |
| `std.graph.dag.Cycle g` | B | `pure` | Return a directed or undirected cycle, including its repeated start. |
| `g std.graph.dag.Resolve targets` | B | `pure` | Return resolved with order and layers for the targets and their transitive predecessors. Reject an unknown vertex or undirected graph. A cycle outside the selected subgraph is irrelevant. |

## std.graph.flow

[Source](../../library/packages/math/graphs/graphflow.hap)

Examples · [MinCut](../../library/tests/cases/math/flow.hap#L10) · [MaxFlow](../../library/tests/cases/math/flow.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.flow.MinCut flow` | B | `pure` | Read the source-to-sink crossing arcs of a MaxFlow result and sum their capacities. Return the two sides, endpoints, capacities and cut value. |
| `g std.graph.flow.MaxFlow pair` | B | `pure` | Return the maximum flow between distinct known source and sink vertices with nonnegative capacities. The result includes arc amounts and the two sides of the residual cut. |

## std.graph.matching

[Source](../../library/packages/math/graphs/matching.hap)

Examples · [Assignment](../../library/tests/cases/math/matching.hap#L16) · [Bipartite](../../library/tests/cases/math/graph-boundaries.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.matching.Assignment matrix` | B | `pure` | Cover the smaller side at minimum total cost. Report original row and column positions in ascending row order, including for a tall matrix. |
| `g std.graph.matching.Bipartite left` | B | `pure` | Supply the keys on one side. Each edge must cross the partition. Direction and cost are irrelevant to maximum cardinality. |

## std.graph.path

[Source](../../library/packages/math/graphs/graphpath.hap)

Examples · [Dijkstra](../../library/tests/cases/math/graph-boundaries.hap#L9) · [BellmanFord](../../library/tests/cases/math/graph-cycles.hap#L30) · [FloydWarshall](../../library/tests/cases/math/graph-boundaries.hap#L10) · [AStar](../../library/tests/cases/math/graph-boundaries.hap#L27) · [Route](../../library/tests/cases/math/graph-boundaries.hap#L54) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `g std.graph.path.Dijkstra start` | B | `pure` | Return paths from a known vertex using nonnegative weights. The first negative arc gives negativeWeight. Use reachable to distinguish a zero cost from an unreachable vertex. Stable discovery order breaks ties. |
| `g std.graph.path.BellmanFord start` | B | `pure` | Synchronous Bellman–Ford passes. Stable minimum per destination, followed by a strict update, retains existing parents on ties. |
| `g std.graph.path.FloydWarshall limit` | B | `pure` | Floyd–Warshall broadcasts one column against one row per pivot. Guard the square before building any dense state. A negative diagonal identifies a source from which Bellman–Ford can extract a witness. |
| `g std.graph.path.AStar query` | B | `pure` | Require a consistent potential that is zero at the destination. This makes it safe to stop as soon as the goal is settled. |
| `paths std.graph.path.Route query` | B | `pure` | Read one destination from single-source paths or a from and to pair from all-pairs paths. Return route with vertices and cost, unknownVertex, unreachable or invalid for a cyclic parent chain. |

## std.graph.spatial

[Source](../../library/packages/math/spatial/spatial.hap)

Examples · [KDTree](../../library/tests/cases/math/graph-boundaries.hap#L40) · [Nearest](../../library/tests/cases/math/graph-boundaries.hap#L42) · [Within](../../library/tests/cases/math/spatial.hap#L9) · [Range](../../library/tests/cases/math/graph-boundaries.hap#L116) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.spatial.KDTree points` | B | `pure` | Index a finite point matrix by alternating median splits across columns. A tree retains original points and uses exact coordinates for comparisons. Reject zero columns and nonfinite coordinates. |
| `tree std.graph.spatial.Nearest q` | B | `pure` | Return k nearest rows ordered by squared distance and original row. Each terminal group has at most k points. Merge it with the current nearest k as a batch, retaining at most 2k candidates during a grade. |
| `tree std.graph.spatial.Within q` | B | `pure` | Include every point in a closed Euclidean ball. |
| `tree std.graph.spatial.Range bounds` | B | `pure` | Query a closed axis-aligned box and return the rows in input order. |

## std.graph.traversal

[Source](../../library/packages/math/graphs/graphwalk.hap)

Examples · [BFS](../../library/tests/cases/math/graph-boundaries.hap#L67) · [DFS](../../library/tests/cases/math/graph-boundaries.hap#L66) · [Reachable](../../library/tests/cases/math/graph-boundaries.hap#L125) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `g std.graph.traversal.BFS start` | B | `pure` | Return a breadth-first walk from start, or unknownVertex. Visit neighbors in stored vertex order. Parent and depth retain the vertex axis. Depth is ¯1 for unreachable vertices. |
| `g std.graph.traversal.DFS start` | B | `pure` | Return a depth-first walk with discovery order, parent and depth, or unknownVertex. An explicit stack follows neighbors in vertex order. Unreachable vertices have depth ¯1. |
| `g std.graph.traversal.Reachable pair` | B | `pure` | Return reachable for a path from pair.from to pair.to. A known vertex reaches itself even without edges. An unknown endpoint gives unknownVertex. |

## std.graph.tree

[Source](../../library/packages/math/graphs/spanning.hap)

Examples · [Kruskal](../../library/tests/cases/math/graph-boundaries.hap#L22) · [Prim](../../library/tests/cases/math/graph-boundaries.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graph.tree.Kruskal g` | B | `pure` | Process undirected edges in stable weight order and join distinct components. Return tree for one component, otherwise forest with the total cost, selected edges and component count. Reject directed input. |
| `std.graph.tree.Prim g` | B | `pure` | Prim starts at the first unvisited vertex when the frontier is empty. Stale candidates are discarded when both endpoints have been visited. |

## std.graphics.camera

[Source](../../library/packages/graphics/geometry/camera.hap)

Examples · [LookAt](../../library/tests/cases/graphics/drawing.hap#L46) · [Perspective](../../library/tests/cases/graphics/drawing.hap#L49) · [Project](../../library/tests/cases/graphics/drawing.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.camera.LookAt spec` | B | `pure` | Build a right-handed f64 view matrix from three-element eye, target and up vectors. Return invalid for a degenerate direction, parallel up vector or nonfinite translation. |
| `std.graphics.camera.Perspective spec` | B | `pure` | Return a right-handed f64 projection with depth from −1 to 1. Supply positive near, far, focal and aspect scalars with near below far. Invalid or unrepresentable scales return invalid. |
| `matrix std.graphics.camera.Project point` | B | `pure` | Project a length-three f64 point or an n by 3 point matrix. Preserve the input shape. Reject a nonfinite result or any point on or behind the eye. Off-screen coordinates remain unclipped. |

## std.graphics.canvas

[Source](../../library/packages/graphics/drawing/canvas.hap)

Examples · [Create](../../library/tests/cases/graphics/canvas.hap#L8) · [Rectangle](../../library/tests/cases/graphics/canvas.hap#L19) · [Line](../../library/tests/cases/graphics/drawing.hap#L14) · [Path](../../library/tests/cases/graphics/canvas.hap#L29) · [Circle](../../library/tests/cases/graphics/canvas.hap#L72) · [Gradient](../../library/tests/cases/graphics/canvas.hap#L59) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.canvas.Create spec` | B | `pure` | Return a uniform straight-alpha RGBA8 image from positive integer width, height and four color bytes. The allocation limit is 16777216 pixels. |
| `image std.graphics.canvas.Rectangle rect` | B | `pure` | Clip a rectangle to the image and paint with color or a matching brush. Use exact x, y, width and height. Right and bottom edges are exclusive. Negative dimensions return invalid. |
| `image std.graphics.canvas.Line spec` | B | `pure` | Draw the segment between from and to with round ends. Supply a positive width and a color or brush. The same transform and clip options apply as for Path. |
| `image std.graphics.canvas.Path spec` | B | `pure` | Paint a flat xy vector or boxed move, line, quad, cubic and close commands with an optional affine transform. Choose fill or stroke. Return limit above 8192 points or 33554432 edge-sample pairs. |
| `image std.graphics.canvas.Circle spec` | B | `pure` | Fill integer pixel centers within radius of x and y, including the boundary. Supply an exact nonnegative radius and a color or device-space brush. |
| `image std.graphics.canvas.Gradient spec` | B | `pure` | Interpolate straight RGBA channels from first to last along the from–to axis. Extend both endpoint colors, then apply optional clip, opacity and composite. Coincident endpoints return invalid. |

## std.graphics.font

[Source](../../library/packages/graphics/fonts/font.hap)

Examples · [Lookup](../../library/tests/fixtures/media/installed.hap#L3) · [Load](../../library/tests/cases/graphics/drawing.hap#L39) · [Shape](../../library/tests/fixtures/media/fontsubset.hap#L29) · [Inspect](../../library/tests/cases/graphics/fonts.hap#L29) · [Metrics](../../library/tests/cases/graphics/fonts.hap#L33) · [Glyphs](../../library/tests/cases/graphics/fonts.hap#L31) · [Advances](../../library/tests/cases/graphics/fonts.hap#L35) · [Coverage](../../library/tests/cases/graphics/fonts.hap#L34) · [Embedding](../../library/tests/cases/graphics/fonts.hap#L44) · [Subset](../../library/tests/cases/graphics/fonts.hap#L45) · [Fallback](../../library/tests/cases/graphics/fonts.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ system std.graphics.font.Lookup spec` | C | `system` | Request a private copy of installed font bytes through system. Supply family, optional weight 1–999 (default 400) and italic (default false). Require an exact style match. A path is never opened as a family. |
| `std.graphics.font.Load bytes` | B | `pure` | Load one in-memory TrueType or OpenType face through the native text provider. A face larger than 32 MiB returns limit. No font is installed. |
| `face std.graphics.font.Shape spec` | B | `pure` | Shape one nonempty script run using a loaded font. Supply text of up to 16384 UTF-8 bytes, integral size 1–4096 pixels and rtl direction. Glyph positions use 1/64 pixel units and clusters index UTF-16. |
| `std.graphics.font.Inspect data` | B | `pure` | Read directory, metrics, names, Unicode maps and embedding flags from private sfnt bytes. Use the resulting face for glyph lookup, fallback and subsetting without installing a font. |
| `std.graphics.font.Metrics face` | B | `pure` | Read unscaled horizontal line metrics, glyph count, units per em and global bounds from an inspected face. |
| `face std.graphics.font.Glyphs input` | B | `pure` | Map text or exact scalar values through the inspected Unicode cmap. Preserve order and use glyph zero for missing characters, surrogates and out-of-range glyph IDs. |
| `face std.graphics.font.Advances ids` | B | `pure` | Gather horizontal advances in font units by zero-based glyph IDs. Return invalid with the first out-of-range position or advances in request order. |
| `std.graphics.font.Coverage face` | B | `pure` | Return sorted Unicode scalars mapping to nonzero glyphs in the inspected face, excluding UTF-16 surrogates and out-of-range glyph IDs. |
| `std.graphics.font.Embedding face` | B | `pure` | Return the inspected OS/2 fsType word and its embedding and subsetting permissions. Check these flags before packaging font data. |
| `face std.graphics.font.Subset input` | B | `pure` | Select characters or glyph IDs from an inspected face and include composite dependencies. Respect embedding and subsetting permissions. Reject malformed or cyclic outlines. |
| `faces std.graphics.font.Fallback input` | B | `pure` | Select the first available face per Unicode scalar. A missing character has face index ¯1, glyph and width zero and a position in missing. |

## std.graphics.layout

[Source](../../library/packages/graphics/layout/graphiclayout.hap)

Examples · [Paginate](../../library/tests/cases/graphics/layout.hap#L29) · [Columns](../../library/tests/cases/graphics/layout.hap#L3) · [Table](../../library/tests/cases/graphics/layout.hap#L10) · [Flow](../../library/tests/cases/graphics/layout.hap#L18) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.layout.Paginate spec` | B | `pure` | Choose minimum-cost page breaks for ordered blocks and a positive height. Honor required breaks, keep flags, repeated headers, widow and orphan counts and penalties. Return exclusive page ends or report tooTall or infeasible. |
| `std.graphics.layout.Columns spec` | B | `pure` | Apportion width above the required minimum vector by preferred growth, using cumulative integer rounding. Return widths summing to the requested width, or tooNarrow with the required total. |
| `std.graphics.layout.Table spec` | B | `pure` | Compute row heights from a matrix of cell heights and supplied column widths. Return padded cell origins, inner widths and outer dimensions. Reject negative padding or an undersized column. |
| `std.graphics.layout.Flow spec` | B | `pure` | Stack nonnegative integer heights with optional leading gaps and a top offset. Return positions and the final edge in flow, or overflow with the first zero-based block past limit. |

## std.graphics.mesh

[Source](../../library/packages/graphics/geometry/mesh.hap)

Examples · [Create](../../library/tests/cases/graphics/drawing.hap#L42) · [Triangles](../../library/tests/cases/graphics/drawing.hap#L43) · [Simplify](../../library/tests/cases/graphics/simplify.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.mesh.Create spec` | B | `pure` | Check flat xyz positions in exact integers or f64 and zero-based triangle indices. Coordinates are bounded by one billion in magnitude. Return mesh or invalid, or limit beyond three million entries in either vector. |
| `std.graphics.mesh.Triangles spec` | B | `pure` | Validate an indexed mesh and gather one row of nine xyz coordinates per triangle into triangles. Preserve winding and position type. |
| `std.graphics.mesh.Simplify spec` | B | `pure` | Cluster on an origin-aligned grid of positive cell size. Keep the first vertex per cell, remove collapsed faces and reindex in encounter order. Return collapsed if none survive or limit above 100000 vertices or faces. |

## std.graphics.render

[Source](../../library/packages/graphics/drawing/render.hap)

Examples · [Target](../../library/tests/cases/graphics/drawing.hap#L33) · [Draw](../../library/tests/cases/graphics/drawing.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.render.Target spec` | B | `pure` | Allocate an RGBA8 canvas with one exact depth per pixel. Supply width, height and a four-byte background color. Initial depth is beyond every accepted integer mesh coordinate. |
| `target std.graphics.render.Draw spec` | B | `pure` | Rasterize indexed integer triangles on the target using a flat shader and color. Interpolate depth at integer pixel centers. Equal depths keep the previous fragment. Return limit when pixel count times index count exceeds 50331648. |

## std.graphics.shader

[Source](../../library/packages/graphics/drawing/shader.hap)

Examples · [Compile](../../library/tests/cases/graphics/drawing.hap#L30) · [Apply](../../library/tests/cases/graphics/drawing.hap#L32) · [Invert](../../library/tests/cases/graphics/shader.hap#L15) · [SwapRB](../../library/tests/cases/graphics/shader.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.shader.Compile source` | B | `pure` | Compile up to 64 words and check underflow before any pixels are shaded. Each invocation starts with its source pixel and ends with one RGBA8 result. Bitwise and, or and xor include the alpha channel in their masks. |
| `shader std.graphics.shader.Apply input` | B | `pure` | Shade a single RGBA8 value or a complete image. Supply a checked word program with optional uniforms, or a kernel verb over height by width by four bytes. A kernel must keep that shape and captures its own parameters. Texture reads always address the unmodified source, even across tiles. Fold pixel masks before placement. Scaling and rounding stay exact. |
| `std.graphics.shader.Invert rgba` | B | `pure` | Invert RGB while preserving the original alpha byte in each RGBA8 pixel. A positional frame of pixels keeps its shape, even when empty. |
| `std.graphics.shader.SwapRB rgba` | B | `pure` | Exchange red and blue in one pixel or a positional frame of RGBA8 pixels. Preserve green, alpha and the original frame shape. |

## std.graphics.texture

[Source](../../library/packages/graphics/drawing/texture.hap)

Examples · [Create](../../library/tests/cases/graphics/drawing.hap#L27) · [Sample](../../library/tests/cases/graphics/drawing.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.graphics.texture.Create spec` | B | `pure` | Check a straight-alpha RGBA8 image of up to 16777216 pixels and a nearest or linear filter. Return texture, invalid or limit. |
| `texture std.graphics.texture.Sample uv` | B | `pure` | Sample a clamped UV pair or an n by 2 matrix on the 0–65535 scale. Return an RGBA8 color or an n by 4 matrix. Linear filtering interpolates all four channels independently, with straight alpha. |

## std.graphics.vector

[Source](../../library/packages/graphics/drawing/vector.hap)

Examples · [Bezier](../../library/tests/cases/graphics/drawing.hap#L17) · [Fill](../../library/tests/cases/graphics/drawing.hap#L19) · [Stroke](../../library/tests/cases/graphics/drawing.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `steps std.graphics.vector.Bezier points` | B | `pure` | Supply 1–4096 steps and eight exact coordinates for four control points. Return flat integer xy points including both endpoints. Round half steps toward positive infinity. |
| `image std.graphics.vector.Fill spec` | B | `pure` | Fill a polygon on the image using evenOdd or nonzero winding. Supply exact points or path commands and a color or brush. Separate subpaths preserve their own winding. |
| `image std.graphics.vector.Stroke spec` | B | `pure` | Stroke exact points or path commands on the image using the supplied width and round end caps. Return a new image or propagate invalid or limit. |

## std.hardware.bacnet

[Source](../../library/packages/system/hardware/bacnet/bacnet.hap)

Examples · [Encode](../../library/tests/cases/system/bacnet.hap#L6) · [Decode](../../library/tests/cases/system/bacnet.hap#L7) · [Match](../../library/tests/cases/system/bacnet.hap#L15) · [Call](../../library/tests/fixtures/network/industrial.hap#L123) · [WithSubscription](../../library/tests/fixtures/network/industrial.hap#L159) · [Receive](../../library/tests/fixtures/network/industrial.hap#L141) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.bacnet.Encode spec` | B | `pure` | Encode an unsegmented BACnet/IP discovery, property or COV service. Return bytes or a validation error. Allow broadcast only for Who-Is and I-Am. Limit the APDU to 1476 bytes. |
| `std.hardware.bacnet.Decode data` | B | `pure` | Validate one complete BACnet/IP datagram and return packet with broadcast, global, priority and message. Preserve invoke IDs. Report unsupported link or network features separately from malformed packets. |
| `request std.hardware.bacnet.Match response` | B | `pure` | Correlate a decoded message to its original request by discovery interval, service, invoke ID and property as applicable. Distinguish reply, failure and mismatch. Validate the first failed multiple-write key. |
| `⎕ port std.hardware.bacnet.Call spec` | D | `network` | Use the granted fixed UDP peer for one directed Who-Is or confirmed service. Broadcast discovery requires a separate listener. Return a correlated reply or the transport, codec or service failure. |
| `⎕ port std.hardware.bacnet.WithSubscription spec` | D | `network` | Bind once for subscription, acknowledgements and cancellation. The run callback borrows the subscription. Retain up to 16 early notifications. Cleanup can return closeFailed with the original reply and reason. |
| `⎕ subscription std.hardware.bacnet.Receive options` | B | `scope` | Receive and validate one change of value under a subscription. Supply timeoutMs or use the plan default. Acknowledge a confirmed notification only after checking its source and requested properties. |

## std.hardware.bluetooth

[Source](../../library/packages/system/hardware/buses/bthci.hap)

Examples · [Command](../../library/tests/cases/system/fundamentals.hap#L69) · [Event](../../library/tests/cases/system/fundamentals.hap#L70) · [Advertising](../../library/tests/cases/system/fundamentals.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.bluetooth.Command spec` | B | `pure` | Build an H4 command packet from a six-bit group, ten-bit command and up to 255 parameter bytes. Return bytes, range or invalid. Sending the packet requires a separate controller. |
| `std.hardware.bluetooth.Event data` | B | `pure` | Read one H4 event packet of type 4. Return its code, parameters and rest. A partial packet reports the missing byte count and another type returns invalid. |
| `std.hardware.bluetooth.Advertising data` | B | `pure` | Consume one length-prefixed LE advertising field, preserving kind, value and rest. Return end for empty input or a zero terminator, and invalid for a truncated field. |

## std.hardware.can

[Source](../../library/packages/system/hardware/industrial/canframe.hap)

Examples · [Encode](../../library/tests/cases/system/fundamentals.hap#L56) · [Parse](../../library/tests/cases/system/fundamentals.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.can.Encode spec` | B | `pure` | Emit a 16-byte little-endian classic CAN data frame. Supply an 11-bit id or a 29-bit id with extended set, and up to eight data bytes. Return invalid for out-of-range fields. |
| `std.hardware.can.Parse wire` | B | `pure` | Decode exactly one 16-byte little-endian classic CAN data frame. Return id, extended and data without padding. Reject error frames, remote requests, reserved identifier bits and payloads over eight bytes. |

## std.hardware.gpio

[Source](../../library/packages/system/hardware/buses/digitalpins.hap)

Examples · [Read](../../library/tests/fixtures/system/controllers.hap#L87) · [Write](../../library/tests/fixtures/system/controllers.hap#L88) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ bank std.hardware.gpio.Read pin` | B | `scope` | Sample bank.read at a zero-based line below bank.count. Convert its physical high flag using activeLow and return active. An unknown line returns range and a non-Boolean level returns invalid. |
| `⎕ bank std.hardware.gpio.Write pin` | B | `scope` | Drive bank.write with the physical high flag for active and activeLow. Reject an unknown line or non-Boolean polarity and state before calling the bank. |

## std.hardware.hid

[Source](../../library/packages/system/hardware/buses/hidreport.hap)

Examples · [Report](../../library/tests/cases/system/fundamentals.hap#L60) · [Parse](../../library/tests/cases/system/fundamentals.hap#L61) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.hid.Report spec` | B | `pure` | Build a zero-padded HID report with a leading id byte. Use id 0 for an unnumbered report. The size of 1 through 65,535 bytes includes the ID. Return range or invalid if the fields do not fit. |
| `std.hardware.hid.Parse data` | B | `pure` | Split a complete HID report of 1 through 65,535 bytes into id and data. Retain all padding for the caller's descriptor. Return range for an empty or oversized report. |

## std.hardware.i2c

[Source](../../library/packages/system/hardware/buses/twowire.hap)

Examples · [Transfer](../../library/tests/fixtures/system/controllers.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ controller std.hardware.i2c.Transfer spec` | B | `scope` | Submit one transaction to controller.transfer with a seven-bit address from 8 through 119, write bytes and read count. Both phases allow up to 65,535 bytes. Combining them sets restart. Return incomplete with the actual reply size on a length mismatch. |

## std.hardware.modbus

[Source](../../library/packages/system/hardware/industrial/modbus.hap)

Examples · [Tcp](../../library/tests/cases/system/fundamentals.hap#L44) · [ParseTcp](../../library/tests/cases/system/fundamentals.hap#L46) · [Rtu](../../library/tests/cases/system/fundamentals.hap#L41) · [ParseRtu](../../library/tests/cases/system/fundamentals.hap#L42) · [ReadHolding](../../library/tests/cases/system/fundamentals.hap#L38) · [ReadCoils](../../library/tests/cases/system/modbus.hap#L5) · [ReadDiscrete](../../library/tests/cases/system/modbus.hap#L16) · [ReadInputs](../../library/tests/cases/system/modbus.hap#L22) · [WriteCoil](../../library/tests/cases/system/modbus.hap#L18) · [WriteRegister](../../library/tests/cases/system/modbus.hap#L21) · [WriteCoils](../../library/tests/cases/system/modbus.hap#L11) · [WriteRegisters](../../library/tests/cases/system/modbus.hap#L25) · [MaskWrite](../../library/tests/cases/system/modbus.hap#L27) · [ReadWrite](../../library/tests/cases/system/modbus.hap#L31) · [Reply](../../library/tests/cases/system/fundamentals.hap#L51) · [Call](../../library/tests/fixtures/network/industrial.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.modbus.Tcp spec` | B | `pure` | Frame a 1 through 253 byte PDU with an unsigned 16-bit transaction ID, protocol zero and an eight-bit unit. Return bytes or invalid. The length includes the unit byte. |
| `std.hardware.modbus.ParseTcp data` | B | `pure` | Consume one Modbus TCP frame, preserving any pipelined bytes in rest. Return need with the additional byte count or invalid for a nonzero protocol or length outside 2 through 254. |
| `std.hardware.modbus.Rtu spec` | B | `pure` | Return a unit byte, a 1 through 253 byte PDU and a little-endian CRC-16/MODBUS. Unit 0 denotes broadcast. Units above 247 return invalid. The serial transport supplies the silent interval. |
| `std.hardware.modbus.ParseRtu data` | B | `pure` | Check one complete 4 through 256 byte RTU frame. Return unit and pdu, checksum for a CRC failure, or invalid for a reserved address or incorrect length. |
| `std.hardware.modbus.ReadHolding spec` | B | `pure` | Build function 03 for count 1 through 125 holding registers. The zero-based start and final address must both fit in 16 bits. Return pdu or invalid. |
| `std.hardware.modbus.ReadCoils spec` | B | `pure` | Build function 01 for count 1 through 2000 coils at a zero-based start. Return pdu or invalid if the interval exceeds the 16-bit address space. |
| `std.hardware.modbus.ReadDiscrete spec` | B | `pure` | Build function 02 for count 1 through 2000 read-only inputs at a zero-based start. Return pdu or invalid for a count or address outside the range. |
| `std.hardware.modbus.ReadInputs spec` | B | `pure` | Build function 04 for count 1 through 125 input registers. Reject intervals outside the zero-based 16-bit address space. Return pdu or invalid. |
| `std.hardware.modbus.WriteCoil spec` | B | `pure` | Encode function 05 for a 16-bit address and a high flag. Emit FF00 for true and 0000 for false. Return pdu or invalid. |
| `std.hardware.modbus.WriteRegister spec` | B | `pure` | Encode function 06 for one unsigned 16-bit value at a 16-bit address. Return pdu or invalid without truncating either field. |
| `std.hardware.modbus.WriteCoils spec` | B | `pure` | Build function 15 at start for 1 through 1968 flags in values. Pack low bits first and clear the final spare bits. Return pdu or invalid for an invalid interval or vector. |
| `std.hardware.modbus.WriteRegisters spec` | B | `pure` | Build function 16 for 1 through 123 consecutive registers at start. Supply an exact integer vector of unsigned 16-bit values. Return pdu or invalid. |
| `std.hardware.modbus.MaskWrite spec` | B | `pure` | Build function 22 for address, andMask and orMask, all unsigned 16-bit fields. Return pdu or invalid. The device applies the masks. |
| `std.hardware.modbus.ReadWrite spec` | B | `pure` | Build function 23. Supply write with start and 1 through 121 values, and read with start and count 1 through 125. The write precedes the read. Return pdu or invalid. |
| `request std.hardware.modbus.Reply pdu` | B | `pure` | Validate the original request PDU and a complete response PDU. Return bits, registers, acknowledged or an exception code. Distinguish an incorrect write echo from invalid lengths, functions and unused bits. |
| `⎕ transport std.hardware.modbus.Call spec` | B | `scope` | Use transport.exchange for one complete request and reply. Supply pdu and unit plus transport rtu or tcp. TCP requires a transaction ID. RTU requires a nonzero unit. Reject extra frames and mismatched units or transactions. |

## std.hardware.opcua

[Source](../../library/packages/system/hardware/opcua/opcua.hap)

Examples · [NodeId](../../library/tests/cases/system/opcua.hap#L6) · [ParseNodeId](../../library/tests/cases/system/opcua.hap#L13) · [Variant](../../library/tests/cases/system/opcua.hap#L19) · [ParseVariant](../../library/tests/cases/system/opcua.hap#L20) · [Encode](../../library/tests/cases/system/opcua.hap#L37) · [Decode](../../library/tests/cases/system/opcua.hap#L38) · [Request](../../library/tests/cases/system/opcua.hap#L62) · [Reply](../../library/tests/cases/system/opcua.hap#L66) · [Discover](../../library/tests/fixtures/network/industrial.hap#L110) · [WithSession](../../library/tests/fixtures/network/industrial.hap#L113) · [Call](../../library/tests/fixtures/network/industrial.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.hardware.opcua.NodeId node` | B | `pure` | Return bytes for namespace plus numeric, string, guid or bytes kind and value. Select the shortest numeric encoding. Limit identifiers to 4096 bytes and require 16 wire-order GUID bytes. |
| `std.hardware.opcua.ParseNodeId data` | B | `pure` | Read one namespace-qualified NodeId and return part with value and rest. Reject unsupported encodings, truncated fields, null identifiers and malformed UTF-8. |
| `std.hardware.opcua.Variant spec` | B | `pure` | Encode a scalar or an array of up to 16,384 elements. Set type and value, plus array and dimensions for a matrix. Numeric arrays take flat flag, ℤ, f32 or f64 vectors. Use unit for a null array. Return bytes or an error. |
| `std.hardware.opcua.ParseVariant data` | B | `pure` | Read one UA Variant of at most 1 MiB. Preserve type, dimensions, nulls and rest. Return flat numeric vectors and boxed variable-width elements. Reserved IDs 26 through 31 carry opaque ByteStrings. |
| `std.hardware.opcua.Encode spec` | B | `pure` | Build a single UA-TCP chunk with a final, continuation or abort marker. Validate the message kind, header and payload bounds. Return bytes or a framing error. |
| `std.hardware.opcua.Decode data` | B | `pure` | Read one UA-TCP chunk, preserving subsequent bytes. Report need for incomplete input. Reject inconsistent sizes or chunk markers before interpreting the body. |
| `std.hardware.opcua.Request spec` | B | `pure` | Encode a bounded UA Binary service request with its token, request ID and timestamp. Service-specific limits apply to items, filters, acknowledgements, subscription and monitoring parameters. |
| `spec std.hardware.opcua.Reply data` | B | `pure` | Match the service encoding, request handle and result counts. Preserve each status, revised parameter, notification and sequence number. Report service failures separately from framing or correlation errors. |
| `⎕ port std.hardware.opcua.Discover spec` | D | `network` | Exchange HEL, OPN, GetEndpoints and CLO on the granted TCP peer. The built-in channel requires the explicit none security setting and provides no transport encryption. |
| `⎕ port std.hardware.opcua.WithSession spec` | D | `network` | Open, activate and release an anonymous session on one granted TCP stream. Supply security none and run. The callback borrows the session. Use an independently protected connection for confidential data. |
| `⎕ session std.hardware.opcua.Call spec` | B | `scope` | Invoke a service on a borrowed session, one call at a time. Publish may block for a change or keep-alive. The caller chooses when to acknowledge a processed notification. |

## std.hardware.serial

[Source](../../library/packages/system/hardware/ports/uart.hap)

Examples · [WithPort](../../library/tests/fixtures/system/uart.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ grant std.hardware.serial.WithPort spec` | C | `serial` | Open the granted serial device exclusively for run. Use baud 1 through 4,000,000, timeoutMs 1 through 60,000, 7 or 8 bits, 1 or 2 stop bits and parity none, odd or even. Scoped read and write transfer up to 65,536 bytes and may return a prefix. Restore settings on close. |

## std.hardware.spi

[Source](../../library/packages/system/hardware/buses/spiduplex.hap)

Examples · [Exchange](../../library/tests/fixtures/system/controllers.hap#L77) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ controller std.hardware.spi.Exchange spec` | B | `scope` | Send command bytes and read dummy clocks under one chip select. Use mode 0 through 3 and hz from 1 through 1,000,000,000. The transaction spans 1 through 1,048,576 bytes. Require a full-duplex reply and return only bytes clocked by the FF padding. |

## std.hardware.usb

[Source](../../library/packages/system/hardware/buses/usbcontrol.hap)

Examples · [List](../../library/tests/fixtures/system/observations.hap#L26) · [Descriptor](../../library/tests/cases/system/fundamentals.hap#L67) · [Setup](../../library/tests/cases/system/fundamentals.hap#L66) · [Control](../../library/tests/fixtures/system/controllers.hap#L95) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.hardware.usb.List ⟨⟩` | C | `system` | Return the host identifiers of present USB devices under the system grant. A composite device can expose several IDs. Listing a device grants no transfer authority. |
| `std.hardware.usb.Descriptor data` | B | `pure` | Read one length-prefixed descriptor from a byte vector. Return kind, body and rest, the additional bytes needed, or invalid when the declared size omits its two-byte header. |
| `std.hardware.usb.Setup spec` | B | `pure` | Return the eight setup bytes or range. Supply unsigned octets kind and request and unsigned 16-bit value, index and length. Multi-byte fields use USB little-endian order. |
| `⎕ device std.hardware.usb.Control spec` | B | `scope` | Invoke device.control with setup bytes and data. For an IN request supply an empty byte vector and accept up to length reply bytes. OUT requires exactly length bytes and an empty reply. Reject invalid payloads. |

## std.http

[Source](../../library/packages/web/http/core/http.hap)

Examples · [TestUser](../../library/tests/cases/web/http.hap#L2) · [Can](../../library/tests/cases/web/http.hap#L3) · [Json](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/response.hap#L41) · [ParseFields](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/request.hap#L34) · [Get](../../library/tests/cases/development/integration.hap#L15) · [Put](../../library/tests/cases/web/http.hap#L17) · [Post](../../library/tests/cases/development/integration.hap#L15) · [Delete](../../library/tests/cases/web/http.hap#L18) · [Send](../../tools/starters/templates/backend/tests.hap#L48) · [Serve](../../library/tests/cases/web/http.hap#L52) · [WithExchange](../../library/tests/cases/web/api-pages.hap#L87) · [Method](../../library/tests/cases/web/http-wire.hap#L35) · [Values](../../library/tests/cases/web/http-state.hap#L27) · [Date](../../library/tests/cases/web/http-wire.hap#L36) · [Preconditions](../../library/tests/cases/web/http-contracts.hap#L19) · [Range](../../library/tests/cases/web/http-wire.hap#L41) · [Negotiate](../../library/tests/cases/web/http-contracts.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.TestUser grants` | C | `pure` | Seal a vector of grants for compact HTTP handler tests. The gateway uses a separate identity protocol. |
| `user std.http.Can grant` | C | `pure` | Test exact membership of the supplied grant in a test principal. |
| `status std.http.Json value` | C | `pure` | Encode the value as UTF-8 JSON and pair the body with the supplied status. Sending the response is a separate request. |
| `std.http.ParseFields bytes` | D | `pure` | Read an ASCII field section into ordered name and value pairs. At most 128 fields and 65,536 octets. Omit the final CRLF. |
| `path std.http.Get run` | C | `pure` | Bind a literal GET path to a handler that receives one message. Serve the resulting route through a listener. |
| `path std.http.Put run` | C | `pure` | Associate a literal PUT path with a low-level request handler. |
| `path std.http.Post run` | C | `pure` | Associate a literal POST path with a low-level request handler. |
| `path std.http.Delete run` | C | `pure` | Associate a literal DELETE path with a low-level request handler. |
| `⎕ client std.http.Send message` | C | `client` | Send a compact request with method, path and a byte-vector body. A nonempty body uses application/json. Use WithExchange for custom headers or streaming. Success contains received.status and received.body. |
| `⎕ listener std.http.Serve routes` | C | `server` | Serve the supplied low-level HTTP routes through the granted server. |
| `⎕ client std.http.WithExchange spec` | D | `exchange` | A response head, pull source and delayed trailer reader are borrowed for one callback. The transport closes on every exit. Only a fixed non-project HTTPS origin can opt into encoded separators after a list key's equals sign. Inbound routing never uses this option. A fixed remote exchange may opt into allowGzip. Payloads stay encoded. Consumers must bound expansion separately from the grant's wire limit. |
| `std.http.Method name` | D | `pure` | Classify a case-sensitive method by safety, idempotence and potential cacheability. Unrecognized methods have all three flags clear. |
| `fields std.http.Values name` | D | `pure` | Select every field value in wire order, matching the name by ASCII case. Keep repeated values separate. A missing name returns an empty text vector. |
| `std.http.Date word` | D | `pure` | Parse an HTTP date in IMF-fixdate, RFC 850 or asctime form. Return seconds since the Unix epoch or invalid. |
| `entity std.http.Preconditions request` | D | `pure` | Evaluate ⟨method, fields⟩ against an entity with exists, etag and modified in Unix seconds. Return 0 to proceed, 304 for an unchanged GET or HEAD, or 412 for a failed precondition. A tag condition takes precedence over its corresponding date. |
| `size std.http.Range value` | D | `pure` | Resolve a byte range set against a known representation length. Return exclusive stops. Skip unsatisfied intervals and reject a malformed set. |
| `offers std.http.Negotiate accept` | D | `pure` | Select an offered media type using an Accept list. Exact ranges override type wildcards and */*. A zero weight excludes the matching offer. Break weight ties in offer order. Return selected or unacceptable. |

## std.http.altsvc

[Source](../../library/packages/web/http/metadata/altsvc.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L131) · [Write](../../library/tests/cases/web/http-extensions.hap#L78) · [Select](../../library/tests/cases/web/http-extensions.hap#L80) · [Frame](../../library/tests/cases/web/http-contracts.hap#L132) · [Read](../../library/tests/cases/web/http-extensions.hap#L144) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.altsvc.Parse word` | D | `pure` | Parse clear or an ordered list of alternatives. Each protocol is a canonical percent-encoded ALPN token. Empty hosts inherit the origin. Lifetimes default to 86,400 seconds. Ignore unknown parameters. |
| `std.http.altsvc.Write alternatives` | D | `pure` | Emit clear or one or more endpoints. Require a port from 1 to 65,535 and a nonnegative maxAge of at most 19 decimal digits. The formatter validates each authority before quoting it. |
| `alternatives std.http.altsvc.Select spec` | D | `pure` | Select the first supported and fresh endpoint for an authenticated origin. Supply canonical protocol tokens and total age in seconds, including the response Age. A network change drops nonpersistent entries. Return none on expiry or failed origin authorization. |
| `std.http.altsvc.Frame spec` | D | `pure` | Form the ALTSVC extension frame. Only stream zero carries an origin. Reject stream IDs outside the unsigned 31-bit range. |
| `std.http.altsvc.Read frame` | D | `pure` | Process the hop-by-hop advertisement. Ignore a mismatched origin scope. |

## std.http.auth

[Source](../../library/packages/web/http/auth/httpauth.hap)

Examples · [Basic](../../library/tests/cases/web/http-state.hap#L46) · [ParseBasic](../../library/tests/cases/web/http-contracts.hap#L128) · [Challenge](../../library/tests/cases/web/http-state.hap#L49) · [Digest](../../library/tests/cases/web/http-state.hap#L51) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.auth.Basic login` | D | `pure` | Encode username and password as one UTF-8 Basic authorization value. A colon in the username or a control character in either credential returns invalid. Use a protected connection. |
| `std.http.auth.ParseBasic word` | D | `pure` | Split a Basic field at the first colon after canonical Base64 and UTF-8 decoding. Return credentials or invalid. Passwords may contain additional colons. |
| `std.http.auth.Challenge word` | D | `pure` | Read one Basic or Digest challenge into a scheme and ordered parameters. Require realm, a nonempty nonce for Digest and unique case-insensitive parameter names. Return challenge or invalid. |
| `challenge std.http.auth.Digest spec` | D | `pure` | Compute HTTP Digest for SHA-256 or SHA-256-sess and qop auth or auth-int. Supply method, uri, username, password, qop, eight lower-case hex digits in nc and a fresh cnonce. Pass exact body bytes for auth-int. Return authorization and response, invalid or unsupported. The caller manages nonce reuse. |

## std.http.bhttp

[Source](../../library/packages/web/http/binary/bhttp.hap)

Examples · [Request](../../library/tests/cases/web/http-contracts.hap#L76) · [Response](../../library/tests/cases/web/http-contracts.hap#L102) · [Parse](../../library/tests/cases/web/http-contracts.hap#L104) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.bhttp.Request spec` | D | `pure` | Encode method, scheme, authority, path (including query), ordered fields and a u8 body. Optional trailers and zero padding share the 16 MiB budget. Set indeterminate to true for terminated sections and 16 KiB chunks. Return bytes, invalid, limit or unsupported for CONNECT. |
| `std.http.bhttp.Response spec` | D | `pure` | Encode status 200 to 599, ordered fields and body with the framing, trailer and padding options of Request. Optional interim holds up to 32 boxed status and fields records (100 to 199 except 101). Return bytes, invalid or limit. Each section permits 1024 fields. |
| `std.http.bhttp.Parse data` | D | `pure` | Decode one complete RFC 9292 u8 vector. Accept both known-length and indeterminate framing, optional omitted trailing empty sections and zero padding. Return message with joined body bytes, trailers, padding count and indeterminate flag. Reject malformed or incomplete parts, return unsupported for CONNECT and limit above 16 MiB. |

## std.http.cache

[Source](../../library/packages/web/http/state/cache.hap)

Examples · [Directives](../../library/tests/cases/web/http-state.hap#L21) · [Store](../../library/tests/cases/web/http-contracts.hap#L163) · [Lookup](../../library/tests/cases/web/http-state.hap#L26) · [Revalidate](../../library/tests/cases/web/http-state.hap#L31) · [Invalidate](../../library/tests/cases/web/http-state.hap#L33) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.cache.Directives value` | D | `pure` | Parse a Cache-Control value into ordered fields with ASCII-lowercase names and unquoted values. Accept valueless flags and retain duplicates. Return invalid for a malformed directive. |
| `request std.http.cache.Store reply` | D | `pure` | Evaluate a GET and its complete response for private or shared reuse. Supply sent and received as Unix seconds. Return entry, uncacheable or invalid. Preserve Vary values in wire order, saturate oversized ages and exclude partial responses. |
| `entry std.http.cache.Lookup request` | D | `pure` | Match a stored entry by URI, cache scope and Vary. Return a hit with updated Age, validation fields for stale content, gatewayTimeout for a blocked only-if-cached refresh, miss or invalid. Callers handle misses across all candidate entries. |
| `entry std.http.cache.Revalidate update` | D | `pure` | Merge a 304 for this one selected representation. Require any ETag to match exactly. Preserve the body and its original framing fields. |
| `entry std.http.cache.Invalidate result` | D | `pure` | Test whether a 2xx or 3xx result of an unsafe method invalidates this entry's target URI. The caller handles related URIs and eviction. |

## std.http.cookie

[Source](../../library/packages/web/http/state/cookie.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L130) · [Set](../../library/tests/cases/web/http-state.hap#L7) · [Store](../../library/tests/cases/web/http-state.hap#L9) · [Select](../../library/tests/cases/web/http-state.hap#L11) · [Header](../../library/tests/cases/web/http-state.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.cookie.Parse word` | D | `pure` | Parse a Cookie field into ordered name and value pairs. Keep duplicate names, strip matching quotes and return invalid for malformed pairs or a name and value over 4096 bytes together. |
| `std.http.cookie.Set word` | D | `pure` | Parse a single Set-Cookie field into cookie or invalid. Check prefix rules, SameSite=None and Partitioned requirements. Keep lifetimes relative until Store applies the origin context and clock. |
| `jar std.http.cookie.Store ctx` | D | `pure` | Apply one Set-Cookie field to the jar with a canonical ASCII host, request path, Unix seconds in now, site and transport policy, HTTP access and partition key. Domain cookies require a trusted publicSuffix. Return a new jar or invalid. Expiry is limited to 400 days. |
| `jar std.http.cookie.Select ctx` | D | `pure` | Select unexpired cookies matching the request host, path, site, partition and transport policy. Longer paths precede shorter paths. Ties use original creation times even after replacement. |
| `std.http.cookie.Header cookies` | D | `pure` | Render selected name and value pairs as one Cookie field value in their current order. Omit storage attributes. Return empty text for an empty selection. |

## std.http.digest

[Source](../../library/packages/web/http/signatures/digest.hap)

Examples · [Make](../../library/tests/cases/web/http-extensions.hap#L6) · [Check](../../library/tests/cases/web/http-extensions.hap#L9) · [Want](../../library/tests/cases/web/http-extensions.hap#L11) · [Choose](../../library/tests/cases/web/http-contracts.hap#L157) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `algorithm std.http.digest.Make bytes` | D | `pure` | Produce a Content-Digest or Repr-Digest field value for sha-256 or sha-512. Supply the matching content or representation octets as a u8 vector. Return value, invalid, unsupported or the digest provider failure. |
| `word std.http.digest.Check bytes` | D | `pure` | Verify each supported dictionary member against the same octets. Return verified names, the first mismatch, unsupported when none match a known algorithm, or the provider or field error. Digest agreement alone does not establish sender identity. |
| `std.http.digest.Want word` | D | `pure` | Parse a Want-Content-Digest or Want-Repr-Digest field to ordered algorithm and weight records. Return invalid for a weight outside the integer interval 0 to 10 or propagate the field limit. |
| `allowed std.http.digest.Choose word` | D | `pure` | Choose sha-256 or sha-512 by the peer’s highest positive weight, breaking ties in local allowed order. Return the algorithm and weight record, none when no algorithm qualifies or a Want parsing error. |

## std.http.hpack

[Source](../../library/packages/web/http/compression/hpack.hap)

Examples · [Start](../../library/tests/cases/web/http-contracts.hap#L86) · [Encode](../../library/tests/cases/web/http-contracts.hap#L89) · [Decode](../../library/tests/cases/web/http-contracts.hap#L87) · [Huffman](../../library/tests/cases/web/http-wire.hap#L16) · [Unhuffman](../../library/tests/cases/web/http-wire.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.hpack.Start maximum` | D | `pure` | Create a fresh directional dynamic table. Supply its maximum in bytes as an exact unsigned 32-bit integer. Share a table only within one connection and trust boundary. |
| `state std.http.hpack.Encode fields` | D | `pure` | Encode a block and return the new dynamic table with the wire bytes. Cookie and authorization fields use never-indexed literals even for an exact match. Return limit "fields" if names and values plus 32 bytes per pair exceed 65,536 octets. No table changes escape a failed encode. |
| `state std.http.hpack.Decode data` | D | `pure` | Decode a complete block as UTF-8 field pairs and return fields with the next state. Reject bad indices, invalid lengths and table updates outside the initial minimum and final sizes. Limit the decoded charge to 64 KiB. |
| `std.http.hpack.Huffman bytes` | D | `pure` | Encode a byte vector using RFC 7541 Appendix B. Return the bytes with the final partial octet padded by ones. No length prefix is added. |
| `std.http.hpack.Unhuffman bytes` | D | `pure` | Return bytes for one Huffman payload or compressionError for EOS, a truncated symbol, excess padding or a non-EOS padding prefix. |

## std.http.link

[Source](../../library/packages/web/http/metadata/link.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L147) · [Write](../../library/tests/cases/web/http-contracts.hap#L148) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.link.Parse word` | D | `pure` | Read a Link field into ordered boxed target and params records. Require a relation list and validate URI references for target and anchor. Retain repeated hreflang and extension parameters. |
| `std.http.link.Write links` | D | `pure` | Serialize one or more boxed links. Reject duplicate singleton attributes, invalid references, noncanonical field names and unsafe field values. Quote separators so a value cannot add a second link. |

## std.http.linktemplate

[Source](../../library/packages/web/http/metadata/linktemplate.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L149) · [Expand](../../library/tests/cases/web/http-contracts.hap#L150) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.linktemplate.Parse word` | D | `pure` | Parse a nonempty structured list of templates. Require rel and validate the target, optional anchor template and var-base reference. Retain the remaining typed target attributes in params. |
| `entry std.http.linktemplate.Expand spec` | D | `pure` | Bind variables before resolving the target, link context and variable base. An absent anchor resolves against the supplied absolute base URI. |

## std.http.metadata

[Source](../../library/packages/web/http/metadata/httpmeta.hap)

Examples · [Lifecycle](../../library/tests/cases/web/http-extensions.hap#L62) · [Dates](../../library/tests/cases/web/http-extensions.hap#L60) · [Encode](../../library/tests/cases/web/http-extensions.hap#L66) · [Decode](../../library/tests/cases/web/http-extensions.hap#L68) · [Disposition](../../library/tests/cases/web/http-extensions.hap#L71) · [Attachment](../../library/tests/cases/web/http-contracts.hap#L151) · [WellKnown](../../library/tests/cases/web/http-extensions.hap#L105) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.metadata.Lifecycle fields` | D | `pure` | Read optional Deprecation and Sunset dates as epoch seconds. Return presence flags to distinguish absent dates from epoch zero. Reject repeated fields and sunsets earlier than deprecation. |
| `std.http.metadata.Dates spec` | D | `pure` | Use integral epoch seconds. A false presence flag suppresses a field. Write Deprecation as a structured date and Sunset in IMF-fixdate format for years 1900 through 9999. |
| `std.http.metadata.Encode spec` | D | `pure` | Encode one RFC 8187 parameter value with UTF-8 percent escapes. Supply an optional language tag. Reject control characters. |
| `std.http.metadata.Decode word` | D | `pure` | Decode a UTF-8 extended parameter with an optional language tag. Check literal attr-char bytes before decoding escapes. A plus sign is data. Reject bad escapes, malformed UTF-8 and control characters. |
| `std.http.metadata.Disposition word` | D | `pure` | Read a Content-Disposition field, preferring filename* to filename. Strip both kinds of path prefix. A present name must have a printable, nonempty final component other than dot or dot-dot. Treat the result as a suggestion and apply local file naming rules before saving. |
| `std.http.metadata.Attachment spec` | D | `pure` | Emit an ASCII fallback followed by the UTF-8 extended parameter. Reject path segments, surrounding whitespace and non-ASCII fallbacks. |
| `std.http.metadata.WellKnown suffix` | D | `pure` | Construct a root-relative well-known path from one registered segment. |

## std.http.multipart

[Source](../../library/packages/web/http/content/multipart.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L122) · [Write](../../library/tests/cases/web/http-contracts.hap#L125) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `boundary std.http.multipart.Parse data` | D | `pure` | Parse up to 1,024 form-data parts in a 16 MiB entity. Supply the unquoted boundary without leading hyphens. Preserve duplicate names, part order and raw body bytes. Treat filenames as untrusted text. |
| `boundary std.http.multipart.Write parts` | D | `pure` | Encode boxed records with name, filename, file, media and body. Reject boundary collisions or control characters in field values. Limit each header to 65,536 bytes and the complete entity to 16 MiB. |

## std.http.ohttp

[Source](../../library/packages/web/http/oblivious/ohttp.hap)

Examples · [Config](../../library/tests/cases/web/http-contracts.hap#L110) · [Keys](../../library/tests/cases/web/http-contracts.hap#L112) · [Open](../../library/tests/fixtures/web/ohttp.hap#L12) · [Unseal](../../library/tests/fixtures/web/ohttp.hap#L17) · [Gateway](../../library/tests/fixtures/web/ohttp.hap#L6) · [Encapsulate](../../library/tests/fixtures/web/ohttp.hap#L9) · [Respond](../../library/tests/fixtures/web/ohttp.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.ohttp.Config bytes` | D | `pure` | Parse a single unprefixed RFC 9458 configuration up to 65535 bytes. Select P-256 with HKDF-SHA256 and AES-128-GCM. Return config with id and uncompressed share, unsupported KEM or invalid encoding. Point validation happens during key agreement. Authenticate the source. |
| `std.http.ohttp.Keys bytes` | D | `pure` | Decode application/ohttp-keys up to 1 MiB. Keep supported keys in wire order. An unsupported suite or KEM contributes no result. A malformed entry invalidates the entire list, even after valid keys. |
| `gateway std.http.ohttp.Open bytes` | D | `pure` | Authenticate the entire request before returning any application fields. |
| `context std.http.ohttp.Unseal bytes` | D | `pure` | Decrypt a response with the matching single-use client context. |
| `⎕ entropy std.http.ohttp.Gateway id` | D | `entropy` | Keep the key handle at the gateway. Only publish the length-prefixed bytes. |
| `⎕ entropy std.http.ohttp.Encapsulate spec` | D | `entropy` | Always create a fresh sender key and keep the response context private. |
| `⎕ entropy std.http.ohttp.Respond spec` | D | `entropy` | Return the response nonce followed by ciphertext and authentication tag. |

## std.http.prefer

[Source](../../library/packages/web/http/metadata/prefer.hap)

Examples · [Parse](../../library/tests/cases/web/advanced-dav.hap#L142) · [Write](../../library/tests/cases/web/advanced-dav.hap#L152) · [Applied](../../library/tests/cases/web/http-contracts.hap#L154) · [Dav](../../library/tests/cases/web/advanced-dav.hap#L143) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.prefer.Parse word` | D | `pure` | Read an ordered vector of boxed preferences. Each entry has a lowercase name, value and params. Only the first occurrence of a preference is retained, including its parameters. |
| `std.http.prefer.Write prefs` | D | `pure` | Serialize a nonempty vector of distinct preferences with parameters. Empty values are written as bare names. |
| `std.http.prefer.Applied prefs` | D | `pure` | Write Preference-Applied for the supplied honored preferences. Keep values and omit the request parameters. |
| `prefs std.http.prefer.Dav request` | D | `pure` | Select WebDAV response status, representation and omission flags. Only compress successful mutations when allSucceeded is true. |

## std.http.priority

[Source](../../library/packages/web/http/priority/priority.hap)

Examples · [Parse](../../library/tests/cases/web/http-extensions.hap#L30) · [Write](../../library/tests/cases/web/http-contracts.hap#L331) · [Update](../../library/tests/cases/web/http-contracts.hap#L141) · [Read](../../library/tests/cases/web/http-contracts.hap#L144) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.priority.Parse word` | D | `pure` | Parse the Priority field as a structured dictionary. Default to urgency 3 and nonincremental delivery. Ignore extensions and ill-typed parameters per RFC 9218. |
| `std.http.priority.Write p` | D | `pure` | Format urgency 0 through 7 and an incremental flag as a Priority field. Include the default urgency explicitly and omit a false incremental flag. |
| `version std.http.priority.Update spec` | D | `pure` | Produce a client PRIORITY_UPDATE for the HTTP/2 connection or HTTP/3 control stream. Use an odd HTTP/2 request ID or a multiple of four for an HTTP/3 request. |
| `version std.http.priority.Read bytes` | D | `pure` | Consume one PRIORITY_UPDATE frame for version 2 or 3. Return its ID, push flag, priority and the unconsumed bytes. The caller checks negotiated stream and push limits. |

## std.http.problem

[Source](../../library/packages/web/http/content/problem.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L116) · [Write](../../library/tests/cases/web/http-contracts.hap#L115) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.problem.Parse data` | D | `pure` | Read application/problem+json and retain extension members in document. Ignore members of the wrong JSON kind. A missing type is about:blank. Zero indicates a missing or unusable status. The HTTP status takes precedence. |
| `std.http.problem.Write record` | D | `pure` | Encode a problem record with JSON-compatible extension members. Type and instance are URI references. Title and detail are text. Supply the actual HTTP status as an exact integer from 100 to 599. |

## std.http.qpack

[Source](../../library/packages/web/http/compression/qpack.hap)

Examples · [Start](../../library/tests/cases/web/http-contracts.hap#L92) · [Encode](../../library/tests/cases/web/http-contracts.hap#L93) · [Decode](../../library/tests/cases/web/http-contracts.hap#L94) · [Insert](../../library/tests/cases/web/http-contracts.hap#L267) · [Receive](../../library/tests/cases/web/http-wire.hap#L24) · [Feedback](../../library/tests/cases/web/http-contracts.hap#L96) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.qpack.Start maximum` | D | `pure` | Begin one direction with a negotiated 62-bit byte limit. Capacity remains zero until a Set Dynamic Table Capacity instruction. |
| `state std.http.qpack.Encode spec` | D | `pure` | Encode ⟨stream, fields⟩ as one field section, bounded to 64 KiB including the 32-byte charge per field. Retain the returned state across streams until Feedback releases its dynamic references. Only acknowledged inserts are used, so this encoder never blocks a stream. |
| `state std.http.qpack.Decode spec` | D | `pure` | Decode one complete section from bytes and a 62-bit stream ID. On success send feedback to the peer. Keep a blocked section until the required insert count arrives. Reject inconsistent counts and charge at most 64 KiB per section. |
| `state std.http.qpack.Insert field` | D | `pure` | Return encoder stream bytes with the new state. An entry costs its UTF-8 length plus 32 bytes and may occupy at most 64 KiB. A blocked result leaves the table unchanged until feedback arrives. |
| `state std.http.qpack.Receive data` | D | `pure` | Apply a complete encoder instruction sequence in order. Return the next decoder state and the Insert Count Increment as feedback. Truncation or a reference outside the table returns compressionError. |
| `state std.http.qpack.Feedback data` | D | `pure` | Apply complete decoder instructions in order. A section ACK releases its stream's oldest outstanding section. Cancellation releases all. Reject unknown ACKs and impossible count increments atomically. |

## std.http.signature

[Source](../../library/packages/web/http/signatures/httpsig.hap)

Examples · [Base](../../library/tests/cases/web/http-extensions.hap#L21) · [Sign](../../library/tests/cases/web/http-extensions.hap#L22) · [Verify](../../library/tests/cases/web/http-contracts.hap#L159) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `message std.http.signature.Base spec` | D | `pure` | Resolve the Signature-Input member named by label against request or response fields. Require 1 to 128 distinct covered identifiers. Return base with bytes, covered, params and canonical input, or invalid. The final signature parameters line has no trailing newline. |
| `message std.http.signature.Sign spec` | D | `pure` | Supply label, input, keyid and an explicit algorithm. Use at least 32 key bytes for hmac-sha256 or a 32-byte seed for ed25519. Return the signed input and signature fields for the selected label. |
| `message std.http.signature.Verify spec` | D | `pure` | Verify the selected signature against local keyid, algorithm, key and the exact ordered covered list. Both headers need the same unique labels. Require a creation time no older than maxAge at now, in Unix seconds. Expiration is exclusive. Pin nonce and tag when supplied. Return verified or invalid. Replay tracking belongs to the caller. |

## std.http.status

[Source](../../library/packages/web/http/metadata/httpstatus.hap)

Examples · [Cache](../../library/tests/cases/web/http-extensions.hap#L43) · [Proxy](../../library/tests/cases/web/http-extensions.hap#L45) · [Write](../../library/tests/cases/web/http-extensions.hap#L43) · [Code](../../library/tests/cases/web/http-contracts.hap#L162) · [EarlyData](../../library/tests/cases/web/http-extensions.hap#L54) · [EarlyHints](../../library/tests/cases/web/http-extensions.hap#L51) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.status.Cache word` | D | `pure` | Read a nonempty Cache-Status list in origin-to-client order. Keep unknown attributes. Require fwd for stored, collapsed and fwd-status and reject a hop advertising both hit and fwd. |
| `std.http.status.Proxy word` | D | `pure` | Read Proxy-Status in wire order. Validate received status codes and use byte sequences for ALPN only when a token cannot represent them. |
| `std.http.status.Write status` | D | `pure` | Check a modified status against the same rules as Cache or Proxy and emit its structured list. Preserve extension parameters in order. |
| `std.http.status.Code n` | D | `pure` | Response metadata for RFCs 8297, 8470, 6585 and 7725. Unknown codes return unknown with the original number. |
| `std.http.status.EarlyData request` | D | `pure` | Treat every occurrence, even malformed ones, as evidence of early data. Reject a Connection nomination. Permit only replay-safe, safe methods and signal a post-handshake retry for 425 on early requests. |
| `std.http.status.EarlyHints links` | D | `pure` | Render checked links in an interim 103 response with an empty body. Return invalid for a malformed or empty link list. |

## std.http.structured

[Source](../../library/packages/web/http/structured/structured.hap)

Examples · [Parse](../../library/tests/cases/web/http-contracts.hap#L136) · [Write](../../library/tests/cases/web/http-contracts.hap#L138) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `kind std.http.structured.Parse word` | D | `pure` | Parse one RFC 9651 item, list or dictionary. Return field with boxed members and parameters, invalid or limit. The limit of 65,536 UTF-8 bytes includes leading spaces. Decimal values are signed thousandths. Repeated keys retain their first position and final value. |
| `std.http.structured.Write field` | D | `pure` | Serialize a typed item, list or dictionary to value. Check unique names, numeric bounds, text alphabets and member shapes first. Return invalid for a malformed field and limit above 65,536 bytes. |

## std.http.v1

[Source](../../library/packages/web/http/v1/http1.hap)

Examples · [ParseRequest](../../library/tests/cases/web/advanced-dav.hap#L3) · [ParseResponse](../../library/tests/cases/web/http-wire.hap#L53) · [WriteRequest](../../library/tests/cases/web/http-contracts.hap#L48) · [WriteResponse](../../library/tests/cases/web/http-contracts.hap#L173) · [Transition](../../library/tests/cases/web/http-contracts.hap#L180) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.v1.ParseRequest bytes` | D | `pure` | Parse one bounded HTTP/1.1 request and preserve pipelined bytes. Require a single valid Host. Chunk size lines are bounded to 8,192 bytes before CRLF. |
| `method std.http.v1.ParseResponse bytes` | D | `pure` | Parse one response with request-method context. Unframed bodies require EOF. |
| `std.http.v1.WriteRequest message` | D | `pure` | Write one origin request with a computed Content-Length. |
| `method std.http.v1.WriteResponse message` | D | `pure` | Serialize one response with HEAD and CONNECT body suppression. |
| `request std.http.v1.Transition response` | D | `pure` | Gate protocol changes after the response. A CONNECT needs a 2xx. For a 101 require Connection upgrade on both messages and verify every selected protocol and version against the client's offer. |

## std.http.v2

[Source](../../library/packages/web/http/v2/http2.hap)

Examples · [Preface](../../library/tests/cases/web/http-contracts.hap#L310) · [Frame](../../library/tests/cases/web/http-contracts.hap#L318) · [Read](../../library/tests/cases/messaging/providers.hap#L116) · [Start](../../library/tests/cases/messaging/providers.hap#L114) · [Receive](../../library/tests/cases/messaging/providers.hap#L117) · [Headers](../../library/tests/cases/web/http-contracts.hap#L53) · [Request](../../library/tests/cases/messaging/providers.hap#L115) · [WithStream](../../library/tests/cases/web/http-stream.hap#L6) · [Send](../../library/tests/cases/web/http-stream.hap#L29) · [Next](../../library/tests/cases/web/http-stream.hap#L33) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.v2.Preface settings` | D | `pure` | Encode the client preface with one non-ACK SETTINGS frame on stream zero. Return bytes or protocolError for an invalid initial frame. |
| `std.http.v2.Frame frame` | D | `pure` | Encode type, flags, stream and payload as one HTTP/2 frame. Limit the stream ID to 31 bits and the byte count to 24 bits. Return protocolError for an invalid frame shape, scope or control size. |
| `std.http.v2.Read bytes` | D | `pure` | Parse one frame from bytes, preserving rest. Return incomplete for a short header or payload, or protocolError for invalid framing. |
| `std.http.v2.Start options` | D | `pure` | Begin one direction of an HTTP/2 connection. Optional capacity, window and maximum default to 4,096 bytes of HPACK, 65,535 bytes per stream and 16,384 bytes per frame. Use a frame limit from 16,384 to 16,777,215. |
| `state std.http.v2.Receive frame` | D | `pure` | Consume a frame in order after the peer preface. Preserve the returned state, dispatch its event and send any reply. CONTINUATION frames must be consecutive. Credit includes padding. |
| `state std.http.v2.Headers spec` | D | `pure` | Encode HEADERS followed by any necessary CONTINUATION frames. Require END_STREAM on trailers and cap the decoded field section at 65,536 bytes. |
| `state std.http.v2.Request request` | D | `pure` | Build a complete request on an odd client stream within initial flow credit. |
| `⎕ port std.http.v2.WithStream spec` | D | `secure` | Start one client request on a fresh TLS connection negotiated as h2. Lend a stream for interleaved writes, response events and trailers. |
| `⎕ stream std.http.v2.Send spec` | D | `scope` | Write a bounded chunk and optionally send END_STREAM. A final chunk may be empty, including while the peer advertises no send credit. |
| `⎕ stream std.http.v2.Next nothing` | D | `scope` | Receive response headers, an unpadded DATA chunk, final trailers or closed. Protocol control frames are handled within the stream. |

## std.http.v3

[Source](../../library/packages/web/http/v3/http3.hap)

Examples · [Frame](../../library/tests/cases/web/http-contracts.hap#L325) · [Read](../../library/tests/cases/web/http-contracts.hap#L62) · [Start](../../library/tests/cases/web/http-contracts.hap#L60) · [Receive](../../library/tests/cases/web/http-contracts.hap#L62) · [Headers](../../library/tests/cases/web/http-wire.hap#L100) · [Request](../../library/tests/cases/web/http-contracts.hap#L61) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.http.v3.Frame f` | D | `pure` | Emit one HTTP/3 frame using QUIC variable-length integers. The payload limit is 16 MiB in both directions. |
| `std.http.v3.Read data` | D | `pure` | Decode one HTTP/3 frame and return frame and rest. A partial input reports the missing byte count in need. Reject reserved HTTP/2 frame types and payloads over 16 MiB. |
| `std.http.v3.Start options` | D | `pure` | Initialize a directional stream from stream ID, control flag and either the current QPACK codec or a byte capacity. Request streams default to ID zero with a disabled dynamic table. |
| `state std.http.v3.Receive frame` | D | `pure` | Check stream placement and decode fields, data or trailers. A control stream starts with one SETTINGS frame. Accept up to 4,096 settings in 64 KiB. Push promises are not negotiated. |
| `state std.http.v3.Headers fields` | D | `pure` | Encode request or response fields for this stream. Preserve the returned state's codec for later streams and decoder feedback. Reject control streams and decoded field sections above 64 KiB. |
| `state std.http.v3.Request request` | D | `pure` | Build request bytes and the next compression state on a client bidirectional stream. Send FIN after the optional DATA frame. |

## std.image

[Source](../../library/packages/media/images/image.hap)

Examples · [Pixels](../../library/tests/cases/media/pixels.hap#L9) · [FromPixels](../../library/tests/cases/media/pixels.hap#L12) · [Metadata](../../library/tests/cases/media/pixels.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.image.Pixels source` | B | `pure` | Validate a row-major straight-alpha RGBA record. Return its bytes as a u8 array with height, width and channel axes, or the extent error. |
| `std.image.FromPixels pixels` | B | `pure` | Pack a nonempty H by W by 4 byte array of at most 16,777,216 pixels. Accept positional axes or height, width, channel in that order. |
| `std.image.Metadata source` | B | `pure` | Report the checked extent, RGBA channel names, eight-bit depth, straight alpha and whether all pixels are opaque. No color profile is inferred. |

## std.image.color

[Source](../../library/packages/media/processing/imgcolor.hap)

Examples · [ToHsv](../../library/tests/cases/media/pixels.hap#L47) · [FromHsv](../../library/tests/cases/media/pixels.hap#L47) · [ToHsl](../../library/tests/cases/media/pixels.hap#L46) · [FromHsl](../../library/tests/cases/media/pixels.hap#L46) · [ToXyz](../../library/tests/cases/media/pixels.hap#L53) · [FromXyz](../../library/tests/cases/media/pixels.hap#L53) · [ToLab](../../library/tests/cases/media/pixels.hap#L54) · [FromLab](../../library/tests/cases/media/pixels.hap#L56) · [Convert](../../library/tests/cases/media/pixels.hap#L57) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.image.color.ToHsv rgb` | B | `pure` | Return exact hue in degrees and unit saturation and value for three sRGB bytes. Grey has hue and saturation zero. |
| `std.image.color.FromHsv c` | B | `pure` | Wrap an exact hue modulo 360 degrees. Require unit saturation and value. Return rounded sRGB bytes or invalid for a malformed triple. |
| `std.image.color.ToHsl rgb` | B | `pure` | Return exact hue in degrees and unit saturation and lightness for three sRGB bytes. Grey has hue and saturation zero. |
| `std.image.color.FromHsl c` | B | `pure` | Wrap an exact hue modulo 360 degrees. Require unit saturation and lightness. Return rounded sRGB bytes or invalid for a malformed triple. |
| `std.image.color.ToXyz rgb` | B | `pure` | Decode the sRGB transfer curve and return a D65 XYZ triple in binary64, normalizing the reference white to Y = 1. |
| `std.image.color.FromXyz xyz` | B | `pure` | Convert a binary64 D65 XYZ triple with unit white luminance to sRGB. Clip out-of-gamut channels and round to bytes. |
| `std.image.color.ToLab rgb` | B | `pure` | Convert sRGB bytes to CIE Lab with the D65 reference white. |
| `std.image.color.FromLab lab` | B | `pure` | Convert CIE L*, a*, b* under the D65 reference white to sRGB, clipping only at the final byte conversion. |
| `profiles std.image.color.Convert rgb` | B | `pure` | Convert three bytes using the from and to profiles srgb or display-p3. Preserve identical profiles exactly and reject unknown names. |

## std.image.compose

[Source](../../library/packages/media/processing/imgcompose.hap)

Examples · [Over](../../library/tests/cases/media/pixels.hap#L40) · [Mask](../../library/tests/cases/media/pixels.hap#L39) · [Composite](../../library/tests/cases/media/pixels.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `front std.image.compose.Over back` | B | `pure` | Composite the left image over the right in straight RGBA. Require equal sizes and emit transparent black where both layers have zero alpha. |
| `source std.image.compose.Mask mask` | B | `pure` | Scale alpha by the corresponding byte of an H by W coverage plane, rounding to the nearest byte. Preserve straight RGB and reject mismatched extents. |
| `back std.image.compose.Composite layer` | B | `pure` | Place a foreground layer on a background at a signed offset, clipping to their intersection. Preserve untouched pixels byte for byte. |

## std.image.features

[Source](../../library/packages/media/processing/imgfeatures.hap)

Examples · [Components](../../library/tests/cases/media/pixels.hap#L76) · [Corners](../../library/tests/cases/media/pixels.hap#L83) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `connectivity std.image.features.Components mask` | B | `pure` | Label a flag plane with four- or eight-connectivity, numbering regions from one in raster order and reserving zero for the background. |
| `threshold std.image.features.Corners plane` | B | `pure` | Harris corners with central differences, a 3 by 3 tensor sum, k = 0.04 and nonmaximum suppression. Threshold is in response units. |

## std.image.filter

[Source](../../library/packages/media/processing/imgfilter.hap)

Examples · [Convolve](../../library/tests/cases/media/pixels.hap#L38) · [Blur](../../library/tests/cases/media/pixels.hap#L34) · [Sharpen](../../library/tests/cases/media/pixels.hap#L36) · [Edges](../../library/tests/cases/media/pixels.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `source std.image.filter.Convolve kernel` | B | `pure` | Filter encoded RGB with the supplied weights, nonzero divisor and bias. Both dimensions must be odd and at most 31. Clamp edges and preserve alpha. |
| `source std.image.filter.Blur radius` | B | `pure` | Average a clamped square of radius 0–15. Sum rows and columns as integers before rounding once. Keep the original alpha at each pixel. |
| `std.image.filter.Sharpen source` | B | `pure` | Add the four-neighbor Laplacian to each encoded color, clamping edges and saturating to bytes. Leave alpha unchanged. |
| `std.image.filter.Edges source` | B | `pure` | Return the saturated Sobel L1 magnitude of luma in all three colors. Repeat border pixels and preserve the original alpha plane. |

## std.image.histogram

[Source](../../library/packages/media/processing/imghistogram.hap)

Examples · [Count](../../library/tests/cases/media/pixels.hap#L61) · [Equalize](../../library/tests/cases/media/pixels.hap#L63) · [Contrast](../../library/tests/cases/media/pixels.hap#L64) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.image.histogram.Count samples` | B | `pure` | Count all byte samples in ravel order with exactly 256 bins. |
| `std.image.histogram.Equalize samples` | B | `pure` | Map the first nonempty bin to zero and the last to 255. Preserve constants. |
| `bounds std.image.histogram.Contrast samples` | B | `pure` | Stretch low through high to 0 through 255 and clip both tails, preserving shape. Require 0 ≤ low < high ≤ 255 and byte samples. |

## std.image.morphology

[Source](../../library/packages/media/processing/imgmorphology.hap)

Examples · [Erode](../../library/tests/cases/media/pixels.hap#L67) · [Dilate](../../library/tests/cases/media/pixels.hap#L68) · [Open](../../library/tests/cases/media/pixels.hap#L65) · [Close](../../library/tests/cases/media/pixels.hap#L66) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `radius std.image.morphology.Erode plane` | B | `pure` | Take the minimum in a clamped square around each byte of a two-dimensional plane. The integer radius ranges from 0 to 255. |
| `radius std.image.morphology.Dilate plane` | B | `pure` | Take the maximum in a clamped square around each byte of a two-dimensional plane. The integer radius ranges from 0 to 255. |
| `radius std.image.morphology.Open plane` | B | `pure` | Erode then dilate a byte plane with the same clamped square of radius 0–255. This removes small bright regions. |
| `radius std.image.morphology.Close plane` | B | `pure` | Dilate then erode a byte plane with the same clamped square of radius 0–255. This fills small dark holes. |

## std.image.transform

[Source](../../library/packages/media/processing/imgtransform.hap)

Examples · [Resize](../../library/tests/cases/media/pixels.hap#L25) · [Rotate](../../library/tests/cases/media/pixels.hap#L19) · [Crop](../../library/tests/cases/media/pixels.hap#L23) · [Flip](../../library/tests/cases/media/pixels.hap#L22) · [Affine](../../library/tests/cases/media/pixels.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `source std.image.transform.Resize spec` | B | `pure` | Produce the requested width and height by bilinear sampling at pixel centers. Clamp edge coordinates and interpolate premultiplied colors to avoid transparent fringes. |
| `source std.image.transform.Rotate degrees` | B | `pure` | Rotate clockwise through any integral number of quarter turns, in degrees. |
| `source std.image.transform.Crop rect` | B | `pure` | Extract width by height pixels starting at zero-based integer x and y. Reject an empty rectangle or any edge beyond the source. |
| `source std.image.transform.Flip axis` | B | `pure` | Reverse the width or height axis of a checked RGBA raster. Keep channel order within each pixel and reject other axis names. |
| `source std.image.transform.Affine spec` | B | `pure` | Inverse-map with a row-major two-by-three destination-to-source matrix. Centers outside the input receive transparent black. |

## std.io

[Source](../../library/packages/system/files/io.hap)

Examples · [WithLines](../../library/tests/fixtures/system/files.hap#L19) · [Write](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/server.hap#L16) · [Flush](../../library/tests/cases/concurrency/streams.hap#L51) · [WriteLine](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/server.hap#L23) · [Copy](../../library/tests/fixtures/system/devices.hap#L7) · [ReadAll](../../library/tests/cases/system/readers.hap#L24) · [Hash](../../library/tests/cases/core/hashing.hap#L53) · [ReadText](../../library/tests/cases/system/readers.hap#L23) · [WithReader](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/server.hap#L19) · [ReadExactly](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/request.hap#L39) · [ReadUntil](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/request.hap#L26) · [SkipExactly](../../library/tests/cases/system/readers.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ files std.io.WithLines options` | B | `files` | Lend a scoped source of numbered UTF-8 lines. Optional lineBytes lowers the 1,048,576 byte limit. Count a CR before LF, excluding the LF itself. |
| `⎕ sink std.io.Write bytes` | B | `sink` | Submit a byte vector once to a borrowed sink. A complete write returns written with the byte count. Preserve writeFailed or uncertain with the confirmed prefix so the caller can decide whether to retry. |
| `⎕ sink std.io.Flush nothing` | B | `sink` | Request a flush on a borrowed sink. Return flushed, flushFailed or uncertain as reported by the sink. File durability requires a separate filesystem sync. |
| `⎕ sink std.io.WriteLine line` | B | `sink` | Encode text as UTF-8, append one LF even for an empty line, and submit once. The result counts bytes including LF and preserves the sink's failure tag. |
| `⎕ source std.io.Copy spec` | C | `scope` | Copy a prefix of at most limit bytes into spec.to. Return copied on EOF, limit without an extra pull at the bound, or the first failure. A partially used input chunk is consumed in full. Leave both ends open. |
| `⎕ source std.io.ReadAll limit` | C | `source` | Collect the remaining bytes from a source or reader. At the nonnegative byte limit, check for EOF before reporting success. Return bytes, limit or the first read failure. |
| `⎕ source std.io.Hash spec` | C | `source` | Consume byte chunks through EOF under a single byte limit, using the named std.bytes.hash algorithm. Return digest, invalid, limit or a read failure. Empty chunks preserve the state. |
| `⎕ source std.io.ReadText limit` | C | `source` | Read through EOF within a byte limit. Decode UTF-8 across chunk boundaries, returning decoded or invalid with a byte offset. Propagate limit and read failures. |
| `⎕ source std.io.WithReader spec` | D | `source` | Lend a buffered reader to a callback. Revoke the reader before returning, including access to the unused tail of a prefetched chunk. |
| `⎕ reader std.io.ReadExactly count` | D | `source` | Consume a nonnegative byte count from a scoped reader. Return bytes, end before a new frame, or short with received and required counts. A zero count needs no pull. |
| `⎕ reader std.io.ReadUntil spec` | D | `source` | Consume the first byte or nonempty bytes delimiter even across chunks. Return bytes without it, tail on unterminated data, or end at a clean boundary. The nonnegative limit excludes a complete delimiter. |
| `⎕ reader std.io.SkipExactly count` | D | `source` | Discard a nonnegative byte count from a scoped reader without collecting skipped chunks. Return skipped, end before any data, short with received and required counts, or a read failure. |

## std.io.archive

[Source](../../library/packages/system/archives/archive.hap)

Examples · [Create](../../library/tests/cases/formats/publications.hap#L8) · [Extract](../../library/tests/cases/formats/scientific.hap#L30) · [Create64](../../library/tests/cases/system/container-prefixes.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.io.archive.Create entries` | B | `pure` | Return a ZIP32 byte vector for up to 4,096 boxed regular files with path and bytes. Use DEFLATE only when smaller, or set store to true for an uncompressed entry. Reject conflicting paths and more than 64 MiB total data. |
| `budget std.io.archive.Extract bytes` | B | `pure` | Verify local and central names, sizes, CRCs and the total output budget before returning entries. Accept stored and DEFLATE regular files in ZIP32 or ZIP64. Input is capped at 128 MiB. Never write files. |
| `std.io.archive.Create64 entries` | B | `pure` | Emit the same regular files as Create with ZIP64 sizes, offsets, end record and locator even for small archives. The same 4,096-member and 64 MiB data limits apply. |

## std.io.console

[Source](../../library/packages/system/terminal/console.hap)

Examples · [ReadLine](../../tools/benchmarker/suites/giga/hapanta/src/desk/repository/database.hap#L13) · [ReadI32](../../compiler/tests/regression/double.hap#L2) · [ReadF32](../../compiler/tests/regression/float.hap#L2) · [Print](../../tools/starters/templates/backend/change.hap#L14) · [Dimensions](../../library/tests/fixtures/system/host.hap#L8) · [ReadRaw](../../library/tests/fixtures/system/host.hap#L9) · [Color](../../library/tests/cases/system/archive.hap#L26) · [Cursor](../../library/tests/cases/system/archive.hap#L25) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.io.console.ReadLine input` | B | `stdin` | Read a single line from standard input with unit. Omit the line ending and preserve an empty line as empty text. End of input and read errors fault. |
| `⎕ std.io.console.ReadI32 input` | B | `stdin` | Read a line of ASCII decimal integers separated by ASCII whitespace. Accept a leading minus and leading zeroes. A blank line returns an empty i32 vector. Report the first invalid word or 32-bit overflow as a fault. |
| `⎕ std.io.console.ReadF32 input` | B | `stdin` | Read ASCII whitespace-separated decimal, exponent, infinity or NaN tokens from one line. Return a positional f32 vector and preserve signed zero. A blank line yields an empty vector. Fault on the first invalid word or out-of-range value. |
| `⎕ std.io.console.Print input` | B | `stdout` | Write a diagnostic rendering of the value to standard output with one host line ending. Return unit on success and fault on an output error. |
| `⎕ terminal std.io.console.Dimensions ⟨⟩` | C | `terminal` | With a terminal grant, return dimensions containing the visible rows and columns. Redirected output returns unavailable. |
| `⎕ terminal std.io.console.ReadRaw milliseconds` | C | `terminal` | Read a key record without echo or line editing. Give an exact timeout of 0 through 3,600,000 ms. Return key with virtualKey, UTF-16 unit, repeat and modifiers, or timeout, range, busy or unavailable. Restore console mode on every exit. |
| `std.io.console.Color index` | B | `pure` | Return the ANSI foreground palette bytes for an exact index from 0 through 255. Unit resets all attributes. Other arguments return range. The caller chooses where to write the bytes. |
| `row std.io.console.Cursor column` | B | `pure` | Encode a cursor position as ANSI bytes. Supply a one-based row and column through 65,535 each. Return range for a noninteger or out-of-bounds coordinate. This operation does not move the cursor itself. |

## std.io.cpio

[Source](../../library/packages/system/archives/cpio.hap)

Examples · [Create](../../library/tests/cases/system/container-prefixes.hap#L21) · [CreateCrc](../../library/tests/cases/system/containers.hap#L33) · [Extract](../../library/tests/cases/system/container-prefixes.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.io.cpio.Create entries` | B | `pure` | Return an SVR4 newc archive of up to 4,096 regular files with four-byte alignment. Reject TRAILER!!! as a filename, conflicting paths and more than 64 MiB total data. |
| `std.io.cpio.CreateCrc entries` | B | `pure` | Emit SVR4 crc entries using the unsigned byte sum modulo 2^32. Apply the same names, padding, count and size rules as Create. |
| `budget std.io.cpio.Extract bytes` | B | `pure` | Validate newc or crc fields, NUL terminators, padding and checksums. Require a TRAILER!!! record and bound all output by the left byte budget. Return entries without writing files. |

## std.io.fs

[Source](../../library/packages/system/files/fs.hap)

Examples · [WithRead](../../library/tests/fixtures/system/files.hap#L20) · [WithReplace](../../library/tests/fixtures/system/files.hap#L16) · [List](../../library/tests/fixtures/system/files.hap#L21) · [Metadata](../../library/tests/fixtures/system/files.hap#L18) · [ReadBytes](../../tools/starters/templates/backend/change.hap#L10) · [Hash](../../library/tests/fixtures/system/hash-file.hap#L3) · [ReadText](../../library/tests/cases/system/readers.hap#L99) · [ReplaceBytes](../../tools/starters/templates/backend/change.hap#L8) · [ReplaceText](../../library/tests/cases/system/readers.hap#L103) · [WithTempDirectory](../../library/tests/fixtures/development/system.hap#L21) · [ReplaceMany](../../library/tests/fixtures/formats/documents.hap#L31) · [CreateDirectory](../../library/tests/fixtures/system/batchwrite.hap#L11) · [CreateDirectories](../../library/tests/fixtures/system/manage.hap#L41) · [Remove](../../library/tests/fixtures/system/denied.hap#L10) · [RemoveAll](../../library/tests/fixtures/system/manage.hap#L63) · [Rename](../../library/tests/fixtures/system/manage.hap#L56) · [Move](../../library/tests/fixtures/system/denied.hap#L16) · [CopyFile](../../library/tests/fixtures/system/manage.hap#L54) · [Append](../../library/tests/fixtures/development/system.hap#L19) · [Truncate](../../library/tests/fixtures/system/manage.hap#L33) · [WithFile](../../library/tests/fixtures/system/manage.hap#L47) · [Seek](../../library/tests/fixtures/system/manage.hap#L5) · [ReadAt](../../library/tests/fixtures/system/denied.hap#L17) · [WriteAt](../../library/tests/fixtures/system/denied.hap#L15) · [Walk](../../library/tests/fixtures/system/batchwrite.hap#L18) · [Glob](../../library/tests/fixtures/system/manage.hap#L60) · [Watch](../../library/tests/fixtures/system/manage.hap#L37) · [Permissions](../../library/tests/fixtures/system/manage.hap#L50) · [WithTempFile](../../library/tests/fixtures/system/denied.hap#L12) · [WithLock](../../library/tests/fixtures/system/denied.hap#L14) · [WithMapping](../../library/tests/fixtures/system/denied.hap#L13) · [WithCreate](../../library/tests/fixtures/system/denied.hap#L3) · [Sync](../../library/tests/fixtures/system/volumes.hap#L10) · [Sparse](../../library/tests/fixtures/system/denied.hap#L6) · [Zero](../../library/tests/fixtures/system/manage.hap#L34) · [Identity](../../library/tests/fixtures/system/volumes.hap#L40) · [SameFile](../../library/tests/fixtures/system/volumes.hap#L42) · [Canonical](../../library/tests/fixtures/system/volumes.hap#L23) · [Capacity](../../library/tests/fixtures/system/volumes.hap#L11) · [HardLink](../../library/tests/fixtures/system/denied.hap#L4) · [SymbolicLink](../../library/tests/fixtures/system/denied.hap#L5) · [ReadLink](../../library/tests/fixtures/system/symlink.hap#L4) · [Attribute](../../library/tests/fixtures/system/volumes.hap#L30) · [SetAttribute](../../library/tests/fixtures/system/denied.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ files std.io.fs.WithRead options` | B | `files` | Lend run a scoped source of nonempty file chunks. Supply a validated relative path and optionally chunk between 1 and 16,384 bytes. Revoke saved requests before close. Return the callback reply, openFailed or the cleanup result. |
| `⎕ files std.io.fs.WithReplace options` | C | `files` | Lend a staged sink for a validated relative path. The callback returns publish or discard with a payload. A confirmed switch returns replaced. Preserve failures and indeterminate outcomes when closing or publishing. |
| `⎕ files std.io.fs.List path` | C | `files` | List immediate child names in scalar order. Pass a validated path or unit for the root. An unrepresentable entry fails the entire list. |
| `⎕ files std.io.fs.Metadata path` | C | `files` | Inspect a relative path or the held root (unit) without following a link. Return metadata with kind, size (known bytes or unknown), flags and timestamps in 100 ns ticks since 1601 UTC. Propagate inspectFailed if attributes are unavailable. A missing creation time is zero on Linux. |
| `⎕ files std.io.fs.ReadBytes spec` | C | `files` | Read through EOF under spec.limit bytes, returning bytes, limit or the first path, open, read or cleanup failure. A file exactly at the limit succeeds. |
| `⎕ files std.io.fs.Hash spec` | C | `files` | Open one relative file and hash its scoped byte source. |
| `⎕ files std.io.fs.ReadText spec` | C | `files` | Decode UTF-8 after reading the complete file under spec.limit bytes. Return decoded, invalid with a byte offset, limit or a file error. An empty file yields empty text. |
| `⎕ files std.io.fs.ReplaceBytes spec` | C | `files` | Stage spec.bytes under spec.path and publish after a complete write. Return replaced with the byte count on success, including zero, and retain any discard or publication failure. |
| `⎕ files std.io.fs.ReplaceText spec` | C | `files` | Replace a file with UTF-8 text without adding a byte order mark or line terminator. |
| `⎕ root std.io.fs.WithTempDirectory spec` | C | `files` | Create a fresh directory beneath the managed root and lend its relative name. Cleanup removes descendants without following links. Report closeFailed if cleanup fails after a normal return. |
| `⎕ files std.io.fs.ReplaceMany entries` | C | `files` | Stage all byte payloads before moving any target. Restore in reverse order on failure. A failed cleanup identifies the recovery directory. |
| `⎕ files std.io.fs.CreateDirectory path` | C | `files` | Create exactly one directory. Distinguish an existing ordinary directory. |
| `⎕ files std.io.fs.CreateDirectories path` | C | `files` | Create missing prefixes in order. A non-directory or a link stops the walk. |
| `⎕ files std.io.fs.Remove path` | C | `files` | Remove one file, link or empty directory. Never remove the granted root. |
| `⎕ files std.io.fs.RemoveAll path` | C | `files` | Collect before deleting. Unlink children before parents and stop on first failure. |
| `⎕ files std.io.fs.Rename spec` | C | `files` | Rename a leaf in place. The replacement name is exactly one path segment. |
| `⎕ files std.io.fs.Move spec` | C | `files` | Move a file or directory within the managed root. The host checks for an existing destination as part of the move and never replaces it. |
| `⎕ files std.io.fs.CopyFile spec` | C | `files` | Stage a bounded copy, publishing only after the source has closed successfully. |
| `⎕ files std.io.fs.Append spec` | C | `files` | Submit one append through an append-only handle, creating a missing leaf. |
| `⎕ files std.io.fs.Truncate spec` | C | `files` | Set an existing file's length to an exact byte count from zero to 256 MiB. Extended bytes read back as zero. Return truncated or the first range or file error. |
| `⎕ files std.io.fs.WithFile spec` | C | `files` | Open an ordinary file for run with explicit write permission. Lend sequential read, write, flush and position operations. The cursor and saved requests expire on return, fault or cancellation. |
| `⎕ cursor std.io.fs.Seek request` | B | `scope` | Move a borrowed file cursor by an integer byte offset from start, current or end. Return position, invalid for another origin or range outside the 256 MiB file limit. |
| `⎕ files std.io.fs.ReadAt spec` | C | `files` | Read up to count bytes from an existing file at offset without borrowing a cursor. Return bytes, possibly empty at EOF. Return range for noninteger, negative or past-256-MiB intervals. |
| `⎕ files std.io.fs.WriteAt spec` | C | `files` | Overwrite an existing file at a nonnegative byte offset. Require an exact offset and an end at most 256 MiB. Return the write acknowledgement or a range or host error. |
| `⎕ files std.io.fs.Walk path` | C | `files` | Return walked with paths relative to the grant root, in sorted depth-first order. Include links without following them. Return limit beyond 65,536 descendants or 128 path segments. |
| `⎕ files std.io.fs.Glob pattern` | C | `files` | Return matched with depth-first paths under the granted root. A question mark matches one scalar, a star matches within a segment and a whole ** segment matches zero or more segments. Limit patterns to 128 segments and 4,096 UTF-8 bytes. Walk limits include excluded entries. |
| `⎕ files std.io.fs.Watch spec` | C | `files` | Await a batch of direct child changes for timeoutMs from zero to 3,600,000. Return changes in notification order or propagate the provider outcome. Rescan on overflow. |
| `⎕ files std.io.fs.Permissions spec` | C | `files` | Set the Windows read-only attribute on an ordinary single-link file. |
| `⎕ root std.io.fs.WithTempFile spec` | C | `files` | Create a fresh empty file below the managed root. Lend its relative name to run. Cleanup also runs after faults and cancellation. Return createFailed on acquisition failure or closeFailed on failed cleanup. |
| `⎕ files std.io.fs.WithLock spec` | C | `files` | Try to lock length bytes at offset immediately. Pass shared or exclusive as mode. The callback gets absolute-offset reads and, only for an exclusive lock, writes. Return busy on conflict, range for invalid bounds or lockFailed if the host cannot lock the file. |
| `⎕ files std.io.fs.WithMapping spec` | C | `files` | Map a nonempty regular file up to 256 MiB during run. Lend absolute-offset read and write operations plus flush. Reads copy bytes. Return range for overruns and readOnly for a write through a read-only mapping. Request write access explicitly with write. |
| `⎕ files std.io.fs.WithCreate spec` | C | `files` | Create a new ordinary file with exclusive access for the callback. Return openFailed for an existing name without modifying it. Closing releases the handle and keeps the file. |
| `⎕ files std.io.fs.Sync path` | C | `files` | Request a flush on an existing ordinary file without changing the cursor or length. Return the provider's flush result. Use a managed root. |
| `⎕ files std.io.fs.Sparse path` | C | `files` | Enable sparse storage for a single-link file. Linux and macOS already allow sparse writes. Zero can release whole blocks on supporting volumes. |
| `⎕ files std.io.fs.Zero spec` | C | `files` | Zero an existing range within a file. Require an exact nonnegative offset and positive length ending at or below 256 MiB. Never extend the file. |
| `⎕ files std.io.fs.Identity path` | C | `files` | Return identity with volume serial, file identifier, link count and storage allocation for a relative path. Return inspectFailed when the host cannot observe the entry. |
| `⎕ files std.io.fs.SameFile pair` | C | `files` | Compare left and right by volume and file identifier. Return same with a flag, or propagate either lookup failure. The two observations need not be simultaneous. |
| `⎕ files std.io.fs.Canonical path` | C | `files` | Recover the stored spelling under the granted root without traversing reparse points. Return canonical or inspectFailed. The name confers no authority to open the result. |
| `⎕ files std.io.fs.Capacity ⟨⟩` | C | `files` | Report byte capacity, volume free space and space available to this account. |
| `⎕ files std.io.fs.HardLink spec` | C | `files` | Link an existing ordinary file to a new name within the same manage grant. |
| `⎕ files std.io.fs.SymbolicLink spec` | C | `files` | Create a file link at path targeting a single sibling segment. Return badPath for a target with more than one segment. Creation depends on the host's privileges, and normal opens still refuse to traverse the link. |
| `⎕ files std.io.fs.ReadLink path` | C | `files` | Read a file link's uninterpreted target and relative flag without opening its target. Return link or the provider's failure. The returned text grants no filesystem access. |
| `⎕ files std.io.fs.Attribute spec` | C | `files` | Read one extended attribute as bytes. Linux and macOS add the user. namespace to the name. Names contain 1 through 255 ASCII letters, digits, dots, underscores or hyphens. Return invalid for a disallowed name. |
| `⎕ files std.io.fs.SetAttribute spec` | C | `files` | Store up to 65,535 bytes in the named extended attribute. An empty vector deletes it. Apply the same name rules as Attribute and report invalid or range before opening the file. |

## std.io.path

[Source](../../library/packages/system/paths/path.hap)

Examples · [Relative](../../library/tests/cases/system/readers.hap#L2) · [Parts](../../library/tests/cases/text/unicode.hap#L57) · [Append](../../library/tests/cases/text/unicode.hap#L22) · [Name](../../library/tests/cases/system/readers.hap#L3) · [Parent](../../library/tests/cases/system/readers.hap#L7) · [Stem](../../library/tests/cases/system/readers.hap#L4) · [Extension](../../library/tests/cases/system/readers.hap#L5) · [WithExtension](../../library/tests/cases/system/readers.hap#L8) · [Render](../../library/tests/cases/system/readers.hap#L6) · [Resolve](../../library/tests/cases/system/readers.hap#L137) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.io.path.Relative s` | B | `pure` | Validate a slash-separated relative path. Report the first invalid scalar offset, counting a multibyte character once. Empty, dot and parent segments are invalid. |
| `std.io.path.Parts path` | B | `pure` | Return a validated relative path's ordered, nonempty segments. |
| `path std.io.path.Append segment` | B | `pure` | Validate one path segment and return a relative path with it appended. |
| `std.io.path.Name path` | B | `pure` | Return the last path segment with the spelling supplied by the caller. |
| `std.io.path.Parent path` | B | `pure` | Return the containing relative path, or absent when the path has just one segment. |
| `std.io.path.Stem path` | B | `pure` | Return the name before its last nonempty extension. |
| `std.io.path.Extension path` | B | `pure` | Return the last extension without a dot, or empty text if there is none. |
| `path std.io.path.WithExtension extension` | B | `pure` | Replace the last nonempty extension with one dot-free suffix. Empty text removes it. Report invalid with a Unicode scalar offset inside the suffix. Leading dots in the stem are preserved. |
| `std.io.path.Render path` | B | `pure` | Render a validated path with portable slash separators. |
| `base std.io.path.Resolve reference` | B | `pure` | Resolve a slash-separated reference against a validated directory or unit for the grant root. Skip empty segments and ".". Report invalid syntax or the first ".." outside the root at its Unicode scalar offset. |

## std.io.sevenzip

[Source](../../library/packages/system/archives/sevenzip.hap)

Examples · [Create](../../library/tests/cases/system/container-prefixes.hap#L29) · [Extract](../../library/tests/cases/system/container-prefixes.hap#L30) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.io.sevenzip.Create entries` | B | `pure` | Emit a plain 7z header with Copy folders, UTF-16LE names and unpacked CRCs. Accept up to 4,096 regular files totalling at most 64 MiB. |
| `budget std.io.sevenzip.Extract bytes` | B | `pure` | Read plain 7z headers, Copy folders and single LZMA or LZMA2 members. Check sizes, CRCs, paths and a combined output budget of up to 64 MiB. Return unsupported for unhandled coding methods. |

## std.io.tar

[Source](../../library/packages/system/archives/tar.hap)

Examples · [Create](../../library/tests/cases/system/container-prefixes.hap#L13) · [Extract](../../library/tests/cases/system/container-prefixes.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.io.tar.Create entries` | B | `pure` | Emit regular files with POSIX USTAR headers, using a local PAX path for long or non-ASCII names. Reject unsafe paths, over 4,096 entries or more than 64 MiB of data. |
| `budget std.io.tar.Extract bytes` | B | `pure` | Decode regular files from V7, USTAR and local PAX records. Check header sums, two terminating zero blocks, names and the total byte budget. Reject links and sparse metadata. Return entries without writing files. |

## std.ipc.bus

[Source](../../library/packages/system/ipc/ipcbus.hap)

Examples · [Authenticate](../../library/tests/fixtures/system/controllers.hap#L54) · [Method](../../library/tests/cases/system/fundamentals.hap#L30) · [Parse](../../library/tests/cases/system/fundamentals.hap#L32) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ transport std.ipc.bus.Authenticate spec` | B | `scope` | Start D-Bus EXTERNAL using an explicit identity of 1 through 1,024 UTF-8 bytes without NUL. Require the exact 16-byte guid from the configured address before sending BEGIN. Supply line and send operations. Return ready on success. Close the stream on any other outcome. |
| `std.ipc.bus.Method spec` | B | `pure` | Encode an argument-free little-endian v1 call. Supply a nonzero u32 serial and ASCII bytes for path, member, destination and optional interface. Accept well-known and unique bus names. Invalid names or serials return invalid before encoding. |
| `std.ipc.bus.Parse data` | B | `pure` | Split one v1 message in either byte order, up to 1 MiB. Check the fixed header and zero padding. Leave variants and body opaque for the caller to interpret using little, kind and flags. Return need with the number of missing bytes, limit, invalid or unsupported. |

## std.ipc.local

[Source](../../library/packages/system/ipc/ipclocal.hap)

Examples · [Frame](../../library/tests/cases/system/fundamentals.hap#L22) · [Parse](../../library/tests/cases/system/fundamentals.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ipc.local.Frame data` | B | `pure` | Prefix a byte vector with its four-byte big-endian length. Return bytes for payloads of zero through 1,048,572 bytes and limit beyond that. |
| `std.ipc.local.Parse data` | B | `pure` | Consume one frame, returning frame with bytes and unconsumed rest. Report need with the additional byte count for a truncated prefix or body. Lengths above 1,048,572 return limit before waiting for a body. |

## std.ipc.pipe

[Source](../../library/packages/system/ipc/ipcpipe.hap)

Examples · [WithServer](../../library/tests/fixtures/system/localpipe.hap#L23) · [WithClient](../../library/tests/fixtures/system/localpipe.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ endpoint std.ipc.pipe.WithServer spec` | C | `ipc` | Create the first local instance of the granted byte pipe. Poll accept until connected. Scoped read and write transfer up to 1 MiB and may return pending, a prefix or closed. The callback and any saved requests lose access on exit. |
| `⎕ endpoint std.ipc.pipe.WithClient spec` | C | `ipc` | Connect to the granted local instance without impersonation. The callback gets read n for 1 through 1,048,576 bytes and write for a byte vector up to that size. Handle pending, short transfers and closure. An absent server returns unavailable. |

## std.ipc.queue

[Source](../../library/packages/system/ipc/ipcqueue.hap)

Examples · [WithReceiver](../../library/tests/fixtures/system/mailslot.hap#L14) · [Send](../../library/tests/fixtures/system/mailslot.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ endpoint std.ipc.queue.WithReceiver spec` | C | `ipc` | Open the granted queue and lend run a nonblocking next operation. Poll next with unit for pending or one complete datagram under bytes. Revoke the operation and close on all exits. |
| `⎕ endpoint std.ipc.queue.Send data` | C | `ipc` | Submit one 1 through 424 byte vector to the granted queue. Return sent with the count, range for an invalid size or unavailable when there is no receiver. The count does not acknowledge delivery. |

## std.ipc.rpc

[Source](../../library/packages/system/ipc/ipcrpc.hap)

Examples · [Call](../../library/tests/fixtures/system/controllers.hap#L50) · [Reply](../../library/tests/fixtures/system/controllers.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ transport std.ipc.rpc.Call spec` | B | `scope` | Encode input, prefix its unsigned 32-bit id and send one length-delimited frame through transport.exchange. Require exactly one response with the same id before invoking decode. Return mismatch for another id, limit above 1,048,568 body bytes and forward codec or transport failures. |
| `⎕ service std.ipc.rpc.Reply wire` | B | `scope` | Require one complete local frame with a four-byte correlation id. Decode the body to input, invoke handle once, then encode reply and echo the id in a new frame. Reject trailing bytes before invoking the handler. Encoding or framing can fail after the handler has run. |

## std.ipc.semaphore

[Source](../../library/packages/system/ipc/ipcsemaphore.hap)

Examples · [WithPermit](../../library/tests/fixtures/system/permit.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ endpoint std.ipc.semaphore.WithPermit spec` | C | `ipc` | Try once to acquire one permit in the granted session. The first creator supplies the count, from 1 through 65,536. Return busy without invoking run when exhausted. Release the permit on callback exit, including faults and cancellation. |

## std.ipc.shared

[Source](../../library/packages/system/ipc/ipcshared.hap)

Examples · [WithRegion](../../library/tests/fixtures/system/region.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ endpoint std.ipc.shared.WithRegion spec` | C | `ipc` | Create or open a named mapping with a size from 1 byte through 16 MiB and a Boolean create flag. Lend read and write for intervals up to 1 MiB within the view. Read returns a copy. Creation rejects an existing name with exists. Synchronize concurrent clients separately. |

## std.jmap

[Source](../../library/packages/messaging/jmap/core/jmap.hap)

Examples · [Session](../../library/tests/cases/messaging/jmap.hap#L2) · [Endpoint](../../library/tests/cases/messaging/jmap.hap#L7) · [Call](../../library/tests/cases/messaging/jmap.hap#L25) · [Request](../../library/tests/cases/messaging/jmap.hap#L19) · [Parse](../../library/tests/cases/messaging/jmap.hap#L27) · [Response](../../library/tests/cases/messaging/jmap.hap#L35) · [Reply](../../library/tests/cases/messaging/jmap.hap#L34) · [Resolve](../../library/tests/cases/messaging/jmap.hap#L38) · [Patch](../../library/tests/cases/messaging/jmap.hap#L47) · [QueryChanges](../../library/tests/cases/messaging/jmap.hap#L60) · [Changes](../../library/tests/cases/messaging/jmap.hap#L54) · [StateChange](../../library/tests/cases/messaging/jmap.hap#L61) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jmap.Session bytes` | D | `pure` | Decode a Session and its core limits, accounts and endpoint templates. |
| `session std.jmap.Endpoint spec` | D | `pure` | Expand a session URL for api, upload, download or events. |
| `std.jmap.Call spec` | B | `pure` | Check a core method or a caller-declared extension invocation. |
| `std.jmap.Request spec` | B | `pure` | Encode a batch, deriving using and checking optional session limits. |
| `std.jmap.Parse bytes` | B | `pure` | Decode a UTF-8 request and retain method arguments as JSON cursors. Require distinct capabilities and ordered name, arguments, id triples. |
| `std.jmap.Response bytes` | B | `pure` | Read ordered method responses or a request-level problem. |
| `std.jmap.Reply spec` | B | `pure` | Write response triples without losing repeated invocation identifiers. |
| `responses std.jmap.Resolve arguments` | B | `pure` | Substitute result references, including array projections. |
| `node std.jmap.Patch changes` | B | `pure` | Apply a PatchObject to an object cursor. A null value removes the named property. Reject overlapping paths, array traversal and missing parents with invalidPatch before committing any change. |
| `previous std.jmap.QueryChanges delta` | B | `pure` | Remove and insert ids against a known ordered query state. |
| `state std.jmap.Changes delta` | B | `pure` | Validate a changes page against the last committed state. |
| `std.jmap.StateChange bytes` | B | `pure` | Decode a push StateChange and its per-account state maps. |

## std.jmap.blob

[Source](../../library/packages/messaging/jmap/blob/jmapblob.hap)

Examples · [Call](../../library/tests/cases/messaging/jmap.hap#L111) · [Source](../../library/tests/cases/messaging/jmap.hap#L87) · [Assemble](../../library/tests/cases/messaging/jmap.hap#L90) · [Read](../../library/tests/cases/messaging/jmap.hap#L95) · [Lookup](../../library/tests/cases/messaging/jmap.hap#L102) · [Receipt](../../library/tests/cases/messaging/jmap.hap#L105) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jmap.blob.Call spec` | D | `pure` | Check a Blob/upload, Blob/get or Blob/lookup invocation. |
| `std.jmap.blob.Source bytes` | D | `pure` | Choose text or base64 for an inline upload source. |
| `store std.jmap.blob.Assemble spec` | D | `pure` | Join inline data and stored ranges under explicit size limits. |
| `bytes std.jmap.blob.Read spec` | D | `pure` | Project a Blob/get range, encoding flags and requested digests. |
| `store std.jmap.blob.Lookup spec` | D | `pure` | Group related ids by type for each requested blob. |
| `std.jmap.blob.Receipt bytes` | D | `pure` | Decode the upload response bytes and return a receipt containing accountId, blobId, a nonempty media type and a nonnegative byte size. |

## std.jmap.client

[Source](../../library/packages/messaging/jmap/client/jmapclient.hap)

Examples · [Discover](../../library/tests/cases/messaging/jmap.hap#L13) · [Plan](../../library/tests/cases/messaging/jmap.hap#L8) · [Events](../../library/tests/cases/messaging/jmap.hap#L141) · [Exchange](../../library/tests/fixtures/messaging/jmap.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jmap.client.Discover origin` | D | `pure` | Build a GET for /.well-known/jmap from an HTTPS origin with a host. Reject credentials, fragments and paths other than the root. |
| `session std.jmap.client.Plan spec` | D | `pure` | Prepare an API, event, upload or download request. |
| `std.jmap.client.Events bytes` | D | `pure` | Read complete state and ping events from a bounded event stream. |
| `⎕ port std.jmap.client.Exchange spec` | D | `exchange` | Send one bounded authenticated request over a trusted TLS port. |

## std.jmap.mail

[Source](../../library/packages/messaging/mail/clients/jmapmail.hap)

Examples · [Call](../../library/tests/cases/messaging/jmap.hap#L18) · [Draft](../../library/tests/cases/messaging/jmap.hap#L65) · [Submit](../../library/tests/cases/messaging/jmap.hap#L129) · [Import](../../library/tests/cases/messaging/jmap.hap#L67) · [Mailbox](../../library/tests/cases/messaging/jmap.hap#L69) · [Email](../../library/tests/cases/messaging/jmap.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jmap.mail.Call spec` | D | `pure` | Construct a Mail, Submission or VacationResponse invocation. |
| `std.jmap.mail.Draft spec` | D | `pure` | Build a plain-text Email/set draft from mailboxIds, from, to, subject and body. Require distinct mailbox ids and at least one recipient. |
| `std.jmap.mail.Submit spec` | D | `pure` | Build EmailSubmission/set for a saved draft, moving it only after success. |
| `std.jmap.mail.Import spec` | D | `pure` | Check an Internet message and describe its uploaded blob for Email/import. |
| `std.jmap.mail.Mailbox node` | D | `pure` | Read a Mailbox cursor with Boolean rights and nonnegative message and thread counts. Unread counts cannot exceed their respective totals. |
| `std.jmap.mail.Email node` | D | `pure` | Read email identifiers, memberships, keywords and size. |

## std.jmap.sharing

[Source](../../library/packages/messaging/jmap/sharing/jmapsharing.hap)

Examples · [Call](../../library/tests/cases/messaging/jmap.hap#L125) · [Principal](../../library/tests/cases/messaging/jmap.hap#L116) · [Owner](../../library/tests/cases/messaging/jmap.hap#L4) · [Notification](../../library/tests/cases/messaging/jmap.hap#L118) · [Share](../../library/tests/cases/messaging/jmap.hap#L120) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jmap.sharing.Call spec` | D | `pure` | Construct Principal or ShareNotification invocations. |
| `std.jmap.sharing.Principal node` | D | `pure` | Read a Principal cursor and return its id, name, type, accounts and original object. An explicit null accounts value stays a JSON cursor. |
| `session std.jmap.sharing.Owner accountId` | D | `pure` | Locate the principal account and owner of a shared account. |
| `std.jmap.sharing.Notification node` | D | `pure` | Read a ShareNotification and validate both permission snapshots. |
| `spec std.jmap.sharing.Share changes` | D | `pure` | Patch shareWith, excluding the implicit owner and returning null after the last revocation. |

## std.jose.jwa

[Source](../../library/packages/security/jose/jwa.hap)

Examples · [Sign](../../library/tests/cases/security/jose.hap#L6) · [Verify](../../library/tests/cases/security/jose.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `key std.jose.jwa.Sign message` | D | `pure` | Sign a byte vector with an explicitly selected HS256, HS384, HS512 or Ed25519 key. Return signature or invalid. Any ops restriction must allow signing. |
| `key std.jose.jwa.Verify signed` | D | `pure` | Verify ⟨message, signature⟩ with a trusted key and algorithm. Support HS, RS, PS and ES 256/384/512 and Ed25519. Reject invalid widths, mismatched key operations or signatures with false. |

## std.jose.jwe

[Source](../../library/packages/security/jose/jwe.hap)

Examples · [Encrypt](../../library/tests/fixtures/security/oauth.hap#L8) · [Decrypt](../../library/tests/fixtures/security/authorization.hap#L133) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.jose.jwe.Encrypt spec` | D | `entropy` | Supply key and up to 65536 plaintext bytes. Encrypt directly with A128GCM, A192GCM or A256GCM and a fresh 96-bit IV from the granted entropy source. Return a compact token or an error. |
| `key std.jose.jwe.Decrypt token` | D | `pure` | Authenticate a compact direct AES-GCM token with a pinned algorithm, key ID and optional content type. Return bytes only after verifying the 16-byte tag. Reject invalid or oversized input. |

## std.jose.jwk

[Source](../../library/packages/security/jose/jwk.hap)

Examples · [Encode](../../library/tests/cases/security/jose.hap#L39) · [Decode](../../library/tests/fixtures/security/authorization.hap#L32) · [Select](../../library/tests/fixtures/security/authorization.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.jose.jwk.Encode key` | D | `pure` | Encode up to 65536 UTF-8 bytes for a validated symmetric key or the public part of an asymmetric key. The oct form contains a secret and must stay private. |
| `alg std.jose.jwk.Decode data` | D | `pure` | Import a UTF-8 JSON Web Key of up to 65536 bytes for the supplied algorithm. Validate type, width, usage and any declared algorithm or key operations. Return key or invalid. |
| `selector std.jose.jwk.Select data` | D | `pure` | Use selector.alg and selector.kid to select a unique local key from a JSON Web Key Set of 1 to 128 entries. Reject missing or duplicate matches. No remote key lookup. |

## std.jose.jws

[Source](../../library/packages/security/jose/jws.hap)

Examples · [Sign](../../library/tests/cases/directory/scim-events.hap#L21) · [Verify](../../library/tests/cases/security/jose.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `key std.jose.jws.Sign payload` | D | `pure` | Sign up to 65536 bytes with an explicit algorithm and optional kid and typ. For RFC 7797 octets set b64 to false and detached to true. Return token or invalid, including when the compact form exceeds 131072 bytes. |
| `key std.jose.jws.Verify token` | D | `pure` | Pin alg, kid, typ and payload mode to the caller's key. Supply payload bytes on the key for detached verification. Return verified header and bytes only after authenticating the signing input, or invalid. |

## std.jose.jwt

[Source](../../library/packages/security/jose/jwt.hap)

Examples · [Issue](../../library/tests/cases/security/identity.hap#L40) · [Verify](../../library/tests/cases/security/jose.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `key std.jose.jwt.Issue claims` | D | `pure` | Sign a JSON claims record containing iss, aud and exp with the supplied key. Use JWT as the default protected type. Detached and unencoded payloads are invalid. |
| `policy std.jose.jwt.Verify token` | D | `pure` | Supply key, issuer, audience and now in Unix seconds. Verify the signature before checking the claims, optional subject, leeway (0 to 120 seconds) and integer maxAge. Return verified claims or invalid. |

## std.ldap

[Source](../../library/packages/directory/ldap/protocol/ldap.hap)

Examples · [Encode](../../library/tests/cases/directory/ldap.hap#L21) · [Decode](../../library/tests/cases/directory/ldap.hap#L22) · [Page](../../library/tests/cases/directory/ldap.hap#L35) · [ReadPage](../../library/tests/cases/directory/ldap.hap#L42) · [NextPage](../../library/tests/cases/directory/ldap.hap#L40) · [PasswordModify](../../library/tests/cases/directory/ldap.hap#L43) · [ReadPassword](../../library/tests/cases/directory/ldap.hap#L44) · [PasswordResponse](../../library/tests/cases/directory/ldap.hap#L45) · [StartTLS](../../library/tests/cases/directory/ldap.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.Encode message` | B | `pure` | Serialize one LDAPv3 message with op and id to definite-length BER bytes. Use IDs 1 to 2147483647 on requests. Return invalid for an illegal operation or limit for a body above 16 MiB. |
| `std.ldap.Decode raw` | B | `pure` | Read a single LDAPv3 frame from a byte vector. Return packet with message and rest, need with the missing byte count, invalid or limit. |
| `std.ldap.Page spec` | B | `pure` | Build the RFC 2696 control with a nonnegative size, optional critical flag and optional opaque cookie bytes. Return control or invalid. |
| `std.ldap.ReadPage control` | B | `pure` | Decode a paged results control into page with size and cookie. Reject a different OID, malformed BER and a missing value. |
| `search std.ldap.NextPage done` | B | `pure` | Match a successful done reply to its search. Return a new message with the next ID and cookie, complete for an empty cookie, failed with the server code, or invalid. Continue on the same connection. |
| `std.ldap.PasswordModify spec` | B | `pure` | Build an RFC 3062 message with id and optional userIdentity, oldPassword and newPassword byte vectors. Omission differs from present empty bytes. Send only over a protected, authenticated session. |
| `std.ldap.ReadPassword m` | B | `pure` | Decode one RFC 3062 request or corresponding extended response. Preserve absent fields in password. Reject unknown, repeated or out-of-order tags. |
| `std.ldap.PasswordResponse spec` | B | `pure` | Construct an extended response from id and optional code. The optional genPasswd bytes are valid only on success. Return message or invalid. |
| `std.ldap.StartTLS id` | B | `pure` | Build the StartTLS extended request for a positive 31-bit id. The returned message does not perform I/O or establish TLS. |

## std.ldap.auth

[Source](../../library/packages/directory/ldap/protocol/ldapauth.hap)

Examples · [Start](../../library/tests/cases/directory/ldap.hap#L58) · [Send](../../library/tests/cases/directory/ldap.hap#L61) · [Receive](../../library/tests/cases/directory/ldap.hap#L64) · [Secured](../../library/tests/cases/directory/ldap.hap#L66) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.auth.Start spec` | B | `pure` | Create an anonymous LDAP state with no pending operations. Set tls to true for implicit TLS and complete Secured before sending requests. |
| `state std.ldap.auth.Send m` | B | `pure` | Check protocol state and message ID before encoding. Return sent with bytes and the next state, blocked or a validation error. Bind and StartTLS need an empty pending list. |
| `state std.ldap.auth.Receive m` | B | `pure` | Correlate a decoded reply with a pending ID. Entries keep a search open. Successful StartTLS moves to handshake until Secured records the verified result. |
| `state std.ldap.auth.Secured tls` | B | `pure` | Record a verified TLS 1.2 or 1.3 handshake in the handshake phase. Supply the actual verified flag and version from a trusted transport. Return state, blocked or invalid. |

## std.ldap.client

[Source](../../library/packages/directory/ldap/client/ldapclient.hap)

Examples · [OverTls](../../library/tests/fixtures/directory/client.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.ldap.client.OverTls spec` | D | `secure` | Send spec.request over a verified TLS 1.3 client grant, optionally performing spec.bind first. Collect up to 4096 reply frames and 16 MiB including BER headers. Return replies, bindFailed, closed, a limit, or the first framing, protocol or transport failure. |

## std.ldap.dn

[Source](../../library/packages/directory/ldap/syntax/ldapdn.hap)

Examples · [Parse](../../library/tests/cases/directory/ldap.hap#L4) · [Format](../../library/tests/cases/directory/ldap.hap#L5) · [Escape](../../library/tests/cases/directory/ldap.hap#L7) · [Unescape](../../library/tests/cases/directory/ldap.hap#L7) · [Parent](../../library/tests/cases/directory/ldap.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.dn.Parse word` | B | `pure` | Parse a complete RFC 4514 distinguished name into a leaf-first dn of boxed relative names with type, binary value and ber fields. The empty string denotes the root. |
| `std.ldap.dn.Format dn` | B | `pure` | Produce formatted RFC 4514 text from a leaf-first dn. Require parsing the result to reproduce the original relative names, types and bytes. |
| `std.ldap.dn.Escape data` | B | `pure` | Quote one literal attribute value supplied as bytes. Preserve printable ASCII where allowed, escape edge spaces and a leading #, and hex-encode nonprintable or non-ASCII octets. |
| `std.ldap.dn.Unescape word` | B | `pure` | Read an escaped DN string value into bytes. Return invalid for reserved literals and malformed escapes. A leading unquoted # belongs to DN parsing. |
| `std.ldap.dn.Parent word` | B | `pure` | Drop the first relative name from a DN text. Return formatted parent text, absent for the root or invalid for malformed input. |

## std.ldap.filter

[Source](../../library/packages/directory/ldap/syntax/ldapfilter.hap)

Examples · [Parse](../../library/tests/cases/directory/ldap.hap#L13) · [Format](../../library/tests/cases/directory/ldap.hap#L14) · [Escape](../../library/tests/cases/directory/ldap.hap#L16) · [Encode](../../library/tests/cases/directory/ldap.hap#L15) · [Decode](../../library/tests/cases/directory/ldap.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.filter.Parse word` | B | `pure` | Parse one complete RFC 4515 expression into a filter tree. Preserve assertion values as bytes and reject trailing input and depth above 64. |
| `std.ldap.filter.Format tree` | B | `pure` | Serialize a decoded tree to formatted text, escaping assertion bytes. Reparse to verify that the same assertions and grouping survive. |
| `std.ldap.filter.Escape data` | B | `pure` | Quote assertion bytes as RFC 4515 text. A literal asterisk becomes a hex escape so it cannot change the filter into a substring test. |
| `std.ldap.filter.Encode word` | B | `pure` | Encode one complete RFC 4515 filter text as a BER Filter. Return bytes or invalid. The input bound is 16 MiB and the root has depth zero. |
| `std.ldap.filter.Decode data` | B | `pure` | Read a single definite-length BER Filter into a filter tree. Reject unsupported tags, extra bytes and children beyond depth 64. |

## std.ldap.ldif

[Source](../../library/packages/directory/ldap/ldif/ldif.hap)

Examples · [Parse](../../library/tests/cases/directory/ldap.hap#L76) · [Format](../../library/tests/cases/directory/ldap.hap#L80) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.ldif.Parse word` | B | `pure` | Read LDIF text using LF or CRLF and optional version 1. Return boxed records or the first invalid or external result. External URLs are never opened. |
| `std.ldap.ldif.Format entries` | B | `pure` | Write boxed entries or change records as version 1 LDIF with Base64 for unsafe values, CRLF endings and 76-byte physical lines. Reject empty or mixed batches. |

## std.ldap.match

[Source](../../library/packages/directory/ldap/schema/ldapmatch.hap)

Examples · [Prepare](../../library/tests/cases/directory/ldap.hap#L92) · [Valid](../../library/tests/cases/directory/ldap.hap#L96) · [Compare](../../library/tests/cases/directory/ldap.hap#L104) · [Evaluate](../../library/tests/cases/directory/ldap.hap#L109) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `mode std.ldap.match.Prepare word` | D | `pure` | Prepare a whole text under ignore, exact, numeric or telephone matching. Apply RFC 4518 mapping and space rules with the library NFKC tables. Return prepared text or invalid. |
| `syntax std.ldap.match.Valid raw` | D | `pure` | Check raw bytes against a named LDAP syntax or its OID. Unknown or unsupported syntax returns false. |
| `rule std.ldap.match.Compare pair` | D | `pure` | Apply the named rule or rule OID to left and right bytes. Return order or undefined. For equality rules only zero versus nonzero is meaningful. |
| `entry std.ldap.match.Evaluate filter` | D | `pure` | Apply a parsed filter tree to an entry. Return match with a flag or undefined. NOT preserves an undefined result. |

## std.ldap.schema

[Source](../../library/packages/directory/ldap/schema/ldapschema.hap)

Examples · [Description](../../library/tests/cases/directory/ldap.hap#L91) · [Attribute](../../library/tests/cases/directory/ldap.hap#L89) · [ObjectClass](../../library/tests/cases/directory/ldap.hap#L90) · [Definitions](../../library/tests/cases/directory/ldap.hap#L88) · [Validate](../../library/tests/cases/directory/ldap.hap#L101) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.schema.Description s` | D | `pure` | Parse an attribute type or numeric OID and its options. Return description with the original type and lowercase options. Reject duplicates regardless of case. |
| `std.ldap.schema.Attribute s` | D | `pure` | Resolve a description against the bundled attribute schema by ASCII name or OID. Return definition with inherited matching rules, absent or invalid. |
| `std.ldap.schema.ObjectClass s` | D | `pure` | Look up one standard class by ASCII descriptor or OID. Return definition with its superior, or absent when the class is unknown. |
| `std.ldap.schema.Definitions category` | D | `pure` | Return boxed definitions for attributes, classes, syntaxes or matching. Other category names return invalid. |
| `std.ldap.schema.Validate entry` | D | `pure` | Check a complete entry against the bundled schema, including class ancestry, required attributes, value constraints and leaf naming. Return valid with the structural class or a tagged failure. |

## std.ldap.url

[Source](../../library/packages/directory/ldap/url/ldapurl.hap)

Examples · [Parse](../../library/tests/cases/directory/ldap.hap#L50) · [Format](../../library/tests/cases/directory/ldap.hap#L52) · [Search](../../library/tests/cases/directory/ldap.hap#L53) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ldap.url.Parse word` | B | `pure` | Parse ldap or ldaps URL text. Split components before decoding escapes. Return url with a validated DN, attributes, scope, filter and extensions, or a tagged failure. |
| `std.ldap.url.Format url` | B | `pure` | Emit a parsed URL with explicit scope, filter and escaped UTF-8 fields. Return formatted text only if it reparses to the same URL. |
| `std.ldap.url.Search url` | B | `pure` | Build a search message from a parsed URL, defaulting the id to 1. Return unsupported for critical extensions. No authentication or connection occurs. |

## std.mail

[Source](../../library/packages/messaging/mail/message/mail.hap)

Examples · [Fields](../../library/tests/cases/messaging/mime.hap#L29) · [WriteFields](../../library/tests/cases/messaging/mime.hap#L36) · [Values](../../library/tests/cases/messaging/mime.hap#L30) · [Address](../../library/tests/cases/messaging/mime.hap#L24) · [Addresses](../../library/tests/cases/messaging/mime.hap#L26) · [Parse](../../library/tests/cases/messaging/mime.hap#L32) · [Write](../../library/tests/cases/messaging/mime.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.Fields data` | D | `pure` | Decode ordered fields without a terminating blank line. The header block is limited to 65536 octets and each physical line to 998. Repeated names are lowercased and retained in wire order. |
| `std.mail.WriteFields fields` | D | `pure` | Serialize ordered name/value pairs with no trailing CRLF. Fold on existing SP or HTAB, reject injected newlines and cap the result at 65536 octets. No individual line may exceed 998 octets. |
| `fields std.mail.Values key` | D | `pure` | Select a vector of values in wire order for a case-insensitive ASCII name. Return empty text vector when absent. Never join repeated fields. |
| `std.mail.Address input` | D | `pure` | Parse one UTF-8 mailbox. Preserve a quoted local part, literal domain and display spelling. Remove comments and surrounding SP or HTAB without joining separate atoms or folding case. |
| `std.mail.Addresses input` | D | `pure` | Parse a UTF-8 mailbox list or groups into boxed records with name and members. Ungrouped addresses use an empty name. Reject malformed or nested groups and comments deeper than 125 levels. |
| `std.mail.Parse data` | D | `pure` | Parse one complete message. Validate the date, sender cardinality, addresses and singleton headers, preserve body octets and report international header use. Header syntax errors are invalid. |
| `std.mail.Write message` | D | `pure` | Validate an ordered field vector before joining it with raw body octets. Write a CRLF blank line. The caller owns transfer encoding and envelope policy. |

## std.mail.aggregate

[Source](../../library/packages/messaging/mail/reports/aggregate.hap)

Examples · [Write](../../library/tests/cases/messaging/mailauth.hap#L93) · [Parse](../../library/tests/cases/messaging/mailauth.hap#L94) · [Compress](../../library/tests/cases/messaging/mailauth.hap#L104) · [Read](../../library/tests/cases/messaging/mailauth.hap#L109) · [Attachment](../../library/tests/cases/messaging/mailauth.hap#L105) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.aggregate.Write report` | D | `pure` | Escape every data field through the XML writer, then enforce the same constraints as Parse. |
| `std.mail.aggregate.Parse data` | D | `pure` | Project the report core by expanded XML names. Foreign extensions are ignored. |
| `std.mail.aggregate.Compress report` | D | `pure` | Gzip transport for application/gzip aggregate attachments. |
| `std.mail.aggregate.Read data` | D | `pure` | Bound concatenated gzip members by the XML reader's 16 MiB ceiling. |
| `receiver std.mail.aggregate.Attachment report` | D | `pure` | Construct a deterministic RFC 9990 subject and one attachment ready for mime.Multipart. |

## std.mail.authresults

[Source](../../library/packages/messaging/mail/authentication/authresults.hap)

Examples · [Parse](../../library/tests/cases/messaging/mailauth.hap#L53) · [Write](../../library/tests/cases/messaging/mailauth.hap#L59) · [Remove](../../library/tests/cases/messaging/mailauth.hap#L52) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.authresults.Parse value` | B | `pure` | Retain the order of methods and repeated properties. |
| `std.mail.authresults.Write results` | B | `pure` | Format an unfolded Authentication-Results value. Empty methods emit none. Reparse the result and reject changes to the service or methods. |
| `services std.mail.authresults.Remove fields` | B | `pure` | Drop local claims and malformed service identifiers at untrusted ingress. Preserve unrelated services and all other fields in their original order. |

## std.mail.dkim

[Source](../../library/packages/messaging/mail/authentication/dkim.hap)

Examples · [Query](../../library/tests/cases/messaging/mailauth.hap#L32) · [Key](../../library/tests/cases/messaging/mailauth.hap#L29) · [Body](../../library/tests/cases/messaging/mailauth.hap#L26) · [Sign](../../library/tests/cases/messaging/mailauth.hap#L35) · [Verify](../../library/tests/cases/messaging/mailauth.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `selector std.mail.dkim.Query domain` | D | `pure` | Normalize both DNS names independently. Reject a combined owner longer than 253 ASCII bytes including the _domainkey label. |
| `std.mail.dkim.Key txt` | D | `pure` | The selector RR contains an SPKI for RSA or a raw Ed25519 public key. |
| `mode std.mail.dkim.Body data` | D | `pure` | Canonicalize arbitrary body octets, including an unterminated final line. |
| `options std.mail.dkim.Sign data` | D | `pure` | Protect the entire body and 1 to 128 field names including From. Optional created and expires are unsigned Unix seconds (up to 12 digits). Return the DNS owner, field and complete message within the header limit. |
| `answer std.mail.dkim.Verify data` | D | `pure` | The resolver must bind its answer to the computed owner. Select signatures by occurrence. |

## std.mail.dmarc

[Source](../../library/packages/messaging/mail/authentication/dmarc.hap)

Examples · [Parse](../../library/tests/cases/messaging/mailauth.hap#L3) · [Queries](../../library/tests/cases/messaging/mailauth.hap#L5) · [Discover](../../library/tests/cases/messaging/mailauth.hap#L7) · [Evaluate](../../library/tests/cases/messaging/mailauth.hap#L10) · [Authorize](../../library/tests/cases/messaging/mailauth.hap#L13) · [Destinations](../../library/tests/cases/messaging/mailauth.hap#L154) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.dmarc.Parse txt` | D | `pure` | Ignore unknown extensions. Invalid dispositions can only request aggregate monitoring. |
| `std.mail.dmarc.Queries domain` | D | `pure` | The author is always queried first, then at most the rightmost seven parents. |
| `dns std.mail.dmarc.Discover author` | D | `pure` | Preserve the policy domain separately from the organizational domain. |
| `dns std.mail.dmarc.Evaluate event` | D | `pure` | Supply the MAIL FROM result and all DKIM assessments, never an untrusted header. |
| `dns std.mail.dmarc.Authorize pair` | D | `pure` | External destinations need an explicit DNS grant under their own domain. |
| `dns std.mail.dmarc.Destinations request` | D | `pure` | Resolve ordered mailto targets. Never follow a second delegation. |

## std.mail.failure

[Source](../../library/packages/messaging/mail/reports/failure.hap)

Examples · [Requested](../../library/tests/cases/messaging/mailauth.hap#L117) · [Write](../../library/tests/cases/messaging/mailauth.hap#L122) · [Parse](../../library/tests/cases/messaging/mailauth.hap#L123) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `policy std.mail.failure.Requested event` | D | `pure` | Honor failure options only for explicitly enabled, authorized destinations. |
| `std.mail.failure.Write report` | D | `pure` | Generate a headers-only report. Callers must deliberately supply the redacted fields. |
| `std.mail.failure.Parse data` | D | `pure` | Read ARF as MIME parts. Never interpret returned evidence as a trusted assessment. |

## std.mail.imap

[Source](../../library/packages/messaging/mail/clients/imap.hap)

Examples · [Command](../../library/tests/cases/messaging/clients.hap#L60) · [Read](../../library/tests/cases/messaging/clients.hap#L63) · [Start](../../library/tests/cases/messaging/clients.hap#L70) · [Send](../../library/tests/cases/messaging/clients.hap#L72) · [Receive](../../library/tests/cases/messaging/clients.hap#L71) · [Sequence](../../library/tests/cases/messaging/clients.hap#L56) · [Mailbox](../../library/tests/cases/messaging/clients.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.imap.Command spec` | B | `pure` | Build a tagged command up to 8192 octets. APPEND requires a NUL-free literal of at most 16 MiB. Send continuation only after the server invites it. |
| `std.mail.imap.Read data` | B | `pure` | Decode one response including up to 128 literals totalling 16 MiB. Only literal8 permits NUL. Keep unread bytes in reply.rest and return incomplete for a split line or payload. |
| `std.mail.imap.Start options` | B | `pure` | Initialize a connection with an optional verified implicit TLS session. |
| `state std.mail.imap.Send spec` | B | `pure` | Track one outstanding tagged operation, STARTTLS, IDLE and authentication. |
| `state std.mail.imap.Receive data` | B | `pure` | Match tagged replies, retain untagged mailbox updates and honor READ-ONLY. A continuation can supply bytes for APPEND or enter IDLE. Reject unmatched tags or expunges beyond the mailbox size. |
| `std.mail.imap.Sequence word` | B | `pure` | Read up to 64 KiB of sequence numbers and ranges. Return first and last without expanding ranges or reversing endpoints. Zero represents * and the saved search result $ returns saved. |
| `std.mail.imap.Mailbox name` | B | `pure` | Quote a UTF-8 mailbox directly. Only INBOX is case-insensitive. |

## std.mail.mediatype

[Source](../../library/packages/messaging/mail/mime/mediatype.hap)

Examples · [Parse](../../library/tests/cases/messaging/mime.hap#L20) · [Write](../../library/tests/cases/messaging/mime.hap#L21) · [Lookup](../../library/tests/cases/messaging/mime.hap#L2) · [Register](../../library/tests/cases/messaging/mime.hap#L9) · [Parameters](../../library/tests/cases/messaging/mime.hap#L14) · [FormatParameters](../../library/tests/cases/messaging/mime.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.mediatype.Parse word` | B | `pure` | Read a media type independently of whether it is registered. |
| `std.mail.mediatype.Write media` | B | `pure` | Write a Content-Type value without the field name. |
| `std.mail.mediatype.Lookup word` | B | `pure` | Look up the offline IANA record, registration tree, syntax suffix and charset. |
| `std.mail.mediatype.Register spec` | B | `pure` | Validate a local registration proposal without altering IANA data. |
| `std.mail.mediatype.Parameters word` | B | `pure` | Parse up to 1024 semicolon-separated pieces. Order continuations before decoding their charset and language. Reject gaps, duplicate keys and invalid escapes. |
| `std.mail.mediatype.FormatParameters params` | B | `pure` | Emit one string of at most 1024 parameter pieces. Quote ASCII values when needed and split extended UTF-8 without dividing percent triplets. Do not include an initial semicolon. |

## std.mail.mime

[Source](../../library/packages/messaging/mail/mime/mime.hap)

Examples · [Encode](../../library/tests/cases/messaging/mime.hap#L41) · [Decode](../../library/tests/cases/messaging/mime.hap#L42) · [EncodeWord](../../library/tests/cases/messaging/mime.hap#L48) · [DecodeWords](../../library/tests/cases/messaging/mime.hap#L46) · [Parse](../../library/tests/cases/messaging/mime.hap#L58) · [Write](../../library/tests/cases/messaging/mime.hap#L58) · [Multipart](../../library/tests/cases/messaging/mime.hap#L54) · [Parts](../../library/tests/cases/messaging/mime.hap#L55) · [Text](../../library/tests/cases/messaging/mime.hap#L56) · [Flowed](../../library/tests/cases/messaging/mime.hap#L65) · [Unflow](../../library/tests/cases/messaging/mime.hap#L66) · [Fragment](../../library/tests/cases/messaging/mime.hap#L67) · [Disposition](../../library/tests/cases/messaging/mime.hap#L70) · [Check](../../library/tests/cases/messaging/mime.hap#L60) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `encoding std.mail.mime.Encode data` | D | `pure` | Encode octets as binary, 7bit, 8bit, base64 or quoted-printable. Check CRLF and 998-octet limits on line-oriented identity encodings. Preserve hard CRLF when wrapping transfer encodings at 76. |
| `encoding std.mail.mime.Decode data` | D | `pure` | Decode a transfer body. Check line limits and escapes for quoted-printable. Ignore non-alphabet MIME base64 transport noise. Return unsupported for unknown encodings. |
| `scheme std.mail.mime.EncodeWord word` | D | `pure` | Use B or Q to encode printable UTF-8 into one or more words of at most 75 ASCII octets. Keep each Unicode scalar inside one word. |
| `std.mail.mime.DecodeWords word` | D | `pure` | Decode B and Q words in an unfolded header value. Drop intervening whitespace only between adjacent encoded words. Reject invalid transfer data or decoded field controls. |
| `std.mail.mime.Parse data` | D | `pure` | Parse a single entity. Multipart children and embedded messages are opened explicitly. |
| `std.mail.mime.Write entity` | D | `pure` | Serialize fields and decoded body bytes, applying the declared transfer encoding. Limit the complete entity to 32 MiB. |
| `boundary std.mail.mime.Multipart children` | D | `pure` | Serialize one to 1,024 boxed entities under a collision-free MIME boundary. Limit the whole body including the closing line to 32 MiB. |
| `boundary std.mail.mime.Parts data` | D | `pure` | Open up to 1,024 child entities from one multipart level. Ignore preamble, epilogue, transport padding and delimiter-like payload. Preserve binary bodies. Return limit for more than 32 MiB of input. |
| `std.mail.mime.Text entity` | D | `pure` | Interpret a decoded text entity using its declared charset and optional flowed format. |
| `std.mail.mime.Flowed spec` | D | `pure` | Wrap text/plain content at a chosen byte width with space stuffing. |
| `std.mail.mime.Unflow spec` | D | `pure` | Recover logical lines using quote depth and DelSp. |
| `word std.mail.mime.Fragment selector` | D | `pure` | Match optional integrity hints against the complete decoded text entity. MD5 is the legacy RFC 5147 fingerprint and authenticates no sender. |
| `std.mail.mime.Disposition data` | D | `pure` | Read the machine-readable fields of a disposition notification. |
| `std.mail.mime.Check data` | D | `pure` | Validate a MIME 1.0 Internet message and at most 1024 descendants, 32 levels deep and 64 MiB decoded. Return the root and direct children. No attachment is opened or executed. |

## std.mail.mtasts

[Source](../../library/packages/messaging/mail/clients/mtasts.hap)

Examples · [Discover](../../library/tests/cases/messaging/mailauth.hap#L78) · [Parse](../../library/tests/cases/messaging/clients.hap#L235) · [Apply](../../library/tests/cases/messaging/clients.hap#L238) · [Refresh](../../library/tests/cases/messaging/mailauth.hap#L84) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.mtasts.Discover domain` | B | `pure` | Derive the TXT owner and the fixed HTTPS policy URL from the destination. |
| `std.mail.mtasts.Parse input` | B | `pure` | Validate one STSv1 TXT record and a UTF-8 policy up to 64 KiB. Check the id, mode, MX patterns and max_age up to 31557600 seconds. Unknown well-formed extension fields are ignored. |
| `policy std.mail.mtasts.Apply delivery` | B | `pure` | The wildcard replaces precisely one label. Certificate validation is supplied by TLS. |
| `cache std.mail.mtasts.Refresh fetch` | B | `pure` | Only a freshly validated HTTPS response can replace a live cached policy. |

## std.mail.pop3

[Source](../../library/packages/messaging/mail/clients/pop3.hap)

Examples · [Command](../../library/tests/cases/messaging/clients.hap#L87) · [Read](../../library/tests/cases/messaging/clients.hap#L88) · [Start](../../library/tests/cases/messaging/clients.hap#L90) · [Send](../../library/tests/cases/messaging/clients.hap#L92) · [Receive](../../library/tests/cases/messaging/clients.hap#L90) · [Discover](../../library/tests/cases/messaging/clients.hap#L86) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.pop3.Command spec` | B | `pure` | Format POP3 commands with checked message numbers and optional TOP counts. |
| `multi std.mail.pop3.Read data` | B | `pure` | Read one +OK or -ERR reply and preserve rest. With multi true, an OK requires a complete dot-terminated block. Unstuff it and retain CRLF in the body. |
| `std.mail.pop3.Start options` | B | `pure` | Begin an authorization session. Supply verified TLS evidence for port 995. |
| `state std.mail.pop3.Send spec` | B | `pure` | Sequence requests. Credentials are only permitted on verified TLS connections. |
| `state std.mail.pop3.Receive data` | B | `pure` | Apply CAPA, login and deletion state. QUIT in transaction enters UPDATE. |
| `std.mail.pop3.Discover answers` | B | `pure` | Prefer eligible implicit TLS SRV records. Filter unavailable targets and invalid priorities or ports and return records sorted by priority. The caller chooses between equal priorities. |

## std.mail.smtp

[Source](../../library/packages/messaging/mail/clients/smtp.hap)

Examples · [Reply](../../library/tests/cases/messaging/clients.hap#L2) · [Command](../../library/tests/cases/messaging/clients.hap#L7) · [Data](../../library/tests/cases/messaging/clients.hap#L14) · [Unstuff](../../library/tests/cases/messaging/clients.hap#L16) · [Start](../../library/tests/cases/messaging/clients.hap#L6) · [Send](../../library/tests/cases/messaging/clients.hap#L23) · [Receive](../../library/tests/cases/messaging/clients.hap#L6) · [Secured](../../library/tests/cases/messaging/clients.hap#L26) · [AuthStatus](../../library/tests/cases/messaging/mailauth.hap#L75) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.smtp.Reply data` | D | `pure` | Read up to 1000 lines of one reply code. Check 512 octets per line including CRLF. Return lines, code, transient, permanent and rest. |
| `std.mail.smtp.Command spec` | D | `pure` | Format a command with envelope addresses separate from mail header fields. |
| `std.mail.smtp.Data bytes` | D | `pure` | Dot-stuff a NUL-free message with CRLF lines up to 998 octets. Add a missing final CRLF before the terminator. An empty input emits the terminator alone. |
| `std.mail.smtp.Unstuff data` | D | `pure` | Decode a dot-terminated block into bytes and rest. Preserve final CRLF. Return incomplete for a missing terminator or invalid for malformed transparency, NUL or line breaks. |
| `std.mail.smtp.Start options` | D | `pure` | Start a client transaction. An implicit TLS peer must be verified before greeting. |
| `state std.mail.smtp.Send spec` | D | `pure` | Sequence a command or message body without opening a network connection. |
| `state std.mail.smtp.Receive data` | D | `pure` | Consume one response, including RFC 7504 service and domain refusal codes. |
| `state std.mail.smtp.Secured tls` | D | `pure` | Commit verified TLS and discard all capabilities learned before STARTTLS. |
| `std.mail.smtp.AuthStatus code` | B | `pure` | Map an RFC 7372 enhanced authentication status to its SMTP reply. |

## std.mail.spf

[Source](../../library/packages/messaging/mail/authentication/spf.hap)

Examples · [Parse](../../library/tests/cases/messaging/mailauth.hap#L17) · [Evaluate](../../library/tests/cases/messaging/mailauth.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.spf.Parse word` | B | `pure` | Parse the entire record before evaluating even an unconditional match. |
| `dns std.mail.spf.Evaluate event` | B | `pure` | Maintain a single evaluation budget across include and redirect frames. |

## std.mail.submission

[Source](../../library/packages/messaging/mail/clients/submission.hap)

Examples · [Plan](../../library/tests/cases/messaging/clients.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.submission.Plan service` | B | `pure` | Select a submission, IMAP or POP3 SRV service. Return the default port, required TLS mode, minimum version and hostname verification policy. Unknown names return unsupported. |

## std.mail.tlsrpt

[Source](../../library/packages/messaging/mail/reports/tlsrpt.hap)

Examples · [Record](../../library/tests/cases/messaging/mailauth.hap#L127) · [Write](../../library/tests/cases/messaging/mailauth.hap#L131) · [Parse](../../library/tests/cases/messaging/mailauth.hap#L132) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.tlsrpt.Record txt` | D | `pure` | Parse the TXT payload at _smtp._tls.<domain>. |
| `std.mail.tlsrpt.Write report` | D | `pure` | Encode per-policy counts and failure categories with RFC 8460 wire names. |
| `std.mail.tlsrpt.Parse data` | D | `pure` | Validate a TLS report and retain JSON cursors for optional detail and extension fields. |

## std.mail.unsubscribe

[Source](../../library/packages/messaging/mail/authentication/unsubscribe.hap)

Examples · [Fields](../../library/tests/cases/messaging/mailauth.hap#L64) · [Request](../../library/tests/cases/messaging/mailauth.hap#L67) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.mail.unsubscribe.Fields uri` | D | `pure` | Create List-Unsubscribe and List-Unsubscribe-Post for an HTTPS URI with a host and no userinfo or fragment. Sign both fields together. |
| `approval std.mail.unsubscribe.Request fields` | D | `pure` | Require evidence for both unique fields and explicit user consent. |

## std.math

[Source](../../library/packages/math/functions/math.hap)

Examples · [Sin](../../library/tests/cases/math/autodiff.hap#L29) · [Cos](../../library/tests/cases/math/autodiff.hap#L30) · [Tan](../../library/tests/cases/math/numbers.hap#L148) · [Atan2](../../library/tests/cases/math/numbers.hap#L149) · [SinCos](../../library/tests/cases/math/numbers.hap#L150) · [Expm1](../../library/tests/cases/math/numbers.hap#L153) · [Log1p](../../library/tests/cases/math/numbers.hap#L154) · [Hypot](../../library/tests/cases/math/numbers.hap#L151) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.Sin x` | B | `pure` | Return the sine of a binary32 angle in radians. |
| `std.math.Sin x` | B | `pure` | Return the sine of a binary64 angle in radians. |
| `std.math.Cos x` | B | `pure` | Return the cosine of a binary32 angle in radians. |
| `std.math.Cos x` | B | `pure` | Return the cosine of a binary64 angle in radians. |
| `std.math.Tan x` | B | `pure` | Return the tangent of a binary32 angle in radians. |
| `std.math.Tan x` | B | `pure` | Return the tangent of a binary64 angle in radians. |
| `y std.math.Atan2 x` | B | `pure` | Return the angle of (x,y) in radians. The left argument is y. |
| `y std.math.Atan2 x` | B | `pure` | Return the angle of (x,y) in radians. The left argument is y. |
| `std.math.SinCos x` | B | `pure` | Return sin and cos in the binary32 or binary64 width of angle x in radians. Preserve the sign of a zero sine. Infinite inputs give two NaNs. Large angles share one high-precision range reduction. |
| `std.math.SinCos x` | B | `pure` | Return both sine and cosine of a binary64 angle in radians. Signed zero is retained by the sine. Infinite inputs give two NaNs. |
| `std.math.Expm1 x` | B | `pure` | Compute exp(x) - 1 at binary32 precision, keeping the small residual near zero. |
| `std.math.Expm1 x` | B | `pure` | Compute exp(x) - 1 at binary64 precision, keeping the small residual near zero. |
| `std.math.Log1p x` | B | `pure` | Compute ln(1+x) at binary32 precision with a centered mantissa. |
| `std.math.Log1p x` | B | `pure` | Compute ln(1+x) at binary64 precision with a centered mantissa. |
| `x std.math.Hypot y` | B | `pure` | Compute the hypotenuse of two binary32 components, scaling by powers of two. |
| `x std.math.Hypot y` | B | `pure` | Compute the hypotenuse of two binary64 components, scaling by powers of two. |

## std.math.autodiff

[Source](../../library/packages/math/calculus/autodiff.hap)

Examples · [Linearize](../../library/tests/cases/math/autodiff.hap#L62) · [JVP](../../library/tests/cases/math/autodiff.hap#L16) · [VJP](../../library/tests/cases/math/autodiff.hap#L17) · [Gradient](../../library/tests/cases/math/autodiff.hap#L21) · [Jacobian](../../library/tests/cases/math/autodiff.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.autodiff.Linearize p` | B | `pure` | Capture one evaluation and its local partials. Each invocation allocates fresh tangent or adjoint slots, so seed vectors can be reused in any order. |
| `p std.math.autodiff.JVP tangent` | B | `pure` | Compute a directional derivative and the primal outputs in one call. |
| `p std.math.autodiff.VJP weights` | B | `pure` | Reverse accumulation produces a weighted sum of Jacobian rows. |
| `std.math.autodiff.Gradient p` | B | `pure` | Return the scalar output and its gradient in x order for one selected output of the computation graph. Repeated inputs accumulate contributions. Bad shapes or references return invalid and nonfinite values are reported separately. |
| `std.math.autodiff.Jacobian p` | B | `pure` | Reuse the primal evaluation for every row of the output-by-input Jacobian. |

## std.math.combinatorics

[Source](../../library/packages/core/algorithms/counting.hap)

Examples · [Factorial](../../library/tests/cases/math/functions.hap#L28) · [Binomial](../../library/tests/cases/core/algorithms.hap#L121) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.combinatorics.Factorial n` | B | `pure` | Return the exact factorial of n. Zero gives one. Negative n fails. |
| `n std.math.combinatorics.Binomial k` | B | `pure` | Return the exact number of ways to choose k of n positions. Negative n or k, or a k greater than n, gives zero. |

## std.math.complex

[Source](../../library/packages/math/functions/complex.hap)

Examples · [Add](../../library/tests/cases/math/functions.hap#L7) · [Multiply](../../library/tests/cases/math/functions.hap#L8) · [Divide](../../library/tests/cases/math/functions.hap#L9) · [Conjugate](../../library/tests/cases/math/functions.hap#L7) · [Polar](../../library/tests/cases/math/functions.hap#L4) · [Rectangular](../../library/tests/cases/math/functions.hap#L6) · [Exp](../../library/tests/cases/math/functions.hap#L10) · [Log](../../library/tests/cases/math/functions.hap#L10) · [Sqrt](../../library/tests/cases/math/functions.hap#L11) · [Sin](../../library/tests/cases/math/functions.hap#L16) · [Cos](../../library/tests/cases/math/functions.hap#L17) · [Power](../../library/tests/cases/math/functions.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `a std.math.complex.Add b` | B | `pure` | Add rectangular components, including equal-shaped component arrays. |
| `a std.math.complex.Multiply b` | B | `pure` | Return the rectangular product of two re and im pairs. Array components multiply element by element with ordinary array agreement. |
| `a std.math.complex.Divide b` | B | `pure` | Divide two rectangular binary64 scalars. Return quotient with re and im, or zero for a zero divisor. Scale by the largest divisor component before forming its squared norm. |
| `std.math.complex.Conjugate z` | B | `pure` | Return a rectangular value with re unchanged and im negated. Component arrays retain shape and the sign of an imaginary zero is reversed. |
| `std.math.complex.Polar z` | B | `pure` | Magnitude and principal argument in radians. |
| `std.math.complex.Rectangular p` | B | `pure` | Convert a radius and angle in radians to Cartesian components. |
| `std.math.complex.Exp z` | B | `pure` | Return re and im for the exponential of a rectangular binary64 scalar. Its modulus is exp(re) and its angle is im in radians. |
| `std.math.complex.Log z` | B | `pure` | Principal logarithm using the signed angle on the branch cut. |
| `std.math.complex.Sqrt z` | B | `pure` | Principal square root with the sign of the imaginary component. |
| `std.math.complex.Sin z` | B | `pure` | Return re and im for the sine of a rectangular binary64 argument in radians. A real argument has zero imaginary sine. |
| `std.math.complex.Cos z` | B | `pure` | Return re and im for the cosine of a rectangular binary64 argument in radians, using the same real sine and cosine kernels as Sin. |
| `z std.math.complex.Power w` | B | `pure` | Compute the principal complex power of z by w using the principal logarithm. A zero exponent gives 1 even for zero base. A positive real exponent maps zero to zero. |

## std.math.constraint

[Source](../../library/packages/math/programming/constraint.hap)

Examples · [Solve](../../library/tests/cases/math/exact-methods.hap#L64) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.constraint.Solve p` | B | `pure` | Search boxed integer domains in order. The accept predicate sees the empty prefix and each attempted extension. Return the first solution and visited count, infeasible or limit. At most 256 domains and a budget of 0 through 10,000,000 attempts are valid. |

## std.math.decimal

[Source](../../library/packages/math/arithmetic/fixeddecimal.hap)

Examples · [Quantize](../../library/tests/cases/math/exact-methods.hap#L13) · [Calculate](../../library/tests/cases/math/exact-methods.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `context std.math.decimal.Quantize x` | B | `pure` | Round an integer or rational to 0 through 10,000 decimal places. The context supplies scale and mode (floor, ceiling, towardZero or nearestEven). Return rounded with value, coefficient, quantum and signed error, or invalid or range. |
| `context std.math.decimal.Calculate p` | B | `pure` | Compute left op right exactly, then Quantize once at the context scale. Choose +, -, × or ÷. A zero divisor returns divisionByZero before rounding. |

## std.math.differentiate

[Source](../../library/packages/math/calculus/differentiate.hap)

Examples · [Derivative](../../library/tests/cases/math/calculus.hap#L13) · [Jacobian](../../library/tests/cases/math/calculus.hap#L15) · [Hessian](../../library/tests/cases/math/calculus.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.differentiate.Derivative p` | B | `pure` | Evaluate the scalar function f at x plus and minus step. Return the central derivative or invalid for a nonpositive or nonfinite binary64 step. |
| `std.math.differentiate.Jacobian p` | B | `pure` | Return the output-by-input Jacobian from two calls of f per input coordinate. Supply a nonempty vector x and a positive step whose doubled value is finite. Invalid settings return invalid. |
| `std.math.differentiate.Hessian p` | B | `pure` | Return the symmetric matrix of second derivatives for a scalar f on a nonempty vector x. Mixed entries reuse four evaluations per coordinate pair. Return invalid if step or the squared stencil scale is unusable. |

## std.math.distribution

[Source](../../library/packages/math/statistics/distribution.hap)

Examples · [PDF](../../library/tests/cases/math/probability.hap#L32) · [CDF](../../library/tests/cases/math/probability.hap#L29) · [Quantile](../../library/tests/cases/math/probability.hap#L31) · [Sample](../../library/tests/cases/math/probability.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `d std.math.distribution.PDF value` | B | `pure` | Evaluate the density of normal, uniform or exponential laws, or the point mass of Poisson or binomial laws. Return pdf, invalid for nonfinite observations or invalid parameters, or a numeric packing error. |
| `d std.math.distribution.CDF value` | B | `pure` | Cumulative probability, including an observation on a discrete atom. |
| `d std.math.distribution.Quantile p` | B | `pure` | Compute the generalized inverse at probability p from 0 through 1. Return quantile, unbounded with the endpoint sign for infinite tails or invalid for an unknown law, illegal parameters or a bad probability. |
| `state std.math.distribution.Sample p` | B | `pure` | Draw count values in order from a validated law and return values and next. Use a nonnegative integer count within the stream budget. Zero consumes nothing. Invalid laws and counts return invalid. |

## std.math.fft

[Source](../../library/packages/math/signals/fft.hap)

Examples · [Forward](../../library/tests/cases/math/scientific-workflows.hap#L39) · [Inverse](../../library/tests/cases/math/scientific-workflows.hap#L41) · [Real](../../library/tests/cases/math/transforms.hap#L5) · [Restore](../../library/tests/cases/math/scientific-workflows.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.fft.Forward z` | B | `pure` | Return spectrum with re and im arrays, unnormalized with a negative sign over every axis. Unequal component shapes, scalars and empty axes return invalid. Work is O(n log n) per power-of-two line and O(n²) at odd lengths. |
| `std.math.fft.Inverse z` | B | `pure` | Transform equal-shaped nonempty re and im arrays with positive sign. Divide both signal components by total cell count. Shape errors return invalid as for Forward. |
| `std.math.fft.Real xs` | B | `pure` | Pack a nonempty binary64 vector from DC through bin floor(n/2). The packed record holds re, im and original length. Other ranks or an empty vector return invalid. |
| `std.math.fft.Restore p` | B | `pure` | Reconstruct the real values from packed re, im and length using Hermitian symmetry. Return invalid for bad sizes or nonzero imaginary DC or Nyquist components. |

## std.math.finiteelement

[Source](../../library/packages/math/calculus/finiteelement.hap)

Examples · [Poisson](../../library/tests/cases/math/calculus.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.finiteelement.Poisson p` | B | `pure` | Solve the one-dimensional Dirichlet problem for strictly increasing nodes, endpoint pair ends and one positive conductivity and constant source per element. Return values including both ends or invalid, nonfinite or singular. Allow 1 through 100,000 interior nodes. |

## std.math.geometry

[Source](../../library/packages/math/algebra/geometry.hap)

Examples · [Cross](../../library/tests/cases/math/measurement.hap#L7) · [Normalize](../../library/tests/cases/math/measurement.hap#L8) · [Plane](../../library/tests/cases/math/measurement.hap#L9) · [Intersect](../../library/tests/cases/math/measurement.hap#L10) · [Transform](../../library/tests/cases/math/measurement.hap#L14) · [Hull](../../library/tests/cases/math/planar.hap#L3) · [Delaunay](../../library/tests/cases/math/planar.hap#L11) · [Voronoi](../../library/tests/cases/math/planar.hap#L23) · [Bounds](../../library/tests/cases/math/planar.hap#L24) · [Clip](../../library/tests/cases/math/planar.hap#L26) · [Contains](../../library/tests/cases/math/planar.hap#L5) · [Ray](../../library/tests/cases/math/planar.hap#L35) · [Overlap](../../library/tests/cases/math/planar.hap#L39) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `a std.math.geometry.Cross b` | B | `pure` | Return vector for the right-handed cross product of two length-three vectors. Other shapes return invalid. |
| `std.math.geometry.Normalize v` | B | `pure` | Return a unit vector using a scaled norm so intermediate squares cannot overflow. A zero vector returns degenerate. Input must be a nonempty finite binary64 vector. |
| `std.math.geometry.Plane p` | B | `pure` | Construct a unit-normal plane from three ordered noncollinear points. |
| `plane std.math.geometry.Intersect line` | B | `pure` | Intersect an infinite line and a plane, distinguishing coincident lines. |
| `p std.math.geometry.Transform point` | B | `pure` | Apply a linear transform and translation to a point. |
| `std.math.geometry.Hull matrix` | B | `pure` | Monotone chain. Collinear sides retain only extreme points. |
| `std.math.geometry.Delaunay matrix` | B | `pure` | Enumerate empty circumcircles for small exact site sets. On a cocircular tie lower the last lifted vertex symbolically, using the opposite signed area. |
| `std.math.geometry.Voronoi p` | B | `pure` | Intersect the supplied rectangular extent with each site's nearer half-planes. |
| `std.math.geometry.Bounds matrix` | B | `pure` | Closed axis-aligned bounding volume for a nonempty point matrix. |
| `subject std.math.geometry.Clip window` | B | `pure` | Sutherland-Hodgman clipping against a convex window supplied in either winding. |
| `polygon std.math.geometry.Contains point` | B | `pure` | Half-open parity crossings with an independent boundary test. |
| `box std.math.geometry.Ray ray` | B | `pure` | Slab intersection with t ≥ 0. Parallel directions never require a division. |
| `a std.math.geometry.Overlap b` | B | `pure` | Test two closed axis-aligned bounding boxes for intersection. Touching faces count as overlap. |

## std.math.integrate

[Source](../../library/packages/math/calculus/integrate.hap)

Examples · [Trapezoid](../../library/tests/cases/math/calculus.hap#L12) · [Simpson](../../library/tests/cases/math/calculus.hap#L9) · [Adaptive](../../library/tests/cases/math/calculus.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.integrate.Trapezoid p` | B | `pure` | Integrate corresponding binary64 x and y vectors by the composite trapezoid rule. Return integral or invalid for unequal lengths, fewer than two nodes or widths that are nonpositive or nonfinite. |
| `std.math.integrate.Simpson p` | B | `pure` | Evaluate f on steps + 1 evenly spaced points from a to b. The integer step count must be even and at least two or the result is invalid. The integral changes sign when the bounds are reversed. |
| `std.math.integrate.Adaptive p` | B | `pure` | Estimate the integral of f from a to b by recursive Simpson refinement. Supply a positive absolute tolerance and integer depth from 0 to 30. Return invalid for bad controls or unconverged with the unresolved midpoint at the depth limit. |

## std.math.interpolate

[Source](../../library/packages/math/calculus/interpolate.hap)

Examples · [Linear](../../library/tests/cases/math/calculus.hap#L36) · [Cubic](../../library/tests/cases/math/calculus.hap#L38) · [Spline](../../library/tests/cases/math/calculus.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `p std.math.interpolate.Linear t` | B | `pure` | Interpolate y at t on a strictly increasing binary64 knot vector x. Return value including both endpoint values, outside with t beyond the domain or invalid for a malformed mesh. |
| `p std.math.interpolate.Cubic t` | B | `pure` | Use one supplied slope per x and y knot for piecewise cubic Hermite interpolation at t. Return value, outside or invalid for a bad mesh or a mismatched slopes vector. |
| `p std.math.interpolate.Spline t` | B | `pure` | Interpolate y at t with zero curvature at both ends of a strictly increasing mesh x. Two knots yield a straight line. The tridiagonal solve uses linear storage. Return value, outside, invalid, singular or nonfinite. |

## std.math.interval

[Source](../../library/packages/math/arithmetic/interval.hap)

Examples · [Bounds](../../library/tests/cases/math/exact-methods.hap#L2) · [Calculate](../../library/tests/cases/math/exact-methods.hap#L4) · [Error](../../library/tests/cases/math/exact-methods.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.interval.Bounds p` | B | `pure` | Return the exact closed interval from center minus radius through center plus radius. A negative radius or an inexact operand returns invalid. |
| `op std.math.interval.Calculate p` | B | `pure` | Enclose left op right for two ordered exact low and high pairs. Accept +, -, × and ÷. Division by an interval containing zero returns divisionByZero. Malformed bounds or an unknown operator return invalid. |
| `a std.math.interval.Error estimate` | B | `pure` | Return the greatest absolute error bound for an exact estimate and closed low and high endpoints. Unordered bounds or an inexact scalar return invalid. |

## std.math.linalg

[Source](../../library/packages/math/algebra/linalg.hap)

Examples · [SolveTriangular](../../library/tests/cases/math/algebra.hap#L15) · [Solve](../../library/tests/cases/math/algebra.hap#L6) · [Factor](../../library/tests/cases/math/algebra.hap#L4) · [LeastSquares](../../library/tests/cases/math/algebra.hap#L24) · [Trace](../../library/tests/cases/math/decompositions.hap#L7) · [Determinant](../../library/tests/cases/math/decompositions.hap#L8) · [Inverse](../../library/tests/cases/math/decompositions.hap#L10) · [Power](../../library/tests/cases/math/decompositions.hap#L11) · [QR](../../library/tests/cases/math/decompositions.hap#L16) · [Cholesky](../../library/tests/cases/math/decompositions.hap#L18) · [Eigen](../../library/tests/cases/math/decompositions.hap#L21) · [SVD](../../library/tests/cases/math/decompositions.hap#L26) · [Pseudoinverse](../../library/tests/cases/math/decompositions.hap#L32) · [Rank](../../library/tests/cases/math/decompositions.hap#L30) · [Condition](../../library/tests/cases/math/decompositions.hap#L31) · [Norm](../../library/tests/cases/math/decompositions.hap#L34) · [Exponential](../../library/tests/cases/math/decompositions.hap#L38) · [Einsum](../../library/tests/cases/math/decompositions.hap#L42) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.linalg.SolveTriangular spec` | B | `pure` | Solve a square triangular system and report an incompatible dimension, a nonzero opposite triangle, or a failed solve. |
| `std.math.linalg.Solve spec` | B | `pure` | Solve the system described by a matrix and right-hand side, then report the solution and residual. |
| `std.math.linalg.Factor matrix` | B | `pure` | Factor a nonempty square matrix with partial row pivoting and report dimension, nonfinite, or singular inputs. |
| `std.math.linalg.LeastSquares spec` | B | `pure` | Fit a solution to the supplied rows and right-hand side. Floating inputs use Householder QR. |
| `std.math.linalg.Trace a` | B | `pure` | Sum a nonempty square diagonal without changing the arithmetic domain. |
| `std.math.linalg.Determinant a` | B | `pure` | The sign of a pivot permutation is the parity of its inversion count. |
| `std.math.linalg.Inverse a` | B | `pure` | Solve once per column of the identity with one pivoted factorization. |
| `a std.math.linalg.Power exponent` | B | `pure` | Repeated squaring supports negative powers through the inverse. |
| `std.math.linalg.QR a` | B | `pure` | Accumulate the Householder transforms on the identity to return full Q. |
| `std.math.linalg.Cholesky matrix` | B | `pure` | Lower Cholesky factor of a real symmetric positive definite matrix. |
| `std.math.linalg.Eigen a` | B | `pure` | Symmetric eigenproblem with orthonormal eigenvectors. |
| `std.math.linalg.SVD a` | B | `pure` | Economy factorization with descending singular values. |
| `std.math.linalg.Pseudoinverse a` | B | `pure` | Moore-Penrose inverse discarding numerical null directions. |
| `std.math.linalg.Rank a` | B | `pure` | Count singular values above the scale-dependent precision threshold. |
| `std.math.linalg.Condition a` | B | `pure` | Report the spectral condition number or numerical singularity. |
| `kind std.math.linalg.Norm a` | B | `pure` | Vector one, two and infinity norms or matrix induced and Frobenius norms. |
| `std.math.linalg.Exponential a` | B | `pure` | Matrix exponential by scaling and squaring. |
| `std.math.linalg.Einsum p` | B | `pure` | Einstein sum of two tensors. Repeated integer labels select diagonals. Labels absent from the output are summed, including one-sided reductions. |

## std.math.linearprogram

[Source](../../library/packages/math/programming/linearprogram.hap)

Examples · [Maximize](../../library/tests/cases/math/exact-methods.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.linearprogram.Maximize p` | B | `pure` | Maximize c·x with Ax ≤ b and x ≥ 0 using exact integer or rational inputs a, b and c. Return maximum with x, value and pivots, or invalid, infeasible, unbounded or limit. The row and column counts sum to at most 512 and the pivot budget is 0 through 100,000. |

## std.math.montecarlo

[Source](../../library/packages/math/statistics/montecarlo.hap)

Examples · [Simulate](../../library/tests/cases/math/inference.hap#L51) · [Integrate](../../library/tests/cases/math/inference.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `state std.math.montecarlo.Simulate p` | B | `pure` | Draw count points of dimensions open-unit coordinates and apply trial to each row. Return estimate with mean, sample variance, standard error and next state. Require at least two trials and at most 4,194,304 draws. Report invalid, exhausted or nonfinite on failure. |
| `state std.math.montecarlo.Integrate p` | B | `pure` | Estimate the integral of f over the finite box from lower to upper. Require positive widths and the same count and draw limits as Simulate. Scale both the estimate and its standard error by volume. |

## std.math.number

[Source](../../library/packages/math/numbers/number.hap)

Examples · [Fma](../../library/tests/cases/math/numbers.hap#L9) · [Convert](../../library/tests/cases/core/hashing.hap#L66) · [Parse](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/settings.hap#L11) · [Round](../../library/tests/cases/math/numbers.hap#L4) · [Classify](../../library/tests/cases/formats/toml.hap#L55) · [Next](../../library/tests/cases/math/numbers.hap#L133) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.number.Fma d` | A | `pure` | Compute x times y plus add with one final rounding. Supply three f32 or three f64 scalars. |
| `target std.math.number.Convert x` | F | `pure` | Convert a numeric cell to a target form, distinguishing out-of-range, inexact, and nonfinite values. |
| `target std.math.number.Parse input` | F | `pure` | Read all of one ASCII decimal text or positional byte vector. Supply ℤ, a fixed integer form, f32 or f64 on the left. A leading minus is optional. Only floats accept a point or signed e/E exponent. Round once to the target width, ties to even. Return number, invalid for syntax, or range for overflow and nonzero input rounding to zero. |
| `"floor" std.math.number.Round q` | B | `pure` | Round an exact rational down to the greatest integer at or below it. |
| `"ceiling" std.math.number.Round q` | B | `pure` | Round an exact rational upward to the least integer greater than or equal to it. |
| `"towardZero" std.math.number.Round q` | B | `pure` | Round an exact rational toward zero by discarding its fractional part. |
| `"nearestAway" std.math.number.Round q` | B | `pure` | Round to the nearest integer, breaking exact ties away from zero. |
| `"nearestEven" std.math.number.Round q` | B | `pure` | Round an exact rational to the nearest integer, choosing the even integer at a tie. |
| `std.math.number.Classify x` | B | `pure` | Return the IEEE class of each f32 or f64 as text. Negative zero and negative infinity retain their sign. Both kinds of NaN give "nan". |
| `std.math.number.Classify x` | B | `pure` | Classify a binary64 value by its representation, including signed zero, subnormal numbers, infinities, and NaN. |
| `x std.math.number.Next y` | B | `pure` | Move x one representable step toward y at their shared f32 or f64 width. Equal zeros take the target sign. The first NaN keeps its sign and payload with the quiet bit set. |
| `x std.math.number.Next y` | B | `pure` | Step one binary64 value toward y. On equality return y, including its zero sign. When either input is NaN, quiet the first NaN in place. |

## std.math.numbertheory

[Source](../../library/packages/math/arithmetic/numbertheory.hap)

Examples · [Divisors](../../library/tests/cases/math/exact-methods.hap#L29) · [Totient](../../library/tests/cases/math/exact-methods.hap#L30) · [Mobius](../../library/tests/cases/math/exact-methods.hap#L31) · [GCD](../../library/tests/cases/math/exact-methods.hap#L26) · [LCM](../../library/tests/cases/math/exact-methods.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.numbertheory.Divisors n` | B | `pure` | List the positive divisors in increasing order without repeating a square root. Return invalid for n below 1 or limit above 10^12. The search examines at most floor(sqrt(n)) candidates. |
| `std.math.numbertheory.Totient n` | B | `pure` | Count the integers from 1 through n coprime to n. Return totient for exact n between 1 and 10^12, invalid below that range and limit above it. |
| `std.math.numbertheory.Mobius n` | B | `pure` | Return mobius for an integer from 1 through 10^12. A repeated prime factor gives zero. Otherwise the result is 1 for an even number of factors and −1 for odd. Return invalid below 1 and limit above the cap. |
| `a std.math.numbertheory.GCD b` | B | `pure` | Return the nonnegative greatest common divisor of two exact integers. Both inputs may be negative and GCD of two zeros is zero. |
| `a std.math.numbertheory.LCM b` | B | `pure` | Return the least nonnegative common multiple of two integers. Zero is absorbing. Division by their GCD precedes the multiplication. |

## std.math.ode

[Source](../../library/packages/math/calculus/ode.hap)

Examples · [Solve](../../library/tests/cases/math/calculus.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `method std.math.ode.Solve p` | B | `pure` | Advance y from a to b in a positive integer number of steps using euler or rk4 and a dyadic time f state callback. Return solution with times and values, including the initial state on the leading axis. Unknown methods and invalid counts return invalid. |

## std.math.optimize

[Source](../../library/packages/math/calculus/optimize.hap)

Examples · [Root](../../library/tests/cases/math/calculus.hap#L20) · [Minimize](../../library/tests/cases/math/calculus.hap#L22) · [Descent](../../library/tests/cases/math/calculus.hap#L24) · [Projected](../../library/tests/cases/math/calculus.hap#L76) · [LeastSquares](../../library/tests/cases/math/calculus.hap#L77) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.optimize.Root p` | B | `pure` | Bisect a continuous binary64 function f on [a,b]. Supply positive tolerance and a nonnegative integer limit. Return root, unbracketed, unconverged with the iteration count, nonfinite with the failing point or invalid. |
| `std.math.optimize.Minimize p` | B | `pure` | Find the location of a unimodal minimum on the finite interval [a,b] by golden-section search. Use f, positive tolerance and a nonnegative integer limit. Return minimum, invalid, nonfinite at a sample or unconverged at the budget. |
| `std.math.optimize.Descent p` | B | `pure` | Use gradient and f on a nonempty binary64 vector x with positive step and tolerance. Return minimum at a small gradient, invalid for bad settings or dimensions, stalled after 50 backtracks or unconverged at limit. |
| `std.math.optimize.Projected p` | B | `pure` | Clip gradient steps into the componentwise lower and upper bounds. Supply x, f, gradient, step, tolerance and an integer limit. Return minimum at a projected stationary point or invalid, stalled or unconverged. |
| `std.math.optimize.LeastSquares p` | B | `pure` | Fit a nonempty vector x using residual and jacobian callbacks. The Jacobian must have one row per residual and at least as many rows as columns. Return fit with x, squaredError and iterations. Report shape, linear solve, backtracking and budget failures. |

## std.math.pde

[Source](../../library/packages/math/calculus/pde.hap)

Examples · [Heat](../../library/tests/cases/math/scientific-identities.hap#L78) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.pde.Heat p` | B | `pure` | Evolve a binary64 vector of length at least three with fixed endpoints. Positive dx and dt and nonnegative diffusivity must give dt × diffusivity / dx² ≤ 0.5. Limit steps to 1,000,000 and step-cell pairs to 100,000,000. Return values, invalid, range, unstable or nonfinite. |

## std.math.polynomial

[Source](../../library/packages/math/calculus/polynomial.hap)

Examples · [Evaluate](../../library/tests/cases/math/calculus.hap#L32) · [Differentiate](../../library/tests/cases/math/calculus.hap#L33) · [Interpolate](../../library/tests/cases/math/calculus.hap#L31) · [Roots](../../library/tests/cases/math/calculus.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `coeff std.math.polynomial.Evaluate x` | B | `pure` | Evaluate nonempty ascending power coefficients at scalar or array x by Horner’s rule. An empty coefficient vector raises a fault. |
| `std.math.polynomial.Differentiate c` | B | `pure` | Differentiate a binary64 coefficient vector in ascending degree order. |
| `std.math.polynomial.Interpolate p` | B | `pure` | Build ascending binary64 coefficients through distinct x and y samples. Return coefficients, invalid for empty or unequal inputs, or duplicate for a repeated abscissa. |
| `std.math.polynomial.Roots c` | B | `pure` | Find the complex roots of ascending binary64 coefficients. A zero leading coefficient or degree below one returns invalid. A linear root is direct. Higher degrees use at most 200 simultaneous Durand-Kerner steps before unconverged. |

## std.math.precision

[Source](../../library/packages/math/arithmetic/precision.hap)

Examples · [Quantize](../../library/tests/cases/math/exact-methods.hap#L17) · [Calculate](../../library/tests/cases/math/exact-methods.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `context std.math.precision.Quantize x` | B | `pure` | Round an exact scalar to 2 through 65,536 significand bits using mode floor, ceiling, towardZero or nearestEven. Return rounded with value, coefficient, quantum and signed error. A carry renormalizes without an exponent limit. Invalid inputs return invalid or range. |
| `context std.math.precision.Calculate p` | B | `pure` | Apply op (+, -, × or ÷) to exact left and right, then Quantize at the selected bit width. A zero divisor returns divisionByZero before rounding. |

## std.math.quaternion

[Source](../../library/packages/math/algebra/quaternion.hap)

Examples · [AxisAngle](../../library/tests/cases/math/scientific-solvers.hap#L32) · [Slerp](../../library/tests/cases/math/scientific-solvers.hap#L33) · [Multiply](../../library/tests/cases/math/scientific-solvers.hap#L34) · [Transform](../../library/tests/cases/math/scientific-solvers.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.quaternion.AxisAngle p` | B | `pure` | Normalize the three-component axis and use angle in radians. Return rotation with the real component first, invalid for a bad shape or angle, or degenerate for a zero axis. |
| `std.math.quaternion.Slerp p` | B | `pure` | Interpolate normalized four-component rotations a and b along the shorter arc for t in [0,1]. Coincident and antipodal inputs represent one rotation. Return rotation, invalid for nonfinite or malformed input, or degenerate for a zero quaternion. |
| `a std.math.quaternion.Multiply b` | B | `pure` | Compute the Hamilton product of finite four-component vectors with the real part first. Return quaternion or invalid for a bad operand. For unit rotations b is applied first. |
| `q std.math.quaternion.Transform p` | B | `pure` | Rotate about the origin, then translate in world coordinates. |

## std.math.random

[Source](../../library/packages/math/random/random.hap)

Examples · [Seed](../../library/tests/cases/development/property-tests.hap#L1) · [Take](../../library/tests/cases/development/exploration.hap#L1) · [Split](../../library/tests/cases/development/property-tests.hap#L9) · [Choice](../../library/tests/cases/math/probability.hap#L7) · [Shuffle](../../library/tests/cases/math/probability.hap#L5) · [Sample](../../library/tests/cases/math/probability.hap#L8) · [Weighted](../../library/tests/cases/math/probability.hap#L9) · [Reservoir](../../library/tests/cases/math/reservoir.hap#L4) · [Feed](../../library/tests/cases/math/reservoir.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.random.Seed spec` | B | `pure` | Initialize version 1 of the deterministic generator with a seed in its admitted range. |
| `state std.math.random.Take n` | B | `pure` | Generate the requested number of deterministic samples and return the advanced state. |
| `state std.math.random.Split label` | B | `pure` | Derive a deterministic bounded substream from a nonnegative label. |
| `state std.math.random.Choice xs` | B | `pure` | Select one leading cell uniformly. Return value and next, invalid for an empty or oversized population, or exhausted if no acceptable draw remains. |
| `state std.math.random.Shuffle xs` | B | `pure` | Permute leading cells without replacement. Return values and next exactly as sampling the entire population. Empty input consumes no draws. Insufficient draw budget returns exhausted. |
| `state std.math.random.Sample p` | B | `pure` | Draw count leading cells from items without replacement in selection order. Return values and next. A noninteger count or one outside 0 through the item count returns invalid. Rejected draws count toward exhaustion. A zero count preserves the stream. |
| `state std.math.random.Weighted p` | B | `pure` | Choose a leading cell in proportion to nonnegative integer weights. Return value and next, exhausted or invalid. Weights must match the population and sum to between 1 and 2,147,483,646. Zero weight excludes a cell. |
| `state std.math.random.Reservoir capacity` | B | `pure` | Create a resumable reservoir backed by an explicit generator state. A zero-capacity reservoir counts items without consuming draws. |
| `reservoir std.math.random.Feed items` | B | `pure` | Feed a vector into Algorithm R. Every item after the initial fill draws from the full prefix, regardless of where a chunk starts. |

## std.math.sequence

[Source](../../library/packages/math/calculus/recurrences.hap)

Examples · [Recurrence](../../library/tests/cases/math/scientific-identities.hap#L81) · [Series](../../library/tests/cases/math/scientific-solvers.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.sequence.Recurrence p` | B | `pure` | Produce count values including the nonempty seed. Step receives the preceding seed-sized window in chronological order. Return invalid for an empty seed or an integer count outside 0 through 1,000,000. |
| `std.math.sequence.Series p` | B | `pure` | Sum through the first term within tolerance using Kahan compensation. The last term alone does not bound the tail of an arbitrary series. |

## std.math.signal

[Source](../../library/packages/math/signals/signal.hap)

Examples · [Convolve](../../library/tests/cases/math/transforms.hap#L22) · [Correlate](../../library/tests/cases/math/scientific-workflows.hap#L42) · [Autocorrelation](../../library/tests/cases/math/scientific-workflows.hap#L42) · [Filter](../../library/tests/cases/math/transforms.hap#L26) · [Smooth](../../library/tests/cases/math/scientific-workflows.hap#L43) · [Peaks](../../library/tests/cases/math/transforms.hap#L30) · [Resample](../../library/tests/cases/math/scientific-workflows.hap#L44) · [Window](../../library/tests/cases/math/transforms.hap#L33) · [Spectrum](../../library/tests/cases/math/transforms.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `a std.math.signal.Convolve b` | B | `pure` | Return the full linear convolution of two nonempty vectors, length m + n − 1. Treat samples outside each vector as zero. If either input is empty, return an empty vector. |
| `a std.math.signal.Correlate b` | B | `pure` | Compute full linear cross-correlation by reversing the right vector before convolution. Return an empty vector if either operand is empty. |
| `std.math.signal.Autocorrelation x` | B | `pure` | Unnormalized real autocorrelation at nonnegative lags. |
| `p std.math.signal.Filter x` | B | `pure` | Causal FIR or IIR with zero initial conditions and explicit denominator. |
| `radius std.math.signal.Smooth x` | B | `pure` | Center a moving mean on each sample, shrinking at both ends. |
| `std.math.signal.Peaks p` | B | `pure` | Strict interior maxima at or above the requested threshold. |
| `p std.math.signal.Resample x` | B | `pure` | Rational rate conversion using a Hann-tapered sinc low-pass kernel. Normalize the truncated kernel at the edges to preserve constant signals. |
| `name std.math.signal.Window n` | B | `pure` | Symmetric windows for finite blocks, with a unit singleton. |
| `p std.math.signal.Spectrum x` | B | `pure` | Compute a one-sided periodogram using positive sampling rate and a named window. Return spectrum with frequency and density, or invalid for a bad rate, window or zero window energy. DC and Nyquist bins are counted once. |

## std.math.sparse

[Source](../../library/packages/math/algebra/sparse.hap)

Examples · [FromEntries](../../library/tests/cases/math/compressed.hap#L2) · [Entries](../../library/tests/cases/math/sparse.hap#L6) · [Dense](../../library/tests/cases/math/compressed.hap#L24) · [Multiply](../../library/tests/cases/math/scientific-workflows.hap#L26) · [Transpose](../../library/tests/cases/math/compressed.hap#L10) · [Add](../../library/tests/cases/math/compressed.hap#L14) · [Compress](../../library/tests/cases/math/compressed.hap#L5) · [Expand](../../library/tests/cases/math/compressed.hap#L7) · [Cholesky](../../library/tests/cases/math/compressed.hap#L23) · [Iterate](../../library/tests/cases/math/compressed.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.sparse.FromEntries spec` | B | `pure` | Canonical row-major coordinates. Duplicate coordinates are rejected even if their values agree. Keep explicitly stored zeros observable. |
| `std.math.sparse.Entries matrix` | B | `pure` | Return the stored coordinate entries of a sparse matrix without expanding its fill value. |
| `std.math.sparse.Dense matrix` | B | `pure` | Expand stored entries and implicit fill values into a dense matrix when the cell count fits the matrix limit. |
| `matrix std.math.sparse.Multiply x` | B | `pure` | Multiply a sparse matrix by a vector or matrix with a compatible leading extent, subject to the result cell limit. |
| `std.math.sparse.Transpose m` | B | `pure` | Swap the COO axes and restore canonical entry order. |
| `a std.math.sparse.Add b` | B | `pure` | Align the union of stored positions and add implicit fills separately. |
| `format std.math.sparse.Compress m` | B | `pure` | Convert canonical coordinates to compressed rows or compressed columns. |
| `std.math.sparse.Expand c` | B | `pure` | Validate pointer endpoints and monotonicity before expanding indices. |
| `std.math.sparse.Cholesky m` | B | `pure` | Row-oriented sparse Cholesky with fill-in charged to the cell budget. |
| `method std.math.sparse.Iterate p` | B | `pure` | Conjugate gradients for SPD systems or diagonal Jacobi updates. The tolerance is an absolute Euclidean residual bound. |

## std.math.special

[Source](../../library/packages/math/functions/special.hap)

Examples · [LogGamma](../../library/tests/cases/math/functions.hap#L23) · [Gamma](../../library/tests/cases/math/functions.hap#L21) · [Beta](../../library/tests/cases/math/functions.hap#L25) · [Erf](../../library/tests/cases/math/functions.hap#L26) · [BesselJ](../../library/tests/cases/math/functions.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.special.LogGamma x` | B | `pure` | Return logGamma, the natural log of gamma at positive binary64 x. Return domain for nonpositive x. Shift small arguments before the Bernoulli expansion. |
| `std.math.special.Gamma x` | B | `pure` | Return gamma for a real binary64 argument. Report pole at zero or a negative integer and use reflection for other negative inputs. |
| `a std.math.special.Beta b` | B | `pure` | Return beta for two positive binary64 shape parameters via log gamma. Nonpositive parameters return domain. |
| `std.math.special.Erf x` | B | `pure` | Approximate the real error function at a binary64 argument with odd symmetry. Return the signed unit limit for magnitudes at least six. |
| `order std.math.special.BesselJ x` | B | `pure` | Return bessel for an integer order of magnitude at most 256 and a binary64 argument of magnitude at most 12. Return domain outside those limits. Negative orders use integer parity. |

## std.math.stats

[Source](../../library/packages/math/statistics/stats.hap)

Examples · [Mean](../../library/tests/cases/core/collections.hap#L88) · [Variance](../../library/tests/cases/core/collections.hap#L90) · [Quantile](../../library/tests/cases/core/collections.hap#L93) · [Median](../../library/tests/cases/core/collections.hap#L92) · [WeightedMean](../../library/tests/cases/math/statistics.hap#L51) · [Covariance](../../library/tests/cases/math/statistics.hap#L63) · [FitLine](../../library/tests/cases/math/statistics.hap#L67) · [RollingMean](../../library/tests/cases/math/statistics.hap#L4) · [Describe](../../library/tests/cases/math/statistics.hap#L79) · [StandardDeviation](../../library/tests/cases/math/probability.hap#L15) · [Correlation](../../library/tests/cases/math/probability.hap#L18) · [Mode](../../library/tests/cases/math/probability.hap#L14) · [Moments](../../library/tests/cases/math/probability.hap#L16) · [Outliers](../../library/tests/cases/math/probability.hap#L17) · [Regression](../../library/tests/cases/math/probability.hap#L23) · [PolynomialRegression](../../library/tests/cases/math/probability.hap#L24) · [MeanTest](../../library/tests/cases/math/probability.hap#L20) · [Confidence](../../library/tests/cases/math/probability.hap#L21) · [Bayes](../../library/tests/cases/math/inference.hap#L5) · [ANOVA](../../library/tests/cases/math/inference.hap#L14) · [ChiSquare](../../library/tests/cases/math/inference.hap#L18) · [MannWhitney](../../library/tests/cases/math/inference.hap#L24) · [KaplanMeier](../../library/tests/cases/math/inference.hap#L33) · [Density](../../library/tests/cases/math/inference.hap#L9) · [Adjust](../../library/tests/cases/math/inference.hap#L29) · [Bootstrap](../../library/tests/cases/math/inference.hap#L40) · [Permutation](../../library/tests/cases/math/inference.hap#L44) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.stats.Mean xs` | B | `pure` | Compute the exact arithmetic mean of a vector. Widen fixed integers before summing. An empty sample returns empty instead of dividing by zero. |
| `std.math.stats.Variance sample` | B | `pure` | Compute exact variance with a nonnegative integer correction. Optional frequencies count repetitions per item. Report insufficient when the total cannot cover the correction. |
| `p std.math.stats.Quantile xs` | B | `pure` | Find the linearly interpolated quantile of numeric items at a probability from zero through one. |
| `std.math.stats.Median xs` | B | `pure` | Return the midpoint quantile of the numeric items, or the empty alternative. |
| `std.math.stats.WeightedMean spec` | B | `pure` | Compute an exact weighted mean. Report the first negative weight or a zero total. |
| `std.math.stats.Covariance spec` | B | `pure` | Divide the centered cross product by count minus a nonnegative correction. |
| `std.math.stats.FitLine spec` | B | `pure` | Fit y = intercept + slope × x using exact centered sums. A constant x has no unique line. |
| `width std.math.stats.RollingMean xs` | B | `pure` | Compute the exact mean for each complete window, preserving the input axis. |
| `std.math.stats.Describe xs` | B | `pure` | Return a five-number summary, count, exact mean and population variance in one report. |
| `std.math.stats.StandardDeviation p` | B | `pure` | Standard deviation using an explicit nonnegative degrees-of-freedom correction. |
| `std.math.stats.Correlation a` | B | `pure` | Pearson correlation matrix with observations in rows. |
| `std.math.stats.Mode xs` | B | `pure` | Return all tied modes in order of first observation. |
| `std.math.stats.Moments xs` | B | `pure` | Population skewness and excess kurtosis of standardized data. |
| `std.math.stats.Outliers xs` | B | `pure` | Return indices beyond Tukey's 1.5 IQR fences for an exact sample. |
| `std.math.stats.Regression p` | B | `pure` | Fit a design matrix with caller-defined columns, including any intercept. |
| `std.math.stats.PolynomialRegression p` | B | `pure` | Build a Vandermonde design with an intercept and increasing powers. |
| `std.math.stats.MeanTest p` | B | `pure` | Two-sided z test for a mean with known population standard deviation. |
| `std.math.stats.Confidence p` | B | `pure` | Two-sided normal confidence interval with a known population deviation. |
| `std.math.stats.Bayes p` | B | `pure` | Posterior mass on a finite hypothesis space. Scale the log weights before summation. |
| `std.math.stats.ANOVA p` | B | `pure` | One-way fixed-effects ANOVA. The label vector permits unequal group sizes. |
| `std.math.stats.ChiSquare p` | B | `pure` | Pearson goodness of fit with fixed expected counts and matching totals. |
| `std.math.stats.MannWhitney p` | B | `pure` | Two-sided rank-sum test. Pool ties and correct the normal variance. |
| `std.math.stats.KaplanMeier p` | B | `pure` | Include censored observations in the risk set at their time, then remove them. |
| `std.math.stats.Density p` | B | `pure` | Evaluate a Gaussian kernel estimate at the supplied grid. |
| `method std.math.stats.Adjust values` | B | `pure` | Return adjusted probabilities in the original order, including tied values. |
| `state std.math.stats.Bootstrap p` | B | `pure` | Bootstrap any scalar statistic, sampling with replacement from an explicit stream. |
| `state std.math.stats.Permutation p` | B | `pure` | Randomization test of the absolute mean difference with the add-one correction. |

## std.math.symbolic

[Source](../../library/packages/math/calculus/symbolic.hap)

Examples · [Simplify](../../library/tests/cases/math/exact-methods.hap#L39) · [Differentiate](../../library/tests/cases/math/exact-methods.hap#L41) · [Evaluate](../../library/tests/cases/math/exact-methods.hap#L42) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.math.symbolic.Simplify node` | B | `pure` | Fold exact constant and variable nodes connected by +, - and ×. Return tree, invalid for a bad node or limit beyond depth 128 or 16,384 input nodes. |
| `name std.math.symbolic.Differentiate node` | B | `pure` | Differentiate an exact expression tree with respect to a nonempty variable name. Return a simplified derivative tree, invalid or limit as in Simplify. |
| `values std.math.symbolic.Evaluate node` | B | `pure` | Substitute an exact scalar from values for every variable and return value. Missing bindings return missing with the name. The same validity and traversal limits as Simplify apply. |

## std.math.timeseries

[Source](../../library/packages/math/statistics/timeseries.hap)

Examples · [Lag](../../library/tests/cases/math/probability.hap#L52) · [Lead](../../library/tests/cases/math/probability.hap#L53) · [Resample](../../library/tests/cases/math/probability.hap#L54) · [EMA](../../library/tests/cases/math/probability.hap#L55) · [ARIMA](../../library/tests/cases/math/inference.hap#L57) · [Kalman](../../library/tests/cases/math/inference.hap#L66) · [ChangePoint](../../library/tests/cases/math/inference.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `p std.math.timeseries.Lag xs` | B | `pure` | Shift a vector later by count and pad the start with fill. Return values of the original length or invalid for a noninteger count or one outside 0 through the vector length. |
| `p std.math.timeseries.Lead xs` | B | `pure` | Shift a vector earlier by count and pad the end with fill. Count must be an integer from zero through the vector length. Return values or invalid. |
| `width std.math.timeseries.Resample xs` | B | `pure` | Average consecutive, disjoint buckets of a positive integer width. Include the final partial bucket. Return values or invalid for a nonpositive width. |
| `alpha std.math.timeseries.EMA xs` | B | `pure` | Smooth the observations with weight alpha in (0,1] and the first observation as the initial value. Return values, preserving empty input, or invalid for a bad weight. |
| `std.math.timeseries.ARIMA p` | B | `pure` | Conditional ARIMA forecasts with known parameters. Use one optional seasonal difference in addition to the ordinary one. Future innovations have mean zero. |
| `std.math.timeseries.Kalman p` | B | `pure` | Scalar linear Gaussian state. Use the Joseph covariance update for roundoff safety. |
| `std.math.timeseries.ChangePoint p` | B | `pure` | Select the earliest best mean shift by reduction in within-segment squared error. |

## std.math.units

[Source](../../library/packages/math/measurement/units.hap)

Examples · [Quantity](../../library/tests/cases/math/measurement.hap#L17) · [Convert](../../library/tests/cases/math/measurement.hap#L18) · [Add](../../library/tests/cases/math/measurement.hap#L24) · [Multiply](../../library/tests/cases/math/measurement.hap#L23) · [Divide](../../library/tests/cases/math/measurement.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `symbol std.math.units.Quantity x` | B | `pure` | Convert a reading to a canonical value and a vector of SI exponents. |
| `q std.math.units.Convert symbol` | B | `pure` | Convert a canonical quantity to the requested unit symbol. Return value in target units, incompatible for mismatched dimensions or absent for an unknown symbol. Temperature offsets apply only at conversion boundaries. |
| `a std.math.units.Add b` | B | `pure` | Sum two canonical values and return a quantity with their dimensions. Mismatched dimension vectors return incompatible with the right operand’s dimensions. |
| `a std.math.units.Multiply b` | B | `pure` | Multiply the canonical values and add the dimension exponents. |
| `a std.math.units.Divide b` | B | `pure` | Subtract dimension exponents when dividing by a nonzero scalar quantity. |

## std.math.wavelet

[Source](../../library/packages/math/signals/wavelet.hap)

Examples · [Forward](../../library/tests/cases/math/scientific-workflows.hap#L48) · [Inverse](../../library/tests/cases/math/transforms.hap#L40) · [Denoise](../../library/tests/cases/math/scientific-workflows.hap#L45) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `levels std.math.wavelet.Forward x` | B | `pure` | Compute an orthonormal Haar transform for a nonempty vector with length divisible by 2 to the power levels. Accept 0 through 62 levels. Return transform with the approximation first, then coarse to fine details, or invalid. |
| `std.math.wavelet.Inverse p` | B | `pure` | Synthesize adjacent pairs from the packed Haar data and integer levels. Return values or invalid for an empty, misaligned or malformed transform. |
| `p std.math.wavelet.Denoise x` | B | `pure` | Soft-threshold Haar detail coefficients and retain the approximation. Supply levels as in Forward and a nonnegative threshold. Return values or invalid. A zero threshold or level count preserves the input exactly. |

## std.media.aac

[Source](../../library/packages/media/audio/aac.hap)

Examples · [Frame](../../library/tests/cases/media/exchange.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.aac.Frame data` | B | `pure` | Split the first ADTS frame and return bytes used, rate in Hz, channel configuration, object type and payload. Skip the optional two-byte CRC without verifying it. Multiple raw blocks return unsupported. |

## std.media.aiff

[Source](../../library/packages/media/audio/aiff.hap)

Examples · [Encode](../../library/tests/cases/media/sound.hap#L8) · [Decode](../../library/tests/cases/media/sound.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.aiff.Encode sound` | B | `pure` | Write uncompressed AIFF with an integral sample rate. Convert interleaved signed little-endian PCM to big-endian samples and pad odd data lengths. Reject partial frames and return limit above 64 MiB. |
| `std.media.aiff.Decode data` | B | `pure` | Decode a complete AIFF form with one COMM and one SSND chunk. Honor the sound data offset and require an integral rate and the declared frame count. Return signed little-endian audio. |

## std.media.ambisonics

[Source](../../library/packages/media/audio/ambisonics.hap)

Examples · [Layout](../../library/tests/cases/media/codecs.hap#L51) · [Acn](../../library/tests/cases/media/codecs.hap#L53) · [Component](../../library/tests/cases/media/codecs.hap#L54) · [Mapping](../../library/tests/cases/media/codecs.hap#L56) · [Demix](../../library/tests/cases/media/codecs.hap#L57) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ambisonics.Layout channels` | B | `pure` | Recover Ambisonic order 0…14 and component count, allowing a trailing stereo pair. Return invalid for counts that match neither layout. |
| `order std.media.ambisonics.Acn degree` | B | `pure` | Return the zero-based Ambisonic channel number for integer order 0…14 and signed degree within that order. Return invalid outside those bounds. |
| `std.media.ambisonics.Component index` | B | `pure` | Invert a zero-based channel index in 0…224 to harmonic order and signed degree. Return invalid for a fractional or out-of-range index. |
| `std.media.ambisonics.Mapping head` | B | `pure` | Validate the channel counts and table of a family 2 index map or family 3 little-endian Q15 matrix. Return the layout, input and output counts, and indices or matrix. |
| `head std.media.ambisonics.Demix samples` | B | `pure` | Apply a validated Opus identification mapping to one decoded sample vector. Index 255 gives silence in family 2. Family 3 scales signed matrix products by 1/32768 without clipping. |

## std.media.audio

[Source](../../library/packages/media/audio/audio.hap)

Examples · [Mix](../../library/tests/cases/media/sound.hap#L23) · [Normalize](../../library/tests/cases/media/sound.hap#L24) · [Resample](../../library/tests/cases/media/sound.hap#L25) · [Echo](../../library/tests/cases/media/sound.hap#L26) · [DecodeWithin](../../library/tests/cases/media/sound.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `a std.media.audio.Mix b` | B | `pure` | Add equal-length signed little-endian PCM16 tracks with matching rates and channels. Clamp each sum to −32768…32767. Return audio, invalid, limit or unsupported for another bit depth. |
| `peak std.media.audio.Normalize sound` | B | `pure` | Scale all signed PCM16 channels to one integer peak in 0…32767. Round nearest with ties toward positive infinity. Return audio unchanged for silence or empty input. |
| `rate std.media.audio.Resample sound` | B | `pure` | Interpolate each channel of signed PCM16 at 1…768000 Hz, rounding halfway values toward positive infinity. Hold the final frame. Return limit above 64 MiB of input or output. This linear interpolator has no antialias filter. |
| `effect std.media.audio.Echo sound` | B | `pure` | Add a delayed copy of PCM16 with a positive whole-frame delay and an integer gain divided by 32768, from −1 to +1 inclusive. Saturate after rounding and preserve the original frame count. |
| `limit std.media.audio.DecodeWithin bytes` | B | `pure` | Ask the host decoder for one interleaved PCM16 track. Supply a 1…67108864-byte output budget and a compressed byte vector up to 64 MiB. Supported formats depend on the host. |

## std.media.avi

[Source](../../library/packages/media/containers/transport/avi.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.avi.Parse data` | B | `pure` | Inspect one RIFF AVI with header and movie lists. Return dimensions, stream and frame counts, microseconds per frame and tagged movie chunks. Require a nonzero stream count and dimensions. |

## std.media.avif

[Source](../../library/packages/media/images/avif.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L98) · [Encode](../../library/tests/cases/media/images.hap#L106) · [Decode](../../library/tests/cases/media/images.hap#L121) · [DecodeWithin](../../library/tests/cases/media/images.hap#L101) · [Pack](../../library/tests/cases/media/images.hap#L97) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.avif.Parse data` | B | `pure` | Inspect the primary AV1 item, configuration, sequence and frame boundaries. Return its sample bytes and spatial extent without entropy decoding. |
| `std.media.avif.Encode image` | B | `pure` | Encode opaque RGBA with an installed AV1 encoder and verify the resulting primary AVIF item and dimensions. Alpha is unsupported. |
| `std.media.avif.Decode data` | B | `pure` | Decode a primary AVIF still with the installed codecs. Apply a maximum of 16,777,216 pixels. |
| `limit std.media.avif.DecodeWithin data` | B | `pure` | Check primary item framing, dimensions and the caller's pixel limit before invoking installed HEIF and AV1 decoders. |
| `std.media.avif.Pack spec` | B | `pure` | Package one AV1 sync sample. Require positive 32-bit width and height, an av1C config of at most 65,535 bytes and a byte-vector sample. Derive the item offset and channel depths. |

## std.media.bmp

[Source](../../library/packages/media/images/bmp.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L30) · [Encode](../../library/tests/cases/media/images.hap#L28) · [Decode](../../library/tests/cases/media/images.hap#L29) · [DecodeWithin](../../library/tests/cases/media/images.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.bmp.Parse data` | B | `pure` | Validate offsets, dimensions, color masks and the complete row extent. |
| `std.media.bmp.Encode image` | B | `pure` | Use top-down BITMAPV4HEADER with explicit alpha and sRGB color space. |
| `std.media.bmp.Decode data` | B | `pure` | Decode supported Windows DIB rows to straight RGBA with a 16,777,216-pixel cap. Unsupported compression and bit masks are reported separately. |
| `limit std.media.bmp.DecodeWithin data` | B | `pure` | Read packed 1-, 4- and 8-bit indices or 16-, 24- and 32-bit Windows bitmap pixels. Honor row padding and signed row order. Check the pixel budget before expansion. |

## std.media.capture

[Source](../../library/packages/media/devices/capture.hap)

Examples · [Camera](../../library/tests/fixtures/media/peripherals.hap#L59) · [Screen](../../library/tests/fixtures/media/peripherals.hap#L60) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ grant std.media.capture.Camera limit` | C | `camera` | Request one RGBA frame from the first camera with a camera grant and an integer pixel limit in 1…16777216. Invalid budgets fail before device access. |
| `⎕ grant std.media.capture.Screen rect` | C | `screen` | With a screen grant, capture a primary-display rectangle using nonnegative integer x and y and positive width and height in pixels. Return limit above 16777216 pixels and reject out-of-display bounds. |

## std.media.cur

[Source](../../library/packages/media/portable/cur.hap)

Examples · [Encode](../../library/tests/cases/media/exchange.hap#L10) · [Decode](../../library/tests/cases/media/exchange.hap#L15) · [DecodeWithin](../../library/tests/cases/media/exchange.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.cur.Encode source` | B | `pure` | Store a single PNG-backed cursor with an image and a zero-based integer hotspot inside its 1–256 pixel dimensions. |
| `std.media.cur.Decode data` | B | `pure` | Return the image and hotspot of a PNG-backed CUR entry. Require its declared and actual dimensions to agree. |
| `limit std.media.cur.DecodeWithin data` | B | `pure` | Check a single-entry cursor directory and hotspot before decoding its PNG within the caller's pixel budget. |

## std.media.dds

[Source](../../library/packages/media/textures/dds.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L38) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L40) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.dds.Encode image` | B | `pure` | Store one straight RGBA8 raster with explicit masks, no mipmaps and a tightly packed row pitch. Validate the full source length. |
| `std.media.dds.Decode data` | B | `pure` | Read one uncompressed DDS raster of at most 16,777,216 pixels. |
| `limit std.media.dds.DecodeWithin data` | B | `pure` | Decode the single-level RGBA8 profile, requiring the exact file length, channel masks and pitch. Limit counts pixels, not bytes. |

## std.media.devices

[Source](../../library/packages/media/devices/devices.hap)

Examples · [WithMicrophone](../../library/tests/fixtures/media/peripherals.hap#L52) · [WithSpeakers](../../library/tests/fixtures/media/peripherals.hap#L53) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ grant std.media.devices.WithMicrophone spec` | C | `microphone` | With a microphone grant, call run with a scoped PCM16 reader for 1 or 2 channels at 8000…192000 Hz. Read from one frame through one second per request. Close the stream on exit. |
| `⎕ grant std.media.devices.WithSpeakers spec` | C | `speakers` | With a speaker grant, call run with a scoped PCM16 writer for 1 or 2 channels at 8000…192000 Hz. Each write accepts whole frames up to one second. Close the stream on exit. |

## std.media.ebml

[Source](../../library/packages/media/containers/matroska/ebml.hap)

Examples · [Vint](../../library/tests/cases/media/codecs.hap#L6) · [ReadVint](../../library/tests/cases/media/codecs.hap#L7) · [Read](../../library/tests/cases/media/codecs.hap#L14) · [Element](../../library/tests/cases/media/codecs.hap#L12) · [Encode](../../library/tests/cases/media/codecs.hap#L15) · [Decode](../../library/tests/cases/media/codecs.hap#L16) · [Unsigned](../../library/tests/cases/media/codecs.hap#L9) · [Integer](../../library/tests/cases/media/codecs.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ebml.Vint n` | B | `pure` | Encode a nonnegative integer below 2^56 − 1 using the shortest EBML size width. Grow the field instead of using an all-ones unknown-size marker. |
| `std.media.ebml.ReadVint data` | B | `pure` | Read one to eight bytes of a variable-size integer. Return vint with width, marker-free value and an unknown flag for all-ones data. Reject a zero first byte and incomplete fields. |
| `std.media.ebml.Read data` | B | `pure` | Return the first element's numeric ID, payload, unknown flag and byte count used. An unknown size consumes the rest of the supplied vector. Accept the Matroska ID 0x80. |
| `std.media.ebml.Element item` | B | `pure` | Write one finite EBML element from a numeric ID with marker bits and a byte vector. Require a shortest-form ID of one to four bytes and reserve all-ones IDs. |
| `std.media.ebml.Encode entries` | B | `pure` | Write a vector of boxed element records in order with known, shortest-form sizes. Reject invalid IDs and non-byte payloads. |
| `std.media.ebml.Decode data` | B | `pure` | Walk sibling elements in one byte vector. Return a vector of boxed elements with lengths relative to each start. An unknown size extends to the end of the input. |
| `std.media.ebml.Unsigned data` | B | `pure` | Decode zero to eight big-endian bytes as a nonnegative integer. The empty payload means zero. Longer payloads return invalid. |
| `std.media.ebml.Integer data` | B | `pure` | Decode up to eight big-endian bytes as a signed two's-complement integer. Return zero for the empty default and invalid for wider values. |

## std.media.exif

[Source](../../library/packages/media/images/exif.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.exif.Parse payload` | B | `pure` | Read the first TIFF directory after the six-byte Exif signature in an APP1 payload. Return the raw fields and next offset. Default an absent orientation to 1 and reject values outside 1–8. |

## std.media.exr

[Source](../../library/packages/media/scientific/openexr.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L63) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L65) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.exr.Encode pixels` | B | `pure` | Store an H by W by 4 f32 RGBA array as uncompressed increasing OpenEXR scanlines. Write channels in A, B, G, R order and preserve sample bits. |
| `std.media.exr.Decode data` | B | `pure` | Decode the supported uncompressed OpenEXR profile as a height by width by channel f32 array of at most 16,777,216 pixels. |
| `limit std.media.exr.DecodeWithin data` | B | `pure` | Read a single-part FLOAT RGBA image with identical zero-origin windows. Validate size, row offsets and scanline headers before unpacking pixels. |

## std.media.fits

[Source](../../library/packages/media/scientific/fits.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L87) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L90) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L91) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.fits.Encode image` | B | `pure` | Store opaque RGBA as three eight-bit planes in the primary FITS HDU. Preserve row order and fill the final data block with zeroes. |
| `std.media.fits.Decode data` | B | `pure` | Read a supported grayscale or RGB FITS primary array of at most 16,777,216 pixels as opaque RGBA. |
| `limit std.media.fits.DecodeWithin data` | B | `pure` | Read an eight-bit primary HDU with one grayscale or three RGB planes. Check pixel count and 2,880-byte padding. Sample scaling is unsupported. |

## std.media.flac

[Source](../../library/packages/media/audio/flac.hap)

Examples · [Parse](../../library/tests/cases/media/codecs.hap#L31) · [Encode](../../library/tests/cases/media/codecs.hap#L30) · [Decode](../../library/tests/cases/media/codecs.hap#L33) · [DecodeWithin](../../library/tests/cases/media/codecs.hap#L32) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.flac.Parse data` | B | `pure` | Read STREAMINFO, then retain each metadata block in file order and the audio offset. Check padding, application IDs, seek order and singleton block counts. Does not decode frame data. |
| `std.media.flac.Encode audio` | B | `pure` | Encode signed interleaved little-endian PCM to native FLAC bytes with an MD5 digest. Accept 1…8 channels and 8, 16, 24 or 32 bits per sample. Reject partial frames and totals outside the 36-bit field. |
| `std.media.flac.Decode data` | B | `pure` | Decode up to 64 MiB of interleaved little-endian PCM. Check the stream's frame CRCs, declared sample count and supplied MD5 before returning audio. |
| `limit std.media.flac.DecodeWithin data` | B | `pure` | Decode FLAC with an integer PCM byte budget. Check the known sample count before expansion, then verify frame CRCs, the sample count and any supplied MD5. Return limit on budget exhaustion. |

## std.media.gif

[Source](../../library/packages/media/images/gif.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L61) · [Encode](../../library/tests/cases/media/images.hap#L56) · [Decode](../../library/tests/cases/media/images.hap#L57) · [DecodeWithin](../../library/tests/cases/media/images.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.gif.Parse data` | B | `pure` | Parse logical screen, bounded sub-blocks, local palettes and graphic controls. |
| `std.media.gif.Encode image` | B | `pure` | Write one GIF89a image with a global palette. Map transparent pixels to transparent black. Reject partial alpha and more than 256 distinct resulting colors. |
| `std.media.gif.Decode data` | B | `pure` | Decode GIF87a or GIF89a with a 16,777,216-pixel screen and cumulative frame budget. Animations retain individual rectangles. |
| `limit std.media.gif.DecodeWithin data` | B | `pure` | Limit both the logical screen area and the sum of decoded rectangles. Return an image for a single full canvas or an animation preserving offsets, disposal and delays in milliseconds. |

## std.media.gltf

[Source](../../library/packages/media/models/gltf.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L43) · [Pack](../../library/tests/cases/media/movies.hap#L42) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.gltf.Parse data` | B | `pure` | Read a glTF 2.0 JSON document or a GLB up to 64 MiB. Check chunk order, lengths and BIN padding. Return a JSON cursor and the unpadded embedded buffer. External resource references are left unresolved. |
| `std.media.gltf.Pack spec` | B | `pure` | Write a GLB v2 of at most 64 MiB. Supply JSON bytes and the exact unpadded buffer. Nonempty data must match buffers[0].byteLength and the corresponding buffer must omit uri. Pad JSON with spaces and BIN with zeros. |

## std.media.hdr

[Source](../../library/packages/media/scientific/rgbe.hap)

Examples · [Encode](../../library/tests/cases/media/exchange.hap#L25) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L74) · [DecodeWithin](../../library/tests/cases/media/exchange.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.hdr.Encode pixels` | B | `pure` | Write an H by W by 4 byte array of Radiance RGBE samples in -Y +X order. Use flat rows outside the scanline coding width range of 8–32,767. |
| `std.media.hdr.Decode data` | B | `pure` | Read at most 16,777,216 RGBE pixels into a labeled byte array. The fourth byte is the shared exponent. |
| `limit std.media.hdr.DecodeWithin data` | B | `pure` | Bound the pixel count and expand flat or run-length RGBE data in -Y +X order. Reject a channel run crossing its row boundary. |

## std.media.heif

[Source](../../library/packages/media/images/heif.hap)

Examples · [Parse](../../library/tests/cases/media/exchange.hap#L22) · [Pack](../../library/tests/cases/media/rasterfiles.hap#L118) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L125) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L123) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.heif.Parse data` | B | `pure` | Inspect hvc1 configuration and length-prefixed random-access NAL units. |
| `std.media.heif.Pack spec` | B | `pure` | Package one self-contained HEVC item with positive 32-bit dimensions, an hvcC config up to 65,535 bytes and a length-prefixed sample. Check parameter sets and NAL framing only. |
| `std.media.heif.Decode data` | B | `pure` | Decode the primary hvc1 item with the installed HEIF codec. Check the 16,777,216-pixel cap before allocating pixels. |
| `limit std.media.heif.DecodeWithin data` | B | `pure` | Use the existing OS HEIF decoder only after checking item and pixel bounds. |

## std.media.hls

[Source](../../library/packages/media/streaming/hls/hls.hap)

Examples · [Parse](../../library/tests/cases/media/streaming.hap#L82) · [Write](../../library/tests/cases/media/streaming.hap#L83) · [Attributes](../../library/tests/cases/media/streaming.hap#L90) · [Select](../../library/tests/cases/media/streaming.hap#L86) · [Resolve](../../library/tests/cases/media/streaming.hap#L89) · [Reload](../../library/tests/cases/media/streaming.hap#L118) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.hls.Parse bytes` | B | `pure` | Decode a UTF-8 master or media playlist. Check NFC, tag scope, version constraints and segment ranges. Return playlist with retained lines or invalid. URI references remain unresolved. |
| `std.media.hls.Write playlist` | B | `pure` | Revalidate playlist.lines and return UTF-8 bytes with LF endings. Changes to derived fields alone do not modify the emitted playlist. |
| `std.media.hls.Attributes word` | B | `pure` | Split a comma-delimited HLS attribute list, respecting quoted values. Return ordered name, value and quoted fields or invalid for duplicate names and malformed quoting. |
| `budget std.media.hls.Select playlist` | B | `pure` | From a master playlist return the first highest-bandwidth non-I-frame variant within the left budget in bits per second. Return absent if none fits or invalid for a media playlist. |
| `base std.media.hls.Resolve location` | B | `pure` | Resolve a playlist URI reference against an absolute base URI on the left. Return uri or invalid, without fetching the resource. |
| `old std.media.hls.Reload latest` | B | `pure` | Compare old and latest media playlists. Verify overlapping segments and EVENT or VOD restrictions before returning update with new segments, skipped count and ended flag. |

## std.media.ico

[Source](../../library/packages/media/portable/ico.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L27) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L28) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ico.Encode source` | B | `pure` | Store one PNG image in an ICO directory. Each edge must be between 1 and 256 pixels. A directory byte of zero encodes 256. |
| `std.media.ico.Decode data` | B | `pure` | Decode one PNG-backed ICO image with at most 256 pixels per axis. The result is a straight-alpha RGBA raster. |
| `limit std.media.ico.DecodeWithin data` | B | `pure` | Read a single-entry PNG icon. Check the directory against the pixel limit, embedded payload length and decoded dimensions. |

## std.media.id3

[Source](../../library/packages/media/metadata/id3.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L25) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.id3.Parse data` | B | `pure` | Inspect the leading ID3v2.3 or v2.4 tag. Return up to 4096 frames in file order with opaque payloads and the total bytes used. Require zero padding and at least one frame. Unsupported tag and frame transformations return unsupported. |

## std.media.jpeg

[Source](../../library/packages/media/images/jpeg.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L85) · [Encode](../../library/tests/cases/media/images.hap#L86) · [Decode](../../library/tests/cases/media/images.hap#L88) · [DecodeWithin](../../library/tests/cases/media/images.hap#L89) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.jpeg.Parse data` | B | `pure` | Inspect 8-bit sequential or progressive marker structure through the exact end marker. Report dimensions, component IDs and scan count. Huffman and entropy validation require decoding. |
| `std.media.jpeg.Encode image` | B | `pure` | Encode opaque RGBA with the installed JPEG codec and verify output dimensions. Require 1–65,535 pixels on each axis and at most 16,777,216 in total. |
| `std.media.jpeg.Decode data` | B | `pure` | Decode to opaque RGBA with the installed JPEG codec. Reject images larger than 16,777,216 pixels before allocating the raster. |
| `limit std.media.jpeg.DecodeWithin data` | B | `pure` | Parse the interchange stream before requesting opaque RGBA from the installed JPEG decoder. Bound the total pixel count by the smaller of limit and 16,777,216. |

## std.media.jxl

[Source](../../library/packages/media/images/jxl.hap)

Examples · [Parse](../../library/tests/cases/media/exchange.hap#L20) · [Pack](../../library/tests/cases/media/exchange.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.jxl.Parse data` | B | `pure` | Inspect a raw JPEG XL stream, a single jxlc box or ordered jxlp fragments. Return the encoded codestream and dimensions from its size header. |
| `std.media.jxl.Pack raw` | B | `pure` | Wrap a raw JPEG XL stream in one jxlc box after reading its size header. Reject a payload that would overflow the 32-bit box length. |

## std.media.ktx

[Source](../../library/packages/media/textures/ktx.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L46) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L48) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L49) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ktx.Encode image` | B | `pure` | Write a single uncompressed 2D RGBA8 level in KTX 1 with a tightly packed row layout. |
| `std.media.ktx.Decode data` | B | `pure` | Read one tightly packed KTX 1 RGBA8 level with a 16,777,216-pixel cap. |
| `limit std.media.ktx.DecodeWithin data` | B | `pure` | Check KTX 1 header, level size, metadata records and pixel budget before returning an uncompressed RGBA8 image. |

## std.media.ktx2

[Source](../../library/packages/media/textures/ktx2.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L54) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L56) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L57) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ktx2.Encode image` | B | `pure` | Write a single uncompressed 2D RGBA8 level in KTX 2 with a tightly packed row layout. |
| `std.media.ktx2.Decode data` | B | `pure` | Read one tightly packed KTX 2 RGBA8 level with a 16,777,216-pixel cap. |
| `limit std.media.ktx2.DecodeWithin data` | B | `pure` | Check KTX 2 header, level size, metadata records and pixel budget before returning an uncompressed RGBA8 image. |

## std.media.matroska

[Source](../../library/packages/media/containers/matroska/matroska.hap)

Examples · [Parse](../../library/tests/cases/media/codecs.hap#L88) · [Decode](../../library/tests/cases/media/codecs.hap#L89) · [Encode](../../library/tests/cases/media/codecs.hap#L87) · [Block](../../library/tests/cases/media/codecs.hap#L79) · [ReadBlock](../../library/tests/cases/media/codecs.hap#L80) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.matroska.Parse data` | B | `pure` | Read one Matroska EBML header and segment. Return the timestamp scale in nanoseconds, distinct tracks and encoded clusters. Resolve unknown cluster lengths at segment-level boundaries. |
| `std.media.matroska.Decode data` | B | `pure` | Parse metadata, then separate blocks and frames in timestamped clusters. Check track references and retain BlockGroup fields. Encoded audio and video remain in their original codecs. |
| `std.media.matroska.Encode movie` | B | `pure` | Write a finite segment with track descriptions, timestamp scale, clusters and encoded frames. Require unique track numbers and UIDs, positive dimensions for video and valid track references. |
| `std.media.matroska.Block block` | B | `pure` | Write boxed frames under a positive track number, signed 16-bit time offset and flags byte. Lacing bits select one frame, Xiph, fixed-width or EBML lacing. Reject more than 256 frames. |
| `std.media.matroska.ReadBlock data` | B | `pure` | Return track number, signed time offset, flags and frames from a block payload. Check reserved bits, frame counts and all implied extents before slicing. |

## std.media.movie

[Source](../../library/packages/media/containers/iso/movie.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.movie.Parse bytes` | B | `pure` | Read movie timescale, raw duration ticks and track handler codes from QuickTime or ISO media boxes. Accept version 0 or 1 movie headers and use the QuickTime brand when ftyp is absent. |

## std.media.mp3

[Source](../../library/packages/media/audio/mp3.hap)

Examples · [Frame](../../library/tests/cases/media/exchange.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.mp3.Frame data` | B | `pure` | Inspect the first MPEG-1, 2 or 2.5 Layer III frame. Return rate in Hz, bitrate in bits per second, channels, samples and bytes used. Return invalid for free format, reserved fields or a truncated frame. |

## std.media.mpegts

[Source](../../library/packages/media/containers/transport/mpegts.hap)

Examples · [Packet](../../library/tests/cases/media/movies.hap#L7) · [Encode](../../library/tests/cases/media/movies.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.mpegts.Packet data` | B | `pure` | Read exactly one clear 188-byte MPEG transport packet. Return PID, payload start flag, continuity counter and payload. Check adaptation extents and reject transport errors and scrambling. |
| `spec std.media.mpegts.Encode payload` | B | `pure` | Pack 1…184 payload bytes, a 13-bit PID, a start flag and a four-bit counter into one transport packet. Fill unused space with an adaptation field. |

## std.media.obj

[Source](../../library/packages/media/models/obj.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.obj.Parse source` | B | `pure` | Read position-only OBJ geometry up to 16 MiB. Resolve positive and relative indices at the face, preserving order by fan triangulation. Ignore grouping and material directives without fetching resources. |

## std.media.ogg

[Source](../../library/packages/media/containers/ogg/ogg.hap)

Examples · [Read](../../library/tests/cases/media/codecs.hap#L66) · [Page](../../library/tests/cases/media/codecs.hap#L67) · [Encode](../../library/tests/cases/media/codecs.hap#L69) · [Decode](../../library/tests/cases/media/codecs.hap#L68) · [Packets](../../library/tests/cases/media/codecs.hap#L70) · [MediaType](../../library/tests/cases/media/codecs.hap#L62) · [OpusHead](../../library/tests/cases/media/codecs.hap#L59) · [ReadOpusHead](../../library/tests/cases/media/codecs.hap#L59) · [OpusTags](../../library/tests/cases/media/codecs.hap#L72) · [ReadOpusTags](../../library/tests/cases/media/codecs.hap#L72) · [MuxOpus](../../library/tests/cases/media/codecs.hap#L65) · [DemuxOpus](../../library/tests/cases/media/codecs.hap#L73) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ogg.Read data` | B | `pure` | Verify the first Ogg page header, segment extents and CRC. Return page with signed granule, serial, sequence, lacing, data and bytes used. Trailing pages are allowed. |
| `std.media.ogg.Page page` | B | `pure` | Serialize one page with at most 255 laces matching its body size. Compute the CRC, retain the signed granule and reject flags outside 0…7 or serial and sequence outside unsigned 32-bit range. |
| `std.media.ogg.Encode pages` | B | `pure` | Write a vector of boxed page records in order, recalculating each CRC. Physical streams may contain several serial numbers. Return invalid for malformed page fields or lacing. |
| `std.media.ogg.Decode data` | B | `pure` | Verify the CRC and extent of every physical page, preserving order across serial numbers. Return boxed pages or invalid on truncation or a malformed header. |
| `std.media.ogg.Packets pages` | B | `pure` | Reassemble one complete logical stream from boxed pages. Require one serial, sequences starting at zero and matching beginning, end and continuation flags. Retain empty packets and reject unfinished tails. |
| `std.media.ogg.MediaType kind` | B | `pure` | Return audio/ogg or video/ogg for the text category audio or video. Other categories use application/ogg. |
| `std.media.ogg.OpusHead head` | B | `pure` | Serialize a version 1 Opus identification packet. Accept implicit mono or stereo, families 1 and 255 with channel indices, or Ambisonic mappings 2 and 3. Check signed gain and pre-skip ranges. |
| `std.media.ogg.ReadOpusHead data` | B | `pure` | Read one complete version 1 identification packet, checking family-specific lengths and channel references. Return head with signed gain, preSkip and rate or invalid. |
| `std.media.ogg.OpusTags tags` | B | `pure` | Encode a UTF-8 vendor and a text vector of comments with little-endian byte lengths. The result is a complete OpusTags packet. |
| `std.media.ogg.ReadOpusTags data` | B | `pure` | Read UTF-8 vendor and comment fields, checking counts and extents before allocation. Ignore trailing application bytes after the last comment. |
| `std.media.ogg.MuxOpus stream` | B | `pure` | Mux head, tags and encoded audio under one serial. Finish each packet on its own page and split large packets at the segment limit. Check multistream durations and an optional final granule. |
| `std.media.ogg.DemuxOpus data` | B | `pure` | Extract head, tags, serial, audio packets and the end granule from a single Ogg Opus stream. Check page integrity, header placement, packet durations and final trimming without decoding samples. |

## std.media.opus

[Source](../../library/packages/media/audio/opus.hap)

Examples · [Parse](../../library/tests/cases/media/codecs.hap#L43) · [Pack](../../library/tests/cases/media/codecs.hap#L43) · [Encode](../../library/tests/cases/media/codecs.hap#L38) · [EncodePackets](../../library/tests/cases/media/codecs.hap#L94) · [Decode](../../library/tests/cases/media/codecs.hap#L39) · [DecodePackets](../../library/tests/cases/media/codecs.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.opus.Parse data` | B | `pure` | Split one Opus packet into boxed encoded frames. Check lengths, padding and the 120 ms duration bound. Return the TOC configuration, stereo flag, samples at 48 kHz and bytes used. |
| `std.media.opus.Pack packet` | B | `pure` | Repacketize boxed byte vectors under one TOC configuration and stereo flag. Reject frames above 1275 bytes or total duration above 120 ms. Choose the shortest length format without carrying padding forward. |
| `std.media.opus.Encode pcm` | B | `pure` | Encode exactly 1920 little-endian PCM bytes as one 20 ms mono packet at 48 kHz, 16 bits per sample. Return invalid for other lengths. |
| `std.media.opus.EncodePackets pcm` | B | `pure` | Encode nonempty, even-length mono PCM16 at 48 kHz, preserving overlap across packets. Report preSkip and the end granule in samples so Ogg can trim the final window. |
| `std.media.opus.Decode data` | B | `pure` | Decode one independent packet to interleaved PCM16 at 48 kHz. Derive one or two channels from the TOC and initialize a fresh decoder. |
| `channels std.media.opus.DecodePackets packets` | B | `pure` | Decode consecutive boxed packets with one decoder state, choosing one or two output channels. Return limit above 16777216 samples per channel. Apply container pre-skip and end trimming separately. |

## std.media.pbm

[Source](../../library/packages/media/portable/pbm.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L15) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L14) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L18) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.pbm.Encode source` | B | `pure` | Write a binary P4 bitmap from opaque RGBA. Threshold integer luma below 128 to black and zero padding bits at every row boundary. |
| `std.media.pbm.Decode data` | B | `pure` | Decode one plain or binary PBM image of at most 16,777,216 pixels. Bit one is black. |
| `limit std.media.pbm.DecodeWithin data` | B | `pure` | Decode P1 text or P4 packed rows to opaque RGBA. Count pixels before unpacking and ignore trailing bits of the final byte in each row. |

## std.media.pgm

[Source](../../library/packages/media/portable/pgm.hap)

Examples · [Encode](../../library/tests/cases/media/exchange.hap#L14) · [Decode](../../library/tests/cases/media/exchange.hap#L14) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.pgm.Encode source` | B | `pure` | Convert opaque RGBA to eight-bit integer luma and write a P5 graymap with maximum sample 255. |
| `std.media.pgm.Decode data` | B | `pure` | Read plain or binary grayscale, including big-endian two-byte samples, with a 16,777,216-pixel cap. |
| `limit std.media.pgm.DecodeWithin data` | B | `pure` | Decode one P2 or P5 graymap with maximum sample 1–65,535. Scale to opaque RGBA and enforce the pixel budget before expansion. |

## std.media.png

[Source](../../library/packages/media/images/png.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L52) · [Encode](../../library/tests/cases/media/images.hap#L47) · [Decode](../../library/tests/cases/media/images.hap#L48) · [DecodeWithin](../../library/tests/cases/media/images.hap#L49) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.png.Parse data` | B | `pure` | Inspect the default image, enforcing critical chunk order and checksum integrity. |
| `std.media.png.Encode image` | B | `pure` | Write truecolor plus alpha, eight bits per sample, with unfiltered rows. |
| `std.media.png.Decode data` | B | `pure` | Decode the default image to straight RGBA with a 16,777,216-pixel cap. For animated PNG this returns only the default image. |
| `limit std.media.png.DecodeWithin data` | B | `pure` | Bound the final pixel count before inflating and require the exact byte count for every scanline, including the seven Adam7 passes when present. |

## std.media.ppm

[Source](../../library/packages/media/portable/ppm.hap)

Examples · [Encode](../../library/tests/cases/media/rasterfiles.hap#L9) · [Decode](../../library/tests/cases/media/rasterfiles.hap#L8) · [DecodeWithin](../../library/tests/cases/media/rasterfiles.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.ppm.Encode source` | B | `pure` | Write interleaved eight-bit red, green and blue samples in a P6 pixmap. Reject non-opaque source pixels. |
| `std.media.ppm.Decode data` | B | `pure` | Read one RGB pixmap to opaque RGBA, scaling each sample to a byte. Limit the result to 16,777,216 pixels. |
| `limit std.media.ppm.DecodeWithin data` | B | `pure` | Decode P3 text or P6 binary RGB with maximum sample 1–65,535. Consume exactly one header separator before binary data and enforce the pixel budget. |

## std.media.qoi

[Source](../../library/packages/media/images/qoi.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L10) · [Encode](../../library/tests/cases/media/images.hap#L9) · [Decode](../../library/tests/cases/media/images.hap#L12) · [DecodeWithin](../../library/tests/cases/media/images.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.qoi.Parse data` | B | `pure` | Inspect the dimensions, channel hint, color space and end marker. |
| `std.media.qoi.Encode image` | B | `pure` | Encode straight RGBA bytes as QOI 1.0, using runs of at most 62 pixels. Prefer index hits, then small or green-relative differences, then literals. |
| `std.media.qoi.Decode data` | B | `pure` | Decode one complete QOI stream to straight RGBA with a 16,777,216-pixel cap, regardless of the three- or four-channel hint. |
| `limit std.media.qoi.DecodeWithin data` | B | `pure` | Reconstruct runs, indexed colors and differences modulo 256. Require exactly the declared pixel count and an exact end marker. Limit may lower the 16,777,216-pixel cap. |

## std.media.rtp

[Source](../../library/packages/media/streaming/rtp/rtp.hap)

Examples · [Encode](../../library/tests/cases/media/srtp.hap#L44) · [Decode](../../library/tests/cases/media/streaming.hap#L7) · [Opus](../../library/tests/cases/media/streaming.hap#L20) · [H264](../../library/tests/cases/media/streaming.hap#L33) · [ReadH264](../../library/tests/cases/media/streaming.hap#L35) · [H265](../../library/tests/cases/media/streaming.hap#L52) · [ReadH265](../../library/tests/cases/media/streaming.hap#L54) · [Packetize](../../library/tests/cases/media/streaming.hap#L24) · [Reassemble](../../library/tests/cases/media/streaming.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.rtp.Encode packet` | B | `pure` | Write one RTP v2 packet from marker, payloadType, sequence, timestamp, ssrc and payload. Accept up to 15 CSRCs, a word-aligned extension and 0–255 padding bytes. Invalid fields return invalid. |
| `std.media.rtp.Decode data` | B | `pure` | Read one datagram into packet. Check CSRC, extension and padding lengths before returning payload bytes, with empty extension or CSRC fields when absent. |
| `std.media.rtp.Opus data` | B | `pure` | Validate one Opus payload and return audio.samples on its 48 kHz RTP clock. Malformed packet framing returns invalid. |
| `limit std.media.rtp.H264 units` | B | `pure` | Pack boxed AVC NAL units including headers into boxed payloads using RFC 6184 mode 1. The left integer limits each payload in bytes, excluding RTP. Omit Annex B start codes. |
| `std.media.rtp.ReadH264 payloads` | B | `pure` | Restore boxed units from single NAL, STAP-A and FU-A payloads in sequence order. Interrupted fragments and invalid nested headers return invalid. |
| `limit std.media.rtp.H265 units` | B | `pure` | Pack boxed HEVC units without start codes or decoding order numbers. Supply a byte limit of 2–65535 on the left. Fragmentation needs room for its three-byte header and data. |
| `std.media.rtp.ReadH265 payloads` | B | `pure` | Restore boxed HEVC units from ordered single NAL, AP or FU payloads without DONL. Reject empty fragments and changes to the reconstructed unit header. |
| `spec std.media.rtp.Packetize units` | B | `pure` | Frame a video access unit or a run of Opus packets. Supply codec, mtu including the 12-byte header, payloadType, sequence, timestamp and ssrc. Return stream.packets and the next sequence and timestamp with wraparound. |
| `codec std.media.rtp.Reassemble packets` | B | `pure` | Supply H264, H265 or opus and ordered boxed RTP datagrams. Return units or invalid on a gap, source change or incomplete video frame. Opus ignores repeated payloads at recent sequence numbers and permits 120-tick clock gaps. |

## std.media.rtsp

[Source](../../library/packages/media/streaming/rtsp/rtsp.hap)

Examples · [Read](../../library/tests/cases/media/streaming.hap#L125) · [Write](../../library/tests/cases/media/streaming.hap#L127) · [Interleave](../../library/tests/cases/media/streaming.hap#L140) · [Transport](../../library/tests/cases/media/streaming.hap#L147) · [Session](../../library/tests/cases/media/streaming.hap#L150) · [Range](../../library/tests/cases/media/streaming.hap#L151) · [Start](../../library/tests/cases/media/streaming.hap#L161) · [Transition](../../library/tests/cases/media/streaming.hap#L162) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.rtsp.Read data` | B | `pure` | Parse one RTSP 2.0 message or binary interleaved frame, preserving rest. Return incomplete for a partial message, limit above the 64 KiB header or 16 MiB body bound, or invalid for malformed framing. |
| `std.media.rtsp.Write message` | B | `pure` | Encode a request or response with integer cseq, optional ordered fields and byte body. Add framing headers and validate the resulting message. Do not supply CSeq, Content-Length or Transfer-Encoding in fields. |
| `channel std.media.rtsp.Interleave data` | B | `pure` | Prefix up to 65535 data bytes with the RTSP binary marker, an integer channel from 0 to 255 and a big-endian size. Return bytes or invalid. |
| `std.media.rtsp.Transport value` | B | `pure` | Parse a Transport header into ordered boxed transports. Commas in quoted parameters stay inside their alternatives. Malformed parameters return invalid. |
| `std.media.rtsp.Session word` | B | `pure` | Parse a Session value into an id of 1–256 ASCII bytes and a decimal timeout in seconds. Use 60 seconds when timeout is absent. |
| `std.media.rtsp.Range value` | B | `pure` | Parse npt, clock or SMPTE range units and optional endpoints. Return range with kind, start and end, preserving open ends as empty text. |
| `std.media.rtsp.Start sequence` | B | `pure` | Create an initial client playback state for an integer CSeq from 0 to 999999999. No network connection is opened. |
| `state std.media.rtsp.Transition exchange` | B | `pure` | Apply a parsed request and response to the playback state. Check matching CSeq and session identity, negotiate SETUP transports and track PLAY, PAUSE and TEARDOWN. Return state or invalid. |

## std.media.sdp

[Source](../../library/packages/media/streaming/sdp/sdp.hap)

Examples · [Parse](../../library/tests/cases/media/streaming.hap#L66) · [Write](../../library/tests/cases/media/streaming.hap#L67) · [Attributes](../../library/tests/cases/media/streaming.hap#L68) · [Formats](../../library/tests/cases/media/streaming.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.sdp.Parse bytes` | D | `pure` | Validate LF or CRLF UTF-8 session descriptions, ordered fields, NTP times and connection scope. Return session with ordered fields and boxed media sections, retaining repeated attributes. |
| `std.media.sdp.Write session` | D | `pure` | Emit CRLF-terminated UTF-8 after checking that parsing the bytes reconstructs the supplied session and media sections. A mismatched or invalid description returns invalid. |
| `name std.media.sdp.Attributes section` | D | `pure` | Return all values of the named attribute in this session or media section, in source order. A bare property contributes empty text. An absent name gives an empty vector. |
| `std.media.sdp.Formats section` | D | `pure` | Map each media format to an RTP payload type and its rtpmap and fmtp data. Reject duplicate mappings, invalid rates or out-of-range payload types. Unmapped types have an empty codec. |

## std.media.srtp

[Source](../../library/packages/media/streaming/rtp/srtp.hap)

Examples · [Derive](../../library/tests/cases/media/srtp.hap#L61) · [Start](../../library/tests/cases/media/srtp.hap#L7) · [Protect](../../library/tests/cases/media/srtp.hap#L12) · [Unprotect](../../library/tests/cases/media/srtp.hap#L17) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.srtp.Derive master` | B | `pure` | Derive separate RTP and RTCP keys at KDR zero. GCM accepts a 16- or 32-byte master key with a 12-byte salt. AES_CM_128_HMAC_SHA1_80 needs a 16-byte key and 14-byte salt and also returns authentication keys. |
| `std.media.srtp.Start spec` | B | `pure` | Bind session material to one ssrc, kind (rtp or rtcp) and direction (send or receive). Optional roc and index are 32-bit media and 31-bit control counters. Only GCM accepts encrypt=false. |
| `state std.media.srtp.Protect raw` | B | `pure` | Protect one full packet, including its tag and control index within 65535 bytes. Continue with protected.state. Refuse repeated sender indices. Retransmit the original sealed bytes. |
| `state std.media.srtp.Unprotect raw` | B | `pure` | Verify a received packet before reading padding or releasing plain.bytes. Continue with plain.state on success. A replay, bad tag, mismatched source or exhausted counter leaves the supplied state unchanged. |

## std.media.svg

[Source](../../library/packages/media/vector/svg.hap)

Examples · [Parse](../../library/tests/cases/media/exchange.hap#L7) · [Write](../../library/tests/cases/media/exchange.hap#L16) · [RenderWithin](../../library/tests/cases/media/exchange.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.svg.Parse data` | B | `pure` | Read a static SVG with integer width and height, rectangles, circles and optional #RRGGBB fills. Coordinates must be nonnegative and at most ten decimal digits. Other elements or attributes return unsupported. |
| `std.media.svg.Write scene` | B | `pure` | Serialize a checked scene as SVG bytes with explicit colors and dimensions. Require nonnegative integer coordinates below 10^10, nonzero viewport dimensions and three-byte RGB values. |
| `limit std.media.svg.RenderWithin scene` | B | `pure` | Rasterize an ordered scene onto transparent RGBA using the canvas renderer. The left argument is a pixel budget. Return limit when the area exceeds the budget or 16777216 pixels. |

## std.media.tiff

[Source](../../library/packages/media/images/tiff.hap)

Examples · [Parse](../../library/tests/cases/media/images.hap#L74) · [Encode](../../library/tests/cases/media/images.hap#L69) · [Decode](../../library/tests/cases/media/images.hap#L70) · [DecodeWithin](../../library/tests/cases/media/images.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.tiff.Parse data` | B | `pure` | Inspect a strip-based first image, validating every IFD storage range. |
| `std.media.tiff.Encode image` | B | `pure` | Store uncompressed straight RGBA as a single little-endian strip. Write ExtraSamples 2 for the unassociated alpha channel. |
| `std.media.tiff.Decode data` | B | `pure` | Decode the first strip-based TIFF directory with a 16,777,216-pixel budget. Reject orientations other than top-left. |
| `limit std.media.tiff.DecodeWithin data` | B | `pure` | Decode top-left chunky eight-bit RGBA, RGB and grayscale strips within the pixel limit. Other supported pixel encodings require the installed TIFF decoder. |

## std.media.video

[Source](../../library/packages/media/video/video.hap)

Examples · [AnnexB](../../library/tests/cases/media/movies.hap#L10) · [Av1](../../library/tests/cases/media/movies.hap#L15) · [Vp9](../../library/tests/cases/media/movies.hap#L17) · [DecodeWithin](../../library/tests/cases/media/movies.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `codec std.media.video.AnnexB data` | B | `pure` | Split h264 or h265 Annex B bytes into at most 65536 boxed units. Strip start codes and trailing zero padding, then check NAL headers and reject aggregation and fragmentation types. |
| `std.media.video.Av1 data` | B | `pure` | Read one size-delimited AV1 unit. Return the type, temporal and spatial layers, payload and bytes used. Allow a padded LEB128 length up to eight bytes with a 32-bit value. |
| `std.media.video.Vp9 data` | B | `pure` | Return boxed frames from a VP9 packet. A superframe index describes one to eight lengths. Reject inconsistent index markers, extents or frame markers. |
| `limit std.media.video.DecodeWithin bytes` | B | `pure` | Request one decoded frame from a host-supported compressed stream up to 64 MiB. Supply an integer pixel limit in 1…16777216. Return limit when the budget is exceeded. |

## std.media.vorbis

[Source](../../library/packages/media/containers/ogg/vorbis.hap)

Examples · [Demux](../../library/tests/cases/media/codecs.hap#L261) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.vorbis.Demux data` | B | `pure` | Validate single-stream Ogg framing, Vorbis identification, comments, setup signature and audio packet type bits. Return sample rate, channel count, block sizes and encoded packets without synthesizing PCM. |

## std.media.wav

[Source](../../library/packages/media/audio/wav.hap)

Examples · [Encode](../../library/tests/cases/media/sound.hap#L6) · [Decode](../../library/tests/cases/media/sound.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.wav.Encode sound` | B | `pure` | Write a PCM RIFF/WAVE file from interleaved signed little-endian samples. Accept 8, 16, 24 or 32 bits, 1…32 channels, 1…768000 Hz and up to 64 MiB in whole frames. Bias 8-bit data to unsigned. |
| `std.media.wav.Decode data` | B | `pure` | Read one integer PCM format and one data chunk, ignoring ancillary chunks. Return signed little-endian audio, invalid for inconsistent alignment or lengths, unsupported for another sample format or limit above 64 MiB. |

## std.media.webp

[Source](../../library/packages/media/images/webp.hap)

Examples · [Parse](../../library/tests/cases/media/codecs.hap#L22) · [Encode](../../library/tests/cases/media/codecs.hap#L21) · [Decode](../../library/tests/cases/media/codecs.hap#L25) · [DecodeWithin](../../library/tests/cases/media/codecs.hap#L24) · [Write](../../library/tests/cases/media/codecs.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.webp.Parse data` | B | `pure` | Inspect the canvas, image and animation chunks without allocating pixels. |
| `std.media.webp.Encode image` | B | `pure` | Write straight RGBA to a lossless VP8L still. Each dimension must fit in 1 through 16,384 pixels and the packed byte count must match. |
| `std.media.webp.Decode data` | B | `pure` | Decode at most 16,777,216 pixels. Return a still or frame rectangles preserving offsets, timing, blending and disposal for an animation. |
| `limit std.media.webp.DecodeWithin data` | B | `pure` | Bound both the canvas and the sum of frame areas. Reconstruct supported literal streams directly and request installed codecs for other compression modes. |
| `std.media.webp.Write chunks` | B | `pure` | Serialize arbitrary RIFF chunks, including metadata and unknown extensions. |

## std.media.xmp

[Source](../../library/packages/media/metadata/xmp.hap)

Examples · [Parse](../../library/tests/cases/media/movies.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.media.xmp.Parse bytes` | B | `pure` | Read RDF descriptions by expanded XML name, accepting an RDF root or a single RDF child of xmpmeta. Require at least one direct Description child. Return XML cursors and preserve their namespaces. |

## std.ml.activation

[Source](../../library/packages/ml/training/activation.hap)

Examples · [ReLU](../../library/tests/cases/ml/training.hap#L6) · [GELU](../../library/tests/cases/ml/training.hap#L7) · [Sigmoid](../../library/tests/cases/ml/training.hap#L8) · [Softmax](../../library/tests/cases/ml/training.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.activation.ReLU x` | B | `pure` | Clamp negative binary64 cells to zero. Preserve the input shape and axis names. |
| `std.ml.activation.GELU x` | B | `pure` | Apply x times the standard normal CDF to each binary64 cell. Retain the shape and axis names, including on an empty input. |
| `std.ml.activation.Sigmoid x` | B | `pure` | Apply the logistic function to binary64 cells without taking a positive exponential. Preserve the shape and labels of the input. |
| `std.ml.activation.Softmax x` | B | `pure` | Return probabilities normalized over each last axis. Subtract the row maximum before exponentiation. Empty, scalar, nonfinite or non-binary64 inputs give invalid. |

## std.ml.classification

[Source](../../library/packages/ml/supervised/classification.hap)

Examples · [KNN](../../library/tests/cases/ml/supervised.hap#L35) · [DecisionTree](../../library/tests/cases/ml/supervised.hap#L49) · [NaiveBayes](../../library/tests/cases/ml/supervised.hap#L40) · [Predict](../../library/tests/cases/ml/supervised.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.classification.KNN p` | B | `pure` | Fit k nearest neighbors from rows of x and aligned labels y. Require 1 ≤ k ≤ the row count. At prediction, input order breaks distance ties and the first label level wins vote ties. |
| `std.ml.classification.DecisionTree p` | B | `pure` | Build a classification tree from x and y using Gini impurity. Set minLeaf to at least one and maxDepth between zero and 64 inclusive. Return model or a validation error. |
| `std.ml.classification.NaiveBayes p` | B | `pure` | Estimate Gaussian feature distributions by class with positive, finite smoothing added to each variance. Fit one prior per observed label. Return model or the first validation error. |
| `model std.ml.classification.Predict data` | B | `pure` | Return labels for new observation rows in training column order. Reject a feature width mismatch. Distance and class ties use training order. |

## std.ml.clustering

[Source](../../library/packages/ml/unsupervised/clustering.hap)

Examples · [KMeans](../../library/tests/cases/ml/clustering.hap#L7) · [Predict](../../library/tests/cases/ml/clustering.hap#L12) · [DBSCAN](../../library/tests/cases/ml/clustering.hap#L19) · [Hierarchical](../../library/tests/cases/ml/clustering.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.clustering.KMeans p` | B | `pure` | Lloyd iterations stop when assignments stabilize. Report squared inertia. |
| `model std.ml.clustering.Predict data` | B | `pure` | Assign new rows to the nearest learned center. Lowest index wins a tie. |
| `std.ml.clustering.DBSCAN p` | B | `pure` | DBSCAN includes the center in each closed epsilon neighborhood. Grow only through core points. Assign shared borders in discovery order. |
| `std.ml.clustering.Hierarchical p` | B | `pure` | Return the full agglomerative merge tree and the labels at k groups. A merge at row i creates node n+i. Leaves are the original row indices. |

## std.ml.decomposition

[Source](../../library/packages/ml/unsupervised/decomposition.hap)

Examples · [PCA](../../library/tests/cases/ml/decomposition.hap#L7) · [ICA](../../library/tests/cases/ml/decomposition.hap#L21) · [NMF](../../library/tests/cases/ml/decomposition.hap#L32) · [Project](../../library/tests/cases/ml/decomposition.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.decomposition.PCA p` | B | `pure` | Return orthogonal axes, sample variances and fractions of total variance. |
| `std.ml.decomposition.ICA p` | B | `pure` | Deflationary FastICA with unit population variance and tanh contrast. The sign of a component is immaterial to the fixed-point test. |
| `std.ml.decomposition.NMF p` | B | `pure` | Alternating multiplicative updates minimize squared reconstruction error. Return both nonnegative factors and the Frobenius residual. |
| `model std.ml.decomposition.Project data` | B | `pure` | Apply fitted PCA or ICA axes without re-centering on the new sample. |

## std.ml.loss

[Source](../../library/packages/ml/training/loss.hap)

Examples · [MSE](../../library/tests/cases/ml/evaluation.hap#L71) · [Huber](../../library/tests/cases/ml/training.hap#L18) · [CrossEntropy](../../library/tests/cases/ml/training.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `target std.ml.loss.MSE prediction` | B | `pure` | Return the mean squared error and its gradient with respect to prediction. Inputs must be equally shaped, nonempty finite binary64 arrays. Report invalid inputs or nonfinite results. |
| `delta std.ml.loss.Huber p` | B | `pure` | Use a positive binary64 delta to join quadratic and linear loss. Return the mean over target and prediction cells and the gradient with respect to prediction. Reject invalid or nonfinite data. |
| `target std.ml.loss.CrossEntropy logits` | B | `pure` | Compute mean cross entropy from last-axis logits and nonnegative target rows of unit mass. Return the value and gradient under loss. Zero target mass contributes zero even for extreme logits. |

## std.ml.metrics

[Source](../../library/packages/ml/evaluation/metrics.hap)

Examples · [Accuracy](../../library/tests/cases/ml/evaluation.hap#L14) · [Confusion](../../library/tests/cases/ml/evaluation.hap#L7) · [F1](../../library/tests/cases/ml/evaluation.hap#L10) · [ROC](../../library/tests/cases/ml/evaluation.hap#L25) · [AUC](../../library/tests/cases/ml/evaluation.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `actual std.ml.metrics.Accuracy predicted` | B | `pure` | Count exact label matches. Both vectors must be nonempty and aligned. |
| `actual std.ml.metrics.Confusion predicted` | B | `pure` | Count actual rows against predicted columns in first-seen label order. |
| `actual std.ml.metrics.F1 predicted` | B | `pure` | Return F1 scores per class and micro, macro and support-weighted averages. Levels follow first occurrence in actual then predicted, including classes seen on only one side. |
| `actual std.ml.metrics.ROC scores` | B | `pure` | Build a curve from binary integer labels and finite binary64 scores. Group equal scores before updating rates. Return oneClass if either label is absent. |
| `std.ml.metrics.AUC curve` | B | `pure` | Integrate a ROC curve using trapezoids over nondecreasing fpr and tpr vectors from zero through one. Return auc, or invalid for malformed inputs. |

## std.ml.optimizer

[Source](../../library/packages/ml/training/optimizer.hap)

Examples · [Start](../../library/tests/cases/ml/evaluation.hap#L68) · [SGD](../../library/tests/cases/ml/training.hap#L41) · [Adam](../../library/tests/cases/ml/evaluation.hap#L69) · [AdamW](../../library/tests/cases/ml/training.hap#L47) · [RMSProp](../../library/tests/cases/ml/training.hap#L51) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.optimizer.Start x` | B | `pure` | Initialize zero moments and step zero for nonempty finite binary64 parameters. The first successful update fixes the method for this state. |
| `s std.ml.optimizer.SGD p` | B | `pure` | Apply a shape-matched gradient with positive rate and momentum in [0,1). Return the next state with updated velocity and parameters. Reject other methods or nonfinite updates. |
| `s std.ml.optimizer.Adam p` | B | `pure` | Use a positive rate and epsilon with beta1 and beta2 in [0,1). Bias-correct both moments and return the next state. Parameters and gradient must agree in shape. |
| `s std.ml.optimizer.AdamW p` | B | `pure` | Apply Adam with decoupled nonnegative weightDecay. Decay changes parameters directly and leaves the moment equations unchanged. |
| `s std.ml.optimizer.RMSProp p` | B | `pure` | Update the running squared gradient with decay in [0,1). A positive epsilon stabilizes the denominator. Require a positive rate and a finite, shape-matched gradient. |

## std.ml.preprocessing

[Source](../../library/packages/ml/preparation/preprocessing.hap)

Examples · [Standardize](../../library/tests/cases/ml/preparation.hap#L5) · [Transform](../../library/tests/cases/ml/preparation.hap#L9) · [Normalize](../../library/tests/cases/ml/preparation.hap#L12) · [Categorical](../../library/tests/cases/ml/preparation.hap#L16) · [OneHot](../../library/tests/cases/ml/preparation.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.preprocessing.Standardize data` | B | `pure` | Fit population deviations. A constant column has scale one, so its training values transform to zero and new deviations remain observable. |
| `model std.ml.preprocessing.Transform data` | B | `pure` | Apply training statistics without refitting on the new observations. |
| `std.ml.preprocessing.Normalize data` | B | `pure` | Normalize individual rows to unit Euclidean norm. Preserve zero rows. |
| `std.ml.preprocessing.Categorical labels` | B | `pure` | Encode a nonempty label vector as levels in encounter order and zero-based codes. The same label always receives its first code. |
| `levels std.ml.preprocessing.OneHot labels` | B | `pure` | Return one binary64 indicator row per label in the supplied level order. Duplicate levels give invalid. An unknown label reports its first zero-based position. |

## std.ml.regression

[Source](../../library/packages/ml/supervised/regression.hap)

Examples · [Logistic](../../library/tests/cases/ml/supervised.hap#L23) · [Ridge](../../library/tests/cases/ml/supervised.hap#L7) · [Lasso](../../library/tests/cases/ml/supervised.hap#L12) · [Predict](../../library/tests/cases/ml/supervised.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.regression.Logistic p` | B | `pure` | Binary logistic regression with stable log likelihood and an analytic gradient. Delegate the Armijo step search to the calculus package. |
| `std.ml.regression.Ridge p` | B | `pure` | Minimize mean half squared error plus lambda times half the squared weight norm. Thin singular factors cover wide and deficient designs. |
| `std.ml.regression.Lasso p` | B | `pure` | Minimize mean half squared error plus lambda times the L1 norm. Each coordinate updates the residual before the next coordinate. |
| `model std.ml.regression.Predict data` | B | `pure` | Return fitted values for linear models and positive probabilities for logistic models. |

## std.ml.tensor

[Source](../../library/packages/ml/tensors/tensor.hap)

Examples · [Contract](../../library/tests/cases/ml/higher-order.hap#L3) · [Pool](../../library/tests/cases/ml/tensor.hap#L17) · [Convolve](../../library/tests/cases/ml/tensor.hap#L25) · [HOSVD](../../library/tests/cases/ml/higher-order.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.tensor.Contract p` | B | `pure` | Contract matched lists of zero-based leftAxes and rightAxes. Return tensor with free axes of left followed by those of right. Repeated or out-of-range axes give invalid. Paired lengths must agree. |
| `std.ml.tensor.Pool p` | B | `pure` | Reduce each batch/channel slice independently. Mean divides by the number of real samples. Negative maxima are not clamped by padding. |
| `std.ml.tensor.Convolve p` | B | `pure` | Apply filters [out, in per group, spatial...] to [batch, in, spatial...]. The default follows neural cross-correlation. Flip only the spatial coordinates for mathematical convolution. |
| `std.ml.tensor.HOSVD p` | B | `pure` | Truncated higher-order SVD. Factor columns span the requested mode subspaces. Keep the projected core axes aligned with the input throughout the sweep. |

## std.ml.validation

[Source](../../library/packages/ml/evaluation/validation.hap)

Examples · [TrainTestSplit](../../library/tests/cases/ml/evaluation.hap#L37) · [KFold](../../library/tests/cases/ml/evaluation.hap#L40) · [CrossValidate](../../library/tests/cases/ml/evaluation.hap#L47) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ml.validation.TrainTestSplit p` | B | `pure` | Shuffle count indices with seed and use the first testSize positions for testing. Both resulting partitions must be nonempty. Return split with train and test or invalid or limit. |
| `std.ml.validation.KFold p` | B | `pure` | Shuffle count positions using seed, then split into k test folds and their complements. Earlier folds get the remainder. Return limit when k × count exceeds 16,777,216 cells. |
| `std.ml.validation.CrossValidate p` | B | `pure` | Score each seeded fold in order without retaining every split. The score callback receives train and test indices. Return scores and mean, or stop at the first failed or nonfinite score. |

## std.net

[Source](../../library/packages/network/transport/net.hap)

Examples · [ParseAddress](../../library/tests/cases/network/addresses.hap#L2) · [FormatAddress](../../library/tests/cases/network/addresses.hap#L5) · [Resolve](../../library/tests/cases/network/addresses.hap#L38) · [WithConnection](../../library/tests/fixtures/network/connection.hap#L8) · [WithListener](../../tools/benchmarker/suites/giga/hapanta/src/desk/app/main.hap#L11) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ParseAddress s` | B | `pure` | Parse an IPv4 or IPv6 literal without DNS. Return address with network-order bytes, or invalid. Host names require a separate resolver capability. |
| `std.net.FormatAddress address` | B | `pure` | Render network-order address bytes as dotted decimal or RFC 5952 IPv6 text. IPv4-mapped addresses retain a dotted-decimal suffix. |
| `⎕ resolver std.net.Resolve input` | C | `resolver` | Resolve a host name admitted by the resolver grant. Success returns resolved addresses. Handle denial or a host failure before selecting an address. Numeric literals can go straight to ParseAddress. |
| `⎕ port std.net.WithConnection spec` | D | `network` | Borrow a TCP source and sink for one run callback at the granted peer. bytes and ms may shorten the launch limits. Return from the callback before reusing its result outside the scope. |
| `⎕ port std.net.WithListener spec` | D | `network` | Borrow a TCP listener at the granted address. The callback receives the bound port and an accept request. Each accept lends one source and sink only until its own callback returns. |

## std.net.amqp

[Source](../../library/packages/messaging/amqp/v1/amqp.hap)

Examples · [Header](../../library/tests/cases/messaging/brokers.hap#L34) · [Protocol](../../library/tests/cases/messaging/brokers.hap#L34) · [Encode](../../library/tests/cases/messaging/brokers.hap#L39) · [Decode](../../library/tests/cases/messaging/brokers.hap#L39) · [Write](../../library/tests/cases/messaging/brokers.hap#L36) · [Read](../../library/tests/cases/messaging/brokers.hap#L37) · [Data](../../library/tests/cases/messaging/brokers.hap#L40) · [Message](../../library/tests/cases/messaging/brokers.hap#L41) · [Publish](../../library/tests/cases/messaging/providers.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.amqp.Header layer` | B | `pure` | AMQP 1.0 negotiation for the transport, TLS and SASL layers. |
| `std.net.amqp.Protocol b` | B | `pure` | Check the eight-byte preamble before accepting frames. |
| `std.net.amqp.Encode item` | B | `pure` | Encode one AMQP 1.0 value. Box list and map elements, using alternating distinct non-null keys and values for a map. Array constructors must agree and empty arrays need an explicit constructor. Stop after 64 nested levels or 65536 entries in one container. |
| `std.net.amqp.Decode data` | B | `pure` | Consume one AMQP value and return its unconsumed suffix. A short outer value returns incomplete. A complete container whose nested values exceed its declared extent returns invalid. |
| `std.net.amqp.Write spec` | B | `pure` | Build a channel frame from command, boxed fields and optional extended header in whole 32-bit words. Use channel zero for open, close and SASL. Validate before serializing a transfer payload. |
| `std.net.amqp.Read b` | B | `pure` | Decode one AMQP 1.0 or SASL frame. Check the header, performative’s field types and required values and return the unconsumed suffix. Only transfer carries a separate payload. |
| `std.net.amqp.Data bytes` | B | `pure` | Encode an AMQP data section for a transfer. |
| `std.net.amqp.Message b` | B | `pure` | Validate a complete message after joining transfers. Return ordered sections with exactly one body family. Enforce property and annotation types, section ordering and multiplicity. |
| `options std.net.amqp.Publish message` | B | `pure` | Send one pre-settled delivery on an established sender link. Put the topic in the message properties' to field and the payload in a data section. |

## std.net.amqp091

[Source](../../library/packages/messaging/amqp/v091/amqp091.hap)

Examples · [Header](../../library/tests/cases/messaging/brokers.hap#L48) · [Write](../../library/tests/cases/messaging/brokers.hap#L49) · [Read](../../library/tests/cases/messaging/brokers.hap#L51) · [Table](../../library/tests/cases/messaging/brokers.hap#L53) · [Fields](../../library/tests/cases/messaging/brokers.hap#L53) · [Method](../../library/tests/cases/messaging/brokers.hap#L54) · [Content](../../library/tests/cases/messaging/brokers.hap#L58) · [Assemble](../../library/tests/cases/messaging/brokers.hap#L59) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.amqp091.Header _` | B | `pure` | The RabbitMQ 0-9-1 protocol identifier precedes connection.start. |
| `std.net.amqp091.Write frame` | B | `pure` | The negotiated maximum includes seven header bytes and the final frame-end byte. |
| `std.net.amqp091.Read data` | B | `pure` | Check the frame terminator, channel-zero rules and declared payload size. |
| `std.net.amqp091.Table items` | B | `pure` | Encode a RabbitMQ field table of uniquely named, boxed entries. The signed 16-bit and 64-bit tags are s and l. Nested arrays omit names. Limit nesting to 32, entries to 65536 and data to 16 MiB. |
| `std.net.amqp091.Fields data` | B | `pure` | Decode a RabbitMQ field table, preserving order and the suffix. Empty or duplicate names fail. A partial outer table is incomplete and an inner value crossing its boundary is invalid. |
| `std.net.amqp091.Method spec` | B | `pure` | Select the method by name. Unknown extensions require numeric IDs and raw arguments. |
| `std.net.amqp091.Content spec` | B | `pure` | Encode a Basic content header and split the body across frames. Pass a nonzero channel and an optional maximum including eight bytes of overhead. The body is capped at 64 MiB. |
| `channel std.net.amqp091.Assemble data` | B | `pure` | Consume consecutive frames for one demultiplexed channel, preserving the next delivery. |

## std.net.cdns

[Source](../../library/packages/network/telemetry/dns/cdns.hap)

Examples · [Encode](../../library/tests/cases/network/telemetry.hap#L100) · [Decode](../../library/tests/cases/network/telemetry.hap#L106) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.cdns.Encode spec` | C | `pure` | Build an RFC 8618 file from absolute ticks, single-question transactions, address events and malformed packets. Each block owns its tables. Set maxItems from 1 to 4096, default 512. |
| `std.net.cdns.Decode data` | C | `pure` | Read a C-DNS file under a 16 MiB CBOR budget, depth 32 and 300000 items. Resolve references within each block and retain document cursors for optional fields outside the projected records. |

## std.net.dhcpv4

[Source](../../library/packages/network/configuration/dhcpv4.hap)

Examples · [Encode](../../library/tests/cases/network/configuration.hap#L18) · [Decode](../../library/tests/cases/network/configuration.hap#L15) · [Discover](../../library/tests/cases/network/configuration.hap#L11) · [Request](../../library/tests/cases/network/configuration.hap#L19) · [Lease](../../library/tests/cases/network/configuration.hap#L22) · [Renew](../../library/tests/cases/network/configuration.hap#L79) · [Decline](../../library/tests/cases/network/configuration.hap#L88) · [Release](../../library/tests/cases/network/configuration.hap#L92) · [Inform](../../library/tests/cases/network/configuration.hap#L135) · [Parameters](../../library/tests/cases/network/configuration.hap#L141) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.dhcpv4.Encode spec` | C | `pure` | Encode a BOOTP envelope with a message type and up to 252 unique options. Split values into 255-byte fragments, use no overload, pad to 300 bytes and reject packets above 65507 bytes. |
| `std.net.dhcpv4.Decode raw` | C | `pure` | Decode one DHCPv4 payload of 244 to 65507 bytes with an END marker. Join split options in options, file, then sname order before checking their lengths. |
| `std.net.dhcpv4.Discover spec` | C | `pure` | Build Ethernet DHCPDISCOVER for a caller-supplied xid and six-byte MAC. Request broadcast delivery and include the client identifier and parameter list. |
| `client std.net.dhcpv4.Request offer` | C | `pure` | Select an OFFER matching the client MAC and transaction ID. Use the server identifier option for the request even if siaddr is different. |
| `request std.net.dhcpv4.Lease ack` | C | `pure` | Match a REQUEST to an ACK or NAK. Return the address and relative renewal and rebinding times in seconds. Reject missing lease duration or out-of-order timers. |
| `client std.net.dhcpv4.Renew lease` | C | `pure` | Renew by unicast to the chosen server or rebind by broadcast. Both carry ciaddr and omit requested address and server identifier. |
| `client std.net.dhcpv4.Decline lease` | C | `pure` | Report a failed address conflict check on a proposed lease. |
| `client std.net.dhcpv4.Release lease` | C | `pure` | Inform the selected server that the bound address is no longer used. |
| `std.net.dhcpv4.Inform spec` | C | `pure` | Request configuration for an address acquired outside DHCP. There is no requested address, lease time or lease-renewal timer in this request. |
| `request std.net.dhcpv4.Parameters ack` | C | `pure` | Correlate an INFORM reply without treating the existing address as a new lease, even when a server echoes it in the offered-address field. |

## std.net.dhcpv6

[Source](../../library/packages/network/configuration/dhcpv6.hap)

Examples · [Encode](../../library/tests/cases/network/configuration.hap#L54) · [Decode](../../library/tests/cases/network/configuration.hap#L48) · [Unwrap](../../library/tests/cases/network/configuration.hap#L56) · [Association](../../library/tests/cases/network/configuration.hap#L66) · [ParseAssociation](../../library/tests/cases/network/configuration.hap#L67) · [Solicit](../../library/tests/cases/network/configuration.hap#L46) · [Match](../../library/tests/cases/network/configuration.hap#L50) · [Select](../../library/tests/cases/network/configuration.hap#L108) · [Request](../../library/tests/cases/network/configuration.hap#L114) · [Lease](../../library/tests/cases/network/configuration.hap#L122) · [Confirm](../../library/tests/cases/network/configuration.hap#L178) · [Renew](../../library/tests/cases/network/configuration.hap#L166) · [Rebind](../../library/tests/cases/network/configuration.hap#L172) · [Release](../../library/tests/cases/network/configuration.hap#L196) · [Decline](../../library/tests/cases/network/configuration.hap#L188) · [InformationRequest](../../library/tests/cases/network/configuration.hap#L208) · [Parameters](../../library/tests/cases/network/configuration.hap#L213) · [Transmission](../../library/tests/cases/network/configuration.hap#L225) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.dhcpv6.Encode spec` | C | `pure` | Emit an ordinary message with a 24-bit transaction ID or a relay layer with two 16-byte addresses. Check singleton options, 1024 options per level and 65527 bytes per message. |
| `std.net.dhcpv6.Decode raw` | C | `pure` | Parse one DHCPv6 message, retaining option order and opaque DUIDs. Keep relay-message contents encoded for explicit policy checks with Unwrap. |
| `std.net.dhcpv6.Unwrap message` | C | `pure` | Decode one relay-message option. Preserve the caller's outer message and reject a switch between relay-forward and relay-reply in nested layers. |
| `std.net.dhcpv6.Association spec` | C | `pure` | Write an IA_NA (3) or IA_PD (25) from id, t1, t2 and suboptions. Validate the resulting grants and return the encoded option. |
| `std.net.dhcpv6.ParseAssociation row` | C | `pure` | Read an IA_NA or IA_PD option. Check timers, delegated prefix lengths and the preferred and valid lifetimes before exposing nested entries. |
| `std.net.dhcpv6.Solicit spec` | C | `pure` | Request a non-temporary address or a delegated prefix. A Rapid Commit offer also permits a matching Reply in place of Advertise. |
| `request std.net.dhcpv6.Match reply` | C | `pure` | Match a response by message type, transaction, DUID and selected server. |
| `solicit std.net.dhcpv6.Select adverts` | C | `pure` | Rank at most 256 advertisements by preference. Keep arrival order on ties. Return agreed SOL_MAX_RT and INF_MAX_RT even if no usable offer remains. |
| `client std.net.dhcpv6.Request offer` | C | `pure` | Use a fresh transaction identifier for Request, retaining the selected server DUID and only the requested association. |
| `request std.net.dhcpv6.Lease reply` | C | `pure` | Expose only positive-lifetime entries on a matching Reply. The caller retains the other options, including the original lease timers. |
| `client std.net.dhcpv6.Confirm lease` | C | `pure` | Confirm an address association after a possible change of link. For delegated prefixes use Rebind with the prefix-probe timer profile. |
| `client std.net.dhcpv6.Renew lease` | C | `pure` | Renew with the allocating server, including all unexpired bindings. |
| `client std.net.dhcpv6.Rebind lease` | C | `pure` | Rebind without a server identifier, preserving the original IAID. |
| `client std.net.dhcpv6.Release lease` | C | `pure` | Release live entries already withdrawn from use. Indices are optional. |
| `client std.net.dhcpv6.Decline lease` | C | `pure` | Decline only addresses whose indices failed duplicate-address detection. |
| `std.net.dhcpv6.InformationRequest spec` | C | `pure` | Request stateless configuration, including information refresh times. |
| `request std.net.dhcpv6.Parameters reply` | C | `pure` | An Information-request cannot confer a lease. An absent refresh interval defaults to one day. The all-ones value represents infinity. |
| `message std.net.dhcpv6.Transmission spec` | C | `pure` | Use caller-supplied elapsed milliseconds and retransmission state to return bytes and timing. Require one elapsed-time option and saturate its centisecond count at 65535. |

## std.net.dns

[Source](../../library/packages/network/dns/dns.hap)

Examples · [Query](../../library/tests/cases/network/discovery.hap#L22) · [Decode](../../library/tests/cases/network/discovery.hap#L23) · [Frame](../../library/tests/cases/network/packets.hap#L73) · [Unframe](../../library/tests/cases/network/packets.hap#L74) · [OverUdp](../../library/tests/fixtures/network/packets.hap#L10) · [OverTcp](../../library/tests/fixtures/network/packets.hap#L11) · [OverTls](../../library/tests/fixtures/network/packets.hap#L12) · [OverHttps](../../library/tests/fixtures/network/packets.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.dns.Query spec` | C | `pure` | Encode one recursive question with a 16-bit id, type and optional class (default IN). Names allow a trailing dot and escaped dots or backslashes. Limit labels to 63 octets and the wire name to 255. |
| `std.net.dns.Decode data` | C | `pure` | Read all four DNS sections, bounding compression to earlier suffixes and 160 traversal steps. Keep original RDATA and parsed common values. Reject trailing bytes and report a limit above 1024 questions and records. |
| `std.net.dns.Frame data` | C | `pure` | Add the two-byte TCP or TLS length prefix to a 12 to 65535 byte DNS message. This operation checks length alone. |
| `std.net.dns.Unframe data` | C | `pure` | Read one stream frame and leave the remaining bytes in rest. Report need with the missing octet count, or invalid for lengths below 12. |
| `⎕ port std.net.dns.OverUdp spec` | D | `network` | Exchange one question with a fixed UDP resolver. A truncated reply remains visible so a caller can retry with a separate TCP grant. |
| `⎕ port std.net.dns.OverTcp spec` | D | `network` | Exchange one length-prefixed question on a scoped TCP connection. Require the response ID, name, class and type to match. |
| `⎕ port std.net.dns.OverTls spec` | D | `secure` | Exchange one framed question on the TLS client grant. Require a matching transaction and question before returning a decoded message. |
| `⎕ port std.net.dns.OverHttps spec` | D | `exchange` | POST application/dns-message to the requested path (default /dns-query) using a TLS exchange. Require a successful HTTP status, one matching media type and at most 65535 response bytes. |

## std.net.dnssd

[Source](../../library/packages/network/dns/dnssd.hap)

Examples · [Browse](../../library/tests/cases/network/discovery.hap#L8) · [Announce](../../library/tests/cases/network/discovery.hap#L11) · [Attributes](../../library/tests/cases/network/discovery.hap#L33) · [Resolve](../../library/tests/cases/network/discovery.hap#L13) · [Discover](../../library/tests/cases/network/discovery.hap#L53) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.dnssd.Browse spec` | C | `pure` | Build a PTR query for a service label, _tcp or _udp and a domain (default local). Use mDNS unless recursive requests ordinary DNS. |
| `std.net.dnssd.Announce spec` | C | `pure` | Emit PTR, SRV, TXT and one address for an instance. A zero TTL sends a goodbye. Reject duplicate TXT keys and cap the complete announcement at 9000 bytes. |
| `std.net.dnssd.Attributes strings` | C | `pure` | Read up to 1024 counted TXT strings of at most 255 bytes. Skip invalid keys and later ASCII case variants. Preserve arbitrary value bytes and distinguish a bare key from an empty value. |
| `spec std.net.dnssd.Resolve message` | C | `pure` | Join live PTR, SRV, TXT and address records in a decoded reply. Ignore incomplete or ambiguous instances. The caller handles cache expiry across packets. |
| `⎕ port std.net.dnssd.Discover spec` | D | `network` | Collect matching local advertisements on a fixed-destination listener. The source port defaults to 5353. A custom port supports local relays. |

## std.net.dtls

[Source](../../library/packages/network/dtls/dtls.hap)

Examples · [Client](../../library/tests/fixtures/network/dtls.hap#L8) · [Server](../../library/tests/fixtures/network/dtls.hap#L13) · [Finish](../../library/tests/fixtures/network/dtls.hap#L15) · [Protect](../../library/tests/fixtures/network/dtls.hap#L21) · [Receive](../../library/tests/fixtures/network/dtls.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ entropy std.net.dtls.Client spec` | D | `entropy` | Begin an external PSK handshake with identity (1–128 octets), a dedicated random 32-byte psk and peer. Send flight.bytes to the peer and retain flight.state privately for Finish. |
| `⎕ entropy std.net.dtls.Server spec` | D | `entropy` | Check a ClientHello against the expected identity and 32-byte PSK before obtaining an ephemeral key. Supply the sender as peer and the datagram as bytes. Continue with the returned flight state. |
| `state std.net.dtls.Finish bytes` | D | `pure` | Verify the peer flight. A ready result contains a private application state and the client Finished or server ACK to send. Keep state bound to the same session. |
| `state std.net.dtls.Protect data` | D | `pure` | Encrypt at most 16384 application bytes for the validated peer. Use the returned packet.state for the next operation. Never reuse the input state. A limit requires checking the size or starting a fresh session. |
| `⎕ entropy std.net.dtls.Receive spec` | D | `entropy` | Authenticate one datagram with state, bytes, from and monotonic nowMs. Keep received.state even for control events. Send any returned bytes to received.to, and deliver data only for a data event. |

## std.net.ftp

[Source](../../library/packages/network/transfer/ftp/ftp.hap)

Examples · [Command](../../library/tests/cases/network/file-transfer.hap#L5) · [Reply](../../library/tests/cases/network/file-transfer.hap#L7) · [Passive](../../library/tests/cases/network/file-transfer.hap#L13) · [Features](../../library/tests/cases/network/file-transfer.hap#L65) · [Listing](../../library/tests/cases/network/file-transfer.hap#L71) · [Entry](../../library/tests/cases/network/file-transfer.hap#L25) · [Transfer](../../library/tests/cases/network/file-transfer.hap#L82) · [TransferTls](../../library/tests/cases/network/file-transfer.hap#L87) · [WithClient](../../library/tests/fixtures/network/transfers.hap#L35) · [WithTls](../../library/tests/fixtures/network/transfers.hap#L36) · [Call](../../library/tests/fixtures/network/transfers.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ftp.Command spec` | D | `pure` | Encode a three- or four-letter uppercase name and optional argument as UTF-8. Reject control characters and commands over 512 octets including the final CRLF. |
| `std.net.ftp.Reply bytes` | D | `pure` | Decode one UTF-8 control response. Return its code, up to 128 lines and the exact unread suffix. A matching code followed by a space ends a multiline reply. |
| `std.net.ftp.Passive reply` | D | `pure` | Extract port 1 through 65535 from PASV or EPSV. Ignore the PASV address so the caller can keep the data socket on the control peer. |
| `std.net.ftp.Features reply` | D | `pure` | Extract a normalized feature list from an RFC 2389 FEAT reply. |
| `std.net.ftp.Listing bytes` | D | `pure` | Parse up to 8192 CRLF-terminated entries in at most 16 MiB. Return boxes in wire order, including repeated entries. Reject lines over 65535 octets. |
| `std.net.ftp.Entry line` | D | `pure` | Read one MLSD entry without its line terminator. Keep the filename and unknown facts, fold ASCII fact names and reject repeated names. |
| `⎕ port std.net.ftp.Transfer spec` | D | `network` | Run one binary transfer on an explicit plaintext grant. Keep data on the control peer. The file limit defaults to 16 MiB and cannot exceed 64 MiB. |
| `⎕ port std.net.ftp.TransferTls spec` | D | `secure` | Use implicit FTPS, or request AUTH TLS explicitly. Always protect both channels. Refusals and certificate errors have no cleartext fallback. |
| `⎕ port std.net.ftp.WithClient spec` | D | `network` | Authenticate on a plaintext grant and lend one serialized session to run. The session expires when the callback returns. |
| `⎕ port std.net.ftp.WithTls spec` | D | `secure` | Lend a protected FTP session to run. Authenticate after the TLS handshake and protect both control and passive data connections. |
| `⎕ client std.net.ftp.Call spec` | D | `scope` | Submit one operation on a borrowed session. Supply operation and any required path, upload body or byte limit. Login and TLS policy stay with the session. |

## std.net.icmp

[Source](../../library/packages/network/packets/icmp.hap)

Examples · [Encode](../../library/tests/cases/network/packets.hap#L51) · [Decode](../../library/tests/cases/network/packets.hap#L53) · [Echo](../../library/tests/cases/network/packets.hap#L50) · [Ping](../../library/tests/fixtures/network/packets.hap#L18) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `pair std.net.icmp.Encode spec` | C | `pure` | Write type, code and 4 to 65531 body bytes using the given endpoints. ICMPv6 includes the IPv6 pseudo-header in the checksum. Bad endpoint or field shapes return invalid. |
| `pair std.net.icmp.Decode data` | C | `pure` | Verify one ICMP message for the supplied address pair. Echo messages require code zero and expose id, sequence, reply and payload alongside the raw body. |
| `pair std.net.icmp.Echo spec` | C | `pure` | Build an echo request or reply using the address family, reply flag, 16-bit id and sequence, and payload octets. Return bytes or invalid without sending the message. |
| `⎕ port std.net.icmp.Ping bytes` | C | `network` | Send one echo to the unicast address fixed at launch. Supply at most 1024 payload octets. Larger requests return limit before contacting the host. |

## std.net.ip

[Source](../../library/packages/network/packets/ip.hap)

Examples · [Checksum](../../library/tests/cases/network/packets.hap#L9) · [Encode](../../library/tests/cases/network/packets.hap#L12) · [Decode](../../library/tests/cases/network/packets.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ip.Checksum bytes` | B | `pure` | Compute the 16-bit Internet checksum over network-order octets. Treat a final odd octet as the high byte of a padded word. An empty input gives 65535. A complete valid header gives zero. |
| `std.net.ip.Encode packet` | B | `pure` | Return bytes for an IPv4 packet with optional aligned header options, or an IPv6 base header and payload. Supply same-family endpoints, protocol, limit and payload octets. Return invalid for bad fields or excessive lengths. |
| `std.net.ip.Decode data` | B | `pure` | Read one complete IPv4 or IPv6 byte vector. Check version, declared length and the IPv4 header checksum. Return packet or invalid. IPv6 extension headers remain at the start of payload. |

## std.net.ipfix

[Source](../../library/packages/network/telemetry/flow/ipfix.hap)

Examples · [Element](../../library/tests/fixtures/network/telemetry.hap#L24) · [Field](../../library/tests/cases/network/telemetry.hap#L3) · [Unsigned](../../library/tests/cases/network/telemetry.hap#L4) · [Number](../../library/tests/fixtures/network/telemetry.hap#L26) · [Template](../../library/tests/cases/network/telemetry.hap#L25) · [Options](../../library/tests/fixtures/network/telemetry.hap#L67) · [Withdraw](../../library/tests/fixtures/network/telemetry.hap#L51) · [Data](../../library/tests/cases/network/telemetry.hap#L25) · [Session](../../library/tests/cases/network/telemetry.hap#L2) · [Encode](../../library/tests/cases/network/telemetry.hap#L26) · [Decode](../../library/tests/cases/network/telemetry.hap#L34) · [Unframe](../../library/tests/cases/network/telemetry.hap#L27) · [Flows](../../library/tests/cases/network/telemetry.hap#L35) · [Aggregate](../../library/tests/cases/network/telemetry.hap#L37) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ipfix.Element id` | C | `pure` | Look up a registered RFC 7012 information element by its IANA ID. Use the resulting type and default width when constructing a template. |
| `id std.net.ipfix.Field length` | C | `pure` | Construct an ordered IANA field with the supplied wire length. Set enterprise to a positive private enterprise number for a vendor-specific element. Template encoding checks the field. |
| `width std.net.ipfix.Unsigned value` | C | `pure` | Encode an exact unsigned integer in the requested number of octets. |
| `field std.net.ipfix.Number bytes` | C | `pure` | Recover an integer from its wire value and known information element. |
| `id std.net.ipfix.Template fields` | C | `pure` | Box an ordinary Template Set definition with the given ID and field order. Repeated elements retain distinct positions in every Data Record. |
| `id std.net.ipfix.Options spec` | C | `pure` | Box an Options Template. The first spec.scope fields of spec.fields identify the scope of each record. Scope and field counts are checked when the set is encoded. |
| `kind std.net.ipfix.Withdraw id` | C | `pure` | Withdraw one template or all of a kind using ID 2 or 3 on reliable transports. |
| `id std.net.ipfix.Data rows` | C | `pure` | Box a Data Set for the template ID. Supply one boxed vector of boxed wire values per row in template order. The session validates the values on encode. |
| `std.net.ipfix.Session spec` | C | `pure` | Create independent state per transport direction and observation domain. The default sequence is zero. Set udp for expiring templates and supply lifetime in seconds if the default 1800 is unsuitable. |
| `session std.net.ipfix.Encode spec` | C | `pure` | Write ordered sets for a single export time. Advance sequence by the number of Data Records only. Adopt the returned session only on success. A message may occupy at most 65535 octets. |
| `session std.net.ipfix.Decode raw` | C | `pure` | Decode ordered sets transactionally. Report a sequence discontinuity without assuming that it distinguishes loss from reordering. |
| `std.net.ipfix.Unframe raw` | C | `pure` | Split one IPFIX message from a reliable byte stream. Inspect the header before buffering the body, leaving the collector session untouched. |
| `keys std.net.ipfix.Flows set` | C | `pure` | Project a decoded ordinary Data Set by distinct, ordered IANA key IDs. Require unique packet and octet counters. Prefer millisecond timestamps and scale second timestamps to milliseconds. |
| `spec std.net.ipfix.Aggregate flows` | C | `pure` | Group half-open flow intervals by key and aligned time bin. Use proportional allocation by default or uniform, start, end or mid. Return a limit before expanding beyond 4096 contributions. |

## std.net.ipp

[Source](../../library/packages/network/printing/ipp/ipp.hap)

Examples · [Attribute](../../library/tests/cases/network/printing.hap#L20) · [Value](../../library/tests/cases/network/printing.hap#L31) · [Encode](../../library/tests/cases/network/printing.hap#L10) · [Decode](../../library/tests/cases/network/printing.hap#L8) · [Values](../../library/tests/cases/network/printing.hap#L30) · [Operation](../../library/tests/cases/network/printing.hap#L70) · [Request](../../library/tests/cases/network/printing.hap#L3) · [Respond](../../library/tests/cases/network/printing.hap#L50) · [Check](../../library/tests/cases/network/printing.hap#L53) · [Printer](../../library/tests/cases/network/printing.hap#L51) · [Jobs](../../library/tests/cases/network/printing.hap#L64) · [Advance](../../library/tests/cases/network/printing.hap#L66) · [Endpoint](../../library/tests/cases/network/printing.hap#L11) · [Plan](../../library/tests/cases/network/printing.hap#L4) · [Exchange](../../library/tests/fixtures/network/printing.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ipp.Attribute spec` | D | `pure` | Construct a boxed attribute from name, tag and value. The name is an ASCII keyword of at most 255 bytes. A collection carries a vector of boxed members. |
| `std.net.ipp.Value attribute` | D | `pure` | Read a boxed attribute. Check scalar lengths and ranges and preserve unknown extension payloads as bytes. A collection returns its member vector. |
| `std.net.ipp.Encode message` | D | `pure` | Serialize ordered groups and append the opaque document after the end marker. Repeated values for one attribute must be contiguous. Reject duplicate name runs and collections deeper than 16. |
| `std.net.ipp.Decode bytes` | D | `pure` | Read a complete message with at most 1024 groups and 1024 values per group or collection. Preserve additional values and the exact document tail. Return invalid for a partial field. |
| `message std.net.ipp.Values query` | D | `pure` | Return every boxed value with the requested name and numeric group tag, preserving message order across repeated groups. |
| `std.net.ipp.Operation code` | D | `pure` | Look up an RFC 8011 operation code and its job, document and URI requirements. Return unsupported for an unrecognized code. |
| `std.net.ipp.Request spec` | D | `pure` | Build a message with the required UTF-8 and language attributes first. Supply a positive id and a printer or job URI. The defaults are IPP/1.1 and language en. |
| `request std.net.ipp.Respond spec` | D | `pure` | Start a response with the request version, id, charset and language. Validate the status and optional operation attributes and groups before returning the message. |
| `printer std.net.ipp.Check request` | D | `pure` | Check target, operation, document format and job template capabilities. |
| `std.net.ipp.Printer response` | D | `pure` | Read printer status, supported attributes and operation ids. |
| `std.net.ipp.Jobs response` | D | `pure` | Extract job summaries from repeated job groups. |
| `job std.net.ipp.Advance event` | D | `pure` | Apply one printer or operator event to an IPP job state. |
| `std.net.ipp.Endpoint uri` | D | `pure` | Map an ipp or ipps URI to HTTP or HTTPS. Use port 631 by default and reject missing hosts, user information, invalid ports and fragments. |
| `std.net.ipp.Plan request` | D | `pure` | Build the application/ipp POST and endpoint for one validated request. No network access occurs during planning. |
| `⎕ port std.net.ipp.Exchange spec` | D | `exchange` | Send the planned POST through the granted exchange. Match the IPPS authority to the TLS grant and enforce maxBytes before returning the decoded response. |

## std.net.irc

[Source](../../library/packages/messaging/irc/irc.hap)

Examples · [Read](../../library/tests/cases/messaging/clients.hap#L104) · [Write](../../library/tests/cases/messaging/clients.hap#L110) · [Fold](../../library/tests/cases/messaging/clients.hap#L111) · [Channel](../../library/tests/cases/messaging/clients.hap#L112) · [Start](../../library/tests/cases/messaging/clients.hap#L117) · [Receive](../../library/tests/cases/messaging/clients.hap#L118) · [Route](../../library/tests/cases/messaging/clients.hap#L126) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.irc.Read data` | B | `pure` | Consume one CRLF-terminated UTF-8 IRC line of at most 512 bytes, preserving its prefix, parameters and following bytes. Interpret the fifteenth argument as the trailing parameter. |
| `std.net.irc.Write message` | B | `pure` | Build a 512-octet IRC line. Only the last parameter can be empty or contain spaces. |
| `std.net.irc.Fold word` | B | `pure` | Fold an IRC name for lookup. Treat square brackets, backslash and tilde as equivalent to braces, vertical bar and caret respectively. Preserve non-ASCII UTF-8 bytes. |
| `std.net.irc.Channel name` | B | `pure` | Check a channel name’s prefix, length, characters and safe channel ID. Return its folded key, local and modeless flags or invalid. |
| `std.net.irc.Start name` | B | `pure` | A local server tree with direct links, users, channels and memberships. |
| `state std.net.irc.Receive event` | B | `pure` | Apply an authenticated client or server event. The caller supplies the trusted source link and local nick independently of the untrusted line. |
| `state std.net.irc.Route spec` | B | `pure` | Resolve direct messages and channel fanout to local users and unique next hops. |

## std.net.kafka

[Source](../../library/packages/messaging/kafka/kafka.hap)

Examples · [Request](../../library/tests/cases/messaging/brokers.hap#L75) · [Read](../../library/tests/cases/messaging/brokers.hap#L69) · [Response](../../library/tests/cases/messaging/brokers.hap#L76) · [Reply](../../library/tests/cases/messaging/brokers.hap#L77) · [Versions](../../library/tests/cases/messaging/brokers.hap#L68) · [Metadata](../../library/tests/cases/messaging/brokers.hap#L70) · [Produce](../../library/tests/cases/messaging/brokers.hap#L94) · [Fetch](../../library/tests/cases/messaging/brokers.hap#L80) · [Offsets](../../library/tests/cases/messaging/brokers.hap#L192) · [Commit](../../library/tests/cases/messaging/brokers.hap#L196) · [Join](../../library/tests/cases/messaging/brokers.hap#L215) · [Assign](../../library/tests/cases/messaging/brokers.hap#L188) · [Sync](../../library/tests/cases/messaging/brokers.hap#L225) · [Heartbeat](../../library/tests/cases/messaging/brokers.hap#L233) · [Batch](../../library/tests/cases/messaging/brokers.hap#L87) · [Records](../../library/tests/cases/messaging/brokers.hap#L88) · [Results](../../library/tests/cases/messaging/brokers.hap#L100) · [Publish](../../library/tests/cases/messaging/providers.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.kafka.Request spec` | B | `pure` | Request headers v1 and v2 both use a signed, noncompact nullable client ID. |
| `std.net.kafka.Read data` | B | `pure` | Read one length-delimited request and retain unknown tags in increasing order. |
| `std.net.kafka.Response spec` | B | `pure` | ApiVersions always uses response header v0, even when the body is flexible. |
| `request std.net.kafka.Reply data` | B | `pure` | Reject a response intended for another outstanding request. |
| `std.net.kafka.Versions spec` | B | `pure` | ApiVersions v3 negotiates the usable API ranges before a version-specific request. |
| `std.net.kafka.Metadata spec` | B | `pure` | Metadata v9 distinguishes a null topic list (all) from an empty list (brokers only). |
| `std.net.kafka.Produce spec` | B | `pure` | Produce v9, one topic partition and one batch per call. |
| `std.net.kafka.Fetch spec` | B | `pure` | Fetch v12 as a consumer with a full, sessionless partition request. |
| `std.net.kafka.Offsets spec` | B | `pure` | Fetch the committed positions of one consumer group and topic (v6). |
| `std.net.kafka.Commit spec` | B | `pure` | OffsetCommit v8. The caller supplies the next offset, never the offset of the last processed message. Bind the commit to its generation. |
| `std.net.kafka.Join spec` | B | `pure` | Join an eager range group with a single-topic version-zero consumer subscription. The inner consumer protocol uses ordinary string lengths. |
| `std.net.kafka.Assign spec` | B | `pure` | Range assignment for the members subscribed to one topic. Sort the member ids so the same membership yields the same partition owners. |
| `std.net.kafka.Sync spec` | B | `pure` | Build a v4 SyncGroup request for a single topic. Supply Assign output on the leader and an empty assignments vector on a follower. Reject repeated members or partition IDs anywhere in the plan. |
| `std.net.kafka.Heartbeat spec` | B | `pure` | A rebalance error invalidates the current assignment until a new sync. |
| `std.net.kafka.Batch spec` | B | `pure` | Build a magic-2 RecordBatch with CRC32C. Use compression 0 for none, 1 for gzip, 2 for Xerial Snappy, 3 for LZ4 or 4 for Zstandard. Require 1 through 65536 records and at most 16 MiB including the header before and after compression. |
| `std.net.kafka.Records data` | B | `pure` | Decode one CRC32C-checked Kafka RecordBatch and retain trailing bytes. Preserve nullable fields, header order and gaps after compaction. Report broker append time when the timestamp type selects it. |
| `request std.net.kafka.Results data` | B | `pure` | Dispatch versioned response bodies after checking the response header. |
| `options std.net.kafka.Publish message` | B | `pure` | Produce a single unkeyed record on the caller-selected partition. |

## std.net.matrix

[Source](../../library/packages/messaging/matrix/matrix.hap)

Examples · [Request](../../library/tests/cases/messaging/matrix.hap#L7) · [Event](../../library/tests/cases/messaging/matrix.hap#L32) · [Reply](../../library/tests/cases/messaging/matrix.hap#L11) · [Call](../../library/tests/fixtures/network/matrix.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.matrix.Request spec` | D | `pure` | Build a credential-free client-server request. Supply one of raw JSON or content for custom events. Path and payload limits are 8192 bytes and 4 MiB. |
| `std.net.matrix.Event root` | D | `pure` | Inspect a JSON cursor for an event. Return the original root and content alongside id, sender, type, optional room and an exact millisecond timestamp. Reject unsafe integers or malformed identifiers. |
| `spec std.net.matrix.Reply response` | D | `pure` | Match a JSON response up to 16 MiB. Keep root cursors, validate event and room identifiers, and prefer a numeric Retry-After header for error.retryMs. |
| `⎕ port std.net.matrix.Call spec` | D | `exchange` | Exchange one bounded JSON message at the exact granted HTTPS homeserver. Supply token except for public operations. No redirection, automatic retry or credential storage. |

## std.net.mdns

[Source](../../library/packages/network/dns/mdns.hap)

Examples · [Query](../../library/tests/cases/network/configuration.hap#L274) · [Decode](../../library/tests/cases/network/discovery.hap#L9) · [Lookup](../../library/tests/fixtures/network/packets.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.mdns.Query spec` | C | `pure` | Encode one Internet-class mDNS question without recursion. The optional unicast flag requests a unicast response. The transaction ID defaults to zero. |
| `std.net.mdns.Decode data` | C | `pure` | Decode a multicast DNS packet. Expose the question unicast bit and record flush bit apart from class, retaining the whole class on OPT records. |
| `⎕ port std.net.mdns.Lookup spec` | C | `network` | Send a single legacy query from an ephemeral port to the granted mDNS group. Require the ID and echoed question to match. |

## std.net.membership

[Source](../../library/packages/network/coordination/membership/membership.hap)

Examples · [Start](../../library/tests/cases/network/membership.hap#L4) · [Leave](../../library/tests/cases/network/membership.hap#L51) · [Encode](../../library/tests/cases/network/membership.hap#L7) · [Decode](../../library/tests/cases/network/membership.hap#L8) · [Probe](../../library/tests/cases/network/membership.hap#L12) · [Receive](../../library/tests/cases/network/membership.hap#L9) · [Schedule](../../library/tests/cases/network/membership.hap#L70) · [Tick](../../library/tests/cases/network/membership.hap#L22) · [Admit](../../library/tests/cases/network/membership.hap#L48) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.membership.Start spec` | D | `pure` | Initialize 1 to 64 distinct positive 32-bit member IDs including spec.id. On restart supply a durable incarnation greater than this identity's last announcement. |
| `std.net.membership.Leave state` | D | `pure` | Cancel this member's probe, mark its roster entry as left and return gossip for the remaining live members. |
| `std.net.membership.Encode message` | D | `pure` | Encode one Hapanta HM1 datagram with 1 to 64 distinct gossip rows. Reject inconsistent probe routing, unknown status names and out-of-range IDs or incarnations. |
| `std.net.membership.Decode bytes` | D | `pure` | Read an entire 33 to 600 byte HM1 datagram. Reject duplicate or zero identities and malformed routing fields. Authenticate the sender in the transport before calling Receive. |
| `state std.net.membership.Probe spec` | D | `pure` | Start one direct probe. Supply a randomized peer selection and up to eight other, distinct members for the indirect second phase. |
| `state std.net.membership.Receive event` | D | `pure` | Receive an authenticated packet. An indirect peer forwards the result only to the original requester. Stale acknowledgements never clear a different in-flight probe, even if they name the same target. |
| `state std.net.membership.Schedule request` | D | `pure` | Expire timers and optionally schedule at most one new probe. A delayed caller does not cause a burst of missed probes. |
| `state std.net.membership.Tick now` | D | `pure` | Advance the clock. A missed probe causes suspicion before failure. Timeouts without indirect helpers skip directly to suspicion. |
| `state std.net.membership.Admit peer` | D | `pure` | Admit a new peer only after the caller validates its identity. Reuse of an old id needs a newer incarnation to supersede its tombstone. |

## std.net.mqtt

[Source](../../library/packages/messaging/mqtt/mqtt.hap)

Examples · [Write](../../library/tests/cases/messaging/brokers.hap#L14) · [Read](../../library/tests/cases/messaging/brokers.hap#L14) · [Matches](../../library/tests/cases/messaging/brokers.hap#L18) · [Start](../../library/tests/cases/messaging/brokers.hap#L27) · [Advance](../../library/tests/cases/messaging/brokers.hap#L27) · [Publish](../../library/tests/cases/messaging/providers.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.mqtt.Write p` | B | `pure` | Frame one MQTT 5 packet from its command and related fields. Validate that command’s flags, reasons, packet ID, singleton properties and bounds. A PUBLISH with an empty topic requires a nonzero alias. |
| `std.net.mqtt.Read data` | B | `pure` | Decode one MQTT 5 packet of at most 16 MiB remaining length. Preserve subsequent bytes in frame.rest. Distinguish split input from malformed packet fields and reserved flags. |
| `filter std.net.mqtt.Matches topic` | B | `pure` | Test a shared or ordinary MQTT filter against a concrete topic. Keep empty levels, reject NUL or more than 65535 UTF-8 bytes and exclude dollar-prefixed names from an initial wildcard. Invalid input is false. |
| `std.net.mqtt.Start maximum` | B | `pure` | Initialize outbound QoS tracking with the peer’s Receive Maximum from 1 through 65535. Keep one state per connection. |
| `state std.net.mqtt.Advance packet` | B | `pure` | Record a sent publish or subscription and process the corresponding acknowledgements. A successful PUBREC yields a PUBREL in send. A duplicate resends it. Reject mismatched or reused identifiers. |
| `options std.net.mqtt.Publish message` | B | `pure` | Publish through the common topic/payload interface, preserving negotiated QoS options. |

## std.net.nats

[Source](../../library/packages/messaging/nats/nats.hap)

Examples · [Connect](../../library/tests/cases/messaging/providers.hap#L28) · [Subscribe](../../library/tests/cases/messaging/framing.hap#L35) · [Publish](../../library/tests/cases/messaging/framing.hap#L24) · [Read](../../library/tests/cases/messaging/framing.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.nats.Connect options` | B | `pure` | CONNECT carries a JSON object. The caller chooses credentials and TLS. |
| `std.net.nats.Subscribe spec` | B | `pure` | Frame a SUB command with topic, subscription ID sid and optional queue. Allow a full-token asterisk or a final greater-than wildcard. Reject empty levels or whitespace. |
| `options std.net.nats.Publish message` | B | `pure` | Frame a binary PUB or HPUB. Supply an optional reply subject and raw NATS/1.0 headers, including the final blank line. The combined payload and headers must fit 16 MiB and the control line 4096 bytes. |
| `std.net.nats.Read bytes` | B | `pure` | Decode a case-insensitive server operation. Preserve subjects, subscription IDs, header bytes, binary payloads and the unconsumed tail. A partial line or payload returns incomplete. The control line including CRLF is bounded to 4096 bytes and the combined body to 16 MiB. |

## std.net.netconf

[Source](../../library/packages/network/management/netconf/netconf.hap)

Examples · [Hello](../../library/tests/cases/network/management.hap#L11) · [Request](../../library/tests/cases/network/management.hap#L19) · [Frame](../../library/tests/cases/network/management.hap#L28) · [Unframe](../../library/tests/cases/network/management.hap#L20) · [Negotiate](../../library/tests/cases/network/management.hap#L12) · [Reply](../../library/tests/cases/network/management.hap#L46) · [Subscription](../../library/tests/cases/network/management.hap#L99) · [Notification](../../library/tests/cases/network/management.hap#L122) · [Receive](../../library/tests/fixtures/network/remote.hap#L27) · [Call](../../library/tests/cases/network/management.hap#L48) · [WithClient](../../library/tests/cases/network/management.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.netconf.Hello spec` | D | `pure` | Advertise 1 to 1,024 distinct capabilities including a base version. Return delimiter-framed XML. Only the server supplies a positive session ID fitting 32 bits. |
| `std.net.netconf.Request spec` | D | `pure` | Wrap one operation from std.formats.xml.Element as an RPC. Encode the message ID as an XML attribute and apply the requested NETCONF framing. |
| `version std.net.netconf.Frame bytes` | D | `pure` | Frame 1 to 4,194,304 XML octets with base version "1.0" or "1.1". Reject a delimiter collision in 1.0. Chunk sizes count octets. |
| `version std.net.netconf.Unframe bytes` | D | `pure` | Extract one XML message as frame.bytes and leave pipelined input in frame.rest. Accept up to 4,096 chunks totalling 4 MiB. A split header or short chunk returns incomplete. |
| `local std.net.netconf.Negotiate data` | D | `pure` | Read a delimiter-framed hello and choose the highest shared base version. Exactly one peer supplies a session ID. Keep bytes after the hello for the first RPC. |
| `spec std.net.netconf.Reply data` | D | `pure` | Match rpc-reply by expanded name and message ID. Keep data namespaces available through the original parsed root, including vendor extensions. |
| `std.net.netconf.Subscription spec` | D | `pure` | Build a create-subscription operation for Call. Omit startTime for live delivery. A bounded replay includes both startTime and stopTime. |
| `version std.net.netconf.Notification data` | D | `pure` | Parse a single framed RFC 5277 notification. Expose the event time, XML payload and any unconsumed bytes for the next message. |
| `⎕ std.net.netconf.Receive channel` | D | `scope` | Drain queued notifications before reading another message. Reading without an active subscription fails before any I/O. |
| `⎕ channel std.net.netconf.Call spec` | D | `scope` | A supplied exchange takes framed bytes. A client lent by WithClient fills in the negotiated version and refuses conflicting requests. |
| `⎕ port std.net.netconf.WithClient spec` | D | `network` | Authenticate and enter the netconf SSH subsystem. Exchange hellos, run sequential operations, then close the NETCONF session and channel. |

## std.net.nfs

[Source](../../library/packages/network/filesystems/nfs/nfs.hap)

Examples · [Request](../../library/tests/cases/network/nfs.hap#L9) · [Frame](../../library/tests/cases/network/nfs.hap#L26) · [Unframe](../../library/tests/cases/network/nfs.hap#L23) · [Reply](../../library/tests/cases/network/nfs.hap#L13) · [OverTcp](../../library/tests/fixtures/network/filesystems.hap#L14) · [OverUdp](../../library/tests/cases/network/nfs.hap#L59) · [WithConnection](../../library/tests/fixtures/network/filesystems.hap#L56) · [Call](../../library/tests/fixtures/network/filesystems.hap#L40) · [Read](../../library/tests/cases/network/nfs.hap#L143) · [Write](../../library/tests/cases/network/nfs.hap#L159) · [List](../../library/tests/cases/network/nfs.hap#L172) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.nfs.Request spec` | D | `pure` | Build one unframed NFSv3 or MOUNT call from operation and a 32-bit xid. Supply an opaque handle of at most 64 bytes when required. Omit auth for AUTH_NONE. |
| `std.net.nfs.Frame bytes` | D | `pure` | Prefix a record of at most 2 MiB with one final RPC fragment marker. The returned bytes include the marker. |
| `std.net.nfs.Unframe raw` | D | `pure` | Reassemble up to 1024 fragments and 2 MiB of payload. Return bytes and rest on success, need for the next partial header or fragment and limit when either budget is exhausted. |
| `spec std.net.nfs.Reply data` | D | `pure` | Match one complete datagram or RPC record against the request xid and procedure. Keep RPC, authentication, NFS and malformed-body errors distinct. |
| `⎕ port std.net.nfs.OverTcp spec` | D | `network` | Execute a single RPC on the granted TCP service, without automatic retransmission after a possibly applied write. |
| `⎕ port std.net.nfs.OverUdp spec` | D | `network` | Send one unframed RPC datagram to the granted MOUNT or NFS endpoint. Check the transaction id before interpreting the procedure result. |
| `⎕ port std.net.nfs.WithConnection spec` | D | `network` | Assign one transaction number per request on a serialized TCP stream. Failed validation consumes no XID. Treat a malformed reply, wrong XID or transport failure as terminal. Keep valid remote errors recoverable. |
| `⎕ session std.net.nfs.Call spec` | D | `scope` | Use the borrowed TCP session to issue one procedure. Omit xid and auth. The connection supplies both and advances xid only after successful encoding. |
| `⎕ session std.net.nfs.Read spec` | D | `scope` | Read up to 16 MiB at the requested offset. Continue on short reads, stop on EOF, and report noProgress if the peer supplies neither bytes nor EOF. |
| `⎕ session std.net.nfs.Write spec` | D | `scope` | Write up to 16 MiB and check the stability verifier through COMMIT when needed. A failed transfer reports the acknowledged prefix separately from the reason. |
| `⎕ session std.net.nfs.List spec` | D | `scope` | Follow opaque directory cookies and verifiers through the final page. Reject repeated cursors. The default limit is 8192 entries and the maximum is 65536. |

## std.net.ntp

[Source](../../library/packages/network/time/ntp.hap)

Examples · [Timestamp](../../library/tests/cases/network/time.hap#L4) · [Instant](../../library/tests/cases/network/time.hap#L17) · [Encode](../../library/tests/cases/network/time.hap#L19) · [Decode](../../library/tests/cases/network/time.hap#L11) · [Request](../../library/tests/cases/network/time.hap#L5) · [Sample](../../library/tests/cases/network/time.hap#L20) · [Exchange](../../library/tests/cases/network/time.hap#L89) · [Authenticate](../../library/tests/cases/network/time.hap#L52) · [Verify](../../library/tests/cases/network/time.hap#L55) · [Interleave](../../library/tests/cases/network/time.hap#L26) · [InterleavedSample](../../library/tests/cases/network/time.hap#L32) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ntp.Timestamp t` | D | `pure` | Project an instant onto the unsigned 32.32 NTP clock. Return exact ticks modulo one era. Fractional ticks round down, including before the 1900 epoch. |
| `pivot std.net.ntp.Instant stamp` | D | `pure` | Expand an unsigned 64-bit timestamp relative to the supplied pivot. Resolve a half-era tie toward the later era and round once to nanoseconds. Out-of-range timestamps return invalid. |
| `std.net.ntp.Encode packet` | D | `pure` | Encode the header and ordered extension vector. Use four reference ID octets and unsigned 64-bit timestamps. Each extension must occupy a multiple of four bytes, at least 16 bytes or 28 for the final field. |
| `std.net.ntp.Decode data` | D | `pure` | Parse 48 to 65535 octets of NTPv4 without a MAC. Preserve the full extension type, classification, order and boxed value bytes. Use Verify for an authenticated trailer. |
| `std.net.ntp.Request sent` | D | `pure` | Build a 48-byte client request using the supplied transmit instant. No system clock is read. The wire timestamp wraps every 2³² seconds. |
| `sent std.net.ntp.Sample spec` | D | `pure` | Match spec.packet to the transmit instant on the left. Supply the local arrival in spec.received. Return signed offset and delay in nanoseconds, or kiss, unsynchronized or invalid. |
| `⎕ port std.net.ntp.Exchange sent` | D | `network` | Each exchange uses a fresh connected UDP socket with a system-selected ephemeral port. |
| `credentials std.net.ntp.Authenticate p` | D | `pure` | Append a nonzero 32-bit key ID and an AES-128-CMAC over the header and extensions. Supply credentials.id and the shared 16-byte credentials.key. The last extension may occupy 16 bytes. |
| `credentials std.net.ntp.Verify raw` | D | `pure` | Check the expected key ID and compare the AES-CMAC before exposing packet fields. Supply the same 16-byte key and ID as Authenticate. An invalid trailer returns invalid. |
| `previous std.net.ntp.Interleave sent` | D | `pure` | Form an RFC 9769 client request using the previous valid exchange and its local transmit instant. |
| `previous std.net.ntp.InterleavedSample current` | D | `pure` | Use the earlier exchange's T1,T2,T4 and the corrected T3. Also handle basic fallback. |

## std.net.nts

[Source](../../library/packages/network/time/nts.hap)

Examples · [Establish](../../library/tests/cases/network/time.hap#L88) · [KeyRequest](../../library/tests/cases/network/time.hap#L59) · [KeyResponse](../../library/tests/cases/network/time.hap#L62) · [Exporter](../../library/tests/cases/network/time.hap#L65) · [Protect](../../library/tests/cases/network/time.hap#L68) · [Open](../../library/tests/cases/network/time.hap#L70) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.net.nts.Establish ⟨⟩` | D | `secure` | Negotiate keys and cookies over a TLS 1.3 client grant, normally on TCP port 4460. |
| `std.net.nts.KeyRequest ⟨⟩` | D | `pure` | Return NTS-KE bytes offering NTPv4 and AEAD_AES_SIV_CMAC_256 (15). Send only inside an authenticated TLS 1.3 connection with ALPN ntske/1. |
| `std.net.nts.KeyResponse data` | D | `pure` | Parse a complete NTS-KE reply into negotiated server, port, cookies and algorithm. Ignore unknown optional records. Reject duplicate singleton records, unsupported choices and unknown critical records. |
| `std.net.nts.Exporter direction` | D | `pure` | Inputs for the TLS exporter, once per direction on the same negotiated connection. |
| `session std.net.nts.Protect spec` | D | `pure` | Protect an NTPv4 request or reply using the directional 32-byte key, aligned unique ID, 48-byte header, cookie and 16-byte nonce. A client may reserve up to seven replacement cookies. |
| `session std.net.nts.Open raw` | D | `pure` | Authenticate a protected datagram using the directional key and expected unique ID. Return verified header and cookies. Trailing fields after the authenticator are excluded from the result. |

## std.net.printermib

[Source](../../library/packages/network/printing/mib/printermib.hap)

Examples · [Object](../../library/tests/cases/network/printing.hap#L94) · [Instance](../../library/tests/cases/network/printing.hap#L91) · [Resolve](../../library/tests/cases/network/printing.hap#L93) · [Errors](../../library/tests/cases/network/printing.hap#L97) · [Subunit](../../library/tests/cases/network/printing.hap#L98) · [Supply](../../library/tests/cases/network/printing.hap#L99) · [Alert](../../library/tests/cases/network/printing.hap#L102) · [Changes](../../library/tests/cases/network/printing.hap#L106) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.printermib.Object name` | D | `pure` | Look up one case-sensitive SMI column name. Return its syntax, access mode, OID and ordered index names or unknown if the column is absent. |
| `name std.net.printermib.Instance indices` | D | `pure` | Append positive integer indices to the named column OID. Enforce each table's index count, the 16-bit subunit limit and the wider alert index. |
| `std.net.printermib.Resolve oid` | D | `pure` | Split a Printer MIB instance OID into its column and indices. Return unknown for unrecognized columns and invalid for malformed index vectors. |
| `std.net.printermib.Errors bytes` | D | `pure` | Decode the first 15 network-order bits of hrPrinterDetectedErrorState. Return active names in bit order and treat missing trailing octets as zero. |
| `std.net.printermib.Subunit status` | D | `pure` | Separate availability, noncritical, critical, online and transition status. |
| `std.net.printermib.Supply reading` | D | `pure` | Interpret a supply level and capacity in the same units. Distinguish unrestricted, unknown and some from measured levels. Include a floored percentage for a positive capacity. |
| `std.net.printermib.Alert row` | D | `pure` | Validate and interpret a Printer MIB alert row. |
| `previous std.net.printermib.Changes current` | D | `pure` | Compare uptime and Counter32 samples. A lower uptime reports a reset. Otherwise compute wrapped differences and flag more events than supplied alerts. |

## std.net.proxy

[Source](../../library/packages/network/proxy/proxy.hap)

Examples · [Greeting](../../library/tests/cases/network/packets.hap#L115) · [Request](../../library/tests/cases/network/packets.hap#L117) · [Reply](../../library/tests/cases/network/packets.hap#L118) · [Datagram](../../library/tests/cases/network/packets.hap#L121) · [DecodeDatagram](../../library/tests/cases/network/packets.hap#L122) · [Login](../../library/tests/cases/network/packets.hap#L132) · [HttpRequest](../../library/tests/cases/network/packets.hap#L127) · [WithTunnel](../../library/tests/fixtures/network/packets.hap#L14) · [WithRelay](../../library/tests/fixtures/network/proxy.hap#L29) · [Send](../../library/tests/fixtures/network/proxy.hap#L16) · [Receive](../../library/tests/fixtures/network/proxy.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.proxy.Greeting methods` | C | `pure` | Write the SOCKS5 method list in preference order. Accept 1 to 255 octets and reject the no-acceptable-methods response code 255. |
| `std.net.proxy.Request spec` | C | `pure` | Encode SOCKS5 CONNECT (1), BIND (2) or UDP ASSOCIATE (3) for host and port. Preserve a domain as UTF-8 bytes for remote resolution. |
| `std.net.proxy.Reply data` | C | `pure` | Read a SOCKS5 status, host and port. Keep subsequent bytes in rest, return need for a partial endpoint, or invalid for malformed framing. |
| `std.net.proxy.Datagram spec` | C | `pure` | Prefix a byte payload with an unfragmented SOCKS5 UDP target. The complete datagram may occupy up to 65507 bytes. |
| `std.net.proxy.DecodeDatagram data` | C | `pure` | Recover a SOCKS5 UDP source and payload. Report nonzero fragment numbers under fragment and reject invalid reserved bytes. |
| `std.net.proxy.Login credentials` | C | `pure` | Encode username and password with one-octet lengths, each 1 to 255 UTF-8 bytes. The RFC 1929 message carries both strings in cleartext. |
| `std.net.proxy.HttpRequest spec` | D | `pure` | Format HTTP CONNECT with the same authority and explicit nonzero port in Host and the request target. Bracket IPv6 and limit optional Basic credentials to an 8192-byte authorization value. |
| `⎕ port std.net.proxy.WithTunnel spec` | D | `network` | Use one buffered reader across method choice, both BIND replies and application data. The ready callback can announce the listener over the application's primary connection before waiting for a peer. |
| `⎕ port std.net.proxy.WithRelay spec` | D | `network` | Ask for UDP ASSOCIATE without guessing the client's externally visible endpoint. Only the numeric control peer can act as relay. |
| `⎕ relay std.net.proxy.Send spec` | D | `scope` | Send one unfragmented payload on the associated UDP socket. |
| `⎕ relay std.net.proxy.Receive spec` | D | `scope` | The socket filters out non-relay senders. Return the encapsulated source and payload without interpreting the application protocol. |

## std.net.psamp

[Source](../../library/packages/network/telemetry/flow/psamp.hap)

Examples · [Select](../../library/tests/cases/network/telemetry.hap#L86) · [Cascade](../../library/tests/cases/network/telemetry.hap#L67) · [Report](../../library/tests/cases/network/telemetry.hap#L73) · [Inspect](../../library/tests/fixtures/network/telemetry.hap#L95) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `selector std.net.psamp.Select input` | C | `pure` | Apply one sampling rule. Count positions and elapsed microseconds start at zero. Supply the draw explicitly for probabilistic selectors, with an f64 draw in [0,1) for probability sampling. |
| `selectors std.net.psamp.Cascade inputs` | C | `pure` | Apply boxed selectors and matching inputs in order. Return selection with selected and passed, stopping at the first exclusion to preserve downstream sampler state. |
| `session std.net.psamp.Report spec` | C | `pure` | Encode an IPFIX message with sequence, selector and statistics options. Pass at most 4096 packets. An empty sample exports counts without a packet Data Set. |
| `std.net.psamp.Inspect set` | C | `pure` | Read basic reports in any field order. Other packet section types and optional fields remain available in the original IPFIX Data Set. |

## std.net.quic

[Source](../../library/packages/network/quic/quic.hap)

Examples · [EncodeInteger](../../library/tests/cases/network/packets.hap#L104) · [DecodeInteger](../../library/tests/cases/network/packets.hap#L109) · [Inspect](../../library/tests/cases/network/packets.hap#L110) · [Exchange](../../library/tests/fixtures/network/packets.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.quic.EncodeInteger n` | D | `pure` | Encode an exact integer from 0 to 2^62−1 in the shortest QUIC representation. Return invalid outside this range. |
| `std.net.quic.DecodeInteger data` | D | `pure` | Read one QUIC integer, accepting legal longer encodings. Return value and rest under integer, or need with the missing octet count. |
| `std.net.quic.Inspect data` | D | `pure` | Read the version, connection IDs and unconsumed long-header bytes without interpreting protected fields. Limit v1 and v2 IDs to 20 bytes and require whole 32-bit entries for version negotiation. |
| `⎕ port std.net.quic.Exchange bytes` | C | `network` | Send bytes and FIN on one bidirectional stream using the supplied QUIC transport grant. Read until peer FIN or a transport failure. |

## std.net.raft

[Source](../../library/packages/network/coordination/raft/raft.hap)

Examples · [Start](../../library/tests/cases/network/raft.hap#L3) · [Encode](../../library/tests/cases/network/raft.hap#L6) · [Decode](../../library/tests/cases/network/raft.hap#L7) · [Tick](../../library/tests/cases/network/raft.hap#L4) · [Receive](../../library/tests/cases/network/raft.hap#L8) · [Propose](../../library/tests/cases/network/raft.hap#L32) · [ReadIndex](../../library/tests/cases/network/raft.hap#L316) · [Reconfigure](../../library/tests/cases/network/raft.hap#L172) · [Compact](../../library/tests/cases/network/raft.hap#L62) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.raft.Start spec` | D | `pure` | Initialize one of up to 255 distinct voters and learners, or restore a complete step.stable with the original peer set. Supply a monotonic now and jitter in [0,election). Persist step.stable before sending, installing a snapshot or applying entries. |
| `std.net.raft.Encode rpc` | D | `pure` | Encode one Hapanta HR1 RPC. A batch contains at most 256 consecutive entries with nondecreasing terms. Check command sizes, configuration markers and positive read tokens before encoding. |
| `std.net.raft.Decode bytes` | D | `pure` | Decode one complete HR1 frame. Return invalid for malformed fields or trailing entry bytes. The carrier must authenticate the sender before Receive. |
| `state std.net.raft.Tick event` | D | `pure` | Run election and heartbeat timers at event.now with event.jitter below the election interval. Reject a clock regression. A leader without recent quorum contact steps down on expiry. |
| `state std.net.raft.Receive rpc` | D | `pure` | Apply a validated RPC addressed to this replica by an authenticated peer. Preserve later entries on a replay. Return conflict for any attempt to replace a committed entry or change a command without a new term. |
| `state std.net.raft.Propose data` | D | `pure` | Offer up to 65,536 command bytes to a leader. Replication may still be pending. Execute only the entries in step.apply after persisting the step. |
| `state std.net.raft.ReadIndex token` | D | `pure` | Ask a fresh quorum to confirm leadership without a log entry. A strictly increasing positive token in this term identifies the read. Apply through step.read.index before serving that request. |
| `state std.net.raft.Reconfigure voters` | D | `pure` | Promote only caught-up replicas. Require a committed current-term entry and serialize membership changes. A new leader finishes a pending transition through ordinary replication, including after a crash. |
| `state std.net.raft.Compact spec` | D | `pure` | Replace an applied, committed prefix ending at spec.index with a complete snapshot up to 16 MiB. Retain the voter configuration at that index and every later entry. |

## std.net.restconf

[Source](../../library/packages/network/management/restconf/restconf.hap)

Examples · [Path](../../library/tests/cases/network/management.hap#L72) · [Request](../../library/tests/cases/network/management.hap#L69) · [Reply](../../library/tests/cases/network/management.hap#L83) · [Call](../../library/tests/fixtures/network/management.hap#L33) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.restconf.Path spec` | D | `pure` | Build an absolute RESTCONF resource path with up to 128 steps and 64 distinct query names. Percent-encode each list key separately in schema order. Limit the target to 8,192 bytes. |
| `std.net.restconf.Request spec` | D | `pure` | Validate a method, resource and optional ifMatch precondition. Accept YANG JSON or XML bodies up to 4 MiB. Return an HTTP message without performing I/O. |
| `method std.net.restconf.Reply reply` | D | `pure` | Keep error documents and status codes, and distinguish a successful bodyless response or conditional GET from a parsed data resource. |
| `⎕ port std.net.restconf.Call spec` | D | `exchange` | Send a validated request through a TLS-backed HTTP exchange. Read at most spec.limit response bytes, default and maximum 4 MiB, then classify the reply by method and status. |

## std.net.sftp

[Source](../../library/packages/network/remote/sftp/sftp.hap)

Examples · [Request](../../library/tests/cases/network/remote.hap#L19) · [Reply](../../library/tests/cases/network/remote.hap#L20) · [WithClient](../../library/tests/fixtures/network/remote.hap#L102) · [Call](../../library/tests/cases/network/remote.hap#L52) · [Get](../../library/tests/fixtures/network/remote.hap#L8) · [Put](../../library/tests/fixtures/network/remote.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.sftp.Request spec` | D | `pure` | Encode a version 3 request with a 32-bit id. INIT omits the id. File offsets are unsigned 64-bit integers and each read or write is limited to 32768 bytes. |
| `spec std.net.sftp.Reply data` | D | `pure` | Check a complete response against the operation and id. Decode up to 4096 names or 256 extension pairs. Return mismatch for a different request id. |
| `⎕ port std.net.sftp.WithClient spec` | D | `network` | Negotiate SFTP version 3 over a pinned SSH subsystem. Lend the initialized client and the peer's extension list to run for the duration of the callback. |
| `⎕ client std.net.sftp.Call spec` | D | `scope` | Send one request over the borrowed channel. Read a single length-prefixed response up to 1 MiB and retain any following packet for the next call. |
| `⎕ client std.net.sftp.Get spec` | D | `scope` | Read a regular file up to the supplied limit of at most 16 MiB. Probe EOF at the limit and report a failed close separately. |
| `⎕ client std.net.sftp.Put spec` | D | `scope` | Create or truncate a regular file and write at most 16 MiB in successive 32 KiB blocks. Validate the byte vector before opening the destination. |

## std.net.smb

[Source](../../library/packages/network/filesystems/smb/smb.hap)

Examples · [Request](../../library/tests/cases/network/smb.hap#L11) · [Frame](../../library/tests/cases/network/smb.hap#L17) · [Unframe](../../library/tests/cases/network/smb.hap#L18) · [Reply](../../library/tests/cases/network/smb.hap#L41) · [WithConnection](../../library/tests/fixtures/network/filesystems.hap#L16) · [WithShare](../../library/tests/cases/network/smb.hap#L69) · [Call](../../library/tests/fixtures/network/filesystems.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.smb.Request spec` | D | `pure` | Encode a single SMB 2.1 request. Supply an unsigned message id and a 16-byte key for established-session commands. Limit read and write counts to 65536 bytes. |
| `std.net.smb.Frame bytes` | D | `pure` | Prefix a 64-byte through 1 MiB SMB message with the direct TCP type byte and 24-bit network-order length. |
| `std.net.smb.Unframe raw` | D | `pure` | Read one direct TCP frame and preserve its unread suffix. Return need for incomplete input and invalid for bad type or length. |
| `spec std.net.smb.Reply data` | D | `pure` | Verify response authentication before accepting the status or data. Check command, message, session and tree identifiers. Return unauthenticated or mismatch separately. |
| `⎕ port std.net.smb.WithConnection spec` | D | `network` | Lend a reader and sink on a single granted TCP connection. The callback owns negotiation, authentication and message identifiers until it returns. |
| `⎕ port std.net.smb.WithShare spec` | D | `network` | Establish one signed SMB 2.1 disk share. Pass server tokens, including the final token, to authenticate. Only a verified session can reach run. The share closes on return. |
| `⎕ session std.net.smb.Call spec` | D | `scope` | A borrowed share fills in the session, tree, credits and ID. The lower-level connection takes the complete request from its caller. |

## std.net.snmp

[Source](../../library/packages/network/management/snmp/snmp.hap)

Examples · [Localize](../../library/tests/cases/network/snmp.hap#L63) · [Encode](../../library/tests/cases/network/snmp.hap#L13) · [Decode](../../library/tests/cases/network/snmp.hap#L15) · [Reply](../../library/tests/cases/network/snmp.hap#L18) · [Notification](../../library/tests/cases/network/snmp.hap#L121) · [Accept](../../library/tests/cases/network/snmp.hap#L39) · [Receive](../../library/tests/fixtures/network/notifications.hap#L5) · [Exchange](../../library/tests/fixtures/network/management.hap#L9) · [Discover](../../library/tests/cases/network/snmp.hap#L106) · [Synchronize](../../library/tests/cases/network/snmp.hap#L108) · [Walk](../../library/tests/cases/network/snmp.hap#L94) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `engine std.net.snmp.Localize password` | D | `pure` | Derive one SHA-256 USM key for a 5 to 32 byte engine ID and an 8 to 1,048,576 byte password. Localize authentication and privacy keys separately. Keep the keys private. |
| `std.net.snmp.Encode spec` | D | `pure` | Encode one SNMP version "1", "2c" or "3" message up to 65,507 bytes and 1,024 bindings. Community strings are explicit raw bytes. A failed USM exchange never selects another version. |
| `policy std.net.snmp.Decode bytes` | D | `pure` | Decode a single BER message under the caller's version and identity policy. A v3 policy always requires an authenticated, time-checked USM envelope. |
| `request std.net.snmp.Reply bytes` | D | `pure` | Verify request ID, version, security identity and scoped context before accepting a response. Keep protocol errors distinct from malformed packets. |
| `std.net.snmp.Notification spec` | D | `pure` | Build a v2c or v3 Trap or Inform PDU with the two mandatory bindings. Supply only the additional bindings in spec.bindings. |
| `policy std.net.snmp.Accept bytes` | D | `pure` | Validate a notification, normalize its OID and retain the original message. Only informs carry a nonempty acknowledgement to send. |
| `⎕ listener std.net.snmp.Receive policy` | D | `scope` | Receive once and restrict any acknowledgement to the original datagram sender. Return address metadata without the write capability. |
| `⎕ port std.net.snmp.Exchange spec` | D | `network` | Perform a request against a fixed UDP agent. Retransmission policy and allocation of fresh request IDs belong to the manager. |
| `⎕ port std.net.snmp.Discover spec` | D | `network` | Ask the granted agent for an untrusted USM engine ID. Validate that candidate independently before key localization and synchronization. |
| `⎕ port std.net.snmp.Synchronize spec` | D | `network` | Authenticate a single clock response with a fresh message ID. Only this empty GET permits an unsynchronized engine clock. Never let a caller-supplied field relax the ordinary Decode time window. |
| `⎕ port std.net.snmp.Walk spec` | D | `network` | Page through a single OID subtree. An incomplete result can resume after the returned last OID with freshly allocated IDs and salts. |

## std.net.ssdp

[Source](../../library/packages/network/discovery/ssdp.hap)

Examples · [Search](../../library/tests/cases/network/discovery.hap#L37) · [Announce](../../library/tests/cases/network/discovery.hap#L41) · [Decode](../../library/tests/cases/network/discovery.hap#L39) · [Discover](../../library/tests/cases/network/discovery.hap#L55) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ssdp.Search spec` | C | `pure` | Write a multicast M-SEARCH with a visible search target, an allowed multicast Host and an integer MX from 1 to 5 seconds. |
| `std.net.ssdp.Announce spec` | C | `pure` | Build an alive, byebye or response packet. Match the USN to the target, require a server and HTTP location for live entries and limit the wire message to 8192 bytes. |
| `std.net.ssdp.Decode bytes` | C | `pure` | Parse a single bodyless SSDP request, response or notification. Reject repeated headers regardless of ASCII case and enforce the 8192-byte message limit. |
| `⎕ port std.net.ssdp.Discover spec` | D | `network` | Search on a granted bound socket. Correlate ST with the requested target and retain one live response per USN and location. The peer and advertised URL are data, never authority to fetch that URL. |

## std.net.ssh

[Source](../../library/packages/network/remote/ssh/ssh.hap)

Examples · [Proposal](../../library/tests/cases/network/remote.hap#L6) · [CheckProposal](../../library/tests/cases/network/remote.hap#L8) · [Execute](../../library/tests/cases/network/remote.hap#L65) · [WithSubsystem](../../library/tests/cases/network/remote.hap#L61) · [WithShell](../../library/tests/cases/network/remote.hap#L84) · [Resize](../../library/tests/cases/network/remote.hap#L101) · [EndInput](../../library/tests/cases/network/remote.hap#L104) · [Send](../../library/tests/cases/network/remote.hap#L68) · [Receive](../../library/tests/cases/network/remote.hap#L70) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.ssh.Proposal cookie` | D | `pure` | Build an SSH_MSG_KEXINIT payload for the fixed SSH-2 profile. Supply a fresh 16-byte cookie for every exchange. |
| `std.net.ssh.CheckProposal packet` | D | `pure` | Inspect one KEXINIT payload of at most 35000 bytes. Check algorithm lists in both directions and the reserved word. Acceptance does not authenticate the peer. |
| `⎕ port std.net.ssh.Execute spec` | D | `network` | Run a trusted command on the pinned host. Supply a 32-byte host key, a 32-byte client seed and up to 1 MiB of stdin. Limit stdout and stderr together to at most 16 MiB. Missing exit status is minus one. |
| `⎕ port std.net.ssh.WithSubsystem spec` | D | `network` | Open one named subsystem and lend its authenticated channel to run. The subsystem name must be 1 through 255 visible ASCII octets. |
| `⎕ port std.net.ssh.WithShell spec` | D | `network` | Run an interactive shell with an optional, explicitly requested PTY. A rejected terminal request ends the session before a shell is started. |
| `⎕ channel std.net.ssh.Resize size` | D | `scope` | Resize a negotiated PTY. The peer sends no success response. |
| `⎕ std.net.ssh.EndInput channel` | D | `scope` | Send EOF on the borrowed channel. This closes only the input direction. Continue receiving output until the peer closes the channel. |
| `⎕ channel std.net.ssh.Send data` | D | `scope` | Write one bounded byte vector on a borrowed shell or subsystem channel. |
| `⎕ channel std.net.ssh.Receive nothing` | D | `scope` | Receive one chunk of stdout or stderr, or the terminal exit status. |

## std.net.stomp

[Source](../../library/packages/messaging/stomp/stomp.hap)

Examples · [Write](../../library/tests/cases/messaging/brokers.hap#L3) · [Read](../../library/tests/cases/messaging/brokers.hap#L5) · [Heartbeats](../../library/tests/cases/messaging/brokers.hap#L8) · [Publish](../../library/tests/cases/messaging/providers.hap#L12) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.stomp.Write f` | B | `pure` | Write one STOMP 1.2 command with ordered headers and a binary body. Insert content-length for nonempty payloads or validate the supplied length. Allow at most 256 fields, 8192 octets per line and 16 MiB of data. |
| `std.net.stomp.Read data` | B | `pure` | Decode one STOMP 1.2 frame or heartbeat. Keep duplicates in wire order and use the first value for protocol decisions. Return incomplete for a split line or body. Reject invalid escapes and missing headers. |
| `local std.net.stomp.Heartbeats remote` | B | `pure` | Negotiate local send and receive intervals in milliseconds from two comma-separated send,receive offers. An absent offer is an empty string. Zero disables its direction. |
| `options std.net.stomp.Publish message` | B | `pure` | Send a binary-safe message to a STOMP destination. |

## std.net.syslog

[Source](../../library/packages/network/telemetry/syslog/syslog.hap)

Examples · [Parse](../../library/tests/cases/messaging/clients.hap#L47) · [Write](../../library/tests/cases/messaging/clients.hap#L50) · [Priority](../../library/tests/cases/messaging/clients.hap#L44) · [FromEvent](../../library/tests/cases/network/telemetry.hap#L9) · [Frame](../../library/tests/cases/network/telemetry.hap#L171) · [Unframe](../../library/tests/fixtures/network/telemetry.hap#L11) · [Datagram](../../library/tests/cases/network/telemetry.hap#L18) · [ReadFrame](../../library/tests/fixtures/network/syslog-listener.hap#L1) · [WriteFrame](../../library/tests/fixtures/network/syslog-transport.hap#L4) · [WithClient](../../library/tests/fixtures/network/syslog-transport.hap#L20) · [WithServer](../../library/tests/fixtures/network/syslog-listener.hap#L10) · [SendUdp](../../library/tests/fixtures/network/syslog-transport.hap#L14) · [ReceiveUdp](../../library/tests/fixtures/network/syslog-listener.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.syslog.Parse data` | D | `pure` | Parse a version 1 message of at most 1 MiB. Keep an absent body distinct from an empty one. Validate UTF-8 after a BOM, leave other bodies opaque and preserve unknown parameter escapes. |
| `std.net.syslog.Write m` | D | `pure` | Serialize an RFC 5424 record. Use present to distinguish an empty body from no MSG, and utf8 to add a BOM. Reject duplicate structured data IDs. Preserve repeated parameters in order within an element. |
| `facility std.net.syslog.Priority severity` | D | `pure` | Return priority with the RFC 5424 PRI value for exact facility 0–23 and severity 0–7. Reject values outside these ranges as invalid. |
| `spec std.net.syslog.FromEvent event` | D | `pure` | Convert a validated std.telemetry.log.Event to an RFC 5424 message. Only its explicit public fields enter the caller's enterprise SD element. |
| `std.net.syslog.Frame data` | D | `pure` | Prefix the complete nonempty message with its decimal octet count and one space. Count any BOM and allow at most 1 MiB. |
| `std.net.syslog.Unframe data` | D | `pure` | Extract the first octet-counted frame and its unconsumed suffix. Require a positive decimal length with no leading zero and enforce the message limit before slicing. |
| `spec std.net.syslog.Datagram data` | D | `pure` | RFC 5426 has one unframed message per datagram. Without a known path budget use the conservative payload size for the selected IP family. |
| `⎕ reader std.net.syslog.ReadFrame _` | D | `source` | Read the ASCII length and exactly that many message octets. Keep the buffered reader for the whole connection so read-ahead stays available for the next frame. |
| `⎕ sink std.net.syslog.WriteFrame data` | D | `sink` | Write a single checked length-prefixed frame to the borrowed sink. Leave embedded newlines intact and add no line terminator. |
| `⎕ port std.net.syslog.WithClient spec` | D | `secure` | Borrow a TLS connection for spec.run using the secure grant's trust anchors and expected peer name. Frame each message sent over the stream. |
| `⎕ port std.net.syslog.WithServer spec` | D | `secure` | Run spec.run with a scoped secure Syslog listener. Each connection carries a stream of octet-counted messages. |
| `⎕ port std.net.syslog.SendUdp spec` | D | `network` | Send a single message through an admitted UDP socket with OS checksums. |
| `⎕ port std.net.syslog.ReceiveUdp _` | D | `network` | Receive one complete datagram on a UDP grant. Never join datagrams. |

## std.net.tcp

[Source](../../library/packages/network/packets/tcp.hap)

Examples · [Encode](../../library/tests/cases/network/packets.hap#L42) · [Decode](../../library/tests/cases/network/packets.hap#L44) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `pair std.net.tcp.Encode segment` | C | `pure` | Write one checked TCP segment for a same-family address pair. Supply from, to, sequence, ack, flags, window and payload. Optional header bytes must be 32-bit aligned and at most 40 bytes. |
| `pair std.net.tcp.Decode data` | C | `pure` | Verify the data offset, length and checksum for one TCP segment and its IP endpoints. Return segment with raw options and payload, or invalid. No stream reassembly is performed. |

## std.net.tftp

[Source](../../library/packages/network/transfer/tftp/tftp.hap)

Examples · [Encode](../../library/tests/cases/network/file-transfer.hap#L33) · [Decode](../../library/tests/cases/network/file-transfer.hap#L35) · [Netascii](../../library/tests/cases/network/file-transfer.hap#L47) · [Local](../../library/tests/cases/network/file-transfer.hap#L49) · [Negotiate](../../library/tests/cases/network/file-transfer.hap#L37) · [Download](../../library/tests/fixtures/network/transfers.hap#L30) · [Upload](../../library/tests/fixtures/network/transfers.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.tftp.Encode spec` | C | `pure` | Serialize an RRQ, WRQ, DATA, ACK, ERROR or nonempty OACK. Requests are limited to 512 octets, DATA to 65464 payload octets and options to 32 unique ASCII names. |
| `std.net.tftp.Decode data` | C | `pure` | Decode exactly one UDP payload. Normalize ASCII modes and option names. Preserve a final empty DATA packet and reject trailing bytes after an ACK. |
| `std.net.tftp.Netascii bytes` | C | `pure` | Convert local LF to CR LF and literal CR to CR NUL. The returned byte vector may be twice the length of the input. |
| `std.net.tftp.Local bytes` | C | `pure` | Decode a fully reassembled netascii byte vector so CR pairs can cross block boundaries. Return invalid for a trailing CR or an unknown escape. |
| `request std.net.tftp.Negotiate reply` | C | `pure` | Match an OACK against the original request by ASCII name. Reject new keys and increased block or window sizes. An RRQ requests tsize with zero. |
| `⎕ port std.net.tftp.Download spec` | C | `network` | Read from the granted server and pin the first same-host transfer ID. |
| `⎕ port std.net.tftp.Upload spec` | C | `network` | Send a byte vector of at most 16 MiB. Include the final empty DATA packet for exact block multiples and complete the last acknowledgement before returning. |

## std.net.tls

[Source](../../library/packages/network/transport/tls.hap)

Examples · [WithClient](../../library/tests/cases/web/http-stream.hap#L20) · [WithServer](../../library/tests/fixtures/network/listener.hap#L12) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.net.tls.WithClient spec` | D | `secure` | The launcher owns trust, expected peer names and server certificates. Supply alpn as a 1 to 255 byte identifier to require that exact application protocol before borrowing the secured byte stream. |
| `⎕ port std.net.tls.WithServer spec` | D | `secure` | Borrow a TLS 1.3 listener with the endpoint and certificate from the secure server grant. The listener callback accepts connections and the peer handler borrows each secured stream. |

## std.net.udp

[Source](../../library/packages/network/packets/udp.hap)

Examples · [Encode](../../library/tests/cases/network/packets.hap#L27) · [Decode](../../library/tests/cases/network/packets.hap#L29) · [Exchange](../../library/tests/cases/network/realtime-contracts.hap#L140) · [WithPeer](../../library/tests/fixtures/network/dtls.hap#L85) · [Send](../../library/tests/fixtures/network/discovery.hap#L5) · [WithListener](../../library/tests/fixtures/network/discovery.hap#L65) · [Join](../../library/tests/fixtures/network/scoped-sockets.hap#L4) · [Leave](../../library/tests/fixtures/network/scoped-sockets.hap#L5) · [Receive](../../library/tests/fixtures/network/discovery.hap#L6) · [Reply](../../library/tests/fixtures/network/scoped-sockets.hap#L18) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `pair std.net.udp.Encode message` | B | `pure` | Write a UDP datagram with from and to ports, payload octets and the checksum for the given address pair. At most 65527 payload bytes fit. The computed zero checksum is written as 65535. |
| `pair std.net.udp.Decode data` | B | `pure` | Verify datagram length and endpoint checksum. IPv4 permits an absent checksum and reports checked false. An absent checksum on IPv6 or any incorrect checksum returns invalid. |
| `⎕ port std.net.udp.Exchange bytes` | D | `network` | Send bytes and wait for one datagram using a UDP grant or a borrowed WithPeer socket. Handle denied and timeout before opening bytes. The caller matches the transaction and authenticates any reply. |
| `⎕ port std.net.udp.WithPeer run` | D | `network` | Keep one UDP socket and source port across calls to run. The grant selects the remote endpoint or admits a listener that pins the first peer. The raw send and receive requests expire when run returns. |
| `⎕ port std.net.udp.Send bytes` | D | `network` | Send one byte vector through a bound sender or a granted UDP endpoint. The receiver comes from the grant or scope. The sent count reports local delivery to the transport. |
| `⎕ port std.net.udp.WithListener spec` | D | `network` | Borrow one datagram listener for the run callback. The network grant fixes the local endpoint and multicast policy. Optional bytes and ms can only shorten the limits. |
| `⎕ std.net.udp.Join listener` | D | `scope` | Rejoin the multicast group on the interface fixed in the listener grant. An already active membership succeeds without joining a second time. |
| `⎕ std.net.udp.Leave listener` | D | `scope` | Stop receiving this group. A subsequent Join can resume membership. |
| `⎕ listener std.net.udp.Receive spec` | D | `scope` | Receive one complete datagram on the borrowed listener. Use timeoutMs up to 300000 and bytes up to 65535 to shorten this read. Out-of-range fields return limit. |
| `⎕ datagram std.net.udp.Reply bytes` | D | `scope` | Send bytes to the source captured by this datagram, even after the listener has received later messages. The sender is scoped to the listener. |

## std.net.unix

[Source](../../library/packages/network/transport/unix.hap)

Examples · [WithConnection](../../library/tests/fixtures/network/scoped-sockets.hap#L85) · [WithListener](../../library/tests/fixtures/network/scoped-sockets.hap#L84) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ port std.net.unix.WithConnection spec` | C | `network` | Borrow a local source and sink at the absolute Unix socket path in a unix-connect grant. The callback cannot select another endpoint. Both handles expire on return. |
| `⎕ port std.net.unix.WithListener spec` | C | `network` | Bind the path in a unix-listen grant and lend accept to the listener callback. Handle bindFailed for an occupied path. Each accepted stream is scoped to its handler. |

## std.net.xmpp

[Source](../../library/packages/messaging/xmpp/xmpp.hap)

Examples · [Jid](../../library/tests/cases/messaging/xmpp.hap#L6) · [Open](../../library/tests/cases/messaging/xmpp.hap#L13) · [Read](../../library/tests/cases/messaging/xmpp.hap#L3) · [Message](../../library/tests/cases/messaging/xmpp.hap#L37) · [Presence](../../library/tests/cases/messaging/xmpp.hap#L44) · [Iq](../../library/tests/cases/messaging/xmpp.hap#L47) · [Manage](../../library/tests/cases/messaging/xmpp.hap#L54) · [Advance](../../library/tests/cases/messaging/xmpp.hap#L57) · [WithClient](../../library/tests/cases/messaging/xmpp.hap#L74) · [Send](../../library/tests/fixtures/network/xmpp.hap#L5) · [Receive](../../library/tests/fixtures/network/xmpp.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.xmpp.Jid word` | B | `pure` | Prepare an ASCII username, IDNA domain or bracketed IPv6 and optional NFC resource. Return local, domain, resource, bare and full spellings. Reject empty explicit parts and oversized JIDs. |
| `std.net.xmpp.Open domain` | B | `pure` | Open an XMPP 1.0 client stream addressed to a domainpart. |
| `std.net.xmpp.Read data` | B | `pure` | Parse one client stream opening, closing, stanza or extension and return rest. Retain the XML node, reject duplicate text languages and decode signed presence priority. Append more bytes on incomplete. |
| `std.net.xmpp.Message spec` | B | `pure` | Emit a message with optional chat state, receipt request, received ID or stable origin. Supply a stanza id to request delivery confirmation. |
| `std.net.xmpp.Presence spec` | B | `pure` | Format directed or broadcast presence including optional XEP-0045 join. |
| `std.net.xmpp.Iq spec` | B | `pure` | Issue an IQ for roster, ping, service discovery or a supplied payload. |
| `std.net.xmpp.Manage spec` | B | `pure` | Begin XEP-0198 stream management, optionally requesting resumption. |
| `state std.net.xmpp.Advance event` | B | `pure` | Feed one local or incoming XEP-0198 event. Count handled stanzas modulo 2^32. On failed resumption return pending bytes after the peer’s last acknowledgement. |
| `⎕ port std.net.xmpp.WithClient spec` | D | `secure` | Direct TLS or an explicit STARTTLS grant. The launcher selects the TLS name and trust anchor independently of the JID. |
| `⎕ session std.net.xmpp.Send data` | C | `scope` | Send a complete serialized stanza on a borrowed session. |
| `⎕ session std.net.xmpp.Receive nothing` | C | `scope` | Receive one frame, retaining any following bytes for the next call. |

## std.net.zmq

[Source](../../library/packages/messaging/zmq/zmq.hap)

Examples · [Greeting](../../library/tests/cases/messaging/framing.hap#L41) · [Handshake](../../library/tests/cases/messaging/framing.hap#L42) · [Ready](../../library/tests/cases/messaging/providers.hap#L49) · [Write](../../library/tests/cases/messaging/framing.hap#L45) · [Publish](../../library/tests/cases/messaging/providers.hap#L23) · [Read](../../library/tests/cases/messaging/framing.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.net.zmq.Greeting _` | B | `pure` | A 64-octet greeting with the standard backwards-compatible signature. |
| `std.net.zmq.Handshake bytes` | B | `pure` | Read one 64-byte ZMTP 3.x NULL greeting. Require a zero as-server flag and reserved bytes. Return the peer minor version and unconsumed bytes or unsupported for a different major version or mechanism. |
| `std.net.zmq.Ready kind` | B | `pure` | Send required Socket-Type metadata for a NULL handshake. |
| `flags std.net.zmq.Write payload` | B | `pure` | Frame at most 16 MiB. Use 0 for a final message part, 1 for MORE or 4 for a command starting with a length-prefixed ASCII name. The payload length selects the one-byte or eight-byte size field. |
| `options std.net.zmq.Publish message` | B | `pure` | Publish a two-part PUB message with the subscription prefix first. |
| `std.net.zmq.Read bytes` | B | `pure` | Read one ZMTP 3 frame within a 16 MiB body budget. Return either a part with more or a command and its data. Reject reserved flag bits, nonalphabetic command names and invalid heartbeat sizes. |

## std.os

[Source](../../library/packages/system/host/information/os.hap)

Examples · [Info](../../library/tests/fixtures/system/host.hap#L2) · [Timing](../../library/tests/fixtures/system/observations.hap#L7) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.Info ⟨⟩` | C | `system` | Return info with the platform, host and process architectures, active logical CPU count, page size and total and available physical bytes. An unrecognized architecture is unknown. A failed query is unavailable. |
| `⎕ machine std.os.Timing ⟨⟩` | C | `system` | Read uptimeMs and estimate bootUnixMs in the same timing record. Uptime includes suspended time. A wall clock adjustment can change the estimated boot instant without changing the boot session. |

## std.os.device

[Source](../../library/packages/system/host/information/osdevice.hap)

Examples · [List](../../library/tests/fixtures/system/observations.hap#L25) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.device.List ⟨⟩` | C | `system` | Return up to 4,096 boxed raw input device records with a numeric type and capabilities for mouse buttons, keyboard keys or HID identifiers and usage. A failed or oversized enumeration returns unavailable. This call does not start an input stream. |

## std.os.directory

[Source](../../library/packages/system/host/identity/osdirectory.hap)

Examples · [Standard](../../library/tests/fixtures/system/observations.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ user std.os.directory.Standard ⟨⟩` | C | `user` | Return config, data, cache and runtime under directories using the granted account’s platform application directories. Return unavailable for a missing base. The locations may not exist and confer no file access. |

## std.os.environment

[Source](../../library/packages/system/process/osenvironment.hap)

Examples · [Read](../../library/tests/fixtures/development/peer.hap#L4) · [Expand](../../library/tests/cases/system/fundamentals.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ env std.os.environment.Read input` | C | `env` | Read a granted variable by name as present or absent. Pass unit to read the entire granted snapshot, which excludes all other names. |
| `variables std.os.environment.Expand template` | B | `pure` | Expand %name% once against an explicit record. %% emits one percent. Return expanded, missing with the first absent name, invalid for bad delimiters or non-text values, or limit beyond 256 substitutions or 65,536 UTF-8 bytes of input or output. |

## std.os.mount

[Source](../../library/packages/system/host/information/osmount.hap)

Examples · [List](../../library/tests/fixtures/system/observations.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.mount.List ⟨⟩` | C | `system` | List mounted paths or assigned Windows drive roots under mounts. This includes network and removable drives. A listed drive may be offline, and a root name grants no file access. Query capacity through a file grant. |

## std.os.permission

[Source](../../library/packages/system/files/ospermission.hap)

Examples · [Descriptor](../../library/tests/fixtures/system/volumes.hap#L13) · [Check](../../library/tests/fixtures/system/denied.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ files std.os.permission.Descriptor path` | C | `files` | Read a file's security descriptor beneath the granted root. Windows returns sddl with owner, group and discretionary ACL. Linux and macOS return posix with numeric uid, gid and mode bits. Return unavailable when the descriptor cannot be read. |
| `⎕ files std.os.permission.Check spec` | C | `files` | Probe read or write access for spec.path. Return allowed with a flag, or invalid for another mode. Check actual access again when opening the resource. |

## std.os.power

[Source](../../library/packages/system/host/information/ospower.hap)

Examples · [Status](../../library/tests/fixtures/system/observations.hap#L27) · [Changes](../../library/tests/cases/system/fundamentals.hap#L18) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.power.Status ⟨⟩` | C | `system` | Report AC state, battery flags, charge percent and remaining seconds as known or unknown, plus cumulative sleepMs. A failed host sample returns unavailable. |
| `before std.os.power.Changes after` | B | `pure` | Compare two status snapshots and list changed fields in ac, battery, percent, sleepMs order. Ignore changes in the remaining-seconds estimate so a countdown alone produces no event. |

## std.os.process

[Source](../../library/packages/system/process/osprocess.hap)

Examples · [List](../../library/tests/fixtures/system/observations.hap#L9) · [Usage](../../library/tests/fixtures/system/observations.hap#L10) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.process.List ⟨⟩` | C | `system` | Return processes with pid, parent, threads and name. The Windows snapshot is capped at 65,536 entries. Report limit or unavailable on failure. Process identifiers may be reused. |
| `⎕ machine std.os.process.Usage ⟨⟩` | C | `system` | Return usage for this process with pid, started and cumulative kernel and user times in Windows 100 ns ticks. Resident, peak resident and private memory are byte counts. Return unavailable on failure. |

## std.os.resource

[Source](../../library/packages/system/host/information/osresource.hap)

Examples · [Sample](../../library/tests/fixtures/system/observations.hap#L13) · [Limits](../../library/tests/fixtures/system/observations.hap#L15) · [Utilization](../../library/tests/cases/system/fundamentals.hap#L12) · [Load](../../library/tests/cases/system/fundamentals.hap#L15) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ machine std.os.resource.Sample ⟨⟩` | C | `system` | Read cumulative idle, kernel and user time in 100 ns units under sample. Kernel includes idle. On a multigroup Windows host these counters describe the calling thread’s primary processor group. A failed query returns unavailable. |
| `⎕ machine std.os.resource.Limits ⟨⟩` | C | `system` | Job membership and configured per-process and per-job memory limits in bytes, plus the active process cap. Each enabled bound is tagged limit. A numeric zero without its flag is unset. |
| `before std.os.resource.Utilization after` | B | `pure` | Compare two samples from the same processor group. Return the exact fraction of nonidle time. A reset, negative counter, kernel time below idle or a zero interval returns invalid. |
| `previous std.os.resource.Load runnable` | B | `pure` | Update one, five and fifteen minute exponential averages every five seconds. Start at 0f64‿0f64‿0f64 and pass the previous load vector on each tick. Supply a nonnegative exact count of runnable tasks up to 2^53. Invalid or nonfinite observations return invalid. |

## std.os.service

[Source](../../library/packages/system/host/signals/osservice.hap)

Examples · [Run](../../library/tests/fixtures/system/observations.hap#L30) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ lifecycle std.os.service.Run spec` | C | `lifecycle` | Invoke start with unit for opened state. Wait for a signal or a timeout from 0 through 3,600,000 ms, then invoke stop with the state even after a fault. Reject invalid durations before start. Forward acquisition failures and report cleanup failures under closeFailed. |

## std.os.signal

[Source](../../library/packages/system/host/signals/ossignal.hap)

Examples · [Wait](../../library/tests/fixtures/system/host.hap#L12) · [Notify](../../library/tests/fixtures/system/host.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ lifecycle std.os.signal.Wait milliseconds` | C | `lifecycle` | Wait for a sticky shutdown event and return signal or timeout. Use zero milliseconds for one poll. Reject nonintegers and delays outside 0 through 3,600,000 ms with range. |
| `⎕ lifecycle std.os.signal.Notify ⟨⟩` | C | `lifecycle` | Signal the supplied lifecycle and return notified. The event stays set for future waiters. No global process lookup is involved. |

## std.os.user

[Source](../../library/packages/system/host/identity/osuser.hap)

Examples · [Current](../../library/tests/fixtures/system/host.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ identity std.os.user.Current ⟨⟩` | C | `user` | Use the user grant to return the current process account name, domain, textual SID and profile directory under user. A failed lookup returns unavailable. The path grants no file access. |

## std.parse.ast

[Source](../../library/packages/text/parsing/ast.hap)

Examples · [Node](../../library/tests/cases/text/parsing.hap#L18) · [Walk](../../library/tests/cases/text/parsing.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.parse.ast.Node spec` | B | `pure` | Validate kind and a half-open scalar span with ordered, boxed children. Return node or invalid for empty kind, negative or inverted spans, overlaps or children outside the parent. |
| `std.parse.ast.Walk root` | B | `pure` | Return boxed nodes in preorder, starting with root. Visit children in their original order and include the root even when it has no children. |

## std.parse.combinator

[Source](../../library/packages/text/parsing/combinator.hap)

Examples · [Literal](../../library/tests/cases/text/parsing.hap#L24) · [Ref](../../library/tests/cases/text/parsing.hap#L31) · [Sequence](../../library/tests/cases/text/parsing.hap#L28) · [Choice](../../library/tests/cases/text/parsing.hap#L26) · [Many](../../library/tests/cases/text/parsing.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.parse.combinator.Literal word` | B | `pure` | Construct a parser for the exact sequence of Unicode scalars in word. An empty literal succeeds without consuming input. |
| `std.parse.combinator.Ref name` | B | `pure` | Build a reference to a named production. The grammar must define it exactly once. Parsing rejects left recursion at the same offset. |
| `std.parse.combinator.Sequence parts` | B | `pure` | Require all boxed expressions to match in order. A failure restores the input and captures at the start of the sequence. |
| `std.parse.combinator.Choice parts` | B | `pure` | Try the boxed expressions in order from the same input position. Keep the first success. A later failure outside this choice does not reopen it. |
| `std.parse.combinator.Many part` | B | `pure` | Repeat part greedily zero or more times. A successful iteration must advance the cursor or the parser returns invalid. |

## std.parse.diagnostic

[Source](../../library/packages/text/parsing/diagnostic.hap)

Examples · [Position](../../library/tests/cases/text/parsing.hap#L12) · [Render](../../library/tests/cases/text/parsing.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `source std.parse.diagnostic.Position offset` | B | `pure` | Map a zero-based scalar offset, including EOF, to a one-based line and column. CRLF counts as one break. Bare CR and LF also end a line. |
| `source std.parse.diagnostic.Render issue` | B | `pure` | Render the containing line with the message and caret. Tabs before the caret stay tabs. Return invalid for offsets outside the source. |

## std.parse.grammar

[Source](../../library/packages/text/parsing/grammar.hap)

Examples · [Parse](../../library/tests/cases/text/parsing.hap#L34) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.parse.grammar.Parse source` | B | `pure` | Parse name = expression followed by a semicolon. Both \| and / denote ordered choice. Return grammar, invalid at a scalar offset or limit above 4,096 tokens or 24 group levels. |

## std.parse.lexer

[Source](../../library/packages/text/parsing/lexer.hap)

Examples · [Scan](../../library/tests/cases/text/parsing.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.parse.lexer.Scan word` | B | `pure` | Return half-open Unicode scalar spans for ASCII names and integers, quoted strings and single symbols. Report the first invalid offset. The source limit is 1,048,576 scalars and the token limit is 65,536. |

## std.parse.peg

[Source](../../library/packages/text/parsing/peg.hap)

Examples · [Parse](../../library/tests/cases/text/parsing.hap#L27) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `program std.parse.peg.Parse word` | B | `pure` | Match the complete source against a grammar or combinator. Return parsed root, mismatch, invalid or limit at a scalar offset. Reject left recursion and stalled loops. Allow 256 frames and 200,000 steps. |

## std.realtime.datachannel

[Source](../../library/packages/network/realtime/channels/datachannel.hap)

Examples · [Start](../../library/tests/cases/network/realtime-contracts.hap#L74) · [Receive](../../library/tests/cases/network/realtime-contracts.hap#L76) · [Send](../../library/tests/cases/network/realtime-contracts.hap#L85) · [Close](../../library/tests/cases/network/realtime-contracts.hap#L89) · [Map](../../library/tests/fixtures/network/realtime.hap#L143) · [ParseMap](../../library/tests/fixtures/network/realtime.hap#L144) · [Negotiate](../../library/tests/cases/network/realtime-contracts.hap#L190) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.datachannel.Start spec` | D | `pure` | Reserve stream 0–65534 for accept, open or negotiated delivery. The DTLS client opens even IDs and the server opens odd IDs. Return state and any OPEN packet. A zero maxMessageSize leaves the application payload unbounded. |
| `state std.realtime.datachannel.Receive packet` | D | `pure` | Consume one complete decrypted SCTP message. An error requires a reset. Explicit DCEP delivery metadata must request ordered, reliable delivery. |
| `state std.realtime.datachannel.Send value` | D | `pure` | Prepare an SCTP packet from text or bytes. The message limit counts UTF-8 bytes before empty-message padding. Force ordered delivery until the peer confirms the channel. |
| `std.realtime.datachannel.Close state` | D | `pure` | Stop user data and request an outgoing SCTP stream reset. The caller must wait for both directions to reset before reusing the stream. |
| `std.realtime.datachannel.Map channel` | D | `pure` | Encode one RFC 8864 dcmap value without the attribute prefix. Supply stream, label, priority, ordering and reliability. Escape quotes, percent signs, controls and non-ASCII UTF-8 bytes. |
| `std.realtime.datachannel.ParseMap value` | D | `pure` | Decode dcmap options, restoring escaped octets and quoted semicolons. Omitted reliability means ordered, reliable delivery. Reject repeated parameters, malformed escapes and invalid UTF-8. |
| `offer std.realtime.datachannel.Negotiate answer` | D | `pure` | Compare media attributes by stream ID. Return channels in answer order and rejected IDs in offer order. Each section permits 256 maps and 1024 associated attributes. Refuse new IDs and changed channel parameters. |

## std.realtime.dcep

[Source](../../library/packages/network/realtime/channels/dcep.hap)

Examples · [Open](../../library/tests/cases/network/realtime-contracts.hap#L71) · [Ack](../../library/tests/fixtures/network/realtime.hap#L118) · [Parse](../../library/tests/cases/network/realtime-contracts.hap#L130) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.dcep.Open spec` | D | `pure` | Encode DATA_CHANNEL_OPEN for ordered or unordered reliable, retransmit-limited or timed delivery. Label and protocol must each fit 65535 UTF-8 bytes. Return bytes or invalid. |
| `std.realtime.dcep.Ack _` | D | `pure` | Return the one-byte DATA_CHANNEL_ACK message. Send it as a complete, reliable and ordered SCTP message on PPID 50. |
| `std.realtime.dcep.Parse bytes` | D | `pure` | Decode exactly one OPEN or ACK. Reject unknown type codes, trailing bytes, bad lengths or invalid UTF-8. Normalize the unused reliability parameter of a reliable OPEN to zero. |

## std.realtime.ice

[Source](../../library/packages/network/realtime/traversal/ice.hap)

Examples · [Credentials](../../library/tests/fixtures/network/realtime-udp.hap#L3) · [Priority](../../library/tests/fixtures/network/realtime.hap#L74) · [PairPriority](../../library/tests/cases/network/realtime-contracts.hap#L183) · [Start](../../library/tests/cases/network/realtime-contracts.hap#L56) · [Next](../../library/tests/cases/network/realtime-contracts.hap#L62) · [Update](../../library/tests/cases/network/realtime-contracts.hap#L59) · [Check](../../library/tests/fixtures/network/realtime-udp.hap#L7) · [Accept](../../library/tests/fixtures/network/realtime.hap#L62) · [Validate](../../library/tests/fixtures/network/realtime-udp.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.realtime.ice.Credentials _` | D | `entropy` | Draw independent ICE username and password material and an unsigned 64-bit role conflict tie-breaker from an entropy grant. |
| `std.realtime.ice.Priority spec` | D | `pure` | Compute a positive UDP candidate priority for component 1 through 256 and a 16-bit local preference. Use the recommended host, peer-reflexive, server-reflexive and relay preferences. |
| `g std.realtime.ice.PairPriority d` | D | `pure` | Combine the controlling priority on the left and controlled priority on the right into an exact pair score. Both priorities must be integers from 1 to 2,147,483,647. |
| `std.realtime.ice.Start spec` | D | `pure` | Begin the RFC 8863 PAC timer, even on an empty checklist. Match by component and address family. Limit candidates to 256 per side and the product to 4,096. Retain up to 100 pairs, breaking priority ties by encounter order. |
| `state std.realtime.ice.Next nowMs` | D | `pure` | Advance monotonic milliseconds and prefer triggered checks. Select a waiting or eligible frozen pair subject to the pacing and foundation rules. Index ¯1 means there is no check to send. |
| `state std.realtime.ice.Update event` | D | `pure` | Commit a check result, nomination, role switch or triggered pair. Triggered checks also respect the remote candidate and retained pair limits. |
| `std.realtime.ice.Check spec` | D | `pure` | Construct an authenticated connectivity check with a fresh transaction ID. Only the controlling agent may request nomination. |
| `spec std.realtime.ice.Accept bytes` | D | `pure` | Validate a received check before responding. Report role conflicts and return the observed peer for triggering a peer-reflexive check. |
| `spec std.realtime.ice.Validate bytes` | D | `pure` | Bind a reply to the original transaction and remote password. Use the same connected socket for the request and response. |

## std.realtime.icesdp

[Source](../../library/packages/network/realtime/signaling/icesdp.hap)

Examples · [Candidate](../../library/tests/cases/network/realtime-contracts.hap#L53) · [Format](../../library/tests/cases/network/realtime-contracts.hap#L65) · [Read](../../library/tests/fixtures/network/realtime.hap#L106) · [Write](../../library/tests/fixtures/network/realtime.hap#L105) · [Restart](../../library/tests/fixtures/network/realtime.hap#L109) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.icesdp.Candidate word` | D | `pure` | Parse a candidate attribute without the prefix. Accept numeric UDP endpoints, a foundation up to 32 bytes and a component from 1 to 256. Preserve extension pairs in order. |
| `std.realtime.icesdp.Format c` | D | `pure` | Serialize one validated UDP candidate. If a family is specified, it must agree with the numeric address. |
| `std.realtime.icesdp.Read spec` | D | `pure` | Resolve session credentials and media overrides, then parse at most 256 candidate values. Validate selected remote endpoints and end-of-candidates for that section. |
| `section std.realtime.icesdp.Write spec` | D | `pure` | Replace the media ICE generation while retaining unrelated attributes. Validate credentials, candidates and selected remote addresses before returning the section. |
| `previous std.realtime.icesdp.Restart next` | D | `pure` | A restart changes both credentials. Reject a partial generation change. |

## std.realtime.jsep

[Source](../../library/packages/network/realtime/signaling/jsep.hap)

Examples · [Start](../../library/tests/cases/network/realtime-contracts.hap#L209) · [Offer](../../library/tests/cases/network/realtime-contracts.hap#L208) · [Answer](../../library/tests/fixtures/network/realtime.hap#L161) · [SetLocal](../../library/tests/cases/network/realtime-contracts.hap#L213) · [SetRemote](../../library/tests/cases/network/realtime-contracts.hap#L210) · [AddCandidate](../../library/tests/fixtures/network/realtime.hap#L172) · [Close](../../library/tests/fixtures/network/realtime.hap#L186) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.jsep.Start _` | D | `pure` | Start a stable signaling state with empty current and pending descriptions for both peers. Keep independent state for each peer connection. |
| `std.realtime.jsep.Offer spec` | D | `pure` | Build an SDP offer for up to 32 tracks with distinct MIDs, ICE credentials and a 32-byte SHA-256 fingerprint. Apply the resulting description separately with SetLocal. |
| `offer std.realtime.jsep.Answer spec` | D | `pure` | Produce an answer for the supplied offer and selected local tracks. Check MID order, codec or data-channel agreement and allowed directions. A zero port rejects the section. |
| `state std.realtime.jsep.SetLocal description` | D | `pure` | Apply a local offer, provisional answer, final answer or rollback. Commit the pending pair on a final answer. Return invalid for a closed peer or an illegal transition. |
| `state std.realtime.jsep.SetRemote description` | D | `pure` | Apply a peer description after checking SDP, prior media order and signaling state. Rollback clears the pending descriptions and preserves the stable pair. |
| `state std.realtime.jsep.AddCandidate event` | D | `pure` | Trickle one remote candidate by mid, binding it to its ICE generation. An empty value signals end-of-candidates for that media section. An exact repeat within the active generation preserves the original SDP. End markers are terminal. |
| `std.realtime.jsep.Close state` | D | `pure` | Close the peer signaling state and discard pending changes. Current descriptions remain available. Further description and candidate updates return invalid. |

## std.realtime.sip

[Source](../../library/packages/network/realtime/sip/sip.hap)

Examples · [ParseUri](../../library/tests/cases/network/sip.hap#L10) · [Parse](../../library/tests/cases/network/sip.hap#L6) · [Read](../../library/tests/cases/network/sip.hap#L27) · [Write](../../library/tests/cases/network/sip.hap#L6) · [Registration](../../library/tests/cases/network/sip.hap#L182) · [Bindings](../../library/tests/cases/network/sip.hap#L187) · [Authorize](../../library/tests/cases/network/sip.hap#L227) · [Cancel](../../library/tests/cases/network/sip.hap#L58) · [Respond](../../library/tests/cases/network/sip.hap#L7) · [Match](../../library/tests/cases/network/sip.hap#L44) · [Dialog](../../library/tests/cases/network/sip.hap#L46) · [Acknowledge](../../library/tests/cases/network/sip.hap#L50) · [InDialog](../../library/tests/cases/network/sip.hap#L55) · [Start](../../library/tests/cases/network/sip.hap#L63) · [Advance](../../library/tests/cases/network/sip.hap#L65) · [OverUdp](../../library/tests/fixtures/network/telephony.hap#L71) · [OverTcp](../../library/tests/fixtures/network/telephony.hap#L69) · [OverTls](../../library/tests/fixtures/network/telephony.hap#L54) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.sip.ParseUri word` | D | `pure` | Parse a SIP or SIPS address up to 8192 UTF-8 bytes. Keep escaped user data and values intact. Decode parameter names before case-insensitive duplicate checks. |
| `std.realtime.sip.Parse data` | D | `pure` | Consume one complete SIP datagram. The first line and unfolded fields may occupy up to 256 physical lines and 65536 bytes before the header terminator. Preserve opaque body bytes. Reject trailing data after a stated length. |
| `std.realtime.sip.Read data` | D | `pure` | Read a SIP stream frame with exactly one Content-Length. Return message with any pipelined bytes in rest, need with the missing byte count or invalid. A partial header needs at least one more byte. |
| `std.realtime.sip.Write spec` | D | `pure` | Encode a request with Via, identities, Call-ID and sequence number. Supply up to 240 optional fields. A nonempty byte body requires Content-Type. Enforce 16 MiB including the header and reject compact duplicates of mandatory fields. |
| `std.realtime.sip.Registration spec` | D | `pure` | Build a REGISTER descriptor for a binding, a removal or a query. |
| `spec std.realtime.sip.Bindings response` | D | `pure` | Correlate a REGISTER response and read the actual contact lifetimes. |
| `spec std.realtime.sip.Authorize login` | D | `pure` | Retry a matched 401 or 407 with Digest, a fresh Via and the next CSeq. The application supplies the expected realm, cnonce and nonce count. |
| `std.realtime.sip.Cancel request` | D | `pure` | Cancel an outstanding INVITE after receiving a provisional response. |
| `request std.realtime.sip.Respond spec` | D | `pure` | Build a 100–699 response from an incoming request. Preserve the Via chain, transaction identifiers and record routes. Supply a To tag after status 100. Reject replies to ACK. |
| `request std.realtime.sip.Match response` | D | `pure` | Compare Call-ID, CSeq number and method, Via branch, sent-by and transport, From tag and any established To tag before accepting a response. |
| `request std.realtime.sip.Dialog response` | D | `pure` | Create a UAC dialog using a tagged response with a single Contact. |
| `dialog std.realtime.sip.Acknowledge spec` | D | `pure` | Acknowledge a successful INVITE on the new dialog route. |
| `dialog std.realtime.sip.InDialog spec` | D | `pure` | Issue an in-dialog request with the next sequence number. |
| `request std.realtime.sip.Start spec` | D | `pure` | Create a client or server transaction using monotonic milliseconds. The initial T1 timer defaults to 500 ms. Pass the server's observed peer endpoint for symmetric routing. |
| `state std.realtime.sip.Advance event` | D | `pure` | Process a tick, client response, server reply or retransmission. Pass monotonic milliseconds and use the returned state for the next event. The caller owns timers and I/O. |
| `⎕ port std.realtime.sip.OverUdp spec` | D | `network` | Send one non-ACK SIP request to the fixed peer and check a single datagram reply. The result can be provisional. Reject SIPS and a non-UDP Via before sending. |
| `⎕ port std.realtime.sip.OverTcp spec` | D | `network` | Exchange one non-ACK SIP request over a granted connection with a TCP Via. Read length-delimited replies and skip up to 32 matching provisional responses. SIPS requires TLS. |
| `⎕ port std.realtime.sip.OverTls spec` | D | `secure` | Exchange one non-ACK request over an authenticated TLS connection. Require a TLS Via and a matching final response after at most 32 provisional replies. |

## std.realtime.sipws

[Source](../../library/packages/network/realtime/sip/sipws.hap)

Examples · [Upgrade](../../library/tests/fixtures/network/realtime.hap#L207) · [Verify](../../library/tests/fixtures/network/realtime.hap#L208) · [Frame](../../library/tests/fixtures/network/realtime.hap#L218) · [Receive](../../library/tests/fixtures/network/realtime.hap#L222) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.sipws.Upgrade request` | D | `pure` | Accept an HTTP WebSocket upgrade after origin authorization. Require a unique list of valid protocol tokens that includes sip and select that protocol. |
| `request std.realtime.sipws.Verify response` | D | `pure` | Check the WebSocket handshake against its request. Require the exact sip subprotocol as the sole selection. |
| `std.realtime.sipws.Frame spec` | D | `pure` | Frame one complete SIP message with a WS or WSS top Via. Pass a fresh four-byte client mask or an empty server mask. Use a binary frame when the message contains non-UTF-8 bytes. |
| `std.realtime.sipws.Receive event` | D | `pure` | Accept one reassembled text or binary event of at most 16 MiB. Check the SIP envelope and top Via transport, preserving body bytes. Text events require valid UTF-8. |

## std.realtime.stun

[Source](../../library/packages/network/realtime/traversal/stun.hap)

Examples · [Transaction](../../library/tests/fixtures/network/realtime-udp.hap#L5) · [Attribute](../../library/tests/cases/network/realtime-contracts.hap#L8) · [Values](../../library/tests/cases/network/realtime-contracts.hap#L11) · [Encode](../../library/tests/cases/network/realtime-contracts.hap#L12) · [Decode](../../library/tests/cases/network/realtime-contracts.hap#L10) · [XorAddress](../../library/tests/fixtures/network/realtime.hap#L37) · [Address](../../library/tests/fixtures/network/realtime.hap#L38) · [LongTerm](../../library/tests/cases/network/realtime-contracts.hap#L151) · [Binding](../../library/tests/cases/network/realtime-contracts.hap#L9) · [Mapped](../../library/tests/fixtures/network/realtime.hap#L17) · [Transact](../../library/tests/cases/network/realtime-contracts.hap#L115) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.realtime.stun.Transaction _` | D | `entropy` | Draw a fresh 96-bit transaction ID from the supplied entropy grant. Reuse it only for retransmitting the same request. |
| `kind std.realtime.stun.Attribute value` | D | `pure` | Construct one boxed attribute from a 16-bit kind and unpadded bytes. Encode supplies word alignment, integrity and the optional fingerprint. |
| `kind std.realtime.stun.Values message` | D | `pure` | Return matching boxed byte vectors in wire order, including repeated attributes. No match gives an empty vector. |
| `std.realtime.stun.Encode spec` | D | `pure` | Emit a complete datagram with up to 256 ordinary attributes. Reserve aligned integrity and fingerprint trailers within the 65,532 byte body limit. The HMAC length ends at the integrity field, the fingerprint length at the last field. |
| `spec std.realtime.stun.Decode data` | D | `pure` | Check framing and optional ID, method and requiredTypes. Require the selected full-length MAC when key is present. Reject an unexpected MAC or ordinary attributes following integrity. Always check a supplied fingerprint. |
| `id std.realtime.stun.XorAddress peer` | D | `pure` | Mask a numeric IPv4 or IPv6 endpoint and a 16-bit port using the cookie and a 12-byte transaction ID. Return the attribute value without its header. |
| `id std.realtime.stun.Address value` | D | `pure` | Decode an 8 or 20 byte XOR address with its original transaction ID. Require the family and length to agree. Return a canonical numeric host and port. |
| `std.realtime.stun.LongTerm spec` | D | `pure` | Derive a key from already prepared credentials using SHA256 or MD5 as negotiated. Require fewer than 509 username bytes and 128 realm characters. The message integrity hash is selected independently. |
| `std.realtime.stun.Binding spec` | D | `pure` | Build a Binding request using spec.id and any supplied attributes, integrity key and fingerprint policy. |
| `spec std.realtime.stun.Mapped data` | D | `pure` | Verify a successful Binding response against the original transaction and recover its single XOR-MAPPED-ADDRESS endpoint. |
| `⎕ peer std.realtime.stun.Transact spec` | D | `network` | Use a borrowed UDP peer to retry identical request bytes after timeout. Match method, class, length, cookie and ID. Allow 1 to 7 attempts and up to 16 reads per attempt. Authenticate the returned bytes before using them. |

## std.realtime.turn

[Source](../../library/packages/network/realtime/traversal/turn.hap)

Examples · [Request](../../library/tests/fixtures/network/realtime-udp.hap#L13) · [Response](../../library/tests/fixtures/network/realtime-udp.hap#L15) · [Channel](../../library/tests/cases/network/realtime-contracts.hap#L28) · [Unchannel](../../library/tests/cases/network/realtime-contracts.hap#L31) · [Indication](../../library/tests/fixtures/network/realtime.hap#L45) · [Start](../../library/tests/cases/network/realtime-contracts.hap#L34) · [Apply](../../library/tests/cases/network/realtime-contracts.hap#L36) · [Send](../../library/tests/cases/network/realtime-contracts.hap#L164) · [Receive](../../library/tests/cases/network/realtime-contracts.hap#L35) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.turn.Request spec` | D | `pure` | Encode Allocate (3), Refresh (4), Send (6), CreatePermission (8) or ChannelBind (9). Use a fresh transaction ID. Apply the server's offered password algorithms for authenticated requests. Send indications omit authentication. |
| `spec std.realtime.turn.Response bytes` | D | `pure` | Match a response by ID, method and configured integrity. Return a success, authentication challenge, protocol error or invalid. Allocation success requires relay and mapped addresses plus nonzero lifetime. |
| `number std.realtime.turn.Channel bytes` | D | `pure` | Frame up to 65,535 payload bytes on a channel from 0x4000 through 0x4fff. The UDP representation omits optional padding. |
| `std.realtime.turn.Unchannel bytes` | D | `pure` | Accept one unpadded or 32-bit padded ChannelData message. Return its number and payload without any alignment octets. |
| `method std.realtime.turn.Indication bytes` | D | `pure` | Decode a Send or Data indication and recover its peer endpoint. |
| `std.realtime.turn.Start now` | D | `pure` | Initialize an inactive allocation with empty permissions and channels at the supplied nonnegative monotonic time in seconds. |
| `state std.realtime.turn.Apply event` | D | `pure` | Apply a matched success at a nondecreasing time. Permissions last 300 seconds per IP. A channel lives for 600 seconds. Its number and endpoint remain reserved for each other for another 300 seconds. |
| `state std.realtime.turn.Send spec` | D | `pure` | Send through a live permission. Prefer a bound channel and otherwise emit a Send indication with the supplied fresh transaction ID. |
| `state std.realtime.turn.Receive spec` | D | `pure` | Accept a Data indication or ChannelData only on the allocated connection. Require both a live allocation and an unexpired permission, even for ChannelData. |

## std.realtime.webrtc

[Source](../../library/packages/network/realtime/signaling/webrtc.hap)

Examples · [Classify](../../library/tests/cases/network/realtime-contracts.hap#L92) · [State](../../library/tests/cases/network/realtime-contracts.hap#L93) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.realtime.webrtc.Classify bytes` | D | `pure` | Route a datagram by its first octet according to RFC 7983. Empty and unassigned ranges return unknown. Validate and authenticate the packet in the selected transport. |
| `std.realtime.webrtc.State spec` | D | `pure` | Report observed readiness from ICE, DTLS, certificate verification and any required SCTP or SRTP results. Closed, failed and disconnected take precedence over setup. |

## std.rpc

[Source](../../library/packages/messaging/rpc/client/rpc.hap)

Examples · [Call](../../library/tests/fixtures/network/providers.hap#L22) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ client std.rpc.Call spec` | D | `exchange` | Send an HTTP/1 unary request via an application-selected provider. Supply options, input and an exact response byte limit from 0 to 16 MiB. Return httpError for non-2xx or forward the provider reply. HTTP/2 streaming needs its own port. |

## std.rpc.capnp

[Source](../../library/packages/messaging/rpc/capnp/capnprpc.hap)

Examples · [Write](../../library/tests/cases/messaging/capnp.hap#L7) · [Read](../../library/tests/cases/messaging/capnp.hap#L7) · [Reply](../../library/tests/cases/messaging/capnp.hap#L15) · [WithConnection](../../library/tests/fixtures/network/wire-rpc.hap#L32) · [WithTls](../../library/tests/fixtures/network/wire-rpc.hap#L31) · [Call](../../library/tests/fixtures/network/wire-rpc.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.rpc.capnp.Write spec` | B | `pure` | Encode bootstrap, call, return, finish, release or abort. |
| `std.rpc.capnp.Read data` | B | `pure` | Decode one unpacked message without reading its segment table twice. Return need for a partial frame or keep the next frame in message.rest. |
| `request std.rpc.capnp.Reply msg` | B | `pure` | Correlate a Return. Bootstrap results are capability pointers into a sender-hosted table. Normal results preserve the payload and table. |
| `⎕ port std.rpc.capnp.WithConnection spec` | D | `network` | Bootstrap a connection over a granted TCP stream and release it on return. |
| `⎕ port std.rpc.capnp.WithTls spec` | D | `secure` | Bootstrap the same session over a granted TLS stream. |
| `⎕ client std.rpc.capnp.Call spec` | D | `scope` | Issue one ordinary call. Await the correlated answer before reusing the reader. The live client supports data results without exported caps. |

## std.rpc.connect

[Source](../../library/packages/messaging/rpc/connect/connectrpc.hap)

Examples · [End](../../library/tests/cases/messaging/connect.hap#L57) · [ParseEnd](../../library/tests/cases/messaging/connect.hap#L62) · [Request](../../library/tests/cases/messaging/connect.hap#L9) · [Write](../../library/tests/cases/messaging/connect.hap#L72) · [Read](../../library/tests/cases/messaging/connect.hap#L58) · [Parse](../../library/tests/cases/messaging/connect.hap#L12) · [Response](../../library/tests/cases/messaging/connect.hap#L16) · [Reply](../../library/tests/cases/messaging/connect.hap#L17) · [Call](../../library/tests/cases/messaging/connect.hap#L46) · [WithStream](../../library/tests/cases/messaging/connect.hap#L99) · [Send](../../library/tests/cases/messaging/connect.hap#L107) · [Receive](../../library/tests/cases/messaging/connect.hap#L110) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.rpc.connect.End spec` | D | `pure` | Frame an EndStreamResponse carrying optional error and trailers. |
| `std.rpc.connect.ParseEnd bytes` | D | `pure` | Read up to 1 MiB of terminal JSON. Return end with trailers and any decoded error. Each metadata key must carry a nonempty string list, with at most 128 values across all keys. |
| `std.rpc.connect.Request spec` | D | `pure` | Format a unary POST, safe GET or a finite sequence of stream messages. |
| `gzip std.rpc.connect.Write bytes` | D | `pure` | Wrap one application message. The flag selects per-message gzip. |
| `gzip std.rpc.connect.Read bytes` | D | `pure` | Consume one envelope from an arbitrary fragment. The flag indicates whether the peer announced gzip. Call ParseEnd only when frame.end. |
| `spec std.rpc.connect.Parse req` | D | `pure` | Validate a complete request against an explicit method descriptor. |
| `spec std.rpc.connect.Response result` | D | `pure` | Format an HTTP reply. A parsed call records peer compression support. |
| `spec std.rpc.connect.Reply response` | D | `pure` | Correlate a response with the request codec and cardinality. |
| `⎕ port std.rpc.connect.Call spec` | D | `exchange` | Perform one bounded exchange. A live bidirectional stream needs a duplex transport. WithStream provides it on a granted TLS connection. |
| `⎕ port std.rpc.connect.WithStream spec` | D | `secure` | Open a streaming method on a fresh HTTP/2 connection. The callback controls message order and the request half-close. |
| `⎕ session std.rpc.connect.Send spec` | C | `scope` | Send a payload, a final payload, or an end-only record. A zero-byte Protobuf message is distinct from closing the request with no message. |
| `⎕ session std.rpc.connect.Receive nothing` | C | `scope` | Read one message, final metadata or an error. Verify the terminal envelope against the end of the underlying HTTP/2 response. |

## std.rpc.grpc

[Source](../../library/packages/messaging/rpc/grpc/grpc.hap)

Examples · [Write](../../library/tests/cases/messaging/grpc.hap#L140) · [Read](../../library/tests/cases/messaging/providers.hap#L92) · [Request](../../library/tests/cases/messaging/grpc.hap#L10) · [Reply](../../library/tests/cases/messaging/grpc.hap#L102) · [Start](../../library/tests/cases/messaging/grpc.hap#L4) · [Accept](../../library/tests/cases/messaging/grpc.hap#L11) · [Send](../../library/tests/cases/messaging/grpc.hap#L5) · [Receive](../../library/tests/cases/messaging/grpc.hap#L6) · [Finish](../../library/tests/cases/messaging/grpc.hap#L7) · [Call](../../library/tests/cases/messaging/providers.hap#L151) · [WithStream](../../library/tests/fixtures/network/grpc.hap#L71) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `compressed std.rpc.grpc.Write bytes` | B | `pure` | Frame an uncompressed or already compressed message. |
| `std.rpc.grpc.Read data` | B | `pure` | Consume one envelope without consuming the next one. |
| `options std.rpc.grpc.Request spec` | B | `pure` | Construct a unary POST or streaming request head. HTTP/2 transports must carry the final trailers independently of the message bytes. |
| `std.rpc.grpc.Reply spec` | B | `pure` | Require a successful HTTP status, trailers and exactly one unary result. |
| `std.rpc.grpc.Start options` | B | `pure` | Select client, server or bidirectional streaming by RPC mode. A record may also supply gzip, encoding, limit and sendLimit. |
| `options std.rpc.grpc.Accept request` | B | `pure` | Validate an incoming HTTP/2 request head, negotiate gzip and prepare service response headers and a directional message stream. |
| `stream std.rpc.grpc.Send spec` | B | `pure` | A client can half-close with or without a final message. Service responses end with trailers. Disable gzip for individual messages. |
| `stream std.rpc.grpc.Receive fragment` | B | `pure` | Feed DATA fragments and preserve any partial envelope. A service uses ⟨bytes, end⟩ to receive the request's END_STREAM marker. |
| `stream std.rpc.grpc.Finish response` | B | `pure` | Validate final status or construct service trailers. |
| `⎕ port std.rpc.grpc.Call spec` | D | `secure` | Exchange one unary Protobuf message on a dedicated TLS HTTP/2 stream. Validate response cardinality and grpc-status, including trailers-only errors. |
| `⎕ port std.rpc.grpc.WithStream spec` | D | `secure` | Borrow send and receive request verbs on a dedicated TLS HTTP/2 connection. The callback can alternate calls and must check the final end or fault event. Early return resets an unfinished stream. |

## std.rpc.jsonrpc

[Source](../../library/packages/messaging/rpc/json/jsonrpc.hap)

Examples · [Request](../../library/tests/cases/messaging/providers.hap#L62) · [Parse](../../library/tests/cases/messaging/providers.hap#L63) · [Reply](../../library/tests/cases/messaging/providers.hap#L67) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.rpc.jsonrpc.Request spec` | B | `pure` | Build a POST to options.path from method, optional object or array params and an optional text, integer or std.formats.json.null ID. Leave out id for notifications. Never send a reserved rpc. method. |
| `std.rpc.jsonrpc.Parse bytes` | B | `pure` | Parse one JSON-RPC 2.0 call. Return the method and probes for params and id. A notification omits id entirely. A JSON null ID is present. |
| `expected std.rpc.jsonrpc.Reply bytes` | B | `pure` | Match a response by exact integer, text or std.formats.json.null ID. Return result as a JSON cursor, fault with an optional data cursor, mismatch for another ID or invalid for a malformed envelope. |

## std.rpc.thrift

[Source](../../library/packages/messaging/rpc/thrift/thriftrpc.hap)

Examples · [Write](../../library/tests/cases/messaging/thrift.hap#L47) · [Read](../../library/tests/cases/messaging/thrift.hap#L49) · [Reply](../../library/tests/cases/messaging/thrift.hap#L59) · [OverTcp](../../library/tests/cases/messaging/thrift.hap#L79) · [OverTls](../../library/tests/cases/messaging/thrift.hap#L80) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.rpc.thrift.Write spec` | B | `pure` | Encode ⟨method,kind,sequence⟩ with optional fields using binary or compact protocol. Use a signed 32-bit sequence and optional Service:method prefix. Framing defaults to true. For exception messages supply either fields or an error record. |
| `std.rpc.thrift.Read bytes` | B | `pure` | Read one strict binary or compact message up to 16 MiB. A framed result retains following bytes in message.rest. Incomplete frames return need. An unframed version marker requires one complete message. |
| `request std.rpc.thrift.Reply response` | B | `pure` | Check framing, protocol, method and sequence against a decoded reply. Report mismatch on disagreement. Distinguish application exceptions from declared exceptions, successful results and void replies. |
| `⎕ port std.rpc.thrift.OverTcp spec` | D | `network` | Send a framed message to the granted TCP endpoint. |
| `⎕ port std.rpc.thrift.OverTls spec` | D | `secure` | Send a framed message to the authenticated TLS endpoint. |

## std.rpc.xmlrpc

[Source](../../library/packages/messaging/rpc/xml/xmlrpc.hap)

Examples · [Request](../../library/tests/cases/messaging/providers.hap#L76) · [Reply](../../library/tests/cases/messaging/providers.hap#L81) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.rpc.xmlrpc.Request spec` | B | `pure` | Write a POST for a classic method name and up to 1024 boxed parameters. Use text, flags, signed 32-bit integers, finite f64, bytes, records and boxed vectors. Limit each group to 1024, nesting to 40 and the complete UTF-8 request to 16 MiB. |
| `std.rpc.xmlrpc.Reply bytes` | B | `pure` | Read exactly one result, including arrays of boxed values and named structures, or a two-member fault. Reject mixed content, duplicate members and numbers outside the classic integer and double syntax. Date-time and extension types return unsupported. |

## std.scim

[Source](../../library/packages/directory/scim/core/scim.hap)

Examples · [Parse](../../library/tests/cases/directory/scim.hap#L7) · [Write](../../library/tests/cases/directory/scim.hap#L11) · [Schema](../../library/tests/cases/directory/scim.hap#L18) · [ResourceType](../../library/tests/cases/directory/scim.hap#L19) · [Config](../../library/tests/cases/directory/scim.hap#L97) · [Filter](../../library/tests/cases/directory/scim.hap#L28) · [Matches](../../library/tests/cases/directory/scim.hap#L29) · [Create](../../library/tests/cases/directory/scim.hap#L13) · [Replace](../../library/tests/cases/directory/scim.hap#L15) · [Patch](../../library/tests/cases/directory/scim.hap#L41) · [Apply](../../library/tests/cases/directory/scim.hap#L111) · [RunBulk](../../library/tests/cases/directory/scim.hap#L142) · [Search](../../library/tests/cases/directory/scim.hap#L60) · [Next](../../library/tests/cases/directory/scim.hap#L64) · [Request](../../library/tests/cases/directory/scim.hap#L92) · [Bulk](../../library/tests/cases/directory/scim.hap#L100) · [BulkResponse](../../library/tests/cases/directory/scim.hap#L103) · [Error](../../library/tests/cases/directory/scim.hap#L105) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.scim.Parse bytes` | D | `pure` | Return a parsed User or Group JSON cursor, or a SCIM error. Reject case-insensitive duplicate fields, invalid core attributes or multiple primary values. Input is bounded to 1 MiB and 32 JSON levels. A parsed password is still sensitive. |
| `std.scim.Write node` | D | `pure` | Validate a User or Group cursor and return UTF-8 response bytes without its core password. The caller must enforce additional privacy rules for custom extensions. |
| `std.scim.Schema name` | D | `pure` | Return discovery bytes for User, Group or EnterpriseUser. The attributes describe case sensitivity, type, cardinality, mutability, references and nested fields. Unknown names return an error. |
| `std.scim.ResourceType name` | D | `pure` | Return a ResourceType JSON document for User or Group, including its endpoint, core schema and supported extensions. Other names return an error. |
| `std.scim.Config options` | D | `pure` | Encode service discovery for authenticationSchemes and optional etag, events, asyncRequest and pagination settings. Default pages contain 100 items with a 1,000-item maximum and 300-second cursor lifetime. |
| `std.scim.Filter expression` | D | `pure` | Compile a SCIM expression into a reusable filter. Enforce 8,192 UTF-8 bytes, 512 tokens and 32 tree levels. Reject invalid literals and core password filters. Value paths bind their predicates to one array element. |
| `filter std.scim.Matches node` | D | `pure` | Test a compiled filter against one JSON resource cursor. Absent paths do not match. Fold case-insensitive text with NFC, compare timestamp instants and respect caseExact identifiers. |
| `identity std.scim.Create node` | D | `pure` | Validate a new resource using the provider-assigned id and optional meta. Return a parsed cursor without client-supplied id, meta, groups or password. Handle credentials separately. |
| `current std.scim.Replace node` | D | `pure` | Replace writable values with those of a resource of the same type. Keep the current id, meta and groups, discard the incoming password and return a validated cursor or an error. |
| `current std.scim.Patch bytes` | D | `pure` | Apply 1 through 256 PatchOp operations in order to a resource cursor. Return the validated cursor only if every step succeeds. Use Write before publishing a response. |
| `resources std.scim.Apply request` | D | `pure` | Execute GET, POST, PUT, PATCH or DELETE on one authorized directory snapshot. Supply a relative path, id for POST and body for writes. Return new resources, HTTP status, location, version and response bytes. No storage is modified. |
| `resources std.scim.RunBulk spec` | D | `pure` | Apply a BulkRequest from spec.bytes with one provider id in spec.ids per POST. Resolve bulkId references and honor failOnErrors. Return the updated snapshot, ordered response bytes and failure count. |
| `options std.scim.Search nodes` | D | `pure` | Filter, sort and project authorized JSON cursors using options.query. Return page bytes and private continuation state. Cursor paging binds an opaque handle to the endpoint, scope, count and original query. Supply now in seconds. |
| `query std.scim.Next bytes` | D | `pure` | Return the original query with a fresh cursor from ListResponse bytes, done on the last page or an error for an invalid continuation. Retain the same server endpoint and authorization context. |
| `std.scim.Request spec` | D | `pure` | Prepare a SCIM method, relative target, headers and body. Pass optional query pairs, ifMatch and asynchronous write preferences. The caller supplies the authorized service origin and transport. |
| `std.scim.Bulk bytes` | D | `pure` | Parse a BulkRequest of at most 1 MiB and 1,000 operations. Check identifiers, methods, paths and payloads. Return ordered operations and failOnErrors without applying any changes. |
| `std.scim.BulkResponse results` | D | `pure` | Encode 1 through 1,000 ordered operation cursors as BulkResponse bytes. Require a three-digit status and a matching SCIM Error for failed requests. |
| `std.scim.Error spec` | D | `pure` | Encode a SCIM Error with an integer HTTP status from 300 through 599, detail and optional scimType. The status field on the wire is text. |

## std.scim.events

[Source](../../library/packages/directory/scim/events/scimevents.hap)

Examples · [Event](../../library/tests/cases/directory/scim-events.hap#L9) · [Issue](../../library/tests/cases/directory/scim-events.hap#L10) · [Verify](../../library/tests/cases/directory/scim-events.hap#L11) · [Accepted](../../library/tests/cases/directory/scim-events.hap#L35) · [Transaction](../../library/tests/cases/directory/scim-events.hap#L40) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `claims std.scim.events.Event spec` | D | `pure` | Build one SCIM event from claims with subject.uri, an event type and a JSON payload cursor. Return unsigned SET bytes or invalid for inconsistent payloads, ambiguous subjects or password content. |
| `key std.scim.events.Issue bytes` | D | `pure` | Sign validated event bytes as an attached secevent+jwt using a dedicated JWS key. Reject detached and unencoded payloads. Keep delivery and encryption separate. |
| `policy std.scim.events.Verify token` | D | `pure` | Authenticate the attached event token and enforce issuer, audience, optional txn, maximum age and previously seen IDs. Use integer seconds with at most 120 seconds of leeway. Persist each accepted issuer and ID atomically. |
| `std.scim.events.Accepted spec` | D | `pure` | Return a bodyless HTTP 202 response with Set-Txn, Location and Preference-Applied. Supply a transaction ID and a rooted path or HTTPS URL for the protected result. Reject unsafe headers and URI fragments. |
| `txn std.scim.events.Transaction index` | D | `pure` | Derive the completion txn by appending a colon and the original zero-based bulk operation index. Reject negative or noninteger indices and transaction IDs with controls or surrounding HTTP whitespace. |

## std.storage.cassandra

[Source](../../library/packages/storage/cassandra/cassandra.hap)

Examples · [Startup](../../library/tests/cases/storage/providers.hap#L26) · [Query](../../library/tests/cases/storage/providers.hap#L13) · [Read](../../library/tests/cases/storage/providers.hap#L57) · [Rows](../../library/tests/cases/storage/providers.hap#L109) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.storage.cassandra.Startup stream` | B | `pure` | Select CQL 3.0.0 before any queries on a connection. |
| `options std.storage.cassandra.Query sql` | B | `pure` | QUERY uses a long string, a consistency level and zero optional flags. |
| `stream std.storage.cassandra.Read data` | B | `pure` | Match a response by stream. Preserve result metadata, rows, error details and authentication challenges for their negotiated handlers. |
| `std.storage.cassandra.Rows frame` | B | `pure` | Decode an unpaged RESULT/Rows frame with full column metadata. Keep the protocol byte stream in Read for other result kinds. |

## std.storage.clickhouse

[Source](../../library/packages/storage/clickhouse/clickhouse.hap)

Examples · [Query](../../library/tests/cases/storage/providers.hap#L15) · [Columns](../../library/tests/cases/storage/providers.hap#L33) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.storage.clickhouse.Query sql` | B | `pure` | HTTP POST preserves SQL bytes, including plus signs and newlines. The query must not override the requested default output format. |
| `std.storage.clickhouse.Columns bytes` | B | `pure` | Preserve typed JSON cursors and require one common row count. |

## std.storage.db

[Source](../../library/packages/storage/relational/db.hap)

Examples · [Table](../../tools/starters/templates/backend/repositories/users.hap#L3) · [Index](../../library/tests/cases/storage/database.hap#L3) · [Relation](../../library/tests/cases/storage/database.hap#L195) · [Schema](../../tools/starters/templates/backend/data.hap#L2) · [Equal](../../library/tests/cases/storage/database.hap#L203) · [Between](../../library/tests/cases/storage/database.hap#L11) · [Order](../../tools/starters/templates/backend/repositories/users.hap#L8) · [Page](../../tools/starters/templates/backend/repositories/users.hap#L7) · [Find](../../tools/starters/templates/backend/repositories/users.hap#L14) · [Select](../../tools/starters/templates/backend/repositories/users.hap#L9) · [Insert](../../tools/starters/templates/backend/repositories/users.hap#L17) · [Replace](../../tools/starters/templates/backend/repositories/users.hap#L22) · [Remove](../../library/tests/cases/storage/database.hap#L25) · [Once](../../library/tests/cases/application/jobs.hap#L64) · [Outcome](../../library/tests/cases/storage/database.hap#L39) · [Plan](../../tools/starters/templates/backend/change.hap#L18) · [Migrate](../../tools/starters/templates/backend/change.hap#L29) · [Backup](../../tools/starters/templates/backend/change.hap#L33) · [Restore](../../tools/starters/templates/backend/change.hap#L42) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.storage.db.Table spec` | D | `pure` | Describe a named table with a row form and key paths. The boxed result lets a schema combine different row forms. |
| `table std.storage.db.Index spec` | D | `pure` | Describe a named index on the supplied table with ordered fields and an explicit uniqueness flag. |
| `std.storage.db.Relation spec` | D | `pure` | Describe a foreign key from source fields to target fields with an explicit deletion policy. |
| `std.storage.db.Schema spec` | D | `pure` | Bind every field against the closed row forms before planning. |
| `field std.storage.db.Equal value` | D | `pure` | Build a query predicate matching the supplied field exactly. |
| `field std.storage.db.Between bounds` | D | `pure` | Build a query predicate admitting field values between inclusive, ordered endpoints. |
| `std.storage.db.Order fields` | D | `pure` | Describe an ordered list of query fields and their directions. |
| `std.storage.db.Page spec` | D | `pure` | Describe a page with size from 1 through 1,000 and the supplied after cursor. |
| `⎕ db std.storage.db.Find query` | D | `database` | Look up one row by key through the scoped database operation. |
| `⎕ db std.storage.db.Select query` | D | `database` | Read an ordered, bounded page of rows matching the supplied table query. |
| `⎕ db std.storage.db.Insert item` | D | `database` | Insert the supplied row into the selected table and report conflicts. |
| `⎕ db std.storage.db.Replace change` | D | `database` | Replace the selected row only when its current revision matches the expected revision. |
| `⎕ db std.storage.db.Remove change` | D | `database` | Remove the selected row only when its current revision matches the expected revision. |
| `⎕ db std.storage.db.Once command` | D | `database` | Record one mutation and its receipt under an owner, operation, and key. Reuse a recorded reply for the same admitted input. |
| `⎕ db std.storage.db.Outcome request` | D | `database` | Look up a mutation receipt to reconcile a previous operation with an uncertain result. |
| `⎕ admin std.storage.db.Plan schema` | D | `migrate` | Inspect the current schema and generate a migration plan for the requested schema without applying it. |
| `⎕ admin std.storage.db.Migrate approval` | D | `migrate` | Approval names the exact plan that was inspected. The provider also verifies its binding and the live schema while holding the migration lock. |
| `⎕ migrate std.storage.db.Backup input` | D | `migrate` | Write a database backup through the granted administrative operation. |
| `⎕ admin std.storage.db.Restore options` | D | `migrate` | Restore a database from a validated backup using the granted administrative operation. |

## std.storage.duckdb

[Source](../../library/packages/storage/embedded/duckdb.hap)

Examples · [Query](../../library/tests/cases/storage/providers.hap#L21) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.storage.duckdb.Query sql` | B | `pure` | Build a DuckDB analytical query for the granted CLI. Named files are read-only. |

## std.storage.embedded

[Source](../../library/packages/storage/embedded/embedded.hap)

Examples · [Result](../../library/tests/cases/storage/providers.hap#L30) · [Run](../../library/tests/fixtures/network/providers.hap#L46) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.storage.embedded.Result child` | B | `pure` | Accept a successful child result containing one JSON array of records. |
| `⎕ program std.storage.embedded.Run spec` | D | `spawn` | Use only the explicitly granted vendor executable. Parse bounded stdout before leaving its callback. The process provider enforces the deadline. |

## std.storage.kv

[Source](../../library/packages/storage/keyvalue/kv.hap)

Examples · [Memory](../../library/tests/cases/core/collections.hap#L103) · [Get](../../library/tests/cases/storage/memory.hap#L5) · [ReplaceIf](../../library/tests/cases/storage/memory.hap#L8) · [Read](../../library/tests/cases/core/collections.hap#L105) · [CompareExchange](../../library/tests/cases/core/collections.hap#L110) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.storage.kv.Memory entries` | C | `local` | Create an isolated in-memory store from unique key-value entries. |
| `⎕ db std.storage.kv.Get key` | C | `store` | Look up a text key. Return present with the stored value or absent for a missing key. |
| `⎕ db std.storage.kv.ReplaceIf edit` | C | `store` | Compare the selected field with expected and atomically replace a matching value of the same form. A missing key or stale expectation returns changed false. |
| `⎕ db std.storage.kv.Read key` | C | `journal` | The durable driver supplies the same answers as these memory operations. A lost acknowledgement must be reconciled by reading. |
| `⎕ db std.storage.kv.CompareExchange edit` | C | `journal` | Publish a replacement only at the expected revision. Use the absent revision to request an insert. |

## std.storage.mongodb

[Source](../../library/packages/storage/mongodb/mongodb.hap)

Examples · [Document](../../library/tests/cases/storage/providers.hap#L73) · [Encode](../../library/tests/cases/storage/providers.hap#L65) · [Command](../../library/tests/cases/storage/providers.hap#L67) · [Read](../../library/tests/cases/storage/providers.hap#L68) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.storage.mongodb.Document data` | B | `pure` | Decode exactly one bounded BSON document into boxed ordered fields. |
| `std.storage.mongodb.Encode fields` | B | `pure` | Preserve command field order. Require unique keys, at most 65536 fields and 16 MiB including the length and terminator. Only nested objects and arrays are already encoded and need a BSON parse. |
| `options std.storage.mongodb.Command fields` | B | `pure` | Issue one kind-zero OP_MSG command, appending the mandatory database. |
| `id std.storage.mongodb.Read data` | B | `pure` | Match responseTo, rejecting unsupported flags and document sequences. |

## std.storage.mssql

[Source](../../library/packages/storage/mssql/mssql.hap)

Examples · [Query](../../library/tests/cases/storage/providers.hap#L11) · [Read](../../library/tests/cases/storage/providers.hap#L51) · [Rows](../../library/tests/cases/storage/providers.hap#L101) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.storage.mssql.Query sql` | B | `pure` | Split a batch at the negotiated packet size and mark only the final EOM. |
| `std.storage.mssql.Read data` | B | `pure` | Reassemble a server tabular response, preserving the token stream. |
| `std.storage.mssql.Rows frame` | B | `pure` | Consume one scalar result set ending in DONE. Do not silently drop extra result sets, errors or compressed rows. |

## std.storage.mysql

[Source](../../library/packages/storage/mysql/mysql.hap)

Examples · [Packet](../../library/tests/cases/storage/wire.hap#L29) · [Read](../../library/tests/cases/storage/wire.hap#L30) · [Join](../../library/tests/cases/storage/wire.hap#L31) · [Length](../../library/tests/cases/storage/wire.hap#L34) · [Field](../../library/tests/cases/storage/wire.hap#L35) · [Greeting](../../library/tests/cases/storage/wire.hap#L51) · [Authenticate](../../library/tests/cases/storage/wire.hap#L53) · [Login](../../library/tests/cases/storage/wire.hap#L54) · [Command](../../library/tests/cases/storage/wire.hap#L28) · [Reply](../../library/tests/cases/storage/wire.hap#L39) · [Row](../../library/tests/cases/storage/wire.hap#L36) · [Column](../../library/tests/cases/storage/wire.hap#L42) · [Execute](../../library/tests/cases/storage/wire.hap#L44) · [Result](../../library/tests/cases/storage/wire.hap#L63) · [Query](../../library/tests/cases/storage/providers.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `sequence std.storage.mysql.Packet data` | B | `pure` | Emit a complete logical payload, including the zero terminator on exact multiples. |
| `std.storage.mysql.Read data` | B | `pure` | Read one classic MySQL packet or return incomplete. The frame carries sequence, payload and rest. A full 16777215-byte payload sets more, so use Join to assemble the logical message. |
| `sequence std.storage.mysql.Join data` | B | `pure` | Check sequence numbers across continuation packets and cap reassembly at 64 MiB. |
| `std.storage.mysql.Length n` | B | `pure` | Encode an unsigned length-encoded integer. 251 requires a two-byte payload. |
| `std.storage.mysql.Field data` | B | `pure` | SQL NULL has a distinct representation from an empty binary string. |
| `std.storage.mysql.Greeting data` | B | `pure` | Decode a protocol 10 greeting with protocol 4.1 and secure connection capabilities. |
| `greeting std.storage.mysql.Authenticate password` | B | `pure` | Fast challenge responses only. Never return the password on a full-auth request. |
| `greeting std.storage.mysql.Login spec` | B | `pure` | Negotiate only implemented flags. An SSLRequest is sent before the TLS handshake. |
| `std.storage.mysql.Command spec` | B | `pure` | Command payloads reset the conversation sequence to zero when packetized. |
| `std.storage.mysql.Reply b` | B | `pure` | Interpret OK, ERR, EOF and authentication continuations. LOCAL INFILE is never automatic. |
| `count std.storage.mysql.Row data` | B | `pure` | Parse an exact column count from a text protocol row without transcoding data. |
| `std.storage.mysql.Column data` | B | `pure` | ColumnDefinition41 metadata including the server character set and flags. |
| `std.storage.mysql.Execute spec` | B | `pure` | Bind nullable parameters with a fresh type vector and little-endian null bitmap. |
| `spec std.storage.mysql.Result data` | B | `pure` | Read a statement preparation or a complete protocol 4.1 result with the EOF mode negotiated by Login. Keep text and binary fields as bytes so the caller can honor each column charset. |
| `options std.storage.mysql.Query sql` | B | `pure` | Frame a COM_QUERY for a negotiated MySQL or MariaDB classic session. |

## std.storage.redis

[Source](../../library/packages/storage/redis/redis.hap)

Examples · [Command](../../library/tests/cases/storage/wire.hap#L2) · [Write](../../library/tests/cases/storage/wire.hap#L7) · [Read](../../library/tests/cases/storage/wire.hap#L4) · [Publish](../../library/tests/cases/messaging/providers.hap#L25) · [Pipeline](../../library/tests/cases/storage/wire.hap#L99) · [Replies](../../library/tests/cases/storage/wire.hap#L102) · [Subscription](../../library/tests/cases/storage/wire.hap#L110) · [Execute](../../library/tests/fixtures/network/redis.hap#L5) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.storage.redis.Command args` | B | `pure` | Write 1 through 65536 boxed byte strings as a RESP command. Check payload size before framing and include all delimiters in the limit. |
| `version std.storage.redis.Write item` | B | `pure` | Canonical output uses counted blobs and aggregates even for streamed inputs. |
| `version std.storage.redis.Read data` | B | `pure` | Read one RESP2 or RESP3 tree, retaining the unconsumed suffix. Limit the frame to 16 MiB, depth to 64 and each group to 65536 boxed children. |
| `options std.storage.redis.Publish message` | B | `pure` | A queue-free Redis PUBLISH command with a binary-safe channel and payload. |
| `std.storage.redis.Pipeline spec` | B | `pure` | Prepare one bounded write and a reply plan. The optional transaction uses MULTI and EXEC on the same connection as every queued command. |
| `plan std.storage.redis.Replies bytes` | B | `pure` | Do not count unsolicited RESP3 pushes as replies. Retain the suffix for the next pipeline. Drain queue errors through EXEC before returning. |
| `version std.storage.redis.Subscription data` | B | `pure` | Interpret channel acknowledgements and binary messages from SUBSCRIBE and UNSUBSCRIBE, in either RESP2 array or RESP3 push form. |
| `⎕ port std.storage.redis.Execute spec` | D | `network` | Own one TCP connection for the complete pipeline. Never retry a write after an ambiguous disconnect. A fresh RESP3 connection needs HELLO 3 before MULTI or any user command, and its reply is consumed separately. |

## std.storage.s3

[Source](../../library/packages/storage/s3/s3.hap)

Examples · [Sign](../../library/tests/cases/storage/providers.hap#L83) · [Exchange](../../library/tests/fixtures/network/providers.hap#L40) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `credentials std.storage.s3.Sign spec` | D | `pure` | Sign only the fields emitted here. Do not follow redirects with the authorization field. Accept UTC YYYYMMDDThhmmssZ and a key up to 1024 UTF-8 bytes. The empty key addresses the bucket root. |
| `⎕ client std.storage.s3.Exchange spec` | D | `exchange` | Bind the signature to the granted TLS authority and bound the response. |

## std.storage.sql

[Source](../../library/packages/storage/relational/sql.hap)

Examples · [WithSession](../../library/tests/cases/storage/relational.hap#L20) · [Transaction](../../library/tests/cases/storage/relational.hap#L46) · [WithRows](../../library/tests/cases/storage/relational.hap#L4) · [Execute](../../library/tests/cases/storage/relational.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ database std.storage.sql.WithSession input` | D | `database` | Borrow a pooled database session for the supplied callback. |
| `⎕ session std.storage.sql.Transaction spec` | D | `database` | Run a callback at serializable, readCommitted or repeatableRead isolation. Only a commit reply publishes changes. Other replies pass through after rollback. |
| `⎕ session std.storage.sql.WithRows spec` | D | `database` | Run a parameterized query and lend a bounded source of typed rows to the callback. |
| `⎕ session std.storage.sql.Execute spec` | D | `database` | Execute an authorized statement with typed parameters and report the affected row count or failure. |

## std.storage.sqlite

[Source](../../library/packages/storage/embedded/sqlite.hap)

Examples · [Query](../../library/tests/cases/storage/providers.hap#L19) · [Header](../../library/tests/cases/storage/providers.hap#L47) · [Record](../../library/tests/cases/storage/providers.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.storage.sqlite.Query sql` | B | `pure` | Prepare one SQLite CLI query for an explicit database or :memory:. |
| `std.storage.sqlite.Header data` | B | `pure` | Inspect a complete database image. A WAL can contain newer pages. |
| `std.storage.sqlite.Record data` | B | `pure` | Decode a UTF-8 table record after the caller has assembled any overflow pages. Return boxed null, integer, real, text and blob values. |

## std.task

[Source](../../library/packages/concurrency/tasks/task.hap)

Examples · [Both](../../library/tests/cases/concurrency/tasks.hap#L6) · [EachBounded](../../library/tests/cases/concurrency/tasks.hap#L13) · [All](../../tools/benchmarker/suites/giga/hapanta/src/desk/api/server.hap#L26) · [Within](../../library/tests/cases/concurrency/tasks.hap#L28) · [Using](../../library/tests/cases/concurrency/tasks.hap#L81) · [Update](../../library/tests/cases/concurrency/coordination.hap#L31) · [WithMonitor](../../library/tests/cases/concurrency/tasks.hap#L57) · [Race](../../library/tests/cases/concurrency/coordination.hap#L5) · [FirstSuccess](../../library/tests/cases/concurrency/coordination.hap#L8) · [Retry](../../library/tests/cases/concurrency/coordination.hap#L18) · [Once](../../library/tests/cases/concurrency/coordination.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.task.Both requests` | B | `scope` | Run two named requests. When both return read, complete holds their named payloads. Otherwise failed contains both raw replies under the original names. |
| `⎕ std.task.EachBounded spec` | B | `scope` | Run one request per item with a positive concurrency limit. Each worker builds its next request after the previous one finishes. |
| `⎕ std.task.All jobs` | C | `scope` | Join all children and return their replies in input order. |
| `⎕ timer std.task.Within spec` | C | `timer` | Run work under a timer deadline in duration.nanoseconds. A nonpositive duration returns expired before starting work. |
| `⎕ opening std.task.Using spec` | B | `scope` | The request produces ⟨opened: resource⟩ or a failure to forward. Only the owner sees the resource. The client receives one operation. Optional finish runs with the private resource and the client's reply after revocation. Release is unconditional even if finish fails. |
| `⎕ cell std.task.Update change` | B | `scope` | Retry a pure transition only when another writer changed this cell. Return the snapshot that won, even if a later writer has moved on. |
| `⎕ initial std.task.WithMonitor spec` | B | `scope` | Lend a scoped monitor that serializes a state transition and wakes waiters after publication. |
| `⎕ std.task.Race jobs` | C | `scope` | Return the index and raw reply of the first finisher, including tagged errors. |
| `⎕ std.task.FirstSuccess spec` | C | `scope` | Cancel siblings on the first accepted reply. Preserve input order on total failure. |
| `⎕ timer std.task.Retry spec` | C | `timer` | Build each attempt on demand. Only rejected replies with another attempt remaining incur a backoff, never faults or cancellation. |
| `⎕ std.task.Once spec` | B | `scope` | Lend a lazy initializer. All callers share one raw result, including tagged failures. |

## std.task.channel

[Source](../../library/packages/concurrency/tasks/channel.hap)

Examples · [WithChannel](../../library/tests/cases/concurrency/coordination.hap#L57) · [Send](../../library/tests/cases/concurrency/coordination.hap#L69) · [Receive](../../library/tests/cases/concurrency/pipelines.hap#L46) · [Close](../../library/tests/cases/concurrency/coordination.hap#L53) · [TrySend](../../library/tests/cases/concurrency/coordination.hap#L50) · [TryReceive](../../library/tests/cases/concurrency/coordination.hap#L49) · [Select](../../library/tests/cases/concurrency/coordination.hap#L52) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ std.task.channel.WithChannel spec` | B | `scope` | Lend a buffered channel with a positive capacity to the supplied callback. |
| `⎕ queue std.task.channel.Send value` | B | `scope` | Send one value through a scoped buffered channel and wait for capacity when needed. |
| `⎕ queue std.task.channel.Receive _` | B | `scope` | Read the next queued value or observe the channel's terminal state. |
| `⎕ queue std.task.channel.Close _` | B | `scope` | Stop accepting sends and return closed, including on repeated closes. Receivers can still drain buffered items before they observe closed. |
| `⎕ queue std.task.channel.TrySend value` | B | `scope` | A full queue replies immediately without establishing or changing the message form. |
| `⎕ queue std.task.channel.TryReceive _` | B | `scope` | Distinguish an open empty queue from a drained closed queue. |
| `⎕ std.task.channel.Select queues` | C | `scope` | Wait for one of 1 through 64 channels. Return its zero-based index and an item or closed reply, consuming nothing from other channels. |

## std.task.stream

[Source](../../library/packages/concurrency/streams/stream.hap)

Examples · [Next](../../library/tests/cases/concurrency/cursors.hap#L13) · [Unfold](../../library/tests/cases/concurrency/pipelines.hap#L40) · [FoldUntil](../../library/tests/cases/concurrency/streams.hap#L12) · [Map](../../library/tests/cases/concurrency/streams.hap#L9) · [Take](../../library/tests/cases/concurrency/streams.hap#L7) · [Filter](../../library/tests/cases/concurrency/streams.hap#L10) · [Batch](../../library/tests/cases/concurrency/streams.hap#L16) · [Collect](../../library/tests/cases/concurrency/cursors.hap#L25) · [From](../../library/tests/cases/concurrency/cursors.hap#L9) · [Drop](../../library/tests/cases/concurrency/cursors.hap#L11) · [Enumerate](../../library/tests/cases/concurrency/cursors.hap#L12) · [TakeWhile](../../library/tests/cases/concurrency/cursors.hap#L24) · [DropWhile](../../library/tests/cases/concurrency/cursors.hap#L34) · [Zip](../../library/tests/cases/concurrency/cursors.hap#L45) · [Concat](../../library/tests/cases/concurrency/cursors.hap#L60) · [Scan](../../library/tests/cases/concurrency/cursors.hap#L35) · [Merge](../../library/tests/cases/concurrency/pipelines.hap#L33) · [Broadcast](../../library/tests/cases/concurrency/pipelines.hap#L51) · [Debounce](../../library/tests/cases/concurrency/pipelines.hap#L80) · [Throttle](../../library/tests/cases/concurrency/pipelines.hap#L66) · [Window](../../library/tests/cases/concurrency/pipelines.hap#L22) · [ParallelMap](../../library/tests/cases/concurrency/pipelines.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ source std.task.stream.Next nothing` | B | `source` | Pass unit to pull one item from the shared cursor. A terminal reply is end or readFailed. |
| `std.task.stream.Unfold spec` | B | `pure` | Build a cursor that advances supplied state using a step verb and remembers its terminal result. |
| `⎕ source std.task.stream.FoldUntil spec` | B | `source` | Reduce a source with the supplied initial state and step, stopping when the step requests it. |
| `source std.task.stream.Map spec` | B | `pure` | Apply a pure apply verb to each item as it is pulled, preserving source order. |
| `source std.task.stream.Take n` | B | `pure` | Expose at most the requested number of items, without pulling once the limit is reached. |
| `source std.task.stream.Filter spec` | B | `pure` | Pull until the pure keep predicate accepts an item or the source terminates. Rejected items still advance the cursor. |
| `source std.task.stream.Batch n` | B | `pure` | Pull up to n scalar items per batch. A short final batch consumes the end event, so the next pull finishes without contacting the source again. |
| `⎕ source std.task.stream.Collect limit` | C | `source` | Collect a bounded vector of items. One extra pull distinguishes an exact fit from an exceeded limit. |
| `std.task.stream.From items` | B | `pure` | Open a fresh cursor over a vector. Pulling from one cursor never changes another. |
| `source std.task.stream.Drop n` | B | `pure` | Skip at most n items on the first pull. A read failure stops the view during the skip too. |
| `std.task.stream.Enumerate source` | B | `pure` | Number emitted items from zero at this point in the pipeline. |
| `source std.task.stream.TakeWhile spec` | B | `pure` | Keep the longest matching prefix. The first failing item is consumed once and omitted. |
| `source std.task.stream.DropWhile spec` | B | `pure` | Drop a matching prefix. Keep the first nonmatch and stop calling the predicate. |
| `left std.task.stream.Zip right` | B | `pure` | Pull left first, then right. A terminal reply on either side ends the view immediately. |
| `left std.task.stream.Concat right` | B | `pure` | Start the second source only after a normal end from the first source. |
| `source std.task.stream.Scan spec` | B | `pure` | Emit the updated state after each input. A pure step receives a record with state and item. |
| `⎕ std.task.stream.Merge spec` | C | `source` | Pull two independent cursors concurrently. An end retires just that input. A failure ends the merged cursor at its output index. |
| `⎕ source std.task.stream.Broadcast queues` | C | `source` | Deliver an item to every destination before pulling again. The caller retains ownership of the channels, including closure. |
| `⎕ source std.task.stream.Debounce spec` | C | `source` | Publish the trailing value after silence, or immediately at normal end. |
| `⎕ source std.task.stream.Throttle spec` | C | `source` | Keep the leading item in each interval measured from the previous emission. |
| `⎕ source std.task.stream.Window spec` | C | `source` | End a nonempty window at the first configured count or elapsed time. |
| `⎕ source std.task.stream.ParallelMap spec` | C | `source` | Map at most limit scalar items concurrently. Emit replies in source order. Workers may compute directly or build a request. A short block has already consumed end, so draining it must not trigger another upstream read. |

## std.telemetry.log

[Source](../../library/packages/application/telemetry/log.hap)

Examples · [Event](../../library/tests/cases/application/telemetry.hap#L19) · [Emit](../../tools/starters/templates/backend/main.hap#L3) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.telemetry.log.Event data` | C | `pure` | Validate ⟨level,name,fields⟩ and discard other top-level fields. Accept debug, info, warning or error with up to 32 named scalars. Each text field may occupy up to 2048 UTF-8 bytes. Invalid input is a caller error. |
| `⎕ logger std.telemetry.log.Emit event` | C | `logger` | Write one validated JSON line to the logger. An encoded payload above 16384 bytes returns ⟨dropped: "bytes"⟩. Otherwise return accepted or unavailable. Include only fields safe to disclose. |

## std.telemetry.metric

[Source](../../library/packages/application/telemetry/metric.hap)

Examples · [Count](../../library/tests/cases/application/telemetry.hap#L29) · [Observe](../../library/tests/cases/application/telemetry.hap#L31) · [Set](../../library/tests/cases/application/telemetry.hap#L30) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `⎕ meter std.telemetry.metric.Count input` | D | `meter` | Submit a nonnegative addition as ⟨name,unit,value⟩ with optional labels. Return accepted, rejected or unavailable. The first accepted sample fixes the name's unit, kind and label keys. |
| `⎕ meter std.telemetry.metric.Observe input` | D | `meter` | Submit a finite observation as ⟨name,unit,value⟩ with optional labels. Return accepted, rejected or unavailable. Label keys are limited to component, method, outcome, region, operation, status and kind. |
| `⎕ meter std.telemetry.metric.Set input` | D | `meter` | Submit a finite gauge value as ⟨name,unit,value⟩ with optional labels. Values may decrease. Return accepted, rejected or unavailable. The meter bounds names and distinct label combinations at 256 each. |

## std.telemetry.otlp

[Source](../../library/packages/application/export/otlp/otlp.hap)

Examples · [Encode](../../library/tests/cases/application/otlp.hap#L26) · [Request](../../library/tests/cases/application/otlp.hap#L15) · [Response](../../library/tests/cases/application/otlp.hap#L66) · [Reply](../../library/tests/cases/application/otlp.hap#L68) · [Export](../../library/tests/fixtures/network/observability.hap#L7) · [ExportGrpc](../../library/tests/cases/application/otlp.hap#L85) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.telemetry.otlp.Encode batch` | D | `pure` | Produce a raw Protobuf or JSON Export request body. Binary output can also be framed by a gRPC transport using the signal's Export RPC. |
| `std.telemetry.otlp.Request batch` | D | `pure` | POST to the standard signal endpoint. Compression is explicit. |
| `batch std.telemetry.otlp.Response result` | D | `pure` | Build success, collector warning or partial acceptance for a receiver. |
| `batch std.telemetry.otlp.Reply response` | D | `pure` | Return accepted, partial, a classified HTTP failure or a parse error. |
| `⎕ port std.telemetry.otlp.Export batch` | D | `exchange` | Send a batch exactly once. TLS is required unless explicitly disabled for a configured cleartext receiver. Never automatically retry a partial result. |
| `⎕ port std.telemetry.otlp.ExportGrpc batch` | D | `secure` | Send a binary batch on the signal-specific Export method over authenticated HTTP/2. Classify gRPC errors without resending the batch. |

## std.telemetry.prometheus

[Source](../../library/packages/application/telemetry/prometheus.hap)

Examples · [Parse](../../library/tests/cases/application/prometheus.hap#L2) · [Write](../../library/tests/cases/application/prometheus.hap#L3) · [Histogram](../../library/tests/cases/application/prometheus.hap#L26) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.telemetry.prometheus.Parse bytes` | D | `pure` | Parse one LF-terminated document. Empty input denotes zero families. |
| `std.telemetry.prometheus.Write families` | D | `pure` | Write boxed or uniform families, sorting labels and retaining sample order. Run the group checks on the final representation as well. |
| `std.telemetry.prometheus.Histogram spec` | D | `pure` | Build a classic histogram from non-cumulative counts and finite, ascending upper bounds. The final count belongs to the overflow bin. |

## std.telemetry.trace

[Source](../../library/packages/application/telemetry/trace.hap)

Examples · [Parse](../../library/tests/cases/application/telemetry.hap#L4) · [Format](../../library/tests/cases/application/telemetry.hap#L5) · [WithSpan](../../library/tests/cases/application/telemetry.hap#L33) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.telemetry.trace.Parse data` | D | `pure` | Parse version-00 traceparent text, a header record or a vector of name/value records. Return absent for no match and malformed for duplicates or invalid identifiers. |
| `std.telemetry.trace.Format ctx` | D | `pure` | Validate and format a trace context as a version-00 traceparent header. |
| `⎕ tracer std.telemetry.trace.WithSpan spec` | D | `tracer` | Call run with a fresh child context for ⟨parent,name,run⟩. Supply a validated parent or unit for a root. Report duration on normal return, fault or cancellation. Preserve the callback's result or failure. |

## std.text

[Source](../../library/packages/text/unicode/text.hap)

Examples · [Show](../../library/tests/cases/core/collection_laws.hap#L29) · [Join](../../tools/benchmarker/suites/giga/hapanta/src/desk/codec/xml.hap#L12) · [Scalars](../../library/tests/cases/formats/markdown.hap#L29) · [FromScalars](../../library/tests/cases/formats/calendar.hap#L38) · [Utf8](../../tools/starters/templates/backend/services/validation.hap#L7) · [FromUtf8](../../tools/starters/templates/backend/change.hap#L13) · [Words](../../library/tests/cases/text/unicode.hap#L18) · [Trim](../../tools/starters/templates/backend/services/changes.hap#L5) · [Graphemes](../../tools/starters/templates/backend/services/validation.hap#L20) · [Normalize](../../library/tests/cases/text/processing.hap#L187) · [FoldCase](../../library/tests/cases/data/pipeline.hap#L8) · [Split](../../tools/benchmarker/suites/giga/hapanta/src/desk/codec/xml.hap#L24) · [Find](../../tools/starters/templates/cli/commands/tests.hap#L4) · [Replace](../../library/tests/cases/formats/calendar.hap#L76) · [StartsWith](../../library/tests/cases/development/expectations.hap#L30) · [EndsWith](../../library/tests/cases/messaging/grpc.hap#L67) · [Cut](../../library/tests/cases/text/patterns.hap#L11) · [Lines](../../library/tests/cases/formats/calendar.hap#L43) · [FindAll](../../library/tests/cases/text/patterns.hap#L8) · [Upper](../../library/tests/cases/text/processing.hap#L2) · [Lower](../../library/tests/cases/text/processing.hap#L3) · [Title](../../library/tests/cases/text/processing.hap#L5) · [PadLeft](../../library/tests/cases/text/processing.hap#L9) · [PadRight](../../library/tests/cases/text/processing.hap#L10) · [Repeat](../../tools/starters/templates/backend/services/tests.hap#L14) · [RemovePrefix](../../library/tests/cases/text/processing.hap#L13) · [RemoveSuffix](../../library/tests/cases/text/processing.hap#L14) · [SplitN](../../library/tests/cases/text/processing.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.Show value` | A | `pure` | Return Hapanta's display representation of a value as text. |
| `delimiter std.text.Join words` | A | `pure` | Join a vector of text values with the supplied delimiter between adjacent values. |
| `std.text.Scalars word` | F | `pure` | Convert text to its ordered vector of Unicode scalar characters. |
| `std.text.FromScalars characters` | F | `pure` | Construct text from a positional vector of Unicode scalar characters. |
| `std.text.Utf8 word` | F | `pure` | Encode a text value as an unsigned byte vector in UTF-8. Preserve a leading U+FEFF and introduce no signature. |
| `std.text.FromUtf8 bytes` | F | `pure` | Decode every byte as UTF-8. Return decoded text or invalid with the zero-based start of the first malformed sequence, including an incomplete tail. |
| `std.text.Words word` | A | `pure` | Split text at runs of Unicode whitespace and omit empty fields. |
| `std.text.Trim word` | A | `pure` | Remove leading and trailing Unicode whitespace while keeping interior text unchanged. |
| `std.text.Graphemes word` | A | `pure` | Split text into default extended grapheme clusters in source order. |
| `name std.text.Normalize word` | B | `pure` | Normalize text to NFC, NFD, NFKC, or NFKD as selected by name. |
| `std.text.FoldCase word` | B | `pure` | Apply full Unicode case folding without locale tailoring or normalization. |
| `delimiter std.text.Split word` | B | `pure` | Split text at literal delimiter occurrences, preserving empty fields. |
| `needle std.text.Find haystack` | B | `pure` | Return found with the first zero-based scalar offset of a nonempty literal, or absent. UTF-8 byte lengths do not affect offsets. |
| `std.text.Replace edit` | B | `pure` | Replace nonoverlapping occurrences of find in the original text with the supplied text. A nonnegative limit bounds substitutions from the left. Zero keeps the original text and one leaves the suffix after the first match untouched. |
| `prefix std.text.StartsWith word` | B | `pure` | Test a literal prefix without normalization or case folding. An empty prefix always matches. |
| `suffix std.text.EndsWith word` | B | `pure` | Compare a literal suffix, including an empty one, without changing case or Unicode normalization. An empty suffix always matches. |
| `delimiter std.text.Cut word` | B | `pure` | Split once at the first literal nonempty delimiter. Return cut with before and after text, possibly empty, or absent when no match exists. |
| `std.text.Lines word` | B | `pure` | Collect complete and unterminated lines. Treat CRLF as one break and accept lone CR or LF. |
| `needle std.text.FindAll haystack` | B | `pure` | Return all starting scalar offsets of a nonempty literal, including overlapping occurrences. |
| `std.text.Upper word` | D | `pure` | Apply full Unicode uppercase mapping. A scalar can expand to several letters. No locale is consulted. |
| `std.text.Lower word` | D | `pure` | Apply default Unicode lowercase mapping including contextual final sigma. Case folding and locale-specific rules are separate operations. |
| `std.text.Title word` | D | `pure` | Titlecase the first cased scalar in each Unicode word segment and lowercase the rest. Preserve punctuation and spacing. |
| `width std.text.PadLeft word` | B | `pure` | Prepend ordinary spaces to reach a nonnegative minimum number of extended grapheme clusters. Keep longer input intact. |
| `width std.text.PadRight word` | B | `pure` | Append ordinary spaces to reach a nonnegative minimum number of extended grapheme clusters. A wide cluster counts once and longer input stays intact. |
| `count std.text.Repeat word` | B | `pure` | Concatenate count copies of the original text. Require a nonnegative integer. Zero copies or an empty source yields empty text. |
| `prefix std.text.RemovePrefix word` | B | `pure` | Strip one literal prefix if present, with exact scalar and case comparison. Otherwise return the input unchanged. |
| `suffix std.text.RemoveSuffix word` | B | `pure` | Strip one literal suffix if present. An empty or missing suffix leaves the input unchanged. |
| `spec std.text.SplitN word` | B | `pure` | Split into at most limit fields, keeping the final unsplit remainder. |

## std.text.bidi

[Source](../../library/packages/text/unicode/bidi.hap)

Examples · [Reorder](../../library/tests/cases/text/legacy.hap#L29) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `mode std.text.bidi.Reorder source` | B | `pure` | Resolve a single implicit-direction line in ltr, rtl or auto mode. Return visual text, base, levels and visual-to-logical indices. Report invalid mode, unsupported controls or limit above 8,192 scalars or 63 open brackets. |

## std.text.collation

[Source](../../library/packages/text/language/collation.hap)

Examples · [Compare](../../library/tests/cases/text/processing.hap#L71) · [Sort](../../library/tests/cases/text/processing.hap#L70) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.collation.Compare spec` | D | `pure` | Compare left and right with the named locale profile. Return order of minus one, zero or one, invalid for malformed tags or unsupported. Canonically equivalent spellings compare equal. |
| `locale std.text.collation.Sort words` | D | `pure` | Stably sort text with the en, de, es, sv or fr profile by base, accents and case. Return sorted original spellings, invalid or unsupported. |

## std.text.distance

[Source](../../library/packages/text/distance/distance.hap)

Examples · [Levenshtein](../../library/tests/cases/text/processing.hap#L35) · [DamerauLevenshtein](../../library/tests/cases/text/processing.hap#L36) · [JaroWinkler](../../library/tests/cases/text/processing.hap#L39) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `left std.text.distance.Levenshtein right` | B | `pure` | Minimum scalar insertions, deletions and substitutions. Strip common ends and keep two rows bounded by the shorter remaining input. |
| `left std.text.distance.DamerauLevenshtein right` | B | `pure` | Return the unrestricted minimum number of scalar insertions, deletions, substitutions and adjacent swaps. A scalar may participate in several edits. No implicit normalization. |
| `left std.text.distance.JaroWinkler right` | B | `pure` | Compute exact scalar similarity with a bonus for up to four common leading scalars above a Jaro score of 0.7. Normalize inputs first for canonical equivalence. |

## std.text.encoding

[Source](../../library/packages/text/codecs/encoding.hap)

Examples · [Encode](../../library/tests/cases/text/legacy.hap#L3) · [Decode](../../library/tests/cases/text/legacy.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `name std.text.encoding.Encode word` | B | `pure` | Encode text without substitution. Return bytes, unmappable at the first unrepresentable scalar offset, or unsupported with the encoding name. Use utf-32 to include a big-endian signature. |
| `name std.text.encoding.Decode raw` | B | `pure` | Decode a byte vector without substitution. Return decoded text, invalid with the starting byte offset of the first malformed sequence, or unsupported with the unknown encoding name. |

## std.text.format

[Source](../../library/packages/text/formatting/format.hap)

Examples · [Integer](../../library/tests/cases/text/formatting.hap#L2) · [Decimal](../../library/tests/cases/text/formatting.hap#L8) · [Template](../../library/tests/cases/text/formatting.hap#L14) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.format.Integer spec` | B | `pure` | Write an integer in radix 2–36. Pad the magnitude with leading zeroes to width and keep its sign outside the padding. The maximum width and digit count are 4,096. |
| `std.text.format.Decimal spec` | B | `pure` | Round exact value once with the selected rounding policy, then print exactly places fractional digits with an ASCII decimal point. Require 0–2048 places and at most 4,096 scaled digits. |
| `std.text.format.Template spec` | B | `pure` | Substitute {name} slots in pattern using the supplied fields, once, without interpreting the inserted text. Return formatted, missing, duplicate, invalid or limit above 256 slots. |

## std.text.fuzzy

[Source](../../library/packages/text/distance/fuzzy.hap)

Examples · [Rank](../../library/tests/cases/text/retrieval.hap#L9) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `query std.text.fuzzy.Rank choices` | B | `pure` | Rank choices by increasing scalar Levenshtein distance after full case folding. Return index, original word and distance. Keep duplicates and retain input order for ties. |

## std.text.glob

[Source](../../library/packages/text/patterns/glob.hap)

Examples · [Match](../../library/tests/cases/text/retrieval.hap#L2) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `word std.text.glob.Match subject` | B | `pure` | Test a case-sensitive whole string. A question mark matches one scalar and a star matches zero or more, including slashes. Other characters are literal. |

## std.text.iregexp

[Source](../../library/packages/text/patterns/iregexp.hap)

Examples · [Valid](../../library/tests/cases/text/iregexp.hap#L22) · [Match](../../library/tests/cases/text/iregexp.hap#L2) · [Search](../../library/tests/cases/text/iregexp.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.iregexp.Valid pattern` | B | `pure` | Check the RFC 9485 pattern dialect without evaluating a subject. Return false for unsupported syntax or a pattern longer than 512 scalars. |
| `pattern std.text.iregexp.Match word` | B | `pure` | Match the entire Unicode scalar sequence, returning false for invalid patterns. |
| `pattern std.text.iregexp.Search word` | B | `pure` | Test a match at any scalar boundary, including the end of the subject. Return false for an invalid pattern or no match. Use Valid to distinguish those outcomes. |

## std.text.layout

[Source](../../library/packages/text/layout/textlayout.hap)

Examples · [Measure](../../library/tests/cases/text/layout.hap#L4) · [Breaks](../../library/tests/cases/text/layout.hap#L36) · [Wrap](../../library/tests/cases/text/layout.hap#L9) · [Align](../../library/tests/cases/text/layout.hap#L15) · [Fit](../../library/tests/cases/text/layout.hap#L28) · [Ellipsize](../../library/tests/cases/text/layout.hap#L30) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.layout.Measure runs` | B | `pure` | Measure styled runs in order. Return scalar offsets for painting each run after wrapping, and the index of the first invalid run on error. |
| `std.text.layout.Breaks word` | B | `pure` | Break positions are exclusive scalar ends at grapheme boundaries. Permit visible hyphens and adjacent ideographs. CRLF is one hard break. |
| `m std.text.layout.Wrap options` | B | `pure` | Wrap measured text without dividing a grapheme. split permits an emergency break. spacesOnly keeps punctuation inside literal tokens. |
| `m std.text.layout.Align spec` | B | `pure` | Return each scalar origin and the end position. Justification distributes the exact remainder across ordinary spaces, including between styles. |
| `m std.text.layout.Fit options` | B | `pure` | Choose the largest integral size for proportional scaling of measured width and height. Never exceed the caller's maximum. |
| `m std.text.layout.Ellipsize spec` | B | `pure` | Keep the longest grapheme prefix that leaves room for the supplied marker text and width. Return shortened text without a marker on an exact fit. |

## std.text.locale

[Source](../../library/packages/text/language/locale.hap)

Examples · [Parse](../../library/tests/cases/data/identifiers.hap#L67) · [Format](../../library/tests/cases/data/identifiers.hap#L68) · [Canonicalize](../../library/tests/cases/data/identifiers.hap#L69) · [Number](../../library/tests/cases/text/processing.hap#L93) · [Currency](../../library/tests/cases/text/processing.hap#L95) · [Date](../../library/tests/cases/text/processing.hap#L99) · [Plural](../../library/tests/cases/text/processing.hap#L102) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.locale.Parse word` | D | `pure` | Check RFC 5646 syntax and retain language, script, region, variants, extensions and private use in conventional case. Return tag or invalid. This checks syntax without requiring registry membership. |
| `std.text.locale.Format tag` | D | `pure` | Render a tag returned by Parse, keeping extension sequences intact. Private-use-only tags start with x and grandfathered tags retain their legacy form. |
| `std.text.locale.Canonicalize word` | D | `pure` | Apply preferred values from the IANA registry and order extension sequences by singleton while preserving the order inside each extension. |
| `std.text.locale.Number spec` | D | `pure` | Format exact value to 0–2048 places using locale grouping and nearest-even rounding. Return formatted text, invalid, unsupported or limit above 4,096 digits. |
| `std.text.locale.Currency spec` | D | `pure` | Format exact value using the locale and uppercase currency code, rounding to the profile's minor units. Return formatted text, unsupported, invalid or limit. |
| `std.text.locale.Date spec` | D | `pure` | Format the supplied Gregorian date for locale. Require integral year, month and day and a valid four-digit civil year. Return formatted text, invalid or unsupported. |
| `name std.text.locale.Plural value` | D | `pure` | Select a cardinal category for an exact value by magnitude. Trailing fractional zeros carry no meaning. Return category, invalid or unsupported for an unknown profile. |

## std.text.markup

[Source](../../library/packages/formats/markup/markup.hap)

Examples · [Escape](../../library/tests/cases/formats/safe-markup.hap#L2) · [Sanitize](../../library/tests/cases/formats/safe-markup.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.markup.Escape word` | D | `pure` | Escape text for literal HTML content or a quoted attribute, including both quote characters. Return escaped text or invalid for forbidden XML characters. URL and script contexts require their own policies. |
| `std.text.markup.Sanitize data` | D | `pure` | Read one balanced fragment up to 1 MiB. Rebuild only basic formatting, block and list elements, remove every attribute and drop disallowed subtrees and comments. Return html or the parse failure. |

## std.text.regex

[Source](../../library/packages/text/patterns/regex.hap)

Examples · [Compile](../../tools/starters/templates/backend/services/validation.hap#L4) · [Match](../../tools/starters/templates/backend/services/validation.hap#L8) · [Search](../../library/tests/cases/text/processing.hap#L48) · [Replace](../../library/tests/cases/text/processing.hap#L59) · [Split](../../library/tests/cases/text/processing.hap#L62) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.regex.Compile pattern` | B | `pure` | Return compiled or invalid for a malformed pattern or more than 512 scalars. Reuse the program with Match, Search, Replace and Split. Group zero is the whole match. |
| `program std.text.regex.Match word` | B | `pure` | Require a whole-subject match for the compiled program. Return match with groups, absent, or limit if the 200,000-step or 4,096-alternative budget is exhausted. |
| `program std.text.regex.Search word` | B | `pure` | Return the leftmost match with exclusive scalar ends and group participation flags, absent for no match, or limit on budget exhaustion. |
| `program std.text.regex.Replace spec` | B | `pure` | Replace nonoverlapping matches in the supplied text using with, where $0 is the match, $n a capture and $$ a dollar sign. Return replaced, invalid for bad references, or limit. |
| `program std.text.regex.Split word` | B | `pure` | Split at nonoverlapping matches and retain empty fields, including at the ends. Return fields or limit. Advance one scalar after an empty match. |

## std.text.search

[Source](../../library/packages/text/language/fulltext.hap)

Examples · [Index](../../library/tests/cases/text/retrieval.hap#L15) · [Find](../../library/tests/cases/text/retrieval.hap#L16) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.search.Index documents` | B | `pure` | Build positional postings for a vector of documents. Store normalized, folded terms in order with zero-based document and token positions. Use the resulting index with Find. |
| `index std.text.search.Find query` | B | `pure` | Require every distinct query term, then order matching document indices by descending total frequency with earlier documents first on ties. Empty queries produce no hits. |

## std.text.segment

[Source](../../library/packages/text/unicode/segment.hap)

Examples · [Words](../../library/tests/cases/text/processing.hap#L22) · [Sentences](../../library/tests/cases/text/processing.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.segment.Words word` | B | `pure` | Return Unicode word-boundary segments in source order, including punctuation and whitespace. Joining with an empty separator reproduces the original text. |
| `std.text.segment.Sentences word` | B | `pure` | Return Unicode sentence-boundary segments in source order, retaining the original punctuation and whitespace. Empty text yields no segments. |

## std.text.stem

[Source](../../library/packages/text/language/stem.hap)

Examples · [English](../../library/tests/cases/text/retrieval.hap#L24) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.stem.English input` | B | `pure` | Reduce common English inflections on a single word, checking vowels and doubled consonants before stripping a suffix. Use the same reduction for queries and indexed text. |

## std.text.template

[Source](../../library/packages/text/formatting/texttemplate.hap)

Examples · [Render](../../library/tests/cases/text/processing.hap#L85) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.template.Render spec` | B | `pure` | Render pattern against fields, HTML-escaping substitutions. Use boolean branches and record loops. Return formatted, missing, invalid or limit above 1,024 tags, 32 levels or the work budget. |

## std.text.transliterate

[Source](../../library/packages/text/language/transliterate.hap)

Examples · [Latin](../../library/tests/cases/text/processing.hap#L76) · [Map](../../library/tests/cases/text/processing.hap#L79) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.transliterate.Latin word` | D | `pure` | Transcribe supported Cyrillic and Greek letters to Latin while preserving unrelated scalars. This letter mapping is independent of the host locale. |
| `rules std.text.transliterate.Map word` | B | `pure` | Match rules by longest from at each scalar position. Emit each to once without rescanning. Return mapped text or invalid for empty or duplicate sources. |

## std.text.utf16

[Source](../../library/packages/text/codecs/utf16.hap)

Examples · [Encode](../../library/tests/cases/formats/encodings.hap#L18) · [Decode](../../library/tests/cases/formats/encodings.hap#L19) · [EncodeBig](../../library/tests/cases/formats/encodings.hap#L16) · [EncodeLittle](../../library/tests/cases/formats/encodings.hap#L17) · [DecodeBig](../../library/tests/cases/formats/encodings.hap#L20) · [DecodeLittle](../../library/tests/cases/formats/encodings.hap#L20) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.utf16.Encode word` | B | `pure` | Emit a big-endian signature followed by UTF-16BE. |
| `std.text.utf16.Decode bytes` | B | `pure` | Consume one UTF-16 byte order signature or default to big endian. Invalid offsets count bytes from the original start, including the signature. |
| `std.text.utf16.EncodeBig word` | B | `pure` | Emit big-endian UTF-16 code units with no implicit signature. |
| `std.text.utf16.EncodeLittle word` | B | `pure` | Emit little-endian UTF-16 code units with no implicit signature. |
| `std.text.utf16.DecodeBig bytes` | B | `pure` | Decode big-endian bytes and preserve any U+FEFF. Return decoded text or invalid with the first bad byte offset for odd length or an unpaired surrogate. |
| `std.text.utf16.DecodeLittle bytes` | B | `pure` | Decode little-endian bytes and preserve any U+FEFF. Return decoded text or invalid with the first bad byte offset for odd length or an unpaired surrogate. |

## std.text.utf8

[Source](../../library/packages/text/codecs/utf8.hap)

Examples · [Valid](../../library/tests/cases/formats/encodings.hap#L8) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.utf8.Valid bytes` | B | `pure` | Return true when the entire byte vector is well-formed UTF-8. For the decoded text or the failing byte offset use std.text.FromUtf8. |

## std.text.width

[Source](../../library/packages/text/unicode/width.hap)

Examples · [Measure](../../library/tests/cases/text/processing.hap#L29) · [Wrap](../../library/tests/cases/text/processing.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.text.width.Measure word` | B | `pure` | Count cells without a cursor, so tabs and control characters occupy zero cells. |
| `limit std.text.width.Wrap word` | B | `pure` | Return lines bounded by a positive terminal cell count, or invalid. Keep hard line breaks and allow an indivisible cluster to exceed the limit on its own line. |

## std.time

[Source](../../library/packages/time/clock/time.hap)

Examples · [instant](../../library/tests/cases/application/jobs.hap#L110) · [duration](../../library/tests/cases/time/clock.hap#L17) · [Add](../../library/tests/cases/time/clock.hap#L10) · [Difference](../../library/tests/cases/time/calendar.hap#L46) · [ParseInstant](../../library/tests/cases/security/identity.hap#L107) · [FormatInstant](../../library/tests/cases/time/calendar.hap#L69) · [Now](../../library/tests/cases/time/clock.hap#L58) · [Frequency](../../library/tests/cases/development/lifecycle.hap#L64) · [Counter](../../library/tests/cases/concurrency/coordination.hap#L20) · [Measure](../../library/tests/cases/development/integration.hap#L64) · [Sleep](../../library/tests/cases/concurrency/pipelines.hap#L68) · [FromUnixMilliseconds](../../library/tests/cases/network/time.hap#L2) · [UnixMilliseconds](../../library/tests/cases/time/dates.hap#L45) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.time.instant` | A | `pure` | A wall-clock instant with an exact unixNanoseconds field measured from the Unix epoch. |
| `std.time.duration` | A | `pure` | A signed elapsed duration stored as an exact nanosecond count. |
| `t std.time.Add d` | A | `pure` | Shift an instant by a signed duration. |
| `later std.time.Difference earlier` | A | `pure` | Subtract the earlier instant from the later instant and return an exact duration. |
| `std.time.ParseInstant s` | B | `pure` | Parse YYYY-MM-DDTHH:MM:SS with optional 1–9 fractional digits and Z or ±HH:MM. Return parsed Unix nanoseconds. Reject leap seconds, -00:00 and UTC dates outside years 1 through 9999 as invalid. |
| `std.time.FormatInstant value` | B | `pure` | Render a UTC timestamp ending in Z, dropping trailing fractional zeroes. Return range when the UTC year falls outside 1 through 9999. |
| `⎕ clock std.time.Now arg` | C | `clock` | Read the granted wall clock and return its current instant or unavailability. |
| `⎕ timer std.time.Frequency arg` | C | `timer` | Return the granted monotonic timer's positive tick rate. |
| `⎕ timer std.time.Counter arg` | C | `timer` | Read the granted monotonic counter in ticks. |
| `⎕ timer std.time.Measure request` | C | `timer` | Run the request once after successful frequency and counter reads. Return measured with the reply and elapsed duration. A failed final read yields untimed with the reply. |
| `⎕ timer std.time.Sleep interval` | C | `timer` | Ask the timer to wait for an exact nanosecond duration. Negative durations raise an error before contacting the timer. |
| `std.time.FromUnixMilliseconds count` | B | `pure` | Convert a signed Unix millisecond count to an instant using exact arithmetic. |
| `std.time.UnixMilliseconds t` | B | `pure` | Return the millisecond containing the instant. Floor also applies before the epoch. |

## std.time.maildate

[Source](../../library/packages/time/internet/maildate.hap)

Examples · [Parse](../../library/tests/cases/time/timestamps.hap#L27) · [Format](../../library/tests/cases/time/timestamps.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.time.maildate.Parse word` | D | `pure` | Read an ASCII mail date without a header name or terminal newline. Accept folded whitespace, nested comments, short years and obsolete zones. Check any weekday and preserve -0000. |
| `std.time.maildate.Format t` | D | `pure` | Write a message date with English names, seconds and a numeric zone. |

## std.time.timestamp

[Source](../../library/packages/time/internet/timestamp.hap)

Examples · [Parse](../../library/tests/cases/time/timestamps.hap#L3) · [Format](../../library/tests/cases/time/timestamps.hap#L5) · [Instant](../../library/tests/cases/time/timestamps.hap#L4) · [ParseExtended](../../library/tests/cases/time/timestamps.hap#L18) · [FormatExtended](../../library/tests/cases/time/timestamps.hap#L19) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.time.timestamp.Parse word` | D | `pure` | Parse RFC 3339 fields, preserving decimal digits and the distinction between Z, +00:00 and -00:00. Accept lowercase t and z. Positive leap seconds are checked against the UTC table through 2016. |
| `std.time.timestamp.Format t` | D | `pure` | Format validated fields without changing the local offset or decimal precision. |
| `std.time.timestamp.Instant t` | D | `pure` | Convert to exact Unix nanoseconds. Report leapSecond for a leap second, precision for nonzero digits beyond nine, and range for year zero or an unsupported UTC date. |
| `std.time.timestamp.ParseExtended word` | D | `pure` | Parse the RFC 9557 timestamp and ordered annotations. A critical zone must agree with the known offset. Reject duplicate critical keys and unsupported critical calendars or tags. |
| `std.time.timestamp.FormatExtended value` | D | `pure` | Serialize annotations, checking the result against the same grammar and critical-tag policy. |

## std.time.tzif

[Source](../../library/packages/time/zones/tzif.hap)

Examples · [Decode](../../library/tests/cases/time/timestamps.hap#L39) · [Encode](../../library/tests/cases/time/timestamps.hap#L40) · [Rules](../../library/tests/cases/time/timestamps.hap#L41) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.time.tzif.Decode data` | B | `pure` | Read a TZif byte vector. Check counts, transition order, indices, leap changes and footer framing. Return zone with the legacy and widest tables, or invalid. |
| `std.time.tzif.Encode zone` | B | `pure` | Write the decoded zone with canonical headers. Reject inconsistent tables and values that would change on a narrower wire representation. |
| `identity std.time.tzif.Rules zone` | B | `pure` | Map a decoded TZif zone to a named, versioned transition table in nanoseconds. An optional throughYear expands the footer. Report leapScale, unspecified or invalidOffset for unrepresentable rules. |

## std.tui

[Source](../../library/packages/ui/tui/tui.hap)

Examples · [Rows](../../library/tests/cases/ui/tui-layout.hap#L8) · [Columns](../../library/tests/cases/ui/tui-controls.hap#L8) · [Paragraph](../../library/tests/cases/ui/tui-layout.hap#L5) · [Grid](../../library/tests/cases/ui/tui-grid.hap#L11) · [Window](../../library/tests/cases/ui/tui.hap#L14) · [Start](../../tools/starters/templates/cli/tests.hap#L4) · [Step](../../tools/starters/templates/cli/tests.hap#L6) · [Snapshot](../../library/tests/cases/ui/tui-area.hap#L18) · [Diff](../../library/tests/cases/ui/tui-controls.hap#L44) · [Decode](../../library/tests/cases/ui/tui-input.hap#L4) · [Run](../../tools/starters/templates/cli/terminal/input.hap#L13) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.tui.Rows spec` | D | `pure` | Stack children with fixed cell heights and negative weights for the remaining rows. |
| `std.tui.Columns spec` | D | `pure` | Place children in fixed or weighted columns. A zero track hides its child. |
| `std.tui.Paragraph spec` | D | `pure` | Wrap text at terminal cell boundaries, optionally skipping offset wrapped lines. |
| `std.tui.Grid spec` | D | `pure` | Show only visible rows. Supply count, selected index, key, a row builder and a change builder. With headings, row returns a text per column. Set gap in cells and align each column at start, center or end. |
| `spec std.tui.Window height` | D | `pure` | Return the half-open visible range for a count, selection and viewport height. |
| `program std.tui.Start size` | D | `pure` | Start a deterministic model, focus scope and frame at the supplied columns and rows. |
| `state std.tui.Step input` | D | `pure` | Apply a key, text, paste, pointer, resize, idle or application event and reconcile focus. |
| `std.tui.Snapshot state` | D | `pure` | Return a vector of plain, cell-padded rows without terminal escape sequences. |
| `previous std.tui.Diff state` | D | `pure` | Encode only damaged terminal rows and cursor changes. Unit requests a full frame. |
| `pending std.tui.Decode bytes` | D | `pure` | Decode VT input into boxed events and a pending byte suffix. Send an empty batch after the Escape timeout. A paste above 65536 bytes returns limit. |
| `⎕ env std.tui.Run program` | D | `terminal` | Drive a full-screen application with terminal and stdout capabilities. Return finished with the final model, or a terminal, limit or sink failure. |

## std.ui

[Source](../../library/packages/ui/views/ui.hap)

Examples · [App](../../tools/starters/templates/desktop/main.hap#L2) · [Bind](../../tools/starters/templates/cli/terminal/picker.hap#L20) · [Text](../../library/tests/cases/ui/commands.hap#L64) · [Heading](../../tools/starters/templates/desktop/views/home.hap#L3) · [Badge](../../library/tests/cases/ui/descriptions.hap#L14) · [Avatar](../../tools/starters/templates/desktop/views/shell.hap#L3) · [Divider](../../library/tests/cases/ui/descriptions.hap#L44) · [Space](../../library/tests/cases/ui/descriptions.hap#L15) · [Button](../../tools/starters/templates/desktop/views/home.hap#L4) · [Counter](../../library/tests/cases/ui/counter.hap#L3) · [Grid](../../library/tests/cases/ui/views.hap#L29) · [Column](../../tools/starters/templates/desktop/views/home.hap#L8) · [List](../../library/tests/cases/ui/views.hap#L15) · [Run](../../tools/starters/templates/desktop/main.hap#L7) · [Row](../../library/tests/cases/ui/layout.hap#L5) · [Panel](../../library/tests/cases/ui/tui-controls.hap#L9) · [Container](../../tools/starters/templates/desktop/views/shell.hap#L18) · [Tiles](../../library/tests/cases/ui/calendar.hap#L14) · [Flow](../../tools/starters/templates/desktop/views/shell.hap#L5) · [Card](../../tools/starters/templates/desktop/views/settings.hap#L5) · [Callout](../../library/tests/cases/ui/descriptions.hap#L17) · [Scroll](../../library/tests/cases/ui/widgets.hap#L20) · [Split](../../library/tests/cases/ui/widgets.hap#L19) · [Stack](../../library/tests/cases/ui/widgets.hap#L12) · [Tabs](../../library/tests/cases/ui/site-controls.hap#L21) · [TextField](../../library/tests/cases/ui/calendar.hap#L13) · [SearchField](../../library/tests/cases/ui/descriptions.hap#L52) · [TextArea](../../library/tests/cases/ui/descriptions.hap#L53) · [NumberField](../../library/tests/cases/ui/site-editors.hap#L19) · [CheckBox](../../library/tests/cases/ui/fieldrules.hap#L11) · [Select](../../library/tests/cases/ui/widgets.hap#L16) · [Switch](../../tools/starters/templates/desktop/views/shell.hap#L4) · [RadioGroup](../../library/tests/cases/ui/composition.hap#L125) · [Segmented](../../tools/starters/templates/desktop/views/settings.hap#L4) · [CheckList](../../library/tests/cases/ui/calendar.hap#L12) · [Slider](../../library/tests/cases/ui/composition.hap#L7) · [Disclosure](../../library/tests/cases/ui/descriptions.hap#L60) · [Accordion](../../library/tests/cases/ui/preferences.hap#L9) · [ColorPicker](../../library/tests/cases/ui/preferences.hap#L6) · [DateField](../../library/tests/cases/ui/window.hap#L58) · [TimePicker](../../library/tests/cases/ui/site-time.hap#L4) · [Menu](../../library/tests/cases/ui/tui-composition.hap#L76) · [Toolbar](../../library/tests/cases/ui/tui-composition.hap#L75) · [Dialog](../../library/tests/cases/ui/navigation.hap#L21) · [Link](../../library/tests/cases/ui/icons.hap#L32) · [Breadcrumbs](../../library/tests/cases/ui/calendar.hap#L7) · [Shell](../../tools/starters/templates/desktop/views/shell.hap#L17) · [Steps](../../library/tests/cases/ui/calendar.hap#L8) · [Progress](../../library/tests/cases/ui/typography.hap#L84) · [Table](../../library/tests/cases/ui/composition.hap#L65) · [Tree](../../library/tests/cases/ui/outlines.hap#L13) · [Enabled](../../library/tests/cases/ui/framework.hap#L35) · [Error](../../library/tests/cases/ui/widgets.hap#L17) · [Live](../../library/tests/cases/ui/paging.hap#L12) · [Focus](../../library/tests/cases/ui/widgets.hap#L37) · [Palette](../../library/tests/cases/ui/framework.hap#L3) · [Theme](../../tools/starters/templates/desktop/views/shell.hap#L19) · [Style](../../tools/starters/templates/desktop/views/shell.hap#L6) · [Calendar](../../library/tests/cases/ui/calendar.hap#L11) · [Metric](../../library/tests/cases/ui/descriptions.hap#L36) · [EmptyState](../../tools/starters/templates/desktop/views/home.hap#L6) · [Icon](../../library/tests/cases/ui/icons.hap#L5) · [iconNames](../../library/tests/cases/ui/icons.hap#L8) · [Image](../../library/tests/cases/ui/views.hap#L31) · [Chart](../../library/tests/cases/ui/comparison.hap#L4) · [Sparkline](../../library/tests/cases/ui/trends.hap#L8) · [AxisControls](../../library/tests/cases/ui/trends.hap#L41) · [CommandPalette](../../tools/starters/templates/cli/terminal/picker.hap#L20) · [Form](../../library/tests/cases/ui/composition.hap#L15) · [Wizard](../../library/tests/cases/ui/wizard.hap#L16) · [Collection](../../library/tests/cases/ui/composition.hap#L68) · [ReorderList](../../library/tests/cases/ui/reorder.hap#L10) · [Validated](../../library/tests/cases/ui/forms.hap#L80) · [Pager](../../library/tests/cases/ui/forms.hap#L84) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ui.App spec` | D | `pure` | Bind a pure model reducer for a single window. When update is absent, the event itself supplies replacements for fields of the current model. |
| `model std.ui.Bind spec` | D | `pure` | Bind to the model field named by the control key, or provide a field selector such as _.contact.name. Choices receive selected. Other inputs receive value. A change patches only the relevant model branch. |
| `std.ui.Text s` | C | `pure` | Describe a plain text view. The site renderer escapes markup characters in the string. |
| `std.ui.Heading spec` | D | `pure` | Give the text a semantic level from 1 through 6, defaulting to 2. Level controls the document hierarchy independently of visual size. |
| `std.ui.Badge spec` | D | `pure` | Label a short status with text and a semantic tone. The default tone is accent. Keep the meaning in the label so it survives colour changes. |
| `std.ui.Avatar spec` | D | `pure` | Show initials from the first grapheme of the first and last words in name. Keep the full accessible name. A blank name or size outside 24 to 128 is invalid. The default size is 40. |
| `std.ui.Divider label` | D | `pure` | Separate sections with a rule and an optional label. Use "" for a plain rule. |
| `std.ui.Space size` | D | `pure` | Reserve 0 to 1024 logical pixels of blank space. Pass a whole number. Use Divider for a visible rule. |
| `std.ui.Button spec` | C | `pure` | Bind an activation event to a labelled command. The optional icon is decorative. Choose primary, secondary (default), quiet or danger for variant. |
| `std.ui.Counter spec` | C | `pure` | With a change builder, step through a bounded range. Both ends are selectable. A browser submits one integer. Supply independent up and down events instead when the model owns the increment policy. |
| `std.ui.Grid spec` | C | `pure` | Show a matrix of cells with row labels in the supplied order. Use Table for records with named fields, sorting or paging. |
| `std.ui.Column children` | C | `pure` | Stack a vector of child views vertically in reading order. Each boxed child retains its own properties and event builders. |
| `std.ui.List children` | C | `pure` | Present a vector of views as an ordered list. Each child supplies the content of one item, including any nested controls. |
| `⎕ window std.ui.Run spec` | C | `window` | Open one native window using the session's window grant. The same view runs under Win32, X11 or AppKit. A missing display returns unavailable. The descriptor supplies the initial model, a draw verb, and an update request. Supply optional size and minimum pairs in logical pixels for the window frame. An optional icon takes square RGBA8 pixels up to 512 per side. Windows can also use an SVG byte vector up to one MiB. |
| `std.ui.Row spec` | D | `pure` | Arrange a vector of children at equal widths or give 1 to 12 children integer weights from 1 to 64. The weighted row stacks when the smallest column cannot meet minimum, from 24 to 4096 logical pixels (default 84). |
| `std.ui.Panel spec` | D | `pure` | Group a single child under a title. Use a Column as the child to keep several controls in one labelled section. |
| `std.ui.Container spec` | D | `pure` | Centre a child within a maximum width of 128 to 8192 logical pixels (default 1080). Inner padding ranges from 0 to 128 and defaults to zero. |
| `std.ui.Tiles spec` | D | `pure` | Fit equal-width tiles with minimum widths of 48 to 4096 logical pixels, up to 1 to 12 columns. Defaults are 240 and 12. A partial final row keeps its column tracks. |
| `std.ui.Flow children` | D | `pure` | Wrap children to the next line when their preferred widths exceed the available space. The children keep their reading order. |
| `std.ui.Card spec` | D | `pure` | Group children on an outline, raised or filled surface. The default is outline. Supply 0 to 128 logical pixels of padding, default 18. |
| `std.ui.Callout spec` | D | `pure` | Set apart a message and its supporting content. Use a critical tone for an alert. |
| `std.ui.Scroll spec` | D | `pure` | Logical sizes scale with the window. Narrow splits flow vertically when both minimum widths no longer fit side by side. |
| `std.ui.Split spec` | D | `pure` | Describe two resizable panes with an initial percentage and minimum widths. |
| `std.ui.Stack children` | D | `pure` | Overlay a vector of children in their declared display and hit order. Place the background before the content it supports. |
| `std.ui.Tabs spec` | D | `pure` | Set selected to the key of a panel in items. Each panel supplies key, label and content. The select builder receives the new panel key. |
| `std.ui.TextField spec` | D | `pure` | Describe a labelled text editor. Use purpose to request email, tel, url or password input. Read-only text remains selectable. A password is masked on desktop and never populated from a server draft. Optional suggestions keep the input editable and supply a list of choices. |
| `std.ui.SearchField spec` | D | `pure` | Edit a search query. Changes carry the full query, including the empty string. |
| `std.ui.TextArea spec` | D | `pure` | Edit multiple lines. A return inserts a line break and never accepts a dialog. |
| `std.ui.NumberField spec` | D | `pure` | Parse a numeric draft against the selected form before invoking the commit builder. |
| `std.ui.CheckBox spec` | D | `pure` | Describe a keyed, labelled checkbox with a flag value. Its change builder maps the next flag to an event. |
| `std.ui.Select spec` | D | `pure` | Show keyed choices in items. Set selected to the current key. The change builder receives the new key when the user chooses another item. |
| `std.ui.Switch spec` | D | `pure` | Describe a keyed on or off setting with label and flag value. Its change builder receives the new flag immediately on activation. |
| `std.ui.RadioGroup spec` | D | `pure` | Present mutually exclusive options with a visible legend and one choice per line. |
| `std.ui.Segmented spec` | D | `pure` | Keep the available choices visible as a strip of single-selection buttons. |
| `std.ui.CheckList spec` | D | `pure` | Select a bounded subset in source order. The optional query binding filters labels and keywords. Bulk actions affect only enabled matches. Each checkbox keeps the stable key prefix_item while filtering. |
| `std.ui.Slider spec` | D | `pure` | Select an integer on a regular sequence including both end points. A desktop label that already describes the value can set showValue to false. |
| `std.ui.Disclosure spec` | D | `pure` | Show or hide a dependent section. The desktop change builder receives the new flag. |
| `std.ui.Accordion spec` | D | `pure` | Expand one section at a time. An empty selected key closes all sections. Each item supplies a key, a label and its content. A browser keeps the group local with named details elements. |
| `std.ui.ColorPicker spec` | D | `pure` | Pick a six-digit RGB colour with a preview, channel sliders and optional labelled swatches. A browser submits one native colour input. |
| `std.ui.DateField spec` | D | `pure` | Validate a date draft and pass its Gregorian year, month, and day to the commit builder. |
| `std.ui.TimePicker spec` | D | `pure` | Choose a 24-hour time. Include second in the value for second precision. The step divides 60 and applies to the least significant field. Desktop changes replace just that field, leaving any other record members intact. |
| `std.ui.Menu spec` | D | `pure` | Group labelled commands in items under a menu label. The same command descriptors can supply a toolbar and keyboard shortcuts. |
| `std.ui.Toolbar spec` | D | `pure` | Present commands as a labelled group of actions. Supply items for shared command descriptors or children for individually wrapped views. |
| `std.ui.Dialog spec` | D | `pure` | Describe a dialog with its content and dismissal and action events. Its width is a maximum. Smaller windows leave room for the outer gutter. Give initialFocus the key of a control to focus when the dialog opens. |
| `std.ui.Link spec` | D | `pure` | Give a destination in target and visible text in label. An optional icon decorates the link. Rendering applies the destination policy. |
| `std.ui.Breadcrumbs spec` | D | `pure` | Render local links in hierarchy order and mark the current page with plain text. |
| `std.ui.Shell spec` | D | `pure` | Place a set of destinations beside the active page. The divider becomes a vertical layout below the two minimum widths. Items with local targets are links. Otherwise the change builder creates desktop navigation events. Use placement "top" to put the rail above the page at every size. A navigation binding keeps the desktop toggle and shortcut available when the list is hidden. Its event changes just the bound field. |
| `std.ui.Steps spec` | D | `pure` | Mark completed, current and pending stages of a workflow by text as well as colour. |
| `std.ui.Progress spec` | D | `pure` | Announce a labelled progress value or an explicit indeterminate state. The view reflects model updates and starts no work or timer. |
| `std.ui.Table spec` | D | `pure` | Show keyed records or a page of a larger source. Omitted columns display every field. Use heading and value or format for each explicit column. Desktop gives each column a minimum (32 to 4096, default 88) and divides remaining width by weight (1 to 64, default 1). Columns after the first can align their heading and values at center or end. Keyboard navigation starts at the first loaded selection in display order. Sorting keeps the cursor on the same row key when present. |
| `std.ui.Tree spec` | D | `pure` | Describe a forest of keyed nodes with parent and child edges. The initial expanded keys also open sections in a browser. Supply select or expand to make the application own those events on desktop. |
| `std.ui.Enabled spec` | D | `pure` | Wrap a child with a flag value controlling activation. Supply a reason when the user needs to know why an action is unavailable. |
| `std.ui.Error spec` | D | `pure` | Attach a message to the field named by target inside child. The field key ties the visible issue to the corresponding control. |
| `std.ui.Live spec` | D | `pure` | Announce changes to text under a stable key. The text remains visible and repeated identical updates share one announcement. |
| `std.ui.Focus spec` | D | `pure` | Request focus on target inside child. Change intent for each new request so drawing the same model again does not steal focus. |
| `std.ui.Palette spec` | D | `pure` | Resolve the blue, jade, plum or clay preset in light or dark mode. Explicit colours override the preset. The palette supplies contrasting labels for filled actions and a separate ink for accent text. |
| `std.ui.Theme spec` | D | `pure` | Scope inherited presentation tokens such as mode to a child and its descendants. Sibling views keep the enclosing theme. |
| `std.ui.Style spec` | D | `pure` | Apply local presentation tokens such as tone and type to one child. Use Theme to supply inherited defaults for a subtree. |
| `std.ui.Calendar spec` | D | `pure` | Pick a civil date within inclusive bounds. Moving by one month keeps the day when possible and clamps it to the last available day. Use arrows to change days or weeks and Page Up or Page Down for months. For a desktop range bind start and end dates plus an optional active endpoint. Moving past the other endpoint moves it to the same date. |
| `std.ui.Metric spec` | D | `pure` | Report a value with optional formatting, a named icon, a status badge and a small trend. A trend always needs its own descriptive label. |
| `std.ui.EmptyState spec` | D | `pure` | Explain an empty result and optionally provide a recovery action. |
| `std.ui.Icon spec` | D | `pure` | Describe an icon resource and its text alternative or decorative role. Supply pixels or a built-in name with an optional logical size from 12 to 128. |
| `std.ui.iconNames` | D | `pure` | Names available for built-in vector icons and labelled commands. |
| `std.ui.Image spec` | D | `pure` | Describe an image resource and its text alternative or decorative role. |
| `std.ui.Chart spec` | D | `pure` | Describe a chart with an exact data table. Cartesian charts may use a bounded horizontal or vertical viewport without losing source rows. An optional format verb on an axis can label its exact endpoints. Pass a vector of named series to share the scale. An optional cursor uses the original row index and can be bound to a slider on desktop. Bind visibility to flags to toggle series and stacked to true for diverging bars. The original source table includes hidden series. |
| `std.ui.Sparkline spec` | D | `pure` | Fit a small labelled trend line to its container. Use Chart for full axes and a table. |
| `std.ui.AxisControls spec` | D | `pure` | Pan, zoom or reset a bounded axis. Disabled commands never construct an application event and the caller owns the current range. |
| `std.ui.CommandPalette spec` | D | `pure` | Present a searchable desktop command dialog. Bind its value to a record with query and index. Up and Down wrap across matches. Enter runs the highlighted action and Escape delivers the supplied dismiss event. |
| `model std.ui.Form spec` | D | `pure` | Draw a card of controls bound to model fields. An entry has a key and a label, plus an optional input verb and its settings. A required field needs visible text, a checked flag or a nonempty selection. A length pair bounds text in graphemes. Check field and model rules before submit. |
| `model std.ui.Wizard spec` | D | `pure` | Guide a desktop user through a vector of forms and review screens. Store the zero-based current step in the model field named by key. Back preserves drafts. Continue and submit check required fields, text lengths and model rules on the current form and every earlier form. |
| `std.ui.Collection spec` | D | `pure` | Filter, stably order and page a local record vector. Supply table for a ready-made display with optional key selection. A draw verb sees only the displayed rows. Optional facets project text categories over the unfiltered source. Each event supplies the complete query state. |
| `std.ui.ReorderList spec` | D | `pure` | Reorder 1 to 64 keyed rows in a bound record. Each row has a label and an optional icon or pinned flag. Pick a row before moving it. Controls and shortcuts keep their keys when the current row moves. |
| `std.ui.Validated spec` | D | `pure` | Attach the first issue for this field to a keyed control. Only a matching issue calls the application-supplied message verb. |
| `std.ui.Pager spec` | D | `pure` | Describe accessible previous and next actions with a live range. Override any of previous, next and status without replacing the other labels. The request builder never sees an index outside the result set. |

## std.ui.chart

[Source](../../library/packages/ui/charts/chart.hap)

Examples · [Line](../../library/tests/cases/ui/comparison.hap#L2) · [Bars](../../library/tests/cases/ui/comparison.hap#L3) · [Scatter](../../library/tests/cases/ui/comparison.hap#L18) · [Histogram](../../library/tests/cases/ui/views.hap#L2) · [Heatmap](../../library/tests/cases/ui/trends.hap#L5) · [BoxPlot](../../library/tests/cases/ui/trends.hap#L6) · [Contours](../../library/tests/cases/ui/trends.hap#L7) · [Navigate](../../library/tests/cases/ui/trends.hap#L84) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ui.chart.Line spec` | D | `pure` | Connect x and y samples in input order. Both arrays must have matching shapes and axis names. A false valid entry breaks the line at that position. |
| `std.ui.chart.Bars spec` | D | `pure` | Describe bars anchored at x with values in y. Preserve the supplied ordering and signs. Require matching shapes and axis names for the two arrays. |
| `std.ui.chart.Scatter spec` | D | `pure` | Describe independent x and y points without joining them. Shapes and axis names must agree. Keep source positions for point selection. |
| `std.ui.chart.Histogram spec` | D | `pure` | Count values between increasing edges. Each bin includes its lower edge, and the last includes its upper edge. Report underflow and overflow separately. |
| `std.ui.chart.Heatmap spec` | D | `pure` | Normalize a rectangular grid against explicit colour limits. Values outside the range saturate, keeping the original grid for inspection. |
| `std.ui.chart.BoxPlot samples` | D | `pure` | Linear interpolation at (n-1)p. Tukey fences select the whiskers from observed values and keep outliers in original encounter order. |
| `level std.ui.chart.Contours grid` | D | `pure` | Interpolate level crossings on a grid of at least two rows and columns. Return boxed zero-based x1, y1, x2, y2 segments in row order. Equal samples are high. An exact saddle pairs top with right and bottom with left. |
| `axis std.ui.chart.Navigate event` | D | `pure` | Apply a positive zoom about a fractional cursor position and pan by a fraction of the new span. Clamp both ends to the data domain. |

## std.ui.desktop

[Source](../../library/packages/ui/desktop/desktop.hap)

Examples · [Stay](../../library/tests/cases/ui/rows.hap#L26) · [Next](../../library/tests/cases/ui/layout.hap#L51) · [Later](../../library/tests/cases/ui/window.hap#L97) · [Cancel](../../library/tests/cases/ui/window.hap#L98) · [Window](../../library/tests/cases/ui/rows.hap#L20) · [Program](../../library/tests/cases/ui/layout.hap#L51) · [Run](../../library/tests/cases/ui/window.hap#L122) · [PickFile](../../library/tests/fixtures/system/devices.hap#L5) · [SaveFile](../../library/tests/fixtures/system/devices.hap#L6) · [ReadClipboard](../../library/tests/fixtures/system/devices.hap#L3) · [WriteClipboard](../../library/tests/fixtures/system/devices.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ui.desktop.Stay model` | D | `pure` | A transition describes work. The event loop is responsible for starting it. |
| `std.ui.desktop.Next model` | D | `pure` | Install a replacement model and reconcile its window views. |
| `model std.ui.desktop.Later job` | D | `pure` | Install the model and start scoped work identified by job.key. The done builder turns the terminal result into an event. |
| `model std.ui.desktop.Cancel key` | D | `pure` | Install a model and request cancellation of the work with the supplied key. |
| `std.ui.desktop.Window spec` | D | `pure` | Describe a keyed window with a title and a model-to-view draw verb. Optional size and minimum pairs are logical widths and heights. |
| `std.ui.desktop.Program spec` | D | `pure` | Describe the initial model, window selection verb, and event update verb for a desktop program. An optional icon applies to every window. Supply a square RGBA8 array, up to 512 pixels per side, or SVG bytes for the Windows renderer. |
| `⎕ window std.ui.desktop.Run program` | D | `window` | Reconcile the program's windows and background work on one display thread. Use the main thread for AppKit. A missing display returns unavailable. |
| `⎕ grant std.ui.desktop.PickFile spec` | D | `picker` | Ask the picker for one file. Return a read handle restricted to the selection, cancelled or a host failure. No parent directory access is implied. |
| `⎕ grant std.ui.desktop.SaveFile spec` | D | `picker` | Ask the picker for a destination. Return a replacement handle for that file, cancelled or a host failure. Other files stay outside the grant. |
| `⎕ clipboard std.ui.desktop.ReadClipboard input` | D | `clipboard` | Read an admitted clipboard media type within a byte bound after a user action. The request requires the clipboard grant and can be denied. |
| `⎕ clipboard std.ui.desktop.WriteClipboard input` | D | `clipboard` | Submit bounded data for an admitted media type after a user action. The clipboard grant is required and the host may deny the request. |

## std.ui.history

[Source](../../library/packages/ui/views/history.hap)

Examples · [Start](../../library/tests/cases/ui/history.hap#L1) · [Record](../../library/tests/cases/ui/history.hap#L2) · [Undo](../../library/tests/cases/ui/history.hap#L3) · [Redo](../../library/tests/cases/ui/history.hap#L4) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.ui.history.Start spec` | D | `pure` | Start at spec.value with empty undo and redo stacks. Keep 1 to 1024 prior edits, default 64. Store transient focus and selection outside the edited value. |
| `history std.ui.history.Record value` | D | `pure` | Record one committed edit. A matching value preserves the redo branch. A different value clears that branch and evicts the oldest excess edit. |
| `std.ui.history.Undo history` | D | `pure` | Restore the previous value. At the oldest retained edit nothing changes. |
| `std.ui.history.Redo history` | D | `pure` | Reapply the next edit, or keep the current value at the end of the history. |

## std.uri

[Source](../../library/packages/network/uri/uri.hap)

Examples · [Parse](../../tools/benchmarker/suites/giga/hapanta/src/desk/controller/router.hap#L3) · [Render](../../library/tests/cases/network/uri.hap#L5) · [Resolve](../../library/tests/cases/network/uri.hap#L5) · [Escape](../../library/tests/cases/network/uri.hap#L20) · [Unescape](../../library/tests/cases/network/uri.hap#L21) · [ParseQuery](../../library/tests/cases/network/uri.hap#L51) · [FormatQuery](../../library/tests/cases/text/patterns.hap#L29) · [ParseForm](../../library/tests/cases/network/uri.hap#L56) · [FormatForm](../../library/tests/cases/text/patterns.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.uri.Parse word` | B | `pure` | Validate an ASCII URI reference without resolving it. Return reference with path and explicit authority, query and fragment presence flags, or invalid with the first bad offset. |
| `std.uri.Render r` | B | `pure` | Assemble a validated reference and check that parsing it reproduces the fields. Preserve explicit empty delimiters and the case of existing percent escapes. |
| `base std.uri.Resolve ref` | B | `pure` | Resolve a reference against an absolute base and remove dot segments. |
| `std.uri.Escape s` | B | `pure` | Encode one URI component as UTF-8 with percent escapes. |
| `std.uri.Unescape s` | B | `pure` | Decode percent escapes once and keep a literal plus sign. Return decoded text or the invalid offset of a malformed escape or invalid UTF-8 byte. |
| `std.uri.ParseQuery raw` | D | `pure` | Decode ordered fields without the leading question mark. Skip empty fields, preserve bare names via hasValue, and leave plus literal. Failures identify the zero-based pair, part and offset. |
| `std.uri.FormatQuery pairs` | D | `pure` | Render ordered query pairs. The optional hasValue flag preserves a bare name without '='. |
| `std.uri.ParseForm raw` | D | `pure` | Decode ordered form fields, mapping plus to space. A bare name has an empty value. Duplicate names remain in input order. Malformed escapes report pair, part and scalar offset. |
| `std.uri.FormatForm pairs` | D | `pure` | Render ordered name and value pairs as URL-encoded form text with '+' for spaces. |

## std.uri.iri

[Source](../../library/packages/network/uri/iri.hap)

Examples · [Parse](../../library/tests/cases/data/identifiers.hap#L34) · [Render](../../library/tests/cases/data/identifiers.hap#L35) · [ToUri](../../library/tests/cases/data/identifiers.hap#L32) · [FromUri](../../library/tests/cases/data/identifiers.hap#L33) · [Resolve](../../library/tests/cases/data/identifiers.hap#L38) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.uri.iri.Parse word` | B | `pure` | Validate an internationalized reference. Return reference with the original spelling of escapes, Unicode components and delimiter presence, or invalid. Private-use scalars are confined to the query. |
| `std.uri.iri.Render r` | B | `pure` | Reconstruct a validated IRI, retaining absent and explicitly empty fields. |
| `std.uri.iri.ToUri word` | B | `pure` | Preserve reserved characters and existing escapes. Encode each non-ASCII scalar into its own UTF-8 percent sequence, then check the URI grammar. |
| `std.uri.iri.FromUri word` | B | `pure` | Restore only valid UTF-8 percent sequences permitted in each IRI component. Retain escaped ASCII delimiters, disallowed scalars and malformed UTF-8 exactly. Return iri or the URI syntax error. |
| `base std.uri.iri.Resolve ref` | B | `pure` | Resolve an IRI reference against an absolute IRI using URI dot-segment rules. |

## std.uri.template

[Source](../../library/packages/network/uri/template.hap)

Examples · [Expand](../../library/tests/cases/data/identifiers.hap#L54) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `pattern std.uri.template.Expand values` | D | `pure` | Expand an RFC 6570 Level 4 template with text, text-vector and record bindings. Omit unbound variables and preserve complete escapes for reserved expansion. Encode non-ASCII literals as UTF-8 percent triplets. Return expanded or invalid on a malformed template. |

## std.uri.urn

[Source](../../library/packages/network/uri/urn.hap)

Examples · [Parse](../../library/tests/cases/data/identifiers.hap#L42) · [Render](../../library/tests/cases/data/identifiers.hap#L47) · [Equivalent](../../library/tests/cases/data/identifiers.hap#L44) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.uri.urn.Parse word` | B | `pure` | Split an RFC 8141 URN into a lowercased namespace identifier, namespace-specific string, resolution, query and fragment. Invalid namespace syntax returns invalid. |
| `std.uri.urn.Render name` | B | `pure` | Render a parsed URN with a lowercase scheme and namespace identifier. |
| `left std.uri.urn.Equivalent right` | B | `pure` | Compare parsed assigned names. Preserve NSS case and percent escapes, ignoring resolution, query and fragment as required by generic equivalence. |

## std.web.api

[Source](../../library/packages/web/backend/api/api.hap)

Examples · [Json](../../tools/starters/templates/backend/controllers/users.hap#L3) · [Empty](../../library/tests/cases/web/backend.hap#L175) · [Problem](../../tools/starters/templates/backend/controllers/users.hap#L4) · [Redirect](../../tools/starters/templates/backend/service.hap#L13) · [Bytes](../../library/tests/cases/web/backend.hap#L205) · [Get](../../tools/starters/templates/backend/controllers/users.hap#L18) · [Delete](../../library/tests/cases/web/backend.hap#L176) · [Post](../../tools/starters/templates/backend/controllers/users.hap#L17) · [Put](../../tools/starters/templates/backend/controllers/users.hap#L19) · [Patch](../../library/tests/cases/web/backend.hap#L179) · [Group](../../library/tests/cases/web/contracts.hap#L24) · [Protect](../../library/tests/cases/web/framework.hap#L57) · [Use](../../library/tests/cases/web/framework.hap#L54) · [Validate](../../library/tests/cases/web/api-read-policy.hap#L102) · [Describe](../../library/tests/cases/web/backend.hap#L231) · [Prepare](../../library/tests/cases/web/api-pages.hap#L157) · [OpenApi](../../library/tests/cases/web/backend.hap#L231) · [Call](../../tools/starters/templates/backend/fixture.hap#L11) · [FoldPages](../../library/tests/cases/web/api-pages.hap#L26) · [ReadWithRetry](../../library/tests/cases/web/api-pages.hap#L110) · [FoldPagesWithRetry](../../library/tests/cases/web/api-pages.hap#L89) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `status std.web.api.Json value` | D | `pure` | Encode a value as JSON and return a response with the supplied status and JSON media type. |
| `std.web.api.Empty status` | D | `pure` | Construct a response with a valid HTTP status and no body. |
| `status std.web.api.Problem problem` | D | `pure` | Construct a JSON problem response with a status from 400 through 599, a public code, and a title. |
| `std.web.api.Redirect path` | D | `pure` | Build a 303 redirect to an absolute path on the same origin. |
| `status std.web.api.Bytes content` | D | `pure` | Construct a response with owned bytes, a media type, and a status that permits a body. |
| `target std.web.api.Get handler` | D | `pure` | Associate a GET target with its handler and the declared route failure responses. Registration does not run the handler. |
| `target std.web.api.Delete handler` | D | `pure` | Associate a DELETE target with its handler and declare the responses used for route failures. |
| `target std.web.api.Post handler` | D | `pure` | Associate a POST target with its handler and declare the responses used for route failures. |
| `target std.web.api.Put handler` | D | `pure` | Associate a PUT target with its handler and declare the responses used for route failures. |
| `target std.web.api.Patch handler` | D | `pure` | Associate a PATCH target with its handler and declare the responses used for route failures. |
| `prefix std.web.api.Group routes` | D | `pure` | Prefix an ordered route vector without changing its policies or responders. Reject invalid or overlapping paths for the same method. |
| `access std.web.api.Protect routes` | D | `pure` | Add a requirement without weakening the original access policy. The gateway evaluates the combined policy before it reads the body. |
| `layer std.web.api.Use routes` | D | `pure` | Wrap a vector of API routes in one layer. The transport still owns decoding, identity and response contract checks. |
| `std.web.api.Validate rules` | D | `pure` | Check the decoded request with form rules. A failed check stops admission with a fixed 422 problem, without exposing field names, codes or rejected values. |
| `std.web.api.Describe routes` | D | `pure` | Return each checked operation in registration order. Never run a handler. |
| `std.web.api.Prepare operation` | D | `pure` | Check an operation once for repeated client calls. Pass the sealed prepared value as operation to Call, ReadWithRetry or either page fold. No transport or identity is captured. Invalid declarations return invalidInput. |
| `std.web.api.OpenApi description` | D | `pure` | Validate the routes with the server and export the public forms in source. |
| `⎕ client std.web.api.Call spec` | D | `exchange` | Send spec.input once with an operation record or its prepared value. Invalid input fails before sending. A declared response yields received. Unexpected or uncertain write outcomes carry the optional key in indeterminate. Never replay a write solely because its reply was lost. |
| `⎕ client std.web.api.FoldPages spec` | D | `exchange` | Fold typed GET replies up to a page limit. Optional cursorField restricts continuations to a changing cursor with all other query fields fixed. |
| `⎕ client std.web.api.ReadWithRetry spec` | D | `exchange` | Retry a bodyless GET only after a definite pre-send connection failure. Optional retry.maxWait caps the cumulative scheduled sleep for this read. |
| `⎕ client std.web.api.FoldPagesWithRetry spec` | D | `exchange` | Restart the connection schedule and optional maxWait for each page. Apply the same cursorField policy as FoldPages. Each checked reply reaches the step once. |

## std.web.backend

[Source](../../library/packages/web/backend/application/backend.hap)

Examples · [Build](../../tools/starters/templates/backend/service.hap#L16) · [Probes](../../tools/starters/templates/backend/service.hap#L12) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.backend.Build spec` | D | `pure` | Combine service modules into a plan. The API path check includes documentation routes. The gateway checks assets, extra routes and policy bounds before listening. |
| `std.web.backend.Probes spec` | D | `pure` | Liveness does no dependency work. Readiness runs checks in order and fails closed. Never serialize diagnostics, identities or service handles. |

## std.web.dom

[Source](../../library/packages/formats/markup/dom.hap)

Examples · [At](../../library/tests/cases/formats/markup.hap#L64) · [Replace](../../library/tests/cases/formats/markup.hap#L70) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `node std.web.dom.At path` | B | `pure` | Follow zero-based child indices through the XML index, counting text and comments. Return node for an empty path and invalid for a negative or missing index. |
| `node std.web.dom.Replace spec` | B | `pure` | Replace the subtree at path with the element cursor in with. Reparse for fresh positions and namespace resolution. The result is a new parsed root and the original cursor remains valid. |

## std.web.form

[Source](../../library/packages/web/forms/form.hap)

Examples · [Required](../../library/tests/cases/ui/composition.hap#L11) · [Range](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/command.hap#L4) · [Rule](../../library/tests/cases/ui/fieldrules.hap#L13) · [Check](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/command.hap#L18) · [Bind](../../tools/benchmarker/suites/giga/hapanta/src/desk/codec/xml.hap#L37) · [Length](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/tickets/command.hap#L5) · [OneOf](../../tools/benchmarker/suites/giga/hapanta/src/desk/domain/watches/filter.hap#L6) · [EqualTo](../../library/tests/cases/ui/forms.hap#L58) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.form.Required field` | D | `pure` | Require a value at a dotted path or field view. Empty text, the empty record, empty vectors and forms fail. Zero and false pass. |
| `field std.web.form.Range bounds` | D | `pure` | Both endpoints are included by default. Set includeLow or includeHigh to false to exclude that endpoint. The field must have the same scalar kind as the bounds. |
| `std.web.form.Rule spec` | D | `pure` | Define a field rule with a code of 1 through 128 Unicode scalars. When the field exists, test receives the entire data record. |
| `rules std.web.form.Check data` | D | `pure` | Apply a rule or array of rules in row-major order. Missing fields fail only required rules. Return valid with the unchanged record or invalid with at most the first 128 field and code pairs. Supply pure, total tests. A full error report can stop further evaluation. |
| `target std.web.form.Bind pairs` | D | `pure` | Bind ordered query or form pairs to a closed record of scalar and vector fields. |
| `field std.web.form.Length spec` | D | `pure` | Require an inclusive length range in items, bytes, scalars, or graphemes. |
| `field std.web.form.OneOf choices` | D | `pure` | Match a present scalar against a vector without converting kinds. No present field can match an empty vector. Missing fields pass. |
| `field std.web.form.EqualTo other` | D | `pure` | If the first field exists, require the second to exist and match exactly, including nested shape and scalar kinds. Use either dotted paths or field views. An absent first field passes. |

## std.web.graphql

[Source](../../library/packages/web/graphql/graphql.hap)

Examples · [Request](../../library/tests/cases/web/providers.hap#L26) · [Reply](../../library/tests/cases/web/providers.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `options std.web.graphql.Request spec` | B | `pure` | Return a POST request for an encoded origin path, or invalid. Supply nonblank query text and optional operationName text, variables and extensions objects. Optional fields admit JSON null. Preserve the JSON reader's default byte, depth, item and digit limits. |
| `std.web.graphql.Reply bytes` | B | `pure` | Parse one JSON response. Return result with presence probes for data, errors and extensions. An absent or null data entry requires errors. Error messages are text. Locations use positive line and column numbers, paths contain text or zero-based indices. Preserve the JSON nodes, including partial data. Ignore unknown response fields. |

## std.web.middleware

[Source](../../library/packages/web/backend/api/middleware.hap)

Examples · [Compose](../../library/tests/cases/web/backend-extensions.hap#L6) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `layers std.web.middleware.Compose handler` | B | `pure` | Wrap a handler with up to 64 layers. Supply a vector of before and/or after records. Box layers with different fields. Before callbacks run in order, returning next with local fields or reply. After callbacks run in reverse through the rejecting layer and its parents. Only run handlers can resolve requests. Return handler or invalid. An empty vector keeps the original handler. |

## std.web.openapi

[Source](../../library/packages/web/backend/api/openclient.hap)

Examples · [Parse](../../library/tests/cases/web/backend-extensions.hap#L41) · [Client](../../library/tests/cases/web/backend-extensions.hap#L36) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.openapi.Parse bytes` | D | `pure` | Read OpenAPI 3.0 or 3.1 JSON up to 1 MiB. Resolve only local references. Reject undeclared captures, conflicting hierarchies, repeated operation IDs and unsupported parameter serialization. |
| `transport std.web.openapi.Client bytes` | D | `pure` | Bind a send request to a parsed document. Supply id, body and exactly the path parameters. Optional query values use wire text. Invalid input returns invalid before sending. An unlisted operation returns unknown. |

## std.web.resource

[Source](../../library/packages/web/backend/api/webresource.hap)

Examples · [Page](../../library/tests/cases/web/framework.hap#L131) · [Reply](../../library/tests/cases/web/framework.hap#L27) · [CheckWrite](../../library/tests/cases/web/framework.hap#L31) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `request std.web.resource.Page rows` | B | `pure` | Slice rows by exact nonnegative offset and positive limit up to maximum. Return page with items, next, more and total, or invalid. An offset at the end returns an empty page. Preserve trailing dimensions. |
| `message std.web.resource.Reply variants` | D | `pure` | Negotiate up to 64 variants by media type and distinct strong entity tag. Honor GET and HEAD conditions before selecting a single byte range. Multiple ranges fall back to the full representation. The gateway suppresses the HEAD body. |
| `request std.web.resource.CheckWrite entity` | D | `pure` | Evaluate If-Match and other preconditions for PUT, PATCH or DELETE against a snapshot. Return proceed with its strong tag, or a reply including 428 for an absent condition and 412 for a missing entity. Recheck the revision in the committing transaction. |

## std.web.securitytxt

[Source](../../library/packages/web/discovery/securitytxt.hap)

Examples · [Parse](../../library/tests/cases/web/http-extensions.hap#L109) · [Write](../../library/tests/cases/web/http-extensions.hap#L108) · [Check](../../library/tests/cases/web/http-extensions.hap#L110) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.securitytxt.Parse bytes` | D | `pure` | Read up to 1 MiB of UTF-8 bytes with LF or CRLF line endings. Require a final line break, a Contact and exactly one Expires. Preserve order, repeated contacts and extension fields. Return document or a syntax, URI or timestamp failure. Verify and unwrap OpenPGP before calling. |
| `std.web.securitytxt.Write fields` | D | `pure` | Emit an ordered vector of name and value records as UTF-8 with CRLF. Reject injected lines, comments in place of names, invalid fields and output larger than 1 MiB. Return bytes or a validation error. |
| `document std.web.securitytxt.Check spec` | D | `pure` | Check a parsed document against now in Unix seconds and the exact HTTPS retrieval URI. Return expired at the deadline, untrusted for a missing canonical match, invalid for userinfo, fragments or an empty host, or contacts in preference order. This does not verify a signature. |

## std.web.server

[Source](../../library/packages/web/backend/server/server.hap)

Examples · [Limit](../../library/tests/cases/web/backend.hap#L102) · [Timeout](../../library/tests/cases/web/backend.hap#L103) · [Cors](../../library/tests/cases/web/backend.hap#L100) · [Static](../../library/tests/cases/web/backend.hap#L91) · [Run](../../tools/starters/templates/backend/main.hap#L4) · [Events](../../library/tests/cases/web/backend.hap#L88) · [Socket](../../library/tests/cases/web/backend.hap#L89) · [Receive](../../library/tests/cases/web/backend.hap#L79) · [Send](../../library/tests/cases/web/backend.hap#L80) · [Close](../../library/tests/cases/web/backend.hap#L81) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.server.Limit policy` | D | `pure` | Create a policy with positive bounds on requests, interval, in-flight work, queue length, and bytes. |
| `std.web.server.Timeout budget` | D | `pure` | Create a policy with positive durations for reading, handling, writing, and draining requests. |
| `std.web.server.Cors origins` | D | `pure` | Declare the origins admitted by the service's cross-origin policy. |
| `prefix std.web.server.Static assets` | D | `pure` | Mount declared static assets under a GET path prefix. |
| `⎕ gateway std.web.server.Run service` | D | `gateway` | Serve a route vector or a record containing routes, optional policies and optional identity. The granted gateway checks the plan before accepting requests and owns connection deadlines and shutdown. |
| `path std.web.server.Events handler` | D | `pure` | Mount a GET route that streams server-sent events through the supplied handler. |
| `path std.web.server.Socket handler` | D | `pure` | Register a GET upgrade handler taking a scoped duplex connection. The gateway checks route access and same-origin policy before switching protocols. |
| `⎕ connection std.web.server.Receive token` | D | `connection` | Wait for one complete WebSocket message under the connection deadline. Return text or bytes. Ping and pong are handled internally. A peer close carries a status and reason. Event streams return oneWay. |
| `⎕ connection std.web.server.Send message` | D | `connection` | Write text or bytes as one WebSocket message, or supply an event record with data and optional id and event fields on an event stream. Return the payload byte count or a scoped connection failure. |
| `⎕ connection std.web.server.Close reason` | D | `connection` | End the scoped connection. Pass unit for no reason or text up to 123 UTF-8 bytes for a normal WebSocket close. A longer reason returns invalidReason. |

## std.web.session

[Source](../../library/packages/web/backend/sessions/websession.hap)

Examples · [Create](../../library/tests/cases/web/backend-extensions.hap#L14) · [Touch](../../library/tests/cases/web/backend-extensions.hap#L16) · [Rotate](../../library/tests/cases/web/backend-extensions.hap#L17) · [Revoke](../../library/tests/cases/web/backend-extensions.hap#L23) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.session.Create spec` | B | `pure` | Give a fresh 32-byte random token, principal and exact nonnegative now. Use positive idle and lifetime in the same clock units. Only the SHA-256 digest is retained in the returned server-side session. |
| `s std.web.session.Touch spec` | B | `pure` | Authenticate a token and update seen without extending the absolute lifetime. A backwards clock or malformed token returns invalid. Both deadlines are exclusive. A wrong token returns denied before renewal. |
| `s std.web.session.Rotate spec` | B | `pure` | Authenticate token and replace it with a distinct fresh 32-byte secret. Atomically replace the previous snapshot and its lookup key. |
| `std.web.session.Revoke s` | B | `pure` | Return a revoked snapshot without the digest. Remove earlier live snapshots from the store. Subsequent Touch and Rotate return expired. |

## std.web.site

[Source](../../library/packages/web/site/site.hap)

Examples · [Render](../../library/tests/cases/ui/comparison.hap#L54) · [Page](../../tools/starters/templates/backend/service.hap#L13) · [Submit](../../library/tests/cases/ui/site-controls.hap#L27) · [Screen](../../library/tests/cases/ui/site-controls.hap#L28) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.site.Render spec` | D | `pure` | Resolve an admitted, fully bound view into an HTML response with status 200 and a UTF-8 body. Escape markup by context. Encode pixel views as embedded straight RGBA PNGs. Invalid views and unbound actions are errors. |
| `path std.web.site.Page handler` | D | `pure` | Bind a GET path to a page handler. The response uses the same HTML renderer as a static page. |
| `path std.web.site.Submit handler` | D | `pure` | Mount a POST submission route that validates input against the handler's form rules. |
| `std.web.site.Screen spec` | D | `pure` | Validate a page and its submissions with their bindings and return the resulting route vector. |

## std.web.sse

[Source](../../library/packages/web/events/sse.hap)

Examples · [Start](../../library/tests/cases/web/providers.hap#L5) · [Feed](../../library/tests/cases/web/providers.hap#L4) · [Parse](../../library/tests/cases/web/providers.hap#L15) · [Request](../../library/tests/cases/web/providers.hap#L19) · [Listen](../../library/tests/fixtures/network/providers.hap#L32) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.sse.Start id` | B | `pure` | Resume with a last event ID free of NUL, LF and CR. The returned state belongs to one stream. A retry of ¯1 means unspecified. |
| `previous std.web.sse.Feed bytes` | B | `pure` | Accept at most 16 MiB per feed. Each event can occupy 1 MiB, counting line endings once. Return batch with boxed events and state, or limit. Strip one initial BOM and replace malformed UTF-8. lastId changes only on a blank line. retry is in milliseconds, saturated at 9,999,999,999. Feed may emit up to 65,536 events. |
| `std.web.sse.Parse bytes` | B | `pure` | Return events, lastId and retry from one finite capture. Never dispatch a trailing event without its blank line. Feed limits apply. |
| `std.web.sse.Request spec` | B | `pure` | Prepare a GET for an encoded path with optional query and lastId. Reject authority changes, fragments, invalid escapes and header controls. An empty ID omits Last-Event-ID. Return request or invalid. |
| `⎕ client std.web.sse.Listen spec` | D | `exchange` | Open one scoped event-stream GET. Supply path, lastId and a request callback run receiving id, name and data. A false result or HTTP 204 returns stopped. A completed stream returns ended with lastId and retry. Forward HTTP, body and decoding failures. The caller reconnects. |

## std.web.websocket

[Source](../../library/packages/web/websocket/websocket.hap)

Examples · [Accept](../../library/tests/cases/web/http-wire.hap#L105) · [Upgrade](../../library/tests/cases/web/http-wire.hap#L108) · [Verify](../../library/tests/cases/web/http-wire.hap#L109) · [Connect](../../library/tests/cases/web/http-wire.hap#L130) · [Frame](../../library/tests/cases/web/http-wire.hap#L113) · [Read](../../library/tests/cases/web/http-wire.hap#L114) · [Start](../../library/tests/cases/web/http-wire.hap#L119) · [Receive](../../library/tests/cases/web/http-wire.hap#L120) · [Compress](../../library/tests/cases/web/http-wire.hap#L117) · [Expand](../../library/tests/cases/web/http-wire.hap#L116) · [Extensions](../../library/tests/cases/web/http-wire.hap#L136) · [Uri](../../library/tests/cases/web/http-wire.hap#L128) <!-- checkout -->

| Call | Stage | Direct access | Behavior |
| --- | --- | --- | --- |
| `std.web.websocket.Accept key` | D | `pure` | Derive Sec-WebSocket-Accept from a canonical standard Base64 nonce containing exactly 16 bytes. Reject incorrect padding and unused bits before hashing the transmitted spelling. |
| `std.web.websocket.Upgrade request` | D | `pure` | Check a GET upgrade after authorizing the Origin. Require Host, Connection, Upgrade, a canonical nonce and version 13. Return a 101 response or protocolError. |
| `request std.web.websocket.Verify response` | D | `pure` | Validate an HTTP/1.1 upgrade or a successful extended CONNECT. Reject an unoffered subprotocol, duplicate selections and unsupported compression parameters. |
| `peer std.web.websocket.Connect spec` | D | `pure` | Build the extended CONNECT pseudo-fields after the peer enables the setting. Supply a ws or wss URI and lowercase fields. Return disabled before the setting or protocolError for an invalid field set. |
| `std.web.websocket.Frame frame` | D | `pure` | Write one fragment up to 16 MiB. Supply a fresh four-byte client mask or an empty server mask. Controls require FIN and at most 125 bytes. Validate close status and UTF-8 before masking. |
| `server std.web.websocket.Read bytes` | D | `pure` | Decode one frame and return frame and rest. Pass true on the receiving server to require a mask. Reject reserved opcodes, nonminimal lengths and bad close data. Report incomplete or a byte limit before consuming the payload. |
| `std.web.websocket.Start options` | D | `pure` | Create an empty receiver with a compression flag and a nonnegative integer byte limit. The limit applies to both the assembled message and the expanded bytes. Return protocolError for invalid settings. |
| `state std.web.websocket.Receive frame` | D | `pure` | Feed a decoded frame to a directional receiver. Retain the returned state after a fragment or interleaved control. Validate text on completion and return invalidText for malformed UTF-8. A close prevents further delivery. |
| `std.web.websocket.Compress payload` | D | `pure` | Compress one independent byte message. Remove the trailing four sync-flush bytes before framing it with RSV1 set on the first fragment. |
| `limit std.web.websocket.Expand payload` | D | `pure` | Restore an independent permessage-deflate payload. Supply the decompressed byte limit on the left. Reassemble all fragments before expanding. |
| `std.web.websocket.Extensions offer` | D | `pure` | Select permessage-deflate with independent full-window messages if the offer permits both no-context-takeover parameters. Otherwise return declined. |
| `std.web.websocket.Uri word` | D | `pure` | Parse a ws or wss reference into secure, authority and an origin-form target. Supply a slash for an absent path, preserve the query and reject credentials or fragments. |

<!-- /stdlib:reference -->
