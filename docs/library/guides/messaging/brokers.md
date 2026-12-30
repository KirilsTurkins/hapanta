# Databases, brokers and RPC

[Library](../../README.md) · [Guides](../README.md) · [std.rpc](../../modules.md#rpc) · [Messaging packages](../../packages.md#messaging)

The wire codecs operate on byte vectors. For a live exchange, the caller supplies the transport, credentials and retry policy.
Keep a receive buffer per connection. On `incomplete`, append more data and retry from the
same position. After consuming a frame, pass its `rest` to the next read. On `invalid`,
`limit`, a text decoding failure or an unsupported variant, stop processing that exchange.
Do not search arbitrary binary payloads for a plausible next frame.

[Storage and recovery](../storage/recovery.md) · [Provider contracts](#provider-contracts) · [RPC and events](#rpc-and-events)

Writers normally return `⟨bytes⟩`. The examples select success fields for fixed inputs.
For live input, check the tag or use `↞` before selecting a field. A boxed vector
such as `[⊂ b"GET" ⋄ ⊂ b"key"]` keeps different lengths and types independent.
Limits below are local allocation policies. Enforce smaller negotiated limits in the caller.

## Redis

Use [RESP2 or RESP3](https://redis.io/docs/latest/develop/reference/protocol-spec/) as
the left argument of `Read` and `Write`. `Command` takes nonempty boxed arguments as
bytes. Send `HELLO 3` with that same encoding to request RESP3. A server error is a valid
reply. Keep RESP3 attributes for the following value and route pushes separately from
the queue of commands awaiting replies.

`Pipeline ⟨version: 3, commands: commands, transaction: true⟩` takes a
boxed vector of argument vectors and wraps them in MULTI and EXEC. Give
the returned plan to `plan Replies data` to separate replies, pushes and
the unused suffix. Retry incomplete input with the entire prefix retained.
`version Subscription data` distinguishes channel acknowledgements and messages.
For a dedicated connection, `⎕ env.network std.storage.redis.Execute spec`
runs one pipeline, negotiating HELLO 3 for RESP3. It never retries writes.
The session retains completed frames across reads. The 16 MiB wire budget
counts the replies and interleaved pushes together. A single frame can nest
up to 64 levels and each group can have up to 65,536 children.

```hapanta
"Redis pipelines preserve the next reply" ⊨
    cmd ← std.storage.redis.Command [⊂ b"GET" ⋄ ⊂ b"id"]
    cmd.bytes ≡ b"*2\r\n$3\r\nGET\r\n$2\r\nid\r\n"
    first ← (3 std.storage.redis.Read b"$2\r\n42\r\n_\r\n").frame
    first.item.value ≡ b"42"
    (3 std.storage.redis.Read first.rest).frame.item.kind ≡ "null"
```

Each item has a `kind` and `value`. Simple strings, errors, big numbers and doubles
use text (`simple`, `error`, `big`, `double`). This keeps number spellings exact.
`integer` and `boolean` use native values. `blob`, `blob-error` and `verbatim` use
bytes, including the verbatim format prefix. Distinguish `null`, `null-array` and
`null-blob` from empty values. Arrays, sets, pushes, maps and attributes contain
boxed items, alternating keys and values for the last two. The reader accepts streamed
blobs, arrays, sets and maps. The writer emits counted forms. Limits are 16 MiB per
value, 64 levels below the root and 65,536 children per container.

## MySQL

For the [classic protocol](https://dev.mysql.com/doc/dev/mysql-server/latest/PAGE_PROTOCOL.html),
`Read` returns one physical packet. `sequence Join bytes` validates continuations and
returns a logical `message` with `payload`, `next` and `rest`. `Packet` performs the
inverse and emits an empty final packet for exact multiples of 16,777,215 bytes.
The logical payload limit is 64 MiB. Sequence numbers wrap at 256.

1. Pass the server's first payload to `Greeting` for protocol 10. For TLS, send
   `greeting Login ⟨sslRequest: true⟩` as packet 1. Establish and verify TLS externally.
2. Call `Login` with `user`, byte `password`, optional `database` and `tls: true`
   on the protected connection. Packetize with the next sequence. `Authenticate`
   computes the fast challenge for caching_sha2_password or mysql_native_password.
   Inspect `Reply` for errors, authentication switches and full-auth requests.
   Fast authentication success still requires the final server OK. No automatic
   cleartext password, RSA exchange or LOCAL INFILE upload occurs.
3. Reset the command sequence to zero. Use `Command` for ping, quit, reset, database,
   query, prepare, close or reset-statement. Bind values through `Execute` using a
   statement ID and boxed params with kind integer, text, blob or null. For the
   prepare response call `⟨prepare: true⟩ std.storage.mysql.Result bytes` first.
   Its `prepared` result supplies the ID, warnings, parameter and result metadata,
   next sequence and unread tail. Check the parameter count before executing.

```hapanta
"MySQL command sequence and nullable row" ⊨
    cmd ← std.storage.mysql.Command ⟨command: "query", text: "SELECT NULL"⟩
    packet ← 0 std.storage.mysql.Packet cmd.bytes
    (0 std.storage.mysql.Join packet.bytes).message.next = 1
    row ← (1 std.storage.mysql.Row [251u8]).row
    (⊃ row[0]).null
```

Use `⟨sequence: 1, binary: false⟩ std.storage.mysql.Result bytes` for a text result
and set `binary` for statement execution. This expects protocol 4.1 EOF terminators.
A `result` has boxed `columns` and `rows`, status, warnings, next sequence and rest.
Each row holds boxed fields with a null flag and bytes. Fixed-width binary fields
keep their little-endian representation. Inspect column type, flags and charset
before conversion. `Length`, `Field`, `Row`, `Column` and `Reply` also work separately.
The decoder bounds sets to 65,535 columns, 65,536 rows and 64 MiB. It does not negotiate
compression, multi-statements or EOF deprecation.

## STOMP

[STOMP 1.2](https://stomp.github.io/stomp-specification-1.2.html) uses UTF-8 commands
and ordered headers. Pass a byte body, even when empty. The writer escapes headers
except on CONNECT and CONNECTED and adds a byte count for nonempty bodies.
The reader accepts LF and CRLF, preserves duplicates and uses the first occurrence
for protocol decisions. It bounds lines to 8,192 bytes, headers to 256 and bodies to 16 MiB.

```hapanta
"STOMP routing and heartbeat intervals" ⊨
    headers ← [⟨name: "destination", value: "/q:orders"⟩]
    packet ← std.net.stomp.Write ⟨command: "SEND", headers: headers, body: b"42"⟩
    (std.net.stomp.Read packet.bytes).frame.headers[0].value ≡ "/q:orders"
    ("50,100" std.net.stomp.Heartbeats "250,20").intervals ≡ ⟨send: 50, receive: 250⟩
```

Pass local then remote heart-beat values. A zero interval disables that direction.
Send `⟨command: "heartbeat"⟩` when idle. A standalone line break produces
`⟨heartbeat: rest⟩`. Receipt tracking and transaction ownership belong to the session.

## MQTT

[MQTT 5.0](https://docs.oasis-open.org/mqtt/mqtt/v5.0/os/mqtt-v5.0-os.html)
packets select the control type with `command`. Use `client` and `clean` for CONNECT,
`topic`, `payload` and `qos` for PUBLISH and a vector of filter/options records for
SUBSCRIBE. Properties are boxed records with numeric `id` and a typed `value`.
For example, property 38 is a user property with a pair of strings. Remaining length
is capped at 16 MiB. `Matches` understands shared filters and the reserved $ namespace.
Keep each name or filter within 65,535 UTF-8 bytes. In a shared subscription,
leave the No Local bit clear. During CONNECT, include an authentication method
if sending authentication data.

```hapanta
"MQTT outbound acknowledgement" ⊨
    packet ← ⟨command: "PUBLISH", topic: "a/temp", qos: 1, id: 8, payload: b"21"⟩
    sent ← (std.net.mqtt.Read (std.net.mqtt.Write packet).bytes).frame
    "a/+" std.net.mqtt.Matches sent.topic
    start ← (std.net.mqtt.Start 10).state
    waiting ← (start std.net.mqtt.Advance sent).state
    0 = ≢ (waiting std.net.mqtt.Advance ⟨command: "PUBACK", id: 8⟩).state.pending
```

Initialize outbound tracking with the peer receive maximum. Advance on each outgoing
publish, subscribe or unsubscribe and its incoming acknowledgements. Send the returned
`send` packet for PUBREC. Store the returned state after each transition. The caller
manages connection lifetime, incoming QoS delivery, topic aliases and persistence.

## AMQP

Use [AMQP 1.0](https://docs.oasis-open.org/amqp/core/v1.0/os/amqp-core-complete-v1.0-os.pdf)
`Header` and `Protocol` for the amqp, sasl or tls preamble. Frame fields are boxed
typed values in performative order. Include explicit nulls for omitted middle fields.
`Read` checks frame extents, channels, mandatory field kinds and transfer payload
placement. It supports the transport performatives from open to close and SASL frames.

```hapanta
"AMQP 1.0 transfer separates the message from the performative" ⊨
    section ← std.net.amqp.Data b"hello"
    handle ← ⟨kind: "uint", value: 0⟩
    packet ← std.net.amqp.Write ⟨command: "transfer", channel: 1, fields: [⊂ handle], payload: section.bytes⟩
    transfer ← (std.net.amqp.Read packet.bytes).frame
    1 = ≢ (std.net.amqp.Message transfer.payload).sections
```

`Encode` and `Decode` handle scalar, described, list, map and array values. Floating,
decimal and UUID fields preserve raw octets. Map entries alternate keys and values.
Use homogeneous arrays with a common constructor. For empty arrays retain the
`constructor` byte vector from the reader. A described array shares its descriptor
as well as its element type. `Data` wraps binary content.
After joining transfer fragments, `Message` checks section order, property types
and body families. Supply at least one data or sequence section, or one AMQP value.
Each map key must be unique, even when two wire encodings represent the same value.
Enforce negotiated frame sizes, link credit, settlement and transaction rules in the
session. Frames are capped at 16 MiB, nesting at 64 and container counts at 65,536.

## AMQP091

[RabbitMQ AMQP 0-9-1](https://www.rabbitmq.com/amqp-0-9-1-reference) uses a separate
preamble, method numbers and field-table types. `Header 0` returns preamble bytes
directly. `Read` and `Write` handle method, header, body and heartbeat frames.
Use `Table` and `Fields` for boxed field records with name, type letter and value.
Tables and arrays allow 32 nested levels. Use distinct table keys of up to
128 characters. Start with an ASCII letter, `$` or `#`. Later characters
can also include digits, underscores and hyphens for RabbitMQ arguments.
Use [RabbitMQ field types](https://www.rabbitmq.com/amqp-0-9-1-errata)
`s` for a signed 16-bit value and `l` for a signed 64-bit value.

```hapanta
"Basic publish sends the method before the content" ⊨
    method ← std.net.amqp091.Method ⟨channel: 1, command: "basic.publish", exchange: "", key: "jobs"⟩
    content ← std.net.amqp091.Content ⟨channel: 1, maximum: 4096, body: b"job", properties: ⟨deliveryMode: 2⟩⟩
    first ← (std.net.amqp091.Read method.bytes , content.bytes).frame
    first.method = 40
    (1 std.net.amqp091.Assemble first.rest).content.body ≡ b"job"
```

`Content` splits a Basic body at the negotiated frame maximum including overhead.
Demultiplex by channel before using `Assemble`. It expects a content header followed
by consecutive body frames. It returns ordered properties, body and rest.
Local bounds are 16 MiB per frame payload and 64 MiB per delivery.

`Method` and `Read` share [64 method layouts](../../../../library/packages/messaging/amqp/v091/methods.hap)
for connection, channel, exchange, queue, Basic, publisher confirms and transactions.
Supply named arguments on the method record. Pass flags as the packed low bits
of an octet. The reader returns the command, numeric class and method, raw argument
bytes and ordered boxed name/value fields. For example, `basic.deliver` yields
consumer, tag, flags, exchange and key in that order. Use
`command: "extension"` with numeric class, method and raw args for other methods.

## Kafka

Use [Kafka's versioned schemas](https://kafka.apache.org/38/generated/protocol_messages.html)
to select a request the peer supports. `Versions` uses ApiVersions v3.
`Metadata` v9 distinguishes omitted topics (all) from an empty list (brokers only).
`Produce` v9 and sessionless `Fetch` v12 operate on one topic partition per request.
Use the same correlation, API key and version for the response. `Results` decodes
the response schemas and preserves unknown tags. Use `Offsets` for OffsetFetch
v6 and `Commit` for a generation-bound OffsetCommit v8. `Assign` sorts member
IDs and partitions a single topic into contiguous ranges. Use `Join` v6 with a
group, member ID (empty initially), topic and session and rebalance timeouts
in milliseconds. After a successful join, the leader passes `Assign` output
as `assignments` to `Sync` v4. Followers send an empty vector. All members
must subscribe to the same topic. Schedule `Heartbeat` v4 on the current
generation and stop consuming on a `rejoin` result. The application owns
coordinator discovery, timers and retries. Inspect per-partition errors.
Pass a fetched partition's non-null records to `Records`, repeating on batch.rest.

```hapanta
"Kafka records distinguish tombstones from empty values" ⊨
    item ← ⟨key: b"x", value: ⟨⟩, timestamp: 1000⟩
    batch ← std.net.kafka.Batch ⟨records: [⊂ item]⟩
    first ← (std.net.kafka.Records batch.bytes).batch
    (⊃ first.records[0]).value ≡ ⟨⟩
```

`Batch` creates [magic-2 batches](https://kafka.apache.org/44/implementation/message-format/)
with millisecond timestamps, sequential offsets and optional boxed headers. Set
`compression` to 0 (default), 1 (gzip), 2 (Xerial Snappy), 3 (LZ4 frame)
or 4 (Zstandard). The expanded record data has a separate byte limit.
Offsets may have gaps after compaction. When the broker sets LogAppendTime,
each record uses the append timestamp from the batch header.
`Records` checks CRC32C before exposing records. The local bounds are 16 MiB and
65,536 records. For raw bodies use `Request` and `Read` for requests, `Response`
and `request Reply bytes` for responses. The header codec selects classic or
flexible framing for known API keys and accounts for the ApiVersions response
exception. Snappy, LZ4, group coordination, idempotent producers, security
negotiation and broker discovery loops are outside this codec.

## Provider contracts

For methods, call correlation, stream framing and error replies see [Thrift, Cap’n Proto and Connect RPC](rpc.md).

Applications select verbs and options at setup. Keep transport grants, connection
state and credentials outside business data. A plan describes one operation.
The application still owns session setup, backpressure and retry policy.
Check the returned tag before using a success field.

### Publication

Use `options Publish ⟨topic,payload⟩` for one binary publication. A successful
writer returns `⟨bytes⟩`. Writing those bytes does not confirm delivery.

```hapanta
"Publish the same job through two providers" ⊨
    Job provider ←
        Publish ← provider.publish
        provider.options Publish ⟨topic: "jobs", payload: b"one"⟩
    nats ← Job ⟨publish: std.net.nats.Publish, options: ⟨⟩⟩
    nats.bytes ≡ b"PUB jobs 3\r\none\r\n"
    mqtt ← Job ⟨publish: std.net.mqtt.Publish, options: ⟨qos: 0⟩⟩
    (std.net.mqtt.Read mqtt.bytes).frame.payload ≡ b"one"
```

| Provider | Session assumptions and options |
| --- | --- |
| `std.net.mqtt` | MQTT 5. Supply `qos` and an identifier for acknowledged QoS levels. Track acknowledgements with `Advance`. |
| `std.net.amqp` | AMQP 1.0 pre-settled transfer on an established link. Supply `channel`, `handle` and delivery `id`. |
| `std.net.stomp` | STOMP SEND with the topic as destination. Use empty options. |
| `std.net.kafka` | One unkeyed record. Supply `partition`, `timestamp`, `correlation`, `acks` and `timeout`. |
| `std.storage.redis` | RESP PUBLISH on the selected Redis connection. Use empty options. |
| `std.net.nats` | [Core NATS](https://docs.nats.io/reference/reference-protocols/nats-protocol) PUB with optional `reply`. Pass a complete `headers` block to send HPUB. Use `Connect` and `Subscribe` for setup. `Read` handles server controls, MSG and HMSG, preserving raw header bytes. |
| `std.net.zmq` | [ZMTP 3](https://rfc.zeromq.org/spec/37/) multipart PUB with topic first. Use `Greeting ⟨⟩`, `Handshake`, `Ready` and `Read` on a trusted channel. NULL provides no authentication or encryption. |

These are frame operations. The caller implements broker discovery, subscription
lifecycle, routing and reconnection. NATS control lines are bounded to 4096 bytes.
NATS headers count toward the 16 MiB payload limit. ZMTP parts have a 16 MiB limit.

```hapanta
"NATS header length counts through the final CRLF" ⊨
    options ← ⟨headers: b"NATS/1.0\r\nX: 1\r\n\r\n"⟩
    message ← ⟨topic: "jobs", payload: b"ok"⟩
    wire ← (options std.net.nats.Publish message).bytes
    wire ≡ b"HPUB jobs 18 20\r\nNATS/1.0\r\nX: 1\r\n\r\nok\r\n"
```

### Query plans

Use `options Query sql` on trusted statements. Pass `⟨⟩` for MySQL and ClickHouse. Preserve the plan's tag when
passing it to the matching executor. The SQL dialect and binding rules still
belong to the selected database.

```hapanta
"Select a query provider before issuing SQL" ⊨
    One provider ←
        Query ← provider.query
        (provider.options Query "SELECT 1").plan
    sql ← One ⟨query: std.storage.mysql.Query, options: ⟨⟩⟩
    sql.kind ≡ "wire"
    analytics ← One ⟨query: std.storage.clickhouse.Query, options: ⟨⟩⟩
    analytics.request.body ≡ b"SELECT 1"
    db ← One ⟨query: std.storage.duckdb.Query, options: ⟨database: ":memory:"⟩⟩
    db.kind ≡ "process"
```

* `wire` carries `bytes` for an established connection. MySQL and MariaDB use
  classic COM_QUERY. For [SQL Server TDS](https://learn.microsoft.com/en-us/openspecs/windows_protocols/ms-tds/58880b9f-381c-43b2-bf8b-0727a98c4f4c)
  supply `packetSize` (512–32767) to `std.storage.mssql.Query` for a 7.2+
  batch outside a transaction. `Read` joins response packets.
  `std.storage.cassandra.Startup stream` and `Query` use
  [CQL v4](https://cassandra.apache.org/doc/stable/cassandra/_attachments/native_protocol_v4.html).
  Supply `stream` and `consistency`, then use `stream Read bytes`.
  Login negotiation, driver pools and prepared statement lifetimes are application responsibilities.
* Both `std.storage.mssql.Rows` and `std.storage.cassandra.Rows` take a successful
  result frame and return `⟨columns,rows⟩`. Each boxed row contains boxed values
  with `⟨⟩` for null. The limit is 4096 columns and 65,536 cells.
  TDS accepts one COLMETADATA, ROW and DONE sequence for integer, bit, bounded
  NVARCHAR and VARBINARY columns. CQL accepts unpaged scalar results with full
  metadata. Other frame contents remain available through `Read`.
* `http` carries a `request` for [ClickHouse HTTP](https://clickhouse.com/docs/interfaces/http).
  Send it as the `message` of a bounded `std.http.WithExchange`. Pass a successful
  JSONColumns body to `std.storage.clickhouse.Columns` for ordered JSON cursors
  and a common row count. Do not override the output format in the SQL.
* `process` carries an argument vector for an explicitly granted
  [SQLite CLI](https://sqlite.org/cli.html) or [DuckDB CLI](https://duckdb.org/docs/stable/clients/cli/overview).
  Use `⎕ env.spawn std.storage.embedded.Run spec` with `spec.query` set to the
  chosen verb, `spec.options.database` set to the trusted file name or `:memory:`
  and `spec.sql` set to one trusted statement. Match the executable grant to
  the provider. Both run in safe mode and request read-only access for named
  files. Each call starts a new process with a 30 second timeout and 1 MiB
  output bound. `Result` checks exit status and reads JSON object rows.
  The library ships neither engine. Independently of the CLI,
  `std.storage.sqlite.Header` inspects a complete [SQLite database image](https://www.sqlite.org/fileformat2.html)
  and `Record` reads an assembled UTF-8 record. They do not traverse pages or replay a WAL.

### Documents and objects

`std.storage.mongodb.Encode` accepts ordered boxed [BSON](https://bsonspec.org/spec.html)
fields with integer `type`, text `key` and `value`. For flat documents outside a MongoDB command, see the [BSON interchange profile](../data/engineering.md#wire-profiles). Supply encoded bytes for
nested documents and a byte `subtype` for binary data. `Document` reads the
scalar and nested profile with a 16 MiB document and depth 32 limit.
`Command` adds the database to a single body [OP_MSG](https://www.mongodb.com/docs/manual/reference/mongodb-wire-protocol/).
`id Read bytes` checks responseTo and preserves the remaining bytes.
Document sequences, compression and checksums are outside this profile.

```hapanta
"Build an ordered MongoDB ping" ⊨
    ping ← [⊂ ⟨type: 16, key: "ping", value: 1⟩]
    cmd ← ⟨id: 7, database: "admin"⟩ std.storage.mongodb.Command ping
    (4 ↓ 8 ↑ cmd.bytes) ≡ 7u8‿0u8‿0u8‿0u8
```

`credentials std.storage.s3.Sign spec` uses [S3 Signature Version 4](https://docs.aws.amazon.com/AmazonS3/latest/API/sig-v4-header-based-auth.html).
Supply a lower-case bucket authority, region, access identifier and secret bytes as
`⟨authority,region,access,secret⟩`. A port, when present, must be in the range
1 through 65535. Use a raw object `key` of up to 1024 UTF-8 bytes or the empty
key for the bucket root. Supply a valid UTC calendar date and time as `timestamp`
in `YYYYMMDDThhmmssZ` form, `method` (GET, HEAD, PUT or DELETE) and byte
`body` (empty except for PUT). To send, include `credentials` and a response
byte `limit` in the same spec for `⎕ client std.storage.s3.Exchange spec`.
The port must match the exact HTTPS authority. Its path checks exclude empty
interior segments, dot segments and decoded delimiters such as question marks.
Signing preserves these bytes for transports that accept them. Do not log the
credential or signed request. Multipart uploads and session tokens are outside this profile.

### RPC and events

`std.rpc` owns the cross-protocol HTTP call. Providers supply a dyadic
`request` and monadic `reply`. Use `⎕ client std.rpc.Call spec` with
`⟨provider,options,input,limit⟩`. The client checks HTTP success and reads at
most the supplied byte limit (maximum 16 MiB) before decoding.

```hapanta
"Bind the JSON-RPC response id at the call site" ⊨
    provider ← ⟨request: std.rpc.jsonrpc.Request, reply: {7 std.rpc.jsonrpc.Reply ⍵}⟩
    Prepare ← provider.request
    Decode ← provider.reply
    req ← ⟨path: "/rpc"⟩ Prepare ⟨method: "sum", id: 7, params: 1‿2⟩
    (std.rpc.jsonrpc.Parse req.request.body).call.method ≡ "sum"
    reply ← Decode b"{\"jsonrpc\":\"2.0\",\"id\":7,\"result\":3}"
    ⟨decoded: 3⟩ ≡ ℤ std.formats.json.As reply.result

"Read partial GraphQL data without losing error details" ⊨
    opt ← ⟨path: "/graphql"⟩
    ⟨request: req⟩ ↞ opt std.web.graphql.Request ⟨query: "{ user { name } }"⟩
    req.method ≡ "POST"
    bytes ← b"{\"data\":{\"user\":null},\"errors\":[{\"message\":\"unavailable\",\"path\":[\"user\"]}]}"
    ⟨result: reply⟩ ↞ std.web.graphql.Reply bytes
    reply.data.exists ∧ reply.errors.exists
    ⟨found: message⟩ ↞ reply.errors.value std.formats.json.Pointer "/0/message"
    (text std.formats.json.As message) ≡ ⟨decoded: "unavailable"⟩

"Feed an event across two byte blocks" ⊨
    a ← ((std.web.sse.Start "") std.web.sse.Feed b"id: 7\ndata: hel").batch
    b ← (a.state std.web.sse.Feed b"lo\n\n").batch
    (⊃ b.events[0]).data ≡ "hello"
    b.state.lastId ≡ "7"
```

* [JSON-RPC 2.0](https://www.jsonrpc.org/specification) supports one call or
  notification at a time. Omit the id for notifications and send the request
  without awaiting a result. Use integer or text IDs for calls. When a peer
  sends an explicit null ID, match it with `std.formats.json.null`. An empty
  object is a different JSON value.
* [XML-RPC](https://xmlrpc.com/spec.md) maps boxed parameter values to text,
  flags, signed 32-bit integers, finite `f64` doubles, byte vectors, records
  and arrays of boxes. Use the same shapes when reading results. The writer
  always uses point notation for doubles. Keep groups within 1024 entries,
  nesting within 40 levels and requests within 16 MiB. Date-time values and
  extension tags are outside this profile.
* [GraphQL over HTTP](https://http-spec.graphql.org/draft/)
  uses `⟨path⟩ std.web.graphql.Request spec`. Supply a nonblank `query` and,
  when needed, `operationName` text, `variables` and `extensions` objects.
  Use an encoded origin path with an optional query. The server validates
  the document against its schema. The JSON reader's default limits apply
  in both directions. `Reply` keeps separate presence probes for `data`,
  `errors` and `extensions`. Check for partial data even when errors exist.
  Error locations use positive line and column numbers. Paths contain field
  names and zero-based list indices.
* [gRPC](https://github.com/grpc/grpc/blob/master/doc/PROTOCOL-HTTP2.md) requires
  a dedicated HTTP/2 transport. For a unary call, use `⎕ env.secure std.rpc.grpc.Call spec`
  with `authority`, `service`, `method` and the serialized Protobuf `payload`.
  Optional `metadata`, `gzip` and `timeoutMs` are applied to this call. The
  response `limit` defaults to 4 MiB and can be raised to 16 MiB. The result
  includes the payload, headers and trailers. Check `fault.code` and
  `fault.message` on RPC failure. See the [OTLP exporter](../application/observability.md#export-over-grpc)
  for a live use of this client. For a custom transport, `std.rpc.grpc.Request`
  takes service options and a method with serialized payload. `Reply` checks
  status, trailers including grpc-status and the body of one response. Include
  response headers for gzip. `Write` and `Read` frame individual messages.
  The application supplies serialization. See [streaming calls](#streaming-calls).
* [Server-sent events](https://html.spec.whatwg.org/multipage/server-sent-events.html)
  use `std.web.sse.Parse` for a finite capture or `Start` and `Feed` for chunks.
  A blank line commits the id and dispatches accumulated data. The decoder
  removes one initial UTF-8 BOM, replaces malformed sequences and holds
  incomplete lines across feeds. The limit is 1 MiB per event, counting CRLF
  once. A feed may contain up to 16 MiB and emit up to 65,536 events.
  `⎕ client std.web.sse.Listen ⟨path,lastId,run⟩`
  opens one scoped GET. The callback receives `⟨id,name,data⟩` and returns
  a boolean to continue. A normal end returns the last id and retry delay
  in milliseconds (¯1 when unspecified, at most 9,999,999,999). HTTP 204 or
  a false callback stops delivery. The caller schedules reconnection.

The following example connects the unary gRPC provider to the existing HTTP/2
codec. It simulates receipt of the peer's initial settings before decoding the
request. A real connection must also handle the preface, SETTINGS acknowledgements,
window updates and response trailers.

```hapanta
"Send a unary gRPC envelope as HTTP/2 HEADERS and DATA" ⊨
    rpc ← (⟨service: "a.Echo"⟩ std.rpc.grpc.Request ⟨method: "Send", payload: b"abc"⟩).request
    target ← ⟨scheme: "https", authority: "example.com", stream: 1, fields: rpc.headers⟩
    conn ← std.http.v2.Start ⟨⟩
    request ← conn std.http.v2.Request rpc ∪ target
    head ← std.http.v2.Read request.bytes
    init ← conn std.http.v2.Receive ⟨type: 4, flags: 0, stream: 0, payload: b""⟩
    metadata ← init.state std.http.v2.Receive head.frame
    (metadata.fields[3]).value ≡ "/a.Echo/Send"
    data ← (std.http.v2.Read head.rest).frame
    data.flags = 1
    (std.rpc.grpc.Read data.payload).frame.payload ≡ b"abc"
```

## Streaming calls

Call `⎕ env.secure std.rpc.grpc.WithStream spec` with the same authority, service,
method and optional headers as `Call`. Replace the payload with a `mode` and
a request verb `run`. The callback borrows two operations on a single HTTP/2
stream. Assign `Send ← session.send` and `Next ← session.receive` inside it.

| Mode | Requests | Successful responses |
| --- | --- | --- |
| `"client"` | Any count | One |
| `"server"` | One | Any count |
| `"bidi"` | Any count | Any count |

* `⎕ Send ⟨payload: bytes⟩` returns `sent.count` and `sent.closed`.
  Use `end: true` on the last message or send `⟨end: true⟩` alone.
  An empty payload still counts as a message. Set `gzip: true` on the
  call to compress each message independently. Set `gzip: false` on a
  single send to leave it uncompressed.
* `⎕ Next ⟨⟩` delivers one `message` with its payload and the initial headers.
  It can run between sends. Calls on this cursor are serialized. Read to
  `end` for success, with both counts, headers and trailers. An RPC `fault`
  can arrive early, with a code, decoded message, metadata and `details`.
  Each boxed detail carries a protobuf type name and the bytes in the
  `value` of its `Any`. The status in `grpc-status-details-bin` must agree
  with the outer `grpc-status`.
  HTTP errors and broken envelopes have separate results. Early callback
  return cancels unfinished work. Both operations expire on return.
* The secure grant bounds the whole connection. The call's `timeoutMs`
  can shorten it. The expanded `limit` defaults to 4 MiB per inbound
  message. The `sendLimit` defaults to 16 MiB. Both have a 16 MiB ceiling.
  Each encoded message is also bounded at 16 MiB. Each direction allows
  up to 65,536 messages.

For a service, the HTTP/2 provider supplies a decoded POST head to
`options std.rpc.grpc.Accept request`. Send the returned headers with
HTTP status 200. Honor `timeout.nanoseconds` if present. Carry the returned
stream through `Receive` and `Send`. Pass request END_STREAM to `Receive`.
Send the fields from `Finish` as trailing HEADERS with END_STREAM. A service
can finish early with a nonzero code. The provider owns the listener, TLS,
flow control and cancellation. The pure client starts with `Start` using
a mode string or a record with `mode`, inbound `encoding`, outbound `gzip`
and optional limits. Both pure directions default to 16 MiB per message.
Feed DATA in chunks up to 16 MiB plus five bytes. Each feed can yield
at most 16 MiB of expanded message data.

```hapanta
"Stream a reply before the client closes its request" ⊨
    rpc ← ⟨service: "a.Echo", method: "Chat", mode: "bidi"⟩
    ⟨request: req⟩ ↞ rpc std.rpc.grpc.Request rpc
    ⟨accepted: service⟩ ↞ rpc std.rpc.grpc.Accept req
    ⟨stream: client⟩ ↞ std.rpc.grpc.Start rpc
    ⟨sent: a⟩ ↞ client std.rpc.grpc.Send ⟨payload: b"one"⟩
    ⟨received: b⟩ ↞ service.stream std.rpc.grpc.Receive a.bytes
    ⟨sent: c⟩ ↞ b.stream std.rpc.grpc.Send ⟨payload: ⊃ b.messages[0]⟩
    ⟨received: d⟩ ↞ a.stream std.rpc.grpc.Receive c.bytes
    d.messages ≡ [⊂ b"one"]
    ⟨sent: e⟩ ↞ d.stream std.rpc.grpc.Send ⟨end: true⟩
    ⟨received: f⟩ ↞ c.stream std.rpc.grpc.Receive ⟨bytes: e.bytes, end: e.end⟩
    ⟨finished: done⟩ ↞ f.stream std.rpc.grpc.Finish ⟨code: 0⟩
    ⟨finished: counts⟩ ↞ e.stream std.rpc.grpc.Finish ⟨status: 200, trailers: done.trailers⟩
    counts ≡ ⟨sent: 1, received: 1⟩
```
