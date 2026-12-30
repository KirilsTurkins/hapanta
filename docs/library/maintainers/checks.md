# Reviewing the structure

[Library](../README.md) · [Maintenance](README.md) · [Catalog](../catalog/README.md)

Use the [contribution workflow](layout.md#check-a-change) to rebuild, regenerate the indexes and check the affected callers. The [index tool](../../publishing.md#maintain-the-standard-library) compares the checkout with the installed manifests. Use `-index` for a read-only check.

The [Hapanta catalog driver](../../../library/tests/catalog/main.hap) reads the contract, role, distribution and scenario tables. Run it from the checkout root after building the compiler. These PowerShell commands use the compiler on your `PATH`.

```powershell
$compiler = (Get-Command hapanta).Source
$bin = Split-Path $compiler
$catalog = @("run", "library/tests/catalog/main.hap", "--grant", "files=read:.",
    "--grant", "stdout", "--grant", "argv", "--grant", "spawn=$compiler", "--", $PWD.Path, $bin)
& $compiler @catalog
```

The [behavior suites](../../../library/tests/README.md) are organized by package family. Use a focused case suite and the relevant host checks when changing a wire or access rule.

## Inspect a dependency or release

Search the current non-trial declarations with `hapanta run tools/publisher --grant argv --grant stdout --grant files=read:. -- -reference "text scalar"`. Each term can match the call, the direct access role or the source comment. The output includes the defining file. The [installed reference](../reference.md) uses the same descriptions. Keep a contiguous `⍝` comment immediately above each shared equation, including each overload. Run the normal index check after editing one.

The generator reads the [stage](../catalog/README.md#stages) of each member in `public.def`. For every member outside stage `+`, include a literal qualified use in a Hapanta starter template, benchmarker suite, library case, fixture, compiler regression or tool. The checkout reference links the first use in that order. Regenerate after moving an example or changing its line number.

Append a qualified member to see its slices, data and roles. Use `--project` to see provider selection and `--storage` to substitute a database. The `--without` check fails when the project needs that provider. Compare an older design directory with `--against` to detect removed public members, changes to ownership, later stages, new access or data requirements and expanded starter permissions.

```powershell
& $compiler @catalog std.http.Json
& $compiler @catalog --project starters/backend --storage postgres
& $compiler @catalog --against ../prior/docs/library
```

## Cases to keep independent

The Members column lists entry points for the exercise. Roles is the exact set of declared non-pure roles in their closure. Some are satisfied inside a scope. Data lists the exact [reference data](contracts.md#data-inputs) reached. Exclude forbids the whole named module or the design slice that owns a particular member. A dash means none. Additional code supplied by the caller is outside these checks.

| Scenario | Members | Roles | Data | Exclude |
| --- | --- | --- | --- | --- |
| Exact context arithmetic | std.math.precision.Calculate std.math.interval.Bounds std.math.decimal.Quantize | - | - | std.math.random std.io std.time |
| Planar partition | std.math.geometry.Delaunay std.math.geometry.Voronoi | - | - | std.graphics.mesh std.ml.tensor std.math.linalg |
| Singular spectrum and filtering | std.math.linalg.SVD std.math.signal.Spectrum std.math.sparse.Iterate | - | - | std.io std.time std.math.random std.task |
| Analytic gradients and updates | std.math.autodiff.Gradient std.ml.loss.CrossEntropy std.ml.optimizer.AdamW | - | - | std.math.differentiate std.math.random std.io std.task |
| Held-out learning | std.ml.validation.CrossValidate std.ml.preprocessing.Standardize std.ml.regression.Ridge std.ml.metrics.F1 | - | - | std.io std.time std.task std.dev.test |
| In-memory publications | std.formats.docx.Encode std.formats.odt.DecodeWithin std.formats.epub.Encode | - | unicode.transforms | std.io.fs std.http std.task std.formats.json |
| Markdown editing | std.formats.markdown.Parse std.formats.markdown.Headings std.formats.markdown.Links std.formats.markdown.Write | - | unicode.casing unicode.spaces unicode.transforms | std.io.fs std.http std.formats.xml std.formats.pdf |
| Measured page composition | std.text.layout.Measure std.text.layout.Wrap std.graphics.layout.Paginate std.formats.pdf.Encode std.graphics.font.Subset | - | unicode.graphemes | std.io.fs std.task std.http std.graphics.font.Load |
| Literal configuration | std.formats.hcl.Parse std.formats.dotenv.Parse std.formats.jsonschema.Validate | - | unicode.spaces | std.io std.io.fs std.http std.formats.xml |
| Fixed wire records | std.formats.sbe.Decode std.formats.capnp.Decode std.formats.thrift.Encode | - | - | std.io std.text.Lines std.formats.json std.formats.xml |
| Inline model files | std.formats.onnx.Decode std.formats.safetensors.Encode std.formats.gguf.Decode | - | - | std.io std.io.fs std.ml.tensor std.ml.optimizer std.task |
| Sparse network analysis | std.graph.FromMatrix std.graph.path.Dijkstra std.graph.flow.MaxFlow std.graph.centrality.PageRank | - | - | std.graph.spatial std.io std.task std.math.random std.data.table |
| Point cloud index | std.graph.spatial.KDTree std.graph.spatial.Nearest std.graph.spatial.Within std.graph.spatial.Range | - | - | std.math.sparse std.collections.heap std.io std.task std.graph.path |
| Reproducible sampling | std.math.distribution.Sample std.math.random.Shuffle | - | - | std.io std.math.linalg std.time std.task |
| Printer job preparation | std.net.ipp.Plan std.net.printermib.Supply | - | - | std.http.WithExchange std.net.ipp.Exchange std.io.ReadAll |
| JMAP method construction | std.jmap.Request std.jmap.mail.Call | - | unicode.spaces unicode.transforms | std.http.WithExchange std.jmap.client.Exchange std.io.ReadAll |
| Sensor columns | std.formats.senml.Columns std.formats.senml.Pack | - | - | std.coap std.cbor std.formats.json std.formats.xml std.io |
| CoAP datagrams | std.coap.Decode std.coap.Encode std.coap.observe.Notify | - | - | std.net.udp std.net.tls std.coap.oscore std.io |
| Flow collector | std.net.ipfix.Unframe std.net.ipfix.Flows std.net.ipfix.Aggregate std.net.psamp.Cascade std.net.cdns.Decode | - | - | std.net.syslog std.net.tls std.telemetry.log std.io |
| Raster processing | std.image.Pixels std.image.transform.Resize std.image.features.Components std.image.color.ToLab | - | - | std.io std.media.jpeg std.media.png std.graphics.canvas |
| Texture and map exchange | std.media.ktx2.DecodeWithin std.media.dds.Encode std.media.ppm.Decode std.media.exr.Encode | - | - | std.io std.media.png std.media.heif std.graphics.canvas |
| In-memory raster conversion | std.media.qoi.Decode std.media.png.Encode std.media.gif.DecodeWithin std.media.bmp.Parse std.media.tiff.Decode std.media.jpeg.Parse std.media.avif.Pack | - | - | std.io.fs std.net std.task std.media.webp |
| PCM round trip | std.media.wav.Decode std.media.audio.Normalize std.media.aiff.Encode | - | - | std.media.devices std.io.fs std.media.video |
| Encoded audio inspection | std.media.ogg.Read std.media.flac.Parse std.media.mp3.Frame std.media.aac.Frame | - | - | std.media.devices std.media.audio.DecodeWithin std.io.fs |
| Texture filter | std.graphics.shader.Compile std.graphics.shader.Apply | - | unicode.spaces | std.media.capture std.io.fs std.ui std.graphics.render std.graphics.canvas |
| Software triangle | std.graphics.render.Target std.graphics.render.Draw | - | unicode.spaces | std.media.capture std.io.fs std.ui |
| Capture one rectangle | std.media.capture.Screen | screen | - | std.media.capture.Camera std.media.devices std.io.fs |
| Portable broker publication | std.net.nats.Publish std.net.mqtt.Publish std.net.amqp.Publish std.net.kafka.Publish std.net.stomp.Publish std.net.zmq.Publish std.storage.redis.Publish | - | unicode.spaces | std.net.WithConnection std.http.Send std.io.fs |
| Database wire plans | std.storage.mysql.Query std.storage.mssql.Query std.storage.cassandra.Query std.storage.mongodb.Command std.storage.s3.Sign std.storage.clickhouse.Query std.storage.sqlite.Query std.storage.duckdb.Query | - | unicode.spaces | std.storage.sql std.app.process std.io.fs std.http.WithExchange |
| Pure collection snapshots | std.collections.map.Merge std.collections.map.Diff std.collections.multiset.Adjust std.collections.multimap.Remove std.collections.ordered.Put std.collections.deque.PopBack std.collections.heap.Pop std.collections.ring.Pop std.collections.trie.Complete std.collections.bloom.Add std.collections.cache.Prune | - | - | std.io std.time std.task std.storage.sql std.algorithm.search |
| Local sequence index | std.collections.ordered.Range std.collections.cache.Get std.collections.trie.Complete std.collections.bloom.MayContain std.algorithm.diff.Apply std.algorithm.select.TopK | - | - | std.io std.time std.task std.storage.sql |
| Disjoint sets and range queries | std.collections.unionfind.Union std.collections.segmenttree.Update std.collections.fenwick.Prefix std.collections.intervaltree.Overlaps std.collections.spatial.RTree std.collections.spatial.Containing std.collections.spatial.Overlaps std.collections.spatial.Insert std.collections.spatial.Update std.collections.spatial.Remove | - | - | std.graph.path std.math.sparse std.bytes.hash std.io std.time std.task |
| Reusable text and snapshots | std.collections.trie.FindAll std.collections.rope.Replace std.collections.persistent.Append std.collections.bimap.Put std.collections.suffix.Find std.algorithm.diff.LCS std.algorithm.alignment.Global | - | - | std.text.regex std.bytes.hash std.math.random std.io std.time std.task |
| Bounded stream state | std.collections.hyperloglog.Estimate std.collections.sketch.Add std.collections.quantile.Feed std.math.random.Feed | - | - | std.io std.time std.task std.storage.sql std.math.stats |
| Pure array analysis | std.array.Concat std.array.RollingSum std.array.SegmentedSum std.array.Neighborhoods std.array.mask.WithMask std.array.mask.Valid std.array.mask.Coalesce | - | - | std.io std.time std.task std.math.stats std.formats.arrow |
| Windowed sensor | std.array.Windows std.math.number.Fma | - | - | std.task std.io std.time |
| Telemetry entry | std.io.console.ReadF32 std.io.console.Print | stdin stdout | - | std.io.fs std.app.process std.task |
| Columnar interchange | std.formats.arrow.Decode std.formats.parquet.Encode | - | - | std.io std.storage.sql std.formats.json std.formats.protobuf |
| Partition scan | std.data.query.Plan std.data.query.Execute std.data.window.Rank | - | - | std.io std.storage.sql std.task.stream std.formats.csv |
| Meter readings | std.data.schema.Evolve std.data.table.Pivot std.data.table.AsOfJoin std.data.window.Rolling std.data.missing.Interpolate | - | - | std.io std.storage.sql std.task.stream std.formats.csv |
| Imported identifier | std.data.uuid.Parse std.data.uuid.Format std.data.uuid.V6 std.data.uuid.Timestamp | - | - | std.crypto.entropy std.io std.storage.sql |
| Receipt identifiers | std.data.uuid.NewV4 std.data.uuid.NewV7 | entropy | - | std.io std.storage.sql std.task.stream |
| Order report | std.data.table.GroupJoin std.data.table.InnerJoin std.math.stats.RollingMean std.collections.map.Diff | - | - | std.storage.sql std.io.fs std.http std.task.stream |
| DAV access check | std.dav.acl.Allows std.dav.acl.Replace | - | - | std.http.Send std.formats.xml std.dav.Request std.net.Resolve std.io |
| Collection history | std.dav.order.Apply std.dav.version.Apply | - | - | std.dav.Request std.http.Send std.io std.formats.xml |
| Namespace lookup | std.formats.xml.ParseWithin std.formats.xml.Descendants std.formats.xml.Attribute std.formats.xml.Raw | - | - | std.formats.xml.Write std.formats.xml.Decode std.http std.net std.io.fs std.formats.json |
| YAML settings | std.formats.yaml.DecodeWithin std.formats.yaml.Encode std.formats.yaml.Parse std.formats.json.At std.formats.yaml.Write | - | - | std.http std.net std.io.fs std.formats.xml std.formats.csv |
| Typed XML | std.formats.xml.DecodeWithin std.formats.xml.Encode | - | - | std.http std.net std.io.fs std.web.form std.formats.csv std.formats.json |
| Unknown JSON shape | std.formats.json.ParseWithin std.formats.json.At std.formats.json.Raw std.formats.json.As | - | - | std.http std.net std.io.fs std.formats.json.Encode std.web.form |
| CSV import | std.formats.csv.Decode std.formats.csv.Records std.formats.csv.Encode | - | - | std.task.stream std.io std.io.fs std.storage.db std.web.form std.formats.json |
| Typed CSV batches | std.formats.csv.StartRecords std.formats.csv.Feed std.formats.csv.Finish | - | - | std.io.fs std.io std.data.pipeline std.formats.json std.storage.db |
| Typed request fields | std.uri.ParseQuery std.web.form.Bind std.formats.json.ProjectWithin | - | - | std.web.server std.web.api std.http std.net std.io.fs |
| Form feedback | std.ui.Validated std.ui.Pager std.web.form.Length | - | unicode.graphemes | std.ui.Run std.ui.desktop std.web.server |
| Headless terminal | std.tui.Start std.tui.Step std.tui.Diff std.tui.Snapshot | - | unicode.cells unicode.graphemes unicode.spaces unicode.word | std.ui.Run std.ui.desktop std.tui.Run std.io.console std.io.fs |
| Stream composition | std.task.stream.Zip std.task.stream.Scan std.task.stream.From std.task.stream.Concat | - | - | std.task.stream.Next std.task std.io.fs |
| Keyed report | std.data.table.GroupBy std.data.table.Join std.math.stats.Mean | - | - | std.storage.sql std.io.fs std.http |
| Decode a wire time | std.time.ParseInstant | - | - | std.time.Now std.time.Sleep std.calendar |
| Read HTTP field lines | std.http.ParseFields | - | - | std.http.Send std.http.Serve std.formats.json std.net std.net.tls |
| Parse HTTP messages offline | std.http.v1.ParseRequest std.http.v2.Receive std.http.v3.Receive | - | unicode.spaces unicode.transforms | std.http.v2.WithStream std.net.tls std.http.Send std.http.Serve |
| Borrow an HTTP/2 stream | std.http.v2.WithStream std.http.v2.Send std.http.v2.Next | scope secure sink source | unicode.spaces unicode.transforms | std.http.v3 std.http.Serve std.net.tls.WithServer std.io.ReadAll |
| Read an oblivious request | std.http.ohttp.Open | - | unicode.spaces unicode.transforms | std.http.ohttp.Gateway std.http.Send std.net.tls |
| Handle a data channel offer | std.realtime.jsep.Answer std.realtime.datachannel.Start std.realtime.webrtc.State | - | unicode.transforms | std.net.udp.WithPeer std.realtime.sip.OverTls std.net.tls |
| Parse SIP offline | std.realtime.sip.Parse std.realtime.sip.Read std.realtime.sipws.Receive | - | unicode.spaces unicode.transforms | std.realtime.sip.OverUdp std.realtime.sip.OverTcp std.realtime.sip.OverTls |
| Pure JSON response | std.http.Json | - | - | std.formats.json.Decode std.http.Send std.http.Serve std.http.TestUser std.net std.net.tls |
| Literal URI authority | std.uri.Parse | - | - | std.net.Resolve std.net.WithConnection std.net.WithListener std.net.tls std.http |
| Only a client | std.http.Send | client | - | std.http.Serve std.http.TestUser std.net.Resolve std.net.WithConnection std.net.WithListener std.net.tls |
| Only a listener | std.http.Serve | server | - | std.http.Send std.http.TestUser std.formats.json std.net.Resolve std.net.WithConnection std.net.WithListener std.net.tls |
| Block compression | std.compress.Start std.compress.Feed std.compress.Finish | - | - | std.io.fs std.io.console std.app.process |
| Archive in memory | std.io.archive.Create std.io.archive.Create64 std.io.archive.Extract std.io.tar.Extract std.io.cpio.Extract std.io.sevenzip.Extract | - | unicode.transforms | std.io.fs std.io.console std.app.process |
| Filesystem administration | std.io.fs.RemoveAll std.io.fs.CreateDirectories std.io.fs.Watch | files | - | std.io.console std.app.process std.os |
| File identity and space | std.io.fs.SameFile std.io.fs.Canonical std.io.fs.Capacity std.os.permission.Check | files | - | std.os.process std.os.device std.task |
| Machine snapshot | std.os.Timing std.os.process.Usage std.os.resource.Sample std.os.power.Status std.hardware.usb.List | system | - | std.app.process std.io.fs std.hardware.serial |
| Local request and reply | std.ipc.pipe.WithServer std.ipc.rpc.Reply | ipc scope | - | std.net std.hardware.serial std.app.process |
| Serial register reader | std.hardware.modbus.ReadHolding std.hardware.modbus.Call std.hardware.serial.WithPort | serial scope | - | std.net std.ipc.pipe std.io.fs |
| Offline bus decoding | std.hardware.modbus.ParseRtu std.hardware.can.Parse std.hardware.usb.Descriptor std.ipc.bus.Parse | - | - | std.hardware.serial std.ipc.pipe std.os std.task |
| Scoped file operations | std.io.fs.WithFile std.io.fs.Seek std.io.fs.WithMapping std.io.fs.WithLock std.io.fs.WithTempDirectory | files scope | - | std.app.process std.io.console std.os.user |
| File read | std.io.fs.ReadText std.io.path.WithExtension | files source scope | - | std.io.fs.WithReplace std.io.Flush std.net std.task.All |
| Stock dashboard | std.io.fs.ReadBytes std.formats.csv.Decode std.data.table.Summarize std.data.table.OrderBy std.text.StartsWith std.ui.TextField std.ui.Table std.ui.Pager std.ui.Column std.ui.Run | files source scope window | unicode.bidi unicode.graphemes unicode.sentence unicode.spaces unicode.word | std.io.fs.WithReplace std.http std.storage.db std.web.server std.app.process |
| File replace | std.io.fs.ReplaceText | files scope | - | std.io.fs.WithRead std.task.stream.Next std.net std.io.WithReader |
| Framed byte input | std.io.WithReader std.io.ReadExactly std.io.ReadUntil std.io.SkipExactly std.io.ReadAll | source scope | - | std.io.fs std.net std.io.Write std.http |
| Scoped line total | std.io.WithLines std.task.stream.FoldUntil std.text.Trim std.math.number.Parse std.io.WriteLine | files source sink scope | unicode.spaces | std.io.fs.WithReplace std.io.fs.List std.io.console std.net |
| Binary copy | std.io.Copy | scope source sink | - | std.io.WriteLine std.text std.io.fs std.formats.json |
| Limited decoder | std.formats.json.DecodeWithin | - | - | std.formats.json.Encode std.http std.task.stream |
| Canonical JSON round trip | std.formats.json.DecodeCanonicalWithin | - | - | std.http std.io.fs std.task.stream std.formats.xml |
| Source view | std.task.stream.Filter std.task.stream.Map std.task.stream.Take | - | - | std.task.stream.Next std.task |
| Concurrent readers | std.task.Both | scope | - | std.time std.telemetry.log std.io.console |
| Wait for one queue | std.task.channel.Select | scope | - | std.time std.io std.task.Retry |
| Bounded stream work | std.task.stream.Merge std.task.stream.Broadcast std.task.stream.ParallelMap | source scope | - | std.time std.io.fs |
| Timed batches | std.task.stream.Window std.task.stream.Debounce | source scope timer | - | std.time.Now std.io.fs |
| Local dispatch | std.http.Can std.http.Json std.formats.json.Decode std.storage.kv.Memory std.storage.kv.Get std.storage.kv.ReplaceIf | local store | - | std.http.Serve std.storage.sql std.net |
| Headless route test | std.dev.test.WithServer | local | - | std.http.Serve std.http.Send std.net.Resolve std.net.WithConnection std.net.WithListener std.net.tls |
| Pure test plan and checks | std.dev.test.Plan std.dev.expect.Equal std.dev.expect.Property std.dev.expect.Snapshot std.dev.test.JUnit | - | - | std.dev.test.Run std.dev.test.Command std.task std.io std.app.process |
| Local test suite | std.dev.test.Run std.dev.test.WithSpy std.dev.test.Eventually std.dev.test.Require | local scope | - | std.app.process std.io.fs std.http.Send std.time.Sleep |
| Test runner with supplied arguments | std.dev.test.Cli | local scope | - | std.io.console std.io.fs std.app.process std.http.Send |
| Granted process test | std.dev.test.Command | spawn scope | - | std.os.environment.Read std.io.fs std.http.Send std.dev.test.WithServer |
| Local task editor | std.ui.history.Start std.ui.history.Record std.ui.history.Undo std.ui.history.Redo std.ui.Form std.ui.Collection std.ui.CommandPalette std.ui.Bind std.ui.App | - | unicode.casing unicode.graphemes unicode.spaces unicode.transforms | std.ui.Run std.ui.desktop std.web.site std.web.server std.storage.db |
| Responsive application | std.ui.App std.ui.Bind std.ui.Shell std.ui.Metric std.ui.Slider std.ui.Calendar std.ui.TimePicker std.ui.Palette std.ui.Sparkline std.ui.iconNames | - | unicode.casing unicode.graphemes unicode.spaces | std.ui.Run std.ui.desktop std.web.site std.web.server |
| Static preview | std.ui.Text std.ui.Grid std.ui.Column std.ui.Button std.ui.List std.ui.Counter | - | - | std.ui.Run std.http std.storage.kv |
| Editor loop | std.ui.Run | window | unicode.bidi unicode.graphemes unicode.sentence unicode.spaces unicode.word | std.http std.storage.kv std.telemetry.log |
| Deferred logging | std.telemetry.log.Event | - | - | std.telemetry.log.Emit std.time.Now |
| Database and broker packets | std.storage.redis.Read std.storage.mysql.Result std.net.stomp.Write std.net.mqtt.Read std.net.amqp.Encode std.net.amqp091.Assemble std.net.kafka.Results | - | - | std.storage.sql std.io.fs std.http.Send std.net.tls |
| Network listener and reply | std.net.udp.WithListener std.net.udp.Receive std.net.udp.Reply | network scope | - | std.net.tls std.net.Resolve std.io.fs |
| Local address selection | std.net.dhcpv4.Lease std.net.dhcpv6.Select std.net.dnssd.Resolve std.net.ssdp.Decode | - | unicode.spaces unicode.transforms | std.net.udp.Exchange std.net.Resolve std.io.fs std.time.Now |
| Managed device envelopes | std.net.snmp.Decode std.net.netconf.Reply std.net.restconf.Request | - | unicode.spaces unicode.transforms | std.net.ssh.Execute std.net.udp.Exchange std.http.WithExchange std.io.fs |
| Remote service packets | std.net.ssh.CheckProposal std.net.sftp.Request std.net.ftp.Passive std.net.tftp.Decode std.net.nfs.Reply std.net.smb.Request | - | - | std.net.WithConnection std.net.udp.Exchange std.crypto.entropy.Bytes std.io.fs |
| Device packets | std.hardware.opcua.Reply std.hardware.bacnet.Match std.hardware.modbus.Reply | - | - | std.hardware.serial.WithPort std.net.WithConnection std.net.udp.Exchange |
| Telephony packets | std.realtime.sip.Advance std.media.srtp.Protect | - | unicode.spaces unicode.transforms | std.net.udp.Exchange std.time.Now std.crypto.entropy.Bytes |
| Chat and stream cursors | std.net.xmpp.Advance std.net.matrix.Reply | - | unicode.spaces unicode.transforms | std.net.tls.WithClient std.http.WithExchange std.io.fs |
| Consensus transitions | std.net.raft.Receive std.net.raft.Tick std.net.membership.Receive std.net.membership.Tick | - | - | std.net.udp.Exchange std.time.Now std.math.random std.io.fs |
| RPC messages | std.rpc.thrift.Read std.rpc.capnp.Reply std.rpc.connect.Request | - | unicode.spaces unicode.transforms | std.http.WithExchange std.net.WithConnection std.net.tls.WithClient |
| Metrics and telemetry batches | std.telemetry.otlp.Encode std.telemetry.prometheus.Write | - | unicode.spaces unicode.transforms | std.http.WithExchange std.time.Now std.io.fs |
| Database cursor | std.storage.sql.WithRows | database source | - | std.http std.data.table std.dev.test |
| Legacy conversion | std.text.encoding.Decode std.text.encoding.Encode | - | encoding.indexes | std.io std.text.bidi std.text.Normalize |
| Single-line reordering | std.text.bidi.Reorder | - | unicode.bidi | std.io std.text.encoding std.text.Normalize |
| Pure source parsing | std.parse.grammar.Parse std.parse.peg.Parse std.parse.diagnostic.Render | - | - | std.io std.dev.analysis std.formats.json std.text.Normalize |
| Scalar edit distances | std.text.distance.Levenshtein std.text.distance.DamerauLevenshtein std.text.distance.JaroWinkler | - | - | std.text.Normalize std.text.Graphemes std.text.locale std.io |
| Text boundaries | std.text.segment.Words std.text.segment.Sentences | - | unicode.word unicode.sentence | std.text.Normalize std.text.Graphemes std.text.locale std.io |
| Default case | std.text.Title | - | unicode.casing unicode.word | std.text.Normalize std.text.Graphemes std.text.locale std.io |
| Visible text | std.text.Graphemes | - | unicode.graphemes | std.text.Trim std.text.Normalize |
| Key preparation | std.text.Normalize std.text.FoldCase | - | unicode.transforms | std.text.Graphemes |
| Fixed-offset civil time | std.calendar.AtOffset | - | - | std.calendar.InZone std.time.Now |
| Zone lookup | std.calendar.Resolve | - | zones.rules | std.time.Now std.net |
| Public route description | std.auth.public std.web.api.Get std.web.api.Json | - | - | std.web.server std.storage.sql std.ui std.auth.Current std.http.WithExchange |
| API contract export | std.web.api.Describe std.web.api.OpenApi | - | - | std.web.api.Call std.web.server.Run std.http.Serve std.storage.db |
| Backend assembly | std.web.backend.Build std.web.backend.Probes std.web.api.Validate | - | - | std.web.server.Run std.http.WithExchange std.auth.Current std.storage.db std.telemetry.log |
| Public form and session | std.web.site.Screen std.web.server.Run | gateway identity | - | std.storage.db std.ui.desktop std.auth.Current |
| Full service host | std.web.server.Run | gateway | - | std.storage.db std.storage.sql std.ui std.ui.desktop std.dev.test std.http.Send std.web.api.Call |
| Typed API client | std.web.api.Call std.web.api.FoldPages | exchange source | - | std.web.api.ReadWithRetry std.time.Sleep std.web.server std.http.Serve std.web.site std.storage.db std.ui.desktop |
| Pages with connection retries | std.web.api.FoldPagesWithRetry | exchange source timer | - | std.web.server std.http.Serve std.web.site std.storage.db std.ui.desktop |
| Single read with connection retries | std.web.api.ReadWithRetry | exchange source timer | - | std.web.api.FoldPages std.web.server std.http.Serve std.web.site std.storage.db |
| Decoded input validation | std.web.api.Validate | - | - | std.web.api.Call std.time.Sleep std.web.server std.storage.db |
| Authenticated mutation | std.auth.Current std.auth.For std.web.api.Put std.storage.db.Find std.storage.db.Replace std.storage.db.Once | identity database | - | std.storage.db.Migrate std.app.jobs std.ui std.web.server.Run |
| Database lookup | std.storage.db.Find | database | - | std.storage.db.Migrate std.storage.db.Backup std.app.jobs std.http std.task.stream |
| Plan a schema | std.storage.db.Plan | migrate database | - | std.web.server std.ui std.app.jobs.Replay |
| Outbox append | std.app.jobs.EnqueueIn | database | - | std.app.jobs.Run std.app.jobs.Replay std.web.server std.storage.db.Migrate |
| Worker runtime | std.app.jobs.Run | queue | - | std.storage.sql std.storage.db std.app.jobs.Replay std.web.server std.ui |
| Host supervision | std.app.Supervise | scope | - | std.web.server std.ui.desktop std.storage.db std.app.jobs |
| Validation rules | std.web.form.Check | - | - | std.http std.web.api std.ui std.storage.db |
| Chart and controls | std.ui.chart.Line std.ui.Chart std.ui.Table std.ui.NumberField | - | unicode.spaces | std.ui.Run std.ui.desktop std.web.site std.io |
| Desktop program | std.ui.desktop.Run | window | unicode.bidi unicode.graphemes unicode.sentence unicode.spaces unicode.word | std.ui.desktop.ReadClipboard std.ui.desktop.PickFile std.web.server std.web.api std.storage.db std.io.fs |
| Site construction | std.web.site.Screen std.web.site.Page std.web.site.Submit | - | - | std.ui.Run std.ui.desktop std.auth.Current std.web.server.Run std.web.api.Call |
| Queue operator | std.app.jobs.Inspect std.app.jobs.Replay | operator | - | std.app.jobs.Run std.storage.db std.web.server |
| Deterministic test data | std.dev.fixture.Build std.dev.fuzz.Run std.dev.replay.Run std.dev.coverage.Report | - | - | std.dev.test std.dev.analysis std.time std.io |
| Source rules | std.dev.lint.Check | - | - | std.dev.analysis std.dev.debug std.io |
| Instrumented events | std.dev.memory.Analyze std.dev.profile.Summarize | - | - | std.os.process std.dev.bench std.time |
| Process profiling | std.dev.profile.Measure | system | - | std.dev.bench std.time std.dev.test |
| Release inventory | std.dev.semver.Compare std.dev.sbom.CycloneDX | - | unicode.spaces | std.io std.time std.dev.test std.dev.analysis |
| Application fixtures | std.dev.test.WithWindow std.dev.test.WithGateway std.dev.test.WithDatabase std.dev.test.WithQueue std.dev.test.WithBrowser | local | unicode.bidi unicode.graphemes unicode.sentence unicode.spaces unicode.word | std.ui.Run std.web.server.Run std.storage.db.Find std.app.jobs.Run |
| Command tree | std.app.cli.Command std.app.cli.Group std.app.cli.Run | scope | - | std.io.console std.app.process std.http std.storage.db |
| Bounded importer | std.data.pipeline.Csv std.data.pipeline.Run | scope source | - | std.storage.db std.storage.sql std.io.fs std.http std.app.jobs |
| Checkpoint writer | std.data.pipeline.Load | database | - | std.app.jobs std.storage.db.Migrate std.io.fs std.web.server |
| Trace propagation | std.telemetry.trace.Parse std.telemetry.trace.Format | - | - | std.telemetry.log std.telemetry.metric std.telemetry.trace.WithSpan |

If a JSON response builder starts depending on the listener, three checks should object. It would be a pure-to-request edge, a stage inversion and a violation of the response scenario. An accidental ordinary dependency on a test fixture is banned even when the fixture is pure.

## What is checked

The [catalog driver](../../../library/tests/catalog/dependencies.hap) checks the source of each fact against the published views.

| Source | What must agree |
| --- | --- |
| Package manifests and `hapanta standard --packages` | The [package index](../packages.md#package-index) lists each owner once, with its peer modules and direct imports. Each alias is used and each peer export has a consumer. |
| `public.def` and the installed declarations | The [module index](../modules.md) names every public member once, with its request and trial marks, source path and contract link. |
| [Contract rows](../catalog/README.md#reading-a-row) | Each member belongs to one slice. The owner, stage and access match its declaration. Each module has one contract page. The overview gives totals by domain. |

The driver also checks cycles, scenario permissions, exclusions, data dependencies and project imports. See the [distribution plan](distribution.md) for additional review criteria. Compare the public names, roles and grants with the preceding release before publishing.

## Diagnose a failed check

First confirm that the compiler, installed sources and checkout describe the same revision. The catalog compares source locations as well as names. A moved helper can invalidate an otherwise unchanged installation.

| Diagnostic | What to inspect |
| --- | --- |
| Stale manifest or missing workspace member | Check the package entry in [the workspace](../../../library/packages/workspace.hap), then rebuild the compiler after manifest or declaration changes. |
| `incorrect exposed modules` | The [workspace reader](../../../compiler/workspace/library.cpp) requires every public source stem in the owning manifest. An exposed helper in another package cannot reuse that stem. Check both the reported manifest and the public declarations for a collision. |
| `stage totals` or `domain totals` | Compare the reported row with the contract pages. The stage table counts members and cumulative modules. The area table counts modules and members on one page. If the contracts match the declarations, rebuild and regenerate the indexes with the [publisher](../../publishing.md#maintain-the-standard-library). |
| `helper position` | Compare the file and line reported by `hapanta standard --helpers` with the checkout. For source-only edits, refresh the `standard_sources` build target and rerun the catalog. |
| `unplanned import` | Follow the named helper to the public operation it calls. Verify the owning contract's direct dependencies and the [workspace check](../../../library/tests/catalog/dependencies.hap). |
| `same-name adapter declaration` | The [registry check](../../../library/tests/catalog/registry.hap) compares a module's native calls with its declarations. For example, `std.media.capture.Camera` validates the pixel budget in [Hapanta](../../../library/packages/media/devices/capture.hap), then calls `native.capture.Camera`. Its [declaration](../../../library/packages/media/devices/public.def) uses `HAP_ADAPTER`. |

After correcting the source or contract, follow the [regeneration and verification steps](layout.md#check-a-change).

## What still needs humans and a compiler

The design check compares structure and literal references. The compiler resolves names and checks the installed declarations. The [native source tests](../../../compiler/tests/app/sources_test.go) compile and link them and the [guide tests](../../../compiler/tests/app/guides_test.go) exercise the examples. The [protocol and interchange tests](../../../compiler/tests/app/network_guides_test.go) run complete pages in both compiler modes without external services. The application and host suites cover behavior. None of these checks alone can infer every dynamic dependency, prove a complexity bound, authenticate a provider or guarantee a compatible release.

For a proposed change, edit one catalog row and its contract, add a scenario that should succeed and a boundary it must not cross, run the checks and review the reverse dependencies. Try the same change in a disposable copy with a duplicate member, a missing dependency, a forbidden test edge and a cycle. The checker must reject the invalid variants. Never rename a public member to repair a private dependency cycle without a compatibility review.

## Find unnecessary helper exports

Use `hapanta standard --helpers` to see which sibling and peer modules call each shared definition in a private module. The catalog check rejects a shared helper with zero importing modules, even when other definitions in that file are still used. It also compares the compiler’s resolved callers and source locations against the checkout. Narrow the unused definition to `←` if it is only needed locally, or remove it if nothing uses it.
