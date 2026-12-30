# Expose Prometheus samples and export OpenTelemetry batches

[Library](../../README.md) · [Guides](../README.md) · [std.telemetry](../../modules.md#telemetry) · [Application packages](../../packages.md#application)

These interfaces support two collection models. A Prometheus scraper reads a snapshot from your endpoint. An OTLP exporter sends a batch to a configured collector. The codecs are pure. `std.telemetry.otlp.Export` and `std.telemetry.otlp.ExportGrpc` perform network exchanges. For Syslog and packet sampling see [Network telemetry](../network/telemetry.md).

## Render a Prometheus scrape

A family has `name`, `type`, optional `help` and ordered `samples`. The sample value may be numeric or an exact decimal string. Use `labels` for dimensions and an optional signed millisecond `timestamp`. Keep names and label sets stable. An unbounded ID, URL or exception text as a label can create a new series on every request.

```hapanta
"Keep a counter above the exact integer range of binary64" ⊨
    labels ← [⟨name: "route", value: "/jobs"⟩]
    sample ← ⟨labels: labels, value: 9007199254740993⟩
    family ← ⟨name: "calls_total", type: "counter", samples: [sample]⟩
    ⟨bytes: data⟩ ↞ std.telemetry.prometheus.Write [family]
    ⟨families: rows⟩ ↞ std.telemetry.prometheus.Parse data
    first ← ⊃ (⊃ rows[0]).samples[0]
    first.value ≡ "9007199254740993"
    data ≡ (std.telemetry.prometheus.Write rows).bytes
```

Return `data` from a metrics endpoint with `Content-Type: text/plain; version=0.0.4; charset=utf-8`. The [text format](https://prometheus.io/docs/instrumenting/exposition_formats/) uses UTF-8 and a final LF. `Write` escapes HELP text and labels, sorts label names and quotes UTF-8 names when necessary. `Parse` preserves the numeric spelling, including signed zero and special values. Keep all samples for a family together and place metadata before them. The parser rejects repeated series after label ordering, conflicting metadata and malformed escapes.

### Convert per-bucket counts

Pass finite ascending bounds and one count for each interval, including the overflow interval. `Histogram` generates cumulative `_bucket` samples, `_sum` and `_count`. It supplies `le`, including the final `+Inf` label.

```hapanta
"Accumulate exclusive bucket counts for exposition" ⊨
    bins ← ⟨name: "request_seconds", bounds: 1‿3, counts: 1‿3‿0, sum: 9⟩
    ⟨family: histogram⟩ ↞ std.telemetry.prometheus.Histogram bins
    ⟨bytes: textBytes⟩ ↞ std.telemetry.prometheus.Write [⊂ histogram]
    ∨/ b"request_seconds_bucket{le=\"3\"} 4\n" ⍷ textBytes
    ∨/ b"request_seconds_count 4\n" ⍷ textBytes
    ⟨invalid: ⟨⟩⟩ ≡ std.telemetry.prometheus.Histogram {1‿3}⌾_.counts bins
```

A classic histogram must include its total and final bucket. For a summary use `quantile` labels plus `_sum` and `_count`. The exposition codec accepts 16 MiB, at most 65536 lines of up to 65536 bytes, and at most 16384 samples per family. The histogram builder accepts up to 4096 bounds. This profile covers Prometheus text 0.0.4. It does not emit OpenMetrics exemplars or native histogram protobufs.

## Prepare an OTLP export

A batch groups up to 4096 items of one `signal` under one `resource` and instrumentation `scope`. Supply `resource` as attributes and `scope` with a name, optional version and attributes. Use boxed key/value rows for attribute names such as `service.name`. A record also works for simple names. Attribute values can be strings, flags, integers, floats, byte vectors, arrays or nested records. Attribute keys must be unique.

| Signal | Example item fields | Endpoint |
| --- | --- | --- |
| `traces` | Nonzero 16-byte `traceId` and 8-byte `spanId`, `name`, `start`, `end`, optional parent, events, links and status | `/v1/traces` |
| `logs` | `time`, `severity` from 0 to 24, `body`, `attributes` and optional trace context | `/v1/logs` |
| `metrics` | `name`, `kind` and `points`. Supported kinds are `gauge`, `sum`, `histogram`, `exponentialHistogram` and `summary` | `/v1/metrics` |

Use integer Unix nanoseconds for timestamps. [OTLP](https://opentelemetry.io/docs/specs/otlp/) JSON represents 64-bit integers as strings, trace and span IDs in hexadecimal, and byte values in base64. The binary form uses the [OpenTelemetry Protobuf schema](https://github.com/open-telemetry/opentelemetry-proto/tree/main/opentelemetry/proto).

```hapanta
"Inspect a JSON trace before giving it to the collector" ⊨
    trace ← (std.bytes.Unhex "0102030405060708090a0b0c0d0e0f10").bytes
    span ← ⟨traceId: trace, spanId: 8 ↑ trace, name: "work", start: 5, end: 9, kind: 2⟩
    resource ← [⊂ ⟨key: "service.name", value: "desk"⟩]
    batch ← ⟨signal: "traces", encoding: "json", resource: resource, scope: ⟨name: "jobs"⟩, items: [span]⟩
    ⟨request: req⟩ ↞ std.telemetry.otlp.Request batch
    req.path ≡ "/v1/traces"
    ⟨parsed: root⟩ ↞ std.formats.json.Parse req.body
    ⟨found: id⟩ ↞ root std.formats.json.Pointer "/resourceSpans/0/scopeSpans/0/spans/0/spanId"
    ⟨decoded: "0102030405060708"⟩ ≡ text std.formats.json.As id
```

`Encode` returns the serialized export request bytes. `Request` adds HTTP headers, path and optional `gzip: true` compression. The default encoding is `"protobuf"`. Metric histograms take separate, non-cumulative counts. A sum may declare `temporality: "delta"` or `"cumulative"` and `monotonic: true`. The application owns the aggregation window and measurement units.

```hapanta
"Classify a partial metrics export and a transient failure" ⊨
    point ← ⟨bounds: 1f64‿3f64, counts: 1‿3‿0, time: 12, sum: 9f64⟩
    metric ← ⟨name: "request_seconds", kind: "histogram", points: [point]⟩
    batch ← ⟨signal: "metrics", items: [metric], gzip: true⟩
    ⟨request: req⟩ ↞ std.telemetry.otlp.Request batch
    "gzip" ∊ req.headers.value
    detail ← ⟨rejected: 1, message: "quota"⟩
    ⟨response: response⟩ ↞ batch std.telemetry.otlp.Response detail
    ⟨partial: detail⟩ ≡ batch std.telemetry.otlp.Reply response
    ⟨httpError: failure⟩ ↞ batch std.telemetry.otlp.Reply {503}⌾_.status response
    failure.retry
```

Grant `exchange=https://collector.example.org:4318;ms=5000` and call `⎕ env.exchange std.telemetry.otlp.Export batch`. For a local loopback test receiver only, set `requireTls: false`. The client sends once, caps an encoded batch at 16 MiB and bounds the encoded and decoded response to 1 MiB. It accepts a single gzip response coding. No global HTTP decompression policy changes.

- `accepted` indicates success.
- `partial` carries the rejected count and message. A zero count can indicate a warning. Retrying the whole batch can duplicate accepted data.
- `httpError` retains status, body, `retry` and `retryAfter`. The retryable statuses are 429, 502, 503 and 504. Respect Retry-After and cap the queue and backoff.
- `invalid` or `limit` indicates a malformed response or exceeded budget. An indeterminate transport failure can occur after transmission.

### Export over gRPC

Grant `secure=connect:collector.example.org:4317;ms=10000`. Add `authority: "collector.example.org:4317"` to a binary batch and call `⎕ env.secure std.telemetry.otlp.ExportGrpc batch`. The client chooses TraceService, LogsService or MetricsService, calls Export over authenticated HTTP/2 and checks the final gRPC status. Use `gzip: true` for per-message compression, `timeoutMs` for a deadline in milliseconds and `metadata` for application fields. JSON is available on the HTTP route.

Successful responses have the same `accepted` and `partial` outcomes as HTTP. A `grpcError` carries `code`, `message`, `retry` and `retryAfterMs`. The last field is `¯1` when no delay was supplied. The [OTLP retry rules](https://opentelemetry.io/docs/specs/otlp/#failures) distinguish temporary overload from a hard size limit. RESOURCE_EXHAUSTED (8) is retryable only with a RetryInfo detail. A mismatch between the status detail and the trailer is invalid. The client does not retry automatically. A partial response may already have committed records.

[All three gRPC signals](../../../../library/tests/fixtures/network/rpc-stream.hap) · [Collector and retry tests](../../../../compiler/tests/app/network_rpc_stream_test.go) <!-- checkout -->

[Export fixture](../../../../library/tests/fixtures/network/observability.hap) · [Collector and coding tests](../../../../compiler/tests/app/network_observability_test.go) <!-- checkout -->
