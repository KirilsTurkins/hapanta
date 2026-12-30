# Giga support desk

Run the same two-controller HTTP/1.1 application in Hapanta, C, C++, Rust, Go and Java. A member can open a ticket, an agent can claim and resolve it, and its owner can reopen it. Each accepted change writes a ticket and an audit event atomically in H2. Agents can also manage live notification filters and test which filters match an incoming event.

| Case | Traffic | Small | Standard |
| --- | --- | ---: | ---: |
| `tickets` | One active client sends logins, ticket commands, reads and failures. | 64 requests | 512 requests |
| `live_desk` | A second client manages watches while the first sends the same ticket stream. | 64 pairs | 512 pairs |

Both cases mix JSON and XML on each connection. A client can submit JSON and ask for an XML reply, submit XML and ask for JSON, or use one format in both directions. Each client requests XML for exactly half its replies, including errors.

Both cases use the same server binary, fixture accounts, loopback listener and H2 protocol. A live watch belongs to its connection, tenant and agent. Watches disappear on disconnect. An agent's filters can be evaluated while the ticket service is waiting for its database.

Read the [version 3 specification](SPECIFICATION.md) for wire formats, input validation, status codes, SQL, token rules and the complete replay protocol. The [benchmarker guide](../../README.md) covers the common toolchains, CPU selection, warm-up, sampling and reporting.

## Run it

From the repository root, inspect a reproducible dataset, check the six servers and measure both sizes.

```powershell
cmake -P cmake/RunComparison.cmake -- -dataset build/benchmarker/desk-input.json -seed 517
cmake -P cmake/RunComparison.cmake -- -case live_desk -size small -verify
cmake -P cmake/RunComparison.cmake -- -case giga -verify
cmake -P cmake/RunComparison.cmake -- -case giga -out build/benchmarker/desk
```

The first command uses CMake and Hapanta. The dataset exporter runs without the six language toolchains or an H2 server. It exports the public fixture keys, account proofs, untimed checks, literal HTTP requests, expected responses, SQL traces and final table fingerprints. The file uses a JSON container. XML tags appear literally in the request and response strings. Decode the container once to recover HTTP line breaks. Use `-case live_desk -size small` to export only the 128-request concurrent input and its checks. Choose `-dataset -` to print the JSON to standard output. Inspect the conflict and retry sequence in PowerShell.

```powershell
$fixture = Get-Content build/benchmarker/desk-input.json -Raw | ConvertFrom-Json
$steps = ($fixture.datasets | Where-Object case -eq 'tickets')[0].exchanges
$steps[36].request
$steps[36].response
$steps[37].response
$steps[38].response
```

Request 37 tries to resolve a ticket with an operation number that has already been used. Look for a 409 reply, a GET that still shows revision 2 and a successful retry at revision 3. The audit independently checks what H2 committed.

To see a concurrent pair, select the live dataset. The first request of every pair belongs to the ticket client in the exported order. Watch request 10 installs a filter. Watch requests 13 and 14 test different priorities against the saved filters.

```powershell
$live = ($fixture.datasets | Where-Object case -eq 'live_desk')[0]
$live.exchanges[18..19] | Select-Object client, step, request, response
$live.exchanges[25,27] | Select-Object request, response
$fixture.duringHeldInsert | Select-Object step, response
```

### Choose the response format

Watch requests 10 and 11 in the small seed-517 input use opposite formats on the same connection. The following extracts omit the token and framing. Inspect `$live.exchanges[19,21]` for the complete exchanges.

| Watch request | Request body | Accept | Reply body (201) |
| --- | --- | --- | --- |
| `PUT /v1/watches/25` | `{"priority":4,"state":"open"}` | `application/xml` | `<response><id>25</id><priority>4</priority><state>open</state></response>` |
| `PUT /v1/watches/24` | `<request><priority>2</priority><state>open</state></request>` | `application/json` | `{"id":24,"priority":2,"state":"open"}` |

