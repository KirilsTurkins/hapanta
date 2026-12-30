# Testing, measurement and operational visibility

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#dev) · [Test suites](../guides/development/testing.md) · [Qualification](../maintainers/evolution.md#qualification) · [Performance](../maintainers/performance.md)

Use `⊨` for [tests](../../specification/26-error-handling.md#test-declarations) and [result laws](../../specification/19-laws.md). The library supplies inputs, fixtures and observations. The test runner reports assertions, source spans and exit status.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| dev.test.cases | development/testing | A | - | pure | Cases |
| dev.test.streams | development/testing | B | task.using | local | WithSource WithSink |
| dev.test.clock | development/testing | C | time.scale | local | WithTime |
| dev.test.http | development/testing | C | http.route http.grants http.fixture | local | WithServer |
| dev.test.properties | development/testing | D | math.random.sequence | pure | ForAll Shrink |
| dev.expect.checks | development/testing | D | text.show text.join text.units formats.json.write | pure | Check Equal Near Tag Snapshot All |
| dev.expect.property | development/testing | D | dev.expect.checks math.random.sequence | pure | Property |
| dev.test.selection | development/testing | D | text.fields math.random.sampling | pure | Plan |
| dev.test.execution | development/testing | D | dev.test.selection dev.expect.checks task.many task.using | local | Run |
| dev.test.summary | development/testing | D | text.join text.show | pure | Summary Require |
| dev.test.junit | development/testing | D | formats.xml.write text.show | pure | JUnit |
| dev.test.cli | development/testing | D | dev.test.execution dev.test.summary dev.test.junit app.cli.options math.number.parse formats.json.write text.units | local | Cli |
| dev.test.spy | development/testing | D | task.using | local | WithSpy |
| dev.test.poll | development/testing | D | dev.expect.checks | local | Eventually |
| dev.test.command | development/testing | D | app.process.launch dev.expect.checks | spawn | Command |
| dev.test.session | development/testing | D | app.process.pipes dev.expect.checks text.units text.join | spawn | WithSession |
| dev.test.steps | development/testing | D | dev.test.execution dev.expect.checks task.monitor text.join | local | WithSteps Step Verify |
| telemetry.log.event | application/telemetry | C | text.units text.show | pure | Event |
| telemetry.log.emit | application/telemetry | C | telemetry.log.event formats.json.write | logger | Emit |
| telemetry.metric.instrument | application/telemetry | D | text.units text.show formats.json.write | meter | Count Observe Set |
| telemetry.trace.context | application/telemetry | D | text.join text.search | pure | Parse Format |
| telemetry.trace.span | application/telemetry | D | telemetry.trace.context text.units text.show | tracer | WithSpan |
| telemetry.prometheus.text | application/telemetry | D | text.units text.words text.show text.join text.search text.fields text.edges math.number.float math.number.parse | pure | Parse Write Histogram |
| telemetry.otlp.wire | application/export/otlp | D | formats.protobuf.fields formats.json.interchange bytes.base math.number.float text.units text.show text.words text.unicode compress.gzip.codec | pure | Encode Request Reply Response |
| telemetry.otlp.export | application/export/otlp | D | telemetry.otlp.wire http.exchange io.read | exchange | Export |
| telemetry.otlp.grpc | application/export/otlp | D | telemetry.otlp.wire rpc.grpc.client text.edges | secure | ExportGrpc |
| dev.bench.measure | development/benchmarks | D | time.timer | timer | Sample |
| dev.profile.measure | development/benchmarks | D | os.process.snapshot | system | Measure |
| dev.profile.intervals | development/benchmarks | D | - | pure | Summarize |
| dev.contract.providers | development/testing | D | dev.expect.checks | pure | Verify |
| dev.mutation.classify | development/testing | D | - | pure | Run |
| dev.fixture.generate | development/generation | D | math.random.sequence | pure | Build |
| dev.fuzz.corpus | development/generation | D | math.random.sequence math.random.sampling | pure | Run |
| dev.coverage.probes | development/instrumentation | D | - | pure | Report |
| dev.memory.events | development/instrumentation | D | - | pure | Analyze |
| dev.replay.transitions | development/instrumentation | D | - | pure | Record Run |
| dev.lint.rules | development/protocols | D | text.units | pure | Check |
| dev.message.values | development/protocols | B | bytes.base formats.json.limited formats.json.unpack text.show text.units | pure | empty Key Field Default Text Integer Flag List Decode |
| dev.coordinates.values | development/protocols | B | bytes.base text.join text.search text.unicode text.units uri.parts uri.reference dev.message.values text.fields | pure | Lines BomWidth OnFirst Selection Statements Range ToScalar Apply Key Path Uri Name |
| dev.frames.values | development/protocols | B | text.fields text.join text.search text.units | pure | Extract |
| dev.frames.output | development/protocols | D | formats.json.write io.bytes text.show text.units | sink | SendBytes Send |
| dev.frames.dispatch | development/protocols | D | dev.frames.values | local | Run |
| dev.sources.output | development/protocols | D | io.text | sink | Error |
| dev.sources.walk | development/protocols | D | dev.sources.output io.fs.read io.fs.tree io.path.relative task.stream.fold text.join text.search text.units | files | Walk |
| dev.peer.values | development/testing | B | text.show text.units | pure | Width Frame |
| dev.peer.session | development/testing | D | dev.frames.values dev.expect.checks dev.test.session dev.test.steps formats.json.interchange formats.json.unpack text.search | spawn | Run |
| dev.peer.dispatch | development/testing | D | dev.test.cli io.bytes time.timer | timer | Cli |
| dev.semver.versions | development/release/versions | D | text.units text.search text.fields text.join | pure | Parse Compare |
| dev.spdx.licenses | development/release/licenses | D | text.units text.words text.search text.fields text.edges text.join | pure | Parse Package |
| dev.sbom.inventory | development/release/inventory | D | dev.spdx.licenses text.units text.join formats.json.write | pure | CycloneDX |
| dev.test.api | development/testing | D | web.server.policy formats.json.canonical web.form.bind | local | WithGateway |
| dev.test.store | development/testing | D | storage.db.schema | local | WithDatabase |
| dev.test.jobs | development/testing | D | app.jobs.work storage.db.schema | local | WithQueue |
| dev.test.window | development/testing | D | ui.desktop.app text.clusters text.join text.units text.search text.layout.runs text.layout.breaks text.layout.lines text.segment.words text.words text.bidi.operations text.segment.sentences | local | WithWindow |
| dev.test.page | development/testing | D | dev.test.api web.site.screen | local | WithBrowser |

## Test plans and reports

The [testing guide](../guides/development/testing.md) covers the options, input shapes and runnable examples.

| Step | Contract |
| --- | --- |
| [Check a result](../guides/development/testing.md#choose-a-check) | `std.dev.expect` produces `⟨ok, checks, errors, message⟩`. A malformed assertion or test reply is an error. `All` sums nested counts and retains failing labels. `Require` bridges a flag, check or report to a named assertion. |
| [Plan and run](../guides/development/testing.md#select-and-run-cases) | `Plan` validates every declaration, expands rows, rejects duplicate names, filters, orders and shards. `Run` executes the selection once under a cooperative deadline. Return `invalid` for unusable settings or an empty run. A list can be empty. |
| [Manage a fixture](../guides/development/testing.md#set-up-and-release-each-case) | Open once for each started case. Revoke borrowed access before unconditional release. Keep setup and teardown errors distinct from failed expectations. |
| [Publish results](../guides/development/testing.md#reports-and-ci) | `Summary` returns text. `JUnit` returns UTF-8 bytes. `Cli` accepts arguments and returns a status and two byte streams. The application owns the output grants. |
| [Check interactions](../guides/development/testing.md#spy-on-a-dependency) | `WithSpy` lends a serialized operation. Each call consumes one trace event in addition to acquisition and release. `Eventually` polls only the supplied observation and can require consecutive successes. |
| [Replay a property](../guides/development/testing.md#properties-and-counterexamples) | `Property` returns one check with diagnostics. Use `ForAll` for the first failing input and `Shrink` for the reduction steps and minimality flag. See the [property tests](../../../library/tests/cases/development/property-tests.hap). |
| [Drive a child](../guides/development/testing.md#system-tests) | `Command` uses one granted program. It checks status and both output streams exactly. A process setup failure is an error. |

## Example · Check incoming trace context

A downstream operation should see the recognized trace field only. Keep absent input distinct from malformed input.

```hapanta
"Only the trace context crosses the boundary" ⊨
    value ← "00-0123456789abcdef0123456789abcdef-0123456789abcdef-01"
    headers ← ⟨traceparent: value, notes: "local"⟩
    ⟨context: context⟩ ↞ std.telemetry.trace.Parse headers
    (std.telemetry.trace.Format context) ≡ ⟨traceparent: value⟩
    (std.telemetry.trace.Parse ⟨⟩) ≡ ⟨absent: ⟨⟩⟩
    (std.telemetry.trace.Parse "truncated") ≡ ⟨malformed: ⟨⟩⟩
```

Use these results to test the caller's policy for starting a new trace or recording a rejected header. The [observation fixtures](../../../library/tests/cases/application/telemetry.hap) also check label sets and metric units.

## Testing the same program in different environments

| Operation on `std.dev.test` | Contract |
| --- | --- |
| `Cases ⟨items,check⟩` | Positional vector of scalar cases and a pure predicate on one case → positional vector of zero-based failing indices in order. Evaluate all cases unless a contract fault occurs. Empty input yields no failures. Use `⊨` to assert the intended count. |
| `⎕ WithSource ⟨events,run⟩` | Supply a scoped source with a script of `item`, `end` or `readFailed` replies. Require exactly one final end or failure. Record each provider pull once, including the first terminal pull. Repeating an end or failure reuses the saved reply. Never contact an external source. |
| `⎕ WithSink ⟨capacity,run⟩` | Supply a scoped byte sink. Record confirmed bytes and flush calls. The first write crossing capacity accepts exactly the remaining prefix and reports a write failure. Permit zero capacity. |
| `⎕ WithTime ⟨start,run⟩` | Supply a wall clock starting at the given instant and a deterministic timer. Use `advance` with a duration to move the timer. Use `jump` with an instant to set the wall clock or a signed duration to adjust it atomically. Both clocks retain arbitrary-precision nanoseconds. Only the timer advances on sleep. A blocked group under a logical deadline can expire without waiting for wall time. |
| `⎕ WithServer ⟨routes,grants,run⟩` | Use the same route validation, grant check and request/response shapes as a service. Supply a bounded in-process client. Each boxed grant opens exactly once for this fixture, so one vector can contain text and record grants. Record ordered requests, matched routes and status outcomes. No listening socket or production identity. Invalid routes return `invalidRoutes` before running. |

Each fixture supplies one borrowed port or a record of such ports to the request builder `run`. On ordinary completion return `⟨observed: ⟨reply,trace⟩⟩`. The trace is an owned positional vector of fixture-specific event records with monotone sequence numbers starting at zero. It records release before returning and never includes a live handle. Require a trace budget and a test-run deadline. If the harness hits either bound, the test fails explicitly. Faults retain their original source site. Local fixtures remove their own need for external grants. A callback still needs whatever it independently uses.

Run the same behavioral suite against the in-memory and production implementations. A real network and database also need independent transport, isolation, recovery and load qualification. A fake cannot prove crash durability or keyboard accessibility.

## Application fixtures

Each runner takes a description and a `run` callback. The callback receives only the declared test ports. The same `observed` and release rules apply. Compose fixtures by nesting scopes when one story spans a gateway, a database and a worker. A local fixture never binds an external port, opens a live user profile or issues a production credential.

For `WithGateway` and `WithBrowser` supply `routes` and optional `policies` at the top level, or pass a `service`. A `bind` verb can construct the service from the fixture's identity capability. All three forms use the [live service planner](backend.md#host-an-application). Both fixtures return `invalidRoutes` before calling `run` on configuration errors.

For `WithWindow` pass `⟨program,events⟩` to replay an ordered script and inspect the final snapshot. An empty script observes the initial draw. Pass `⟨program,run⟩` to borrow `send` and `inspect` and check intermediate model, view and focus changes. Those operations expire when the callback returns. The [window tests](../../../library/tests/cases/ui/window.hap) include serial updates, two-window redraws and completion after cancellation. A [loaded row](../../../library/tests/cases/ui/rows.hap) returned by `send ⟨key: "orders", row: 0⟩` includes the key, columns, cells, selection flag and reader `caption`. An unloaded row returns `⟨unloaded: index⟩` without formatting any cells.

Each node reports the accessible `label` separately from the desktop `caption`. For example, a progress caption adds the percentage and a button caption includes its local shortcut. The `accelerator` stays unchanged for scripted input. The `face` record describes the label's semantic `role`, `bold` weight and reference `size` at a body size of 16. The inherited `fontSize` and device scale determine the final glyph measurements. See the [type and caption tests](../../../library/tests/cases/ui/typography.hap).

| Operation on `std.dev.test` | Exercise | Observe |
| --- | --- | --- |
| `WithGateway` | Feed an actual service plan through route binding, limits, authorization, body validation and response handling. Freeze the clock or simulate a disconnect. | Ordered admission, handler starts, response commitment, selected public headers, status, cancellation and drain |
| `WithDatabase` | Install a schema and typed rows in isolation. Interleave readers and writers. Script pre-commit abort, loss of a successful acknowledgement, unavailability and an incompatible schema. | Snapshots, conditional update outcomes, transaction boundaries, receipts, pending outbox and cleanup |
| `WithQueue` | Advance scheduled time, expire a lease, redeliver and crash immediately after an effect. | Claims, fencing decisions, attempts, acknowledgements, quarantine and authorized replay |
| `WithWindow` | Draw the real program into a semantic tree. Deliver keyboard, edit, selection, resize, close and delayed completion events by stable key. | Accessible roles and labels, selection, focus, model transitions, work descriptions and joined tasks |
| `WithBrowser` | Visit page routes and submit forms with scripts absent. Exercise invalid tokens, stale sessions and refresh. | Links, labels, form targets, escaped output, issue association, redirects and request count |

The release suite must also hit the [real distribution](../maintainers/distribution.md#proof-before-a-starter-can-ship). A semantic tree can catch a missing label. It cannot certify a native screen reader. A transaction fixture can rehearse a lost reply. It cannot certify disk recovery.

## Logging and telemetry

[Prometheus and OTLP](../guides/application/observability.md) accept completed observations independently of a clock or logging sink. A scrape preserves distinct series and exact decimal spellings. Only the OTLP exporter needs a collector exchange. It distinguishes full acceptance, partial results and retryable transport statuses without automatic retransmission.

`std.telemetry.log.Event ⟨level,name,fields⟩` builds a pure value. Use a documented severity, stable event name and explicit record of permitted scalar fields. Use `"debug"`, `"info"`, `"warning"` and `"error"` initially. Reject invalid levels as a caller error. Avoid any automatic traversal of the caller's data. Do not read a clock, sample a random ID or format secrets. A field that cannot be disclosed must be withheld before construction.

`⎕ logger std.telemetry.log.Emit event` validates and encodes a single JSON record. The local sink writes one line to standard error. An encoded record of more than 16,384 bytes returns `⟨dropped: "bytes"⟩` before writing. Otherwise `accepted` means the sink accepted the line and `unavailable` signals a write failure. An audit entry that must commit with a business transaction belongs in its transactional contract. Logging failure cannot silently repeat that transaction.

`⎕ meter std.telemetry.metric.Count sample` adds the nonnegative `value` of `⟨name, unit, value, labels⟩` to a counter. Omit `labels` for an unlabeled metric. `Observe` records an observation in a declared unit. `Set` replaces a gauge. A metric identity fixes its name, unit, kind and allowed label keys. The local meter accepts up to 256 metric names and 256 distinct label combinations per metric. Use only `component`, `method`, `outcome`, `region`, `operation`, `status` and `kind` as label keys. Request IDs, raw paths and subject IDs cannot be metric labels. Return acceptance, rejection or unavailability explicitly.

`std.telemetry.trace.Parse headers` validates an incoming trace context and reports a valid context, absence or malformed input. `std.telemetry.trace.Format context` emits only allowed propagation fields. `⎕ tracer std.telemetry.trace.WithSpan ⟨parent,name,run⟩` lends a child context and ends its span once on success, failure or cancellation. A collector outage cannot change the business result. The application still observes local drop counts and diagnostics.

`⎕ timer std.dev.bench.Sample ⟨count,work⟩` takes a nonnegative ℤ length. A request runs once per repetition. A verb receives the zero-based iteration index and can return a value or one request. The result is a vector of durations in call order, including a typed empty vector for zero repetitions. A timer read failure returns `unavailable` and stops the loop. Completed effects are never retried.

| Area | What belongs in the shared contract | What stays in a provider |
| --- | --- | --- |
| `std.telemetry.metric` | Distinguish monotone increments, current gauges and observations. Fix unit, attribute cardinality limits and invalid sample policy. | Histograms, aggregation interval, retention and export backend |
| `std.telemetry.trace` | Validate propagation fields. Explicit parent, scope, cancellation and finally-ended span. Drop sensitive attributes. | Sampling, storage, collector endpoints and vendor formats |
| `std.dev.bench` | Monotonic durations, input size, repetitions, warm-up, validation, distribution, units and receipt metadata | Profilers, instruction counters, dashboards and CI thresholds |

Use [W3C trace context](https://www.w3.org/TR/trace-context/) and [OpenTelemetry's trace API](https://opentelemetry.io/docs/specs/otel/trace/api/) when shaping interoperable adapters. Inbound trace data is untrusted metadata. It grants no permissions and must be size-limited.

## Developer tools

[Examples](../guides/development/tools.md#exercise-a-target) use the same test runner as assertions. Probes, allocation events, mutants and recorded inputs come from the caller. The library never rewrites source files or intercepts host requests.

| Call under `std.dev` | Input and result |
| --- | --- |
| `fixture.Build` | Supply integer `seed` in 1…2147483646 and nonnegative `start,count` with sum at most 32767. `i Generate stream` receives the absolute index and its own version 1 substream. Returns boxed `items` or `invalid`. |
| `fuzz.Run` | Use the same seed and count bounds starting at zero. Supply `generate`, `mutate` and `target`. Generate on even iterations and whenever the corpus is empty. Otherwise call `input Mutate stream` on a uniformly selected corpus entry using the remainder of that iteration's stream. The target returns a flag `ok` and text vector `hits`. The first failure returns `failed` with seed, index, input and hits. A successful input joins the boxed corpus only when it adds a probe. `passed` contains the corpus and distinct hits. |
| `provider contract.Verify examples` | Each example has a name, request and expected reply. The pure provider takes the request. Exact comparisons return one combined assertion with failing labels. An empty suite is an error. Box rows or individual request and expected values when their forms vary. |
| `mutation.Run` | Supply `original`, vector `mutants` and unary `check` accepting either version. Failed or erroneous original checks return `baseline`. Otherwise the report partitions zero-based mutant indices into `killed`, `survived` and `errors`. A malformed reply counts as an error. |
| `sites coverage.Report hits` | Each site has a unique nonempty text ID `id` and a `kind` of statement, branch or function. Register each branch outcome separately. Supply executed IDs in a text vector, including repetitions. The report preserves site order and counts covered and total sites per kind. Unknown probes, kinds and duplicate IDs are invalid. |
| `memory.Analyze events` | Each allocation has kind `allocate`, a live-unique text ID, nonempty site and nonnegative byte count. A `free` uses that ID. Returns allocation count, cumulative allocated bytes, retained and peak live bytes and the outstanding allocations with original indices. The first unmatched release, duplicate live ID or invalid event returns its zero-based index. |
| `profile.Summarize samples` | Group nonnegative elapsed and CPU nanoseconds, allocations and bytes by nonempty label in first-seen order. Each row contributes one call. Use disjoint intervals to avoid double counting. |
| `⎕ machine profile.Measure options` | Requires `system`. Supply `count` from 0 to 32767 and `work` as for `bench.Sample`. Each sample records process CPU nanoseconds, signed private and resident byte deltas and process peak resident bytes. Other threads contribute. An unavailable snapshot stops execution without retrying work. |
| `step replay.Record spec` and `step replay.Run tape` | Start at `initial` and apply the pure dyad `state Step input` to each item of `inputs`. Record every input and resulting state. Replay recomputes each state and returns `replayed` with the final state or `diverged` with the first differing index, expected and actual states. Include environmental observations explicitly in the inputs. |
| `rules lint.Check snapshot` | Supply unique nonempty rule codes with unary `run` callbacks and a snapshot containing `text` and any analysis data. Each rule returns a vector of diagnostics with nonempty message, zero-based scalar offset and nonnegative width. Findings preserve rule and callback order. An out-of-range span invalidates the run. |
| `semver.Parse` and `left semver.Compare right` | Parse complete [SemVer 2.0.0](https://semver.org/spec/v2.0.0.html) text into a tagged version with exact major, minor and patch numbers and prerelease and build identifier vectors. Compare two parsed versions to get ¯1, 0 or 1. Ignore build metadata. |
| `spdx.Parse` and `spdx.Package` | Parse [SPDX expression syntax](https://spdx.github.io/spdx-spec/v2.3.1/SPDX-license-expressions/) to postfix tokens, preserving attached plus signs. Accept at most 4096 ASCII bytes and 64 nested groups. The caller checks identifiers against its chosen license and exception lists. Package takes a local SPDXRef id, name, version and license and returns package metadata with a `spdxId` field. |
| `sbom.CycloneDX components` | Return [CycloneDX 1.5 JSON](https://cyclonedx.org/docs/1.5/json/) bytes in `encoded` or `invalid`. Supply library components with unique nonempty text id, name, version, license expression and a text vector `dependsOn`. Dependencies must be distinct known IDs other than the component itself. Order follows the input. No file scan, network lookup or registry validation occurs. |

## Tools are separate clients

The test runner, package resolver, language server, formatter, documentation generator, profiler and application launcher consume the same published interfaces. No application needs to link them to use a result form or run a test fixture. Doc examples need an edition, required facilities and expected observations. The package graph for development tools and test kits must stay out of a production build unless the program explicitly uses their public functionality.