The first request sets `Content-Type: application/json`. The second sets `Content-Type: application/xml`. A GET can request XML without sending any body. The same choice applies to errors. A missing `Accept` or `*/*` selects JSON. See [representation selection](SPECIFICATION.md#representation-selection) for 400, 406 and 415 and [the schedule](SPECIFICATION.md#representation-schedule) for how the runner balances the mix.

### How the runner proves concurrency

The [runner](../../capture/desk.hap) holds a real transaction open before timing. A server that waits for the ticket handler to finish before serving watches cannot pass. The [JDBC host](../../drivers/giga/H2Host.java) releases the insert only after the runner has checked the other client's replies.

```mermaid
sequenceDiagram
    participant R as Runner
    participant T as Ticket controller
    participant H as H2 host
    participant W as Watch controller
    R->>W: Save a rule on the first connection
    W-->>R: 201 Created
    R->>T: Create ticket on the first connection
    T->>H: BEGIN and INSERT ticket
    H-->>R: HELD
    Note over T,H: The insert has run and remains uncommitted
    loop 16 requests on the second connection
        R->>W: Manage or match filters
        W-->>R: Checked HTTP response
    end
    R->>H: RELEASE
    H-->>T: Insert acknowledged
    T->>H: INSERT event
    H-->>T: Injected failure
    T->>H: ROLLBACK
    T-->>R: 500 storage_error
    R->>W: Read the original rule on the first connection
    W-->>R: 200 with the original filter
```

The clients use the same agent and watch ID with different filters. This checks both simultaneous progress and isolation. See the [complete sequence](SPECIFICATION.md#untimed-checks) for the other error cases and cleanup.

### H2 setup

The measurement and verification commands require the [usual six toolchains](../../README.md#requirements), a HotSpot JDK 17 or newer and the [H2 2.4.240 JDBC jar](https://repo.maven.apache.org/maven2/com/h2database/h2/2.4.240/). The runner checks SHA-256 before launching Java. Specify `-h2 <path>` or set `H2_JAR`. Otherwise the runner searches the working directory, `build/tools` there and in the checkout, the local Maven repository and the Gradle dependency cache. A normal run never downloads code. To make a local copy when needed, run the following from the repository root.

```powershell
$jar = "build/tools/h2-2.4.240.jar"
New-Item -ItemType Directory -Force build/tools | Out-Null
Invoke-WebRequest -Uri "https://repo.maven.apache.org/maven2/com/h2database/h2/2.4.240/h2-2.4.240.jar" -OutFile $jar
if ((Get-FileHash $jar -Algorithm SHA256).Hash -ne "29b70e427cc1c40cdc376283adbb0cc62853073797bb5fe5761f81fe73d57ce0") {
    throw "H2 driver checksum mismatch"
}
cmake -P cmake/RunComparison.cmake -- -case tickets -size small -h2 $jar -verify
```

No database installation, port reservation, Maven project, Gradle project, Cargo project or additional Go module is required. The [driver](../../capture/prepare.hap) builds the applications from their sources and stages a private driver copy. One [JDBC host](../../drivers/giga/H2Host.java) creates an in-memory database from [schema.sql](schema.sql) for a case and size. It exits after all six servers stop.

## Project layout

Pick a language and start at `src/desk/app/`. To follow the same code in another implementation, change only the language folder. For example, [Go](go/src/desk/controller/), [Hapanta](hapanta/src/desk/controller/) and [Java](java/src/desk/controller/) all put the ticket and watch handlers in `src/desk/controller/`.

```text
<language>/
├── resources/
│   └── application.properties
└── src/desk/
    ├── app/          main, settings
    ├── api/          server
    ├── controller/   router, request, ticket controller, watch controller, response
    ├── service/      sessions, workflow, subscriptions
    ├── domain/       identity, failure
    │   ├── tickets/  command, ticket
    │   └── watches/  filter, watch
    ├── repository/   database, accounts, tickets, events
    ├── security/     credentials, tokens
    └── codec/        JSON, XML and wire encodings
```

The [source map](#find-the-same-layer-in-each-implementation) links each of these files. Each implementation has the same eight directories under `src/desk/` and two subdirectories under `domain/`. Identifiers follow the conventions of each language, so the watch handler is `watchController.hap`, `watch_controller.c`, `watch_controller.cpp`, `watch_controller.rs`, `watch_controller.go` or `WatchController.java`.

### Packaged configuration

Each project owns a `resources/application.properties` file next to its `src/` directory. The reference setting allows four active watches per connection.

```properties
watches.limit=4
```

The build checks that all six files agree and bundles each project's copy with its application. Each server parses the property at startup, before announcing its port. The subscription service uses the resulting limit on both connections. With four watches saved, the agent can still edit an existing rule. Adding a fifth returns HTTP 409 with `watch_limit`. Deleting a rule frees one slot.

| Language | How the application reads the resource |
| --- | --- |
| Hapanta | `--resource settings=resources/application.properties` supplies the file as bytes in `env.resources.settings`. The loader uses `std.formats.properties.Decode` and `Lookup`, checks the decimal range and enforces the canonical byte layout. |
| C and C++ | The Windows SDK resource compiler creates an `RCDATA` entry named `APPLICATION`. Each loader reads the byte range in its own executable. |
| Rust | `include_str!` embeds the file relative to the settings module. |
| Go | [The resource package](go/resources/embed.go) uses `//go:embed` and exposes the embedded string to the settings loader. |
| Java | The JDK packages the file at the root of `desk.jar`. The settings loader uses `getResourceAsStream` and `java.util.Properties`. |

All six builds use identical settings. The [staging script](../../../../cmake/StageComparison.cmake) checks each copy before the [builder](../../capture/build.hap) embeds it. Rebuild after changing a setting.

### Follow a request

The entry point in `app/` loads the settings, receives the two fixture keys and starts the listener in `api/`. The listener owns the connection lifetime. The controller checks the route, verifies the caller through `security/` and validates the input with `codec/`. The `Content-Type` field selects the decoder. After the controller returns a result, `Accept` selects the response encoder. An unsupported `Accept` stops the request before dispatch.

- **Resolve a ticket**. Follow the ticket controller into `service/workflow`, then `domain/tickets/ticket`, `repository/tickets` and `repository/events`. If an operation number already exists, the workflow rolls back both writes. The response mapper returns 409. Request 38 in the example above confirms that the ticket kept its previous revision.
- **Register a watch**. Follow `PUT /v1/watches/10` into the watch controller, `domain/watches/watch` and `service/subscriptions`. The service saves the filter for the authenticated agent on that connection. A later `POST /v1/watches/match` returns the matching IDs in numeric order. The entire path can run while the ticket service waits for H2.

### How each language expresses these boundaries

- **Hapanta** lists ten packages in [workspace.hap](hapanta/src/desk/workspace.hap). The [entry point](hapanta/src/desk/app/package.hap) imports only [desk/api](hapanta/src/desk/api/package.hap). The [controller](hapanta/src/desk/controller/package.hap) names [tickets](hapanta/src/desk/domain/tickets/package.hap) and [watches](hapanta/src/desk/domain/watches/package.hap) separately. Each exposes two modules. The ticket package also imports the parent [domain](hapanta/src/desk/domain/package.hap) for identities and failures. The [service](hapanta/src/desk/service/package.hap) coordinates these packages with the [repository](hapanta/src/desk/repository/package.hap) and [security](hapanta/src/desk/security/package.hap). The [codec](hapanta/src/desk/codec/package.hap) has no application dependencies. See [local resolution](../../../../docs/specification/06-modules.md#local-resolution) for how a nested member finds this workspace.
- **C** places headers next to their implementations. Compare the public [workflow functions](c/src/desk/service/workflow.h) with the private `save` helper in [workflow.c](c/src/desk/service/workflow.c).
- **C++** uses the `desk` namespace. The [workflow](cpp/src/desk/service/workflow.hpp) and [sessions](cpp/src/desk/service/sessions.hpp) receive references to the same database. Socket and Winsock lifetimes are scoped to the server.
- **Rust** starts from [app/main.rs](rust/src/desk/app/main.rs). The [desk module](rust/src/desk/mod.rs) exposes `serve` and `Keys` to that entry point. Its [API](rust/src/desk/api/mod.rs) uses the [controller](rust/src/desk/controller/mod.rs) to dispatch a request. The [repository](rust/src/desk/repository/mod.rs) exposes the database type and keeps query helpers private.
- **Go** uses `package main` in [app/main.go](go/src/desk/app/main.go) and one package per source directory in the existing repository module. The service defines the small interfaces it consumes. The repository implements them using the same pipe for account reads, ticket writes and events.
- **Java** starts with `desk.app.Main`. Each directory is a package under `desk`. The listener imports both public controllers from `desk.controller`. The router stays private to its package. Records carry validated forms and domain values.

## Find the same layer in each implementation

| Responsibility | Hapanta | C | C++ | Rust | Go | Java |
| --- | --- | --- | --- | --- | --- | --- |
| Application settings | [`application.properties`](hapanta/resources/application.properties) | [`application.properties`](c/resources/application.properties) | [`application.properties`](cpp/resources/application.properties) | [`application.properties`](rust/resources/application.properties) | [`application.properties`](go/resources/application.properties) | [`application.properties`](java/resources/application.properties) |
| Settings loader | [`settings.hap`](hapanta/src/desk/app/settings.hap) | [`settings.c`](c/src/desk/app/settings.c) | [`settings.cpp`](cpp/src/desk/app/settings.cpp) | [`settings.rs`](rust/src/desk/app/settings.rs) | [`settings.go`](go/src/desk/app/settings.go) | [`Settings.java`](java/src/desk/app/Settings.java) |
| Application entry | [`main.hap`](hapanta/src/desk/app/main.hap) | [`main.c`](c/src/desk/app/main.c) | [`main.cpp`](cpp/src/desk/app/main.cpp) | [`main.rs`](rust/src/desk/app/main.rs) | [`main.go`](go/src/desk/app/main.go) | [`Main.java`](java/src/desk/app/Main.java) |
| Loopback server | [`server.hap`](hapanta/src/desk/api/server.hap) | [`server.c`](c/src/desk/api/server.c) | [`server.cpp`](cpp/src/desk/api/server.cpp) | [`server.rs`](rust/src/desk/api/server.rs) | [`server.go`](go/src/desk/api/server.go) | [`Server.java`](java/src/desk/api/Server.java) |
| Route match | [`router.hap`](hapanta/src/desk/controller/router.hap) | [`router.c`](c/src/desk/controller/router.c) | [`router.cpp`](cpp/src/desk/controller/router.cpp) | [`router.rs`](rust/src/desk/controller/router.rs) | [`router.go`](go/src/desk/controller/router.go) | [`Router.java`](java/src/desk/controller/Router.java) |
| Input validation | [`request.hap`](hapanta/src/desk/controller/request.hap) | [`request.c`](c/src/desk/controller/request.c) | [`request.cpp`](cpp/src/desk/controller/request.cpp) | [`request.rs`](rust/src/desk/controller/request.rs) | [`request.go`](go/src/desk/controller/request.go) | [`Request.java`](java/src/desk/controller/Request.java) |
| Ticket controller | [`ticketController.hap`](hapanta/src/desk/controller/ticketController.hap) | [`ticket_controller.c`](c/src/desk/controller/ticket_controller.c) | [`ticket_controller.cpp`](cpp/src/desk/controller/ticket_controller.cpp) | [`ticket_controller.rs`](rust/src/desk/controller/ticket_controller.rs) | [`ticket_controller.go`](go/src/desk/controller/ticket_controller.go) | [`TicketController.java`](java/src/desk/controller/TicketController.java) |
| Watch controller | [`watchController.hap`](hapanta/src/desk/controller/watchController.hap) | [`watch_controller.c`](c/src/desk/controller/watch_controller.c) | [`watch_controller.cpp`](cpp/src/desk/controller/watch_controller.cpp) | [`watch_controller.rs`](rust/src/desk/controller/watch_controller.rs) | [`watch_controller.go`](go/src/desk/controller/watch_controller.go) | [`WatchController.java`](java/src/desk/controller/WatchController.java) |
| HTTP results | [`response.hap`](hapanta/src/desk/controller/response.hap) | [`response.c`](c/src/desk/controller/response.c) | [`response.cpp`](cpp/src/desk/controller/response.cpp) | [`response.rs`](rust/src/desk/controller/response.rs) | [`response.go`](go/src/desk/controller/response.go) | [`Response.java`](java/src/desk/controller/Response.java) |
| JSON profile | [`json.hap`](hapanta/src/desk/codec/json.hap) | [`json.h`](c/src/desk/codec/json.h) | [`json.hpp`](cpp/src/desk/codec/json.hpp) | [`json.rs`](rust/src/desk/codec/json.rs) | [`json.go`](go/src/desk/codec/json.go) | [`Json.java`](java/src/desk/codec/Json.java) |
| XML profile | [`xml.hap`](hapanta/src/desk/codec/xml.hap) | [`xml.h`](c/src/desk/codec/xml.h) | [`xml.hpp`](cpp/src/desk/codec/xml.hpp) | [`xml.rs`](rust/src/desk/codec/xml.rs) | [`xml.go`](go/src/desk/codec/xml.go) | [`Xml.java`](java/src/desk/codec/Xml.java) |
| Identity and roles | [`identity.hap`](hapanta/src/desk/domain/identity.hap) | [`identity.h`](c/src/desk/domain/identity.h) | [`identity.hpp`](cpp/src/desk/domain/identity.hpp) | [`identity.rs`](rust/src/desk/domain/identity.rs) | [`identity.go`](go/src/desk/domain/identity.go) | [`Identity.java`](java/src/desk/domain/Identity.java) |
| Ticket commands | [`command.hap`](hapanta/src/desk/domain/tickets/command.hap) | [`command.h`](c/src/desk/domain/tickets/command.h) | [`command.hpp`](cpp/src/desk/domain/tickets/command.hpp) | [`command.rs`](rust/src/desk/domain/tickets/command.rs) | [`command.go`](go/src/desk/domain/tickets/command.go) | [`Command.java`](java/src/desk/domain/tickets/Command.java) |
| Ticket policy | [`ticket.hap`](hapanta/src/desk/domain/tickets/ticket.hap) | [`ticket.c`](c/src/desk/domain/tickets/ticket.c) | [`ticket.cpp`](cpp/src/desk/domain/tickets/ticket.cpp) | [`ticket.rs`](rust/src/desk/domain/tickets/ticket.rs) | [`ticket.go`](go/src/desk/domain/tickets/ticket.go) | [`Ticket.java`](java/src/desk/domain/tickets/Ticket.java) |
| Watch filters | [`filter.hap`](hapanta/src/desk/domain/watches/filter.hap) | [`filter.h`](c/src/desk/domain/watches/filter.h) | [`filter.hpp`](cpp/src/desk/domain/watches/filter.hpp) | [`filter.rs`](rust/src/desk/domain/watches/filter.rs) | [`filter.go`](go/src/desk/domain/watches/filter.go) | [`Filter.java`](java/src/desk/domain/watches/Filter.java) |
| Watch rule | [`watch.hap`](hapanta/src/desk/domain/watches/watch.hap) | [`watch.h`](c/src/desk/domain/watches/watch.h) | [`watch.hpp`](cpp/src/desk/domain/watches/watch.hpp) | [`watch.rs`](rust/src/desk/domain/watches/watch.rs) | [`watch.go`](go/src/desk/domain/watches/watch.go) | [`Watch.java`](java/src/desk/domain/watches/Watch.java) |
| Failure types | [`failure.hap`](hapanta/src/desk/domain/failure.hap) | [`failure.h`](c/src/desk/domain/failure.h) | [`failure.hpp`](cpp/src/desk/domain/failure.hpp) | [`failure.rs`](rust/src/desk/domain/failure.rs) | [`failure.go`](go/src/desk/domain/failure.go) | [`Failure.java`](java/src/desk/domain/Failure.java) |
| Login proofs | [`credentials.hap`](hapanta/src/desk/security/credentials.hap) | [`credentials.c`](c/src/desk/security/credentials.c) | [`credentials.cpp`](cpp/src/desk/security/credentials.cpp) | [`credentials.rs`](rust/src/desk/security/credentials.rs) | [`credentials.go`](go/src/desk/security/credentials.go) | [`Credentials.java`](java/src/desk/security/Credentials.java) |
| JWT issuance and checks | [`tokens.hap`](hapanta/src/desk/security/tokens.hap) | [`tokens.c`](c/src/desk/security/tokens.c) | [`tokens.cpp`](cpp/src/desk/security/tokens.cpp) | [`tokens.rs`](rust/src/desk/security/tokens.rs) | [`tokens.go`](go/src/desk/security/tokens.go) | [`Tokens.java`](java/src/desk/security/Tokens.java) |
| Sign-in service | [`sessions.hap`](hapanta/src/desk/service/sessions.hap) | [`sessions.c`](c/src/desk/service/sessions.c) | [`sessions.cpp`](cpp/src/desk/service/sessions.cpp) | [`sessions.rs`](rust/src/desk/service/sessions.rs) | [`sessions.go`](go/src/desk/service/sessions.go) | [`Sessions.java`](java/src/desk/service/Sessions.java) |
| Ticket workflow | [`workflow.hap`](hapanta/src/desk/service/workflow.hap) | [`workflow.c`](c/src/desk/service/workflow.c) | [`workflow.cpp`](cpp/src/desk/service/workflow.cpp) | [`workflow.rs`](rust/src/desk/service/workflow.rs) | [`workflow.go`](go/src/desk/service/workflow.go) | [`Workflow.java`](java/src/desk/service/Workflow.java) |
| Subscription index | [`subscriptions.hap`](hapanta/src/desk/service/subscriptions.hap) | [`subscriptions.c`](c/src/desk/service/subscriptions.c) | [`subscriptions.cpp`](cpp/src/desk/service/subscriptions.cpp) | [`subscriptions.rs`](rust/src/desk/service/subscriptions.rs) | [`subscriptions.go`](go/src/desk/service/subscriptions.go) | [`Subscriptions.java`](java/src/desk/service/Subscriptions.java) |
| H2 channel | [`database.hap`](hapanta/src/desk/repository/database.hap) | [`database.c`](c/src/desk/repository/database.c) | [`database.cpp`](cpp/src/desk/repository/database.cpp) | [`database.rs`](rust/src/desk/repository/database.rs) | [`database.go`](go/src/desk/repository/database.go) | [`Database.java`](java/src/desk/repository/Database.java) |
| Account lookup | [`accounts.hap`](hapanta/src/desk/repository/accounts.hap) | [`accounts.c`](c/src/desk/repository/accounts.c) | [`accounts.cpp`](cpp/src/desk/repository/accounts.cpp) | [`accounts.rs`](rust/src/desk/repository/accounts.rs) | [`accounts.go`](go/src/desk/repository/accounts.go) | [`Accounts.java`](java/src/desk/repository/Accounts.java) |
| Ticket reads and writes | [`tickets.hap`](hapanta/src/desk/repository/tickets.hap) | [`tickets.c`](c/src/desk/repository/tickets.c) | [`tickets.cpp`](cpp/src/desk/repository/tickets.cpp) | [`tickets.rs`](rust/src/desk/repository/tickets.rs) | [`tickets.go`](go/src/desk/repository/tickets.go) | [`Tickets.java`](java/src/desk/repository/Tickets.java) |
| Audit event | [`events.hap`](hapanta/src/desk/repository/events.hap) | [`events.c`](c/src/desk/repository/events.c) | [`events.cpp`](cpp/src/desk/repository/events.cpp) | [`events.rs`](rust/src/desk/repository/events.rs) | [`events.go`](go/src/desk/repository/events.go) | [`Events.java`](java/src/desk/repository/Events.java) |

The base64url adapters live next to the document codecs in [C](c/src/desk/codec/base64.c), [C++](cpp/src/desk/codec/base64.cpp) and [Rust](rust/src/desk/codec/base64.rs). Hapanta, Go and Java use their standard libraries' unpadded URL encoders directly.

## Library choices

| Language | Standard facilities used by the server |
| --- | --- |
| Hapanta | `std.task.All` runs two connections. Each `std.io.WithReader` reads a bounded head through the blank line with `ReadUntil`, then reads the body with `ReadExactly`. `std.http.ParseFields` validates the ASCII field section and preserves every occurrence in order. `std.web.form.Bind` maps the resulting pairs and XML scalars to typed records. `std.formats.json.DecodeCanonicalWithin` enforces both the JSON limits and the exact wire spelling. `std.web.form.Check` validates both formats. `std.collections.map` stores watches, `std.crypto` checks signatures and `std.bytes` handles base64url. `std.http.Json` produces JSON replies. |
| C | C17 threads, mutexes, `qsort`, standard I/O, bounded formatting, string operations, numeric conversion, fixed-width integers and checked lengths. Winsock, Windows CNG and Crypt32 supply TCP, HMAC and Base64. |
| C++ | C++20 `std::async`, `std::map`, tuple keys, strings and views, streams, ranges, `from_chars`, `format`, `variant`, `visit`, containers and scoped socket ownership. The same Windows APIs supply TCP, HMAC and Base64. |
| Rust | `std::thread::scope`, `BTreeMap`, `std::net`, buffered I/O, strings, iterators, slices, numeric parsing, typed errors and formatting. Windows CNG supplies HMAC. The application implements the bounded JSON and XML profiles and unpadded base64url. |
| Go | `net/http.Server`, `ConnContext`, maps and `ServeMux` with path parameters, `encoding/json`, `encoding/xml`, `regexp`, `encoding/base64`, `encoding/hex`, `crypto/hmac` and `crypto/sha256`. |
| Java | The JDK HTTP server, a two-thread executor, connection-scoped entries in a concurrent map, URI and header accessors, records, compiled patterns, StAX XML readers, `Mac`, `MessageDigest.isEqual`, `Base64`, `HexFormat`, buffered streams and a shutdown latch. |

Each language owns the application decisions, statements and transaction boundaries. All six send typed SQL parameters over the same local pipe. Even Java uses this channel. Only the common host links the H2 driver through JDBC. This avoids giving one application a private in-process database path while the others have to cross a process boundary.

## Read the results

Each profile has a throughput and latency chart, an operation table, a format table and a replay detail page. **Ticket formats** and **Concurrent formats** show the count and median request latency for each combination of request and response type. Compare the six servers across the same row. Differences between rows also reflect the operations, sizes and errors in each group. Compare the same input across languages. Use the ticket results to inspect SQL commits, rollbacks and reads. In the live results, use **Latency by controller** to compare ticket and watch P50, P95 and P99 while both clients are active. Compare ticket P95 against the sequential profile of the same size to see how its response time changes with another client.

- **Requests per second** divides all responses by elapsed replay time. Higher is better.
- **P50, P95 and P99** measure individual completions. A pair shares a start time. Its slower completion determines elapsed time, so overlapping work is counted once.
- **Memory and size** cover the six servers. The report lists the shared JDBC host separately.

The bundle includes `http-dataset.json`. Its exchange order matches `RequestTicks` in each sample of `run.json`. Divide ticks by that series' `Hz` for seconds. Validation, the held insert and startup are outside the timed samples.

To keep idle sockets open, the [runner](../../capture/desk.hap) checks for a refresh between replays and every 16 completed requests within a replay. After ten seconds it sends the same untimed, unauthenticated summary request on every active connection. The request must return 401 and never reaches H2. `KeepAlives` in `run.json` gives the count per active connection, omitted when zero. Allow the host to finish other builds before measuring. A long pause between checks can exceed the [Windows receive limit](../../../../docs/library/guides/network/protocols.md).

The fixed clock and credentials are public test data. Keep the servers on loopback. The run measures concurrent progress on one logical CPU. It does not estimate multicore scaling or production capacity.
