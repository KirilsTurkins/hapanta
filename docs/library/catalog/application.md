# Application services, persistence and work

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#app) · [Starters](../../guides/starters/README.md) · [Bundled engines](../maintainers/distribution.md) · [Backend update](../../guides/starters/README.md#follow-an-update) · [Forms in a UI](interfaces.md#editing-and-feedback) · [Lower-level SQL](services.md#sql-sessions)

The application is the composition point. An HTTP server can use the database without loading a queue. A scheduled worker can use the queue without a server. A form can run over one edit or a batch in pure code. The database, workers and pipelines share a rule about failure. **Report what is known to have committed. Keep uncertainty visible.**

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| app.resilience.breaker | application/admission | D | - | pure | Create Enter Leave |
| app.resilience.retry | application/admission | D | - | scope | Retry |
| app.ratelimit.operations | application/admission | D | - | pure | Create Take |
| app.pool.borrow | application/admission | D | task.monitor task.using | scope | With |
| app.cache.load | application/caching | D | collections.cache.eviction | scope | Aside |
| app.feature.operations | application/registry | D | text.units bytes.hash.operations | pure | Enabled |
| app.discovery.operations | application/registry | D | - | pure | Create Register Remove Resolve |
| app.schedule.operations | application/scheduling | D | calendar.days text.words text.search text.units text.fields text.join text.unicode | pure | Cron Next |
| app.outbox.transaction | application/jobs | D | app.jobs.outbox | database | Publish |
| app.workflow.transaction | application/workflows | D | storage.db.once | database | Run |
| app.idempotency.transaction | storage/relational | D | storage.db.once | database | Request |
| app.host | application/startup | D | - | scope | Supervise |
| app.health | application/startup | D | - | pure | Healthy Unready |
| app.wait | application/startup | D | - | lifecycle | AwaitStop |
| web.form.rules | web/forms | D | text.units text.join | pure | Required Range Rule |
| web.form.check | web/forms | D | web.form.rules | pure | Check |
| web.form.bind | web/forms | D | math.number.parse calendar.wire | pure | Bind |
| web.form.length | web/forms | D | web.form.rules text.clusters | pure | Length |
| web.form.input | web/forms | D | web.form.rules | pure | OneOf EqualTo |
| storage.db.schema | storage/relational | D | text.join | pure | Table Index Relation Schema |
| storage.db.query | storage/relational | D | storage.db.schema | pure | Equal Between Order Page |
| storage.db.read | storage/relational | D | storage.db.schema storage.sql.session | database | Find |
| storage.db.list | storage/relational | D | storage.db.query storage.sql.rows | database | Select |
| storage.db.write | storage/relational | D | storage.db.schema storage.sql.exec | database | Insert Replace Remove |
| storage.db.once | storage/relational | D | storage.db.schema storage.sql.transaction | database | Once Outcome |
| storage.db.change | storage/relational | D | storage.db.schema storage.sql.transaction | migrate | Plan Migrate |
| storage.db.backup | storage/relational | D | storage.db.schema | migrate | Backup Restore |
| app.jobs.work | application/jobs | D | time.scale | pure | Task Every |
| app.jobs.write | application/jobs | D | app.jobs.work | queue | Enqueue |
| app.jobs.outbox | application/jobs | D | app.jobs.work storage.sql.transaction | database | EnqueueIn |
| app.jobs.run | application/jobs | D | app.jobs.work | queue | Run |
| app.jobs.manage | application/jobs | D | app.jobs.work | operator | Inspect Replay |
| data.pipeline.plan | data/pipeline | D | - | pure | Stage |
| data.pipeline.csv | data/pipeline | D | formats.csv.incremental task.stream.views | pure | Csv |
| data.pipeline.run | data/pipeline | D | data.pipeline.plan task.stream.pull task.many | scope | Run |
| data.pipeline.load | data/pipeline | D | data.pipeline.plan storage.sql.transaction | database | Load |

## Application lifetime

Use a single `Run` for a single component. `⎕ std.app.Supervise ⟨parts,drain⟩` coordinates a vector of named, required, long-lived request descriptions. Each part is `⟨name,work⟩` with a distinct name. The host supplies a child lifetime to every part, collects its readiness signal and owns cancellation. Preflight every part before the first start. A failure during startup stops and joins the started subset. Tear down in reverse dependency order. A dependent resource outlives every child borrowing it.

- `std.app.Healthy summary` and `std.app.Unready reason` construct small public readiness values. No active probe or I/O. Keep diagnostic detail separate. A running process can be alive while it is unready to accept traffic.
- `⎕ lifecycle std.app.AwaitStop ⟨⟩` waits for the host stop signal. Subsequent waits observe the same stop. Code can use this in a custom long-running part. Built-in runners already cooperate with their child lifetime.
- On stop or an unexpected return, withdraw readiness, stop intake and drain within a positive duration. Then request cancellation and join all children. A deadline does not release a live borrow. Return `stopped` with ordered terminal reports or `failed` with the first observed cause, per-part outcomes and cleanup failures. Preserve all uncertain work IDs.
- The supervisor owns no automatic restart policy. A failed component may have performed writes. A deliberate restart needs new resources and any required reconciliation.

## Forms and validation

`std.web.form.Required field`, `field std.web.form.Range ⟨low,high⟩` and `std.web.form.Rule ⟨field,code,test⟩` produce inspectable rule values. Use dotted text such as `"order.id"` or a direct view such as `_.order.id`. Both produce the same path. A view with an index fails when constructing the rule. Required rejects a missing field, empty text, an empty vector, an empty record or a form. It accepts zero and false.

Range requires comparable finite endpoints in ascending order. It includes both endpoints by default. Set either `includeLow` or `includeHigh` to false to exclude that endpoint. For example, `"hour" std.web.form.Range ⟨low: 0, high: 24, includeHigh: false⟩` admits exact integers from 0 through 23. A different width, an array, NaN or an infinity fails the check. A custom test is a total pure flag verb over the bound record. Use it for relationships such as matching two extents. It cannot perform a lookup.

```hapanta
Nonnegative edit ← ∧/ edit.units ≥ 0
rules ← [
    (std.web.form.Required "id") ⋄
    (std.web.form.Rule ⟨field: "units", code: "negative", test: Nonnegative⟩)
]
Validate edit ← rules std.web.form.Check edit

"Report missing and negative fields together" ⊨
    ok ← ⟨id: "A", units: 0‿3⟩
    (Validate ok) ≡ ⟨valid: ok⟩
    ⟨invalid: issues⟩ ↞ Validate ⟨id: "", units: 2‿¯1⟩
    issues.field ≡ "id"‿"units"
    issues.code ≡ "required"‿"negative"
```

`Check` returns `⟨valid: original⟩` or `⟨invalid: issues⟩` with a bounded vector of `⟨field,code⟩` in declaration order. Missing fields skip every rule except `Required`. A present field can fail several rules. Checking stops at the 128th failure. An empty rule list accepts the record. `OneOf` uses the exact scalar type of its choices. An empty choice vector rejects every present value. For `EqualTo`, the other path must exist whenever the first field exists. Check that the rules name the intended fields when writing the form. A collection of issues stays data. The UI can associate issues with controls, the CLI can print paths, and an API can translate approved codes. Do not copy secret input into messages. Apply the same rules again at the service. Permission and current-state invariants belong at the point of mutation.

### Bind request fields

Pass the ordered pairs from [`std.uri.ParseQuery` or `ParseForm`](formats.md) to `target std.web.form.Bind pairs`. Bound the raw request size before parsing. The target is a closed record form. Use a scalar field for exactly one occurrence and a vector field for repeated values in input order. An absent vector is empty if its shape permits zero. Using an unsupported field form or an array of rank above one is a programming fault.

```hapanta
search ← ⟨q: text, tag: text[tag:·], limit: u8, preview: flag⟩
Read raw ←
    ⟨pairs: pairs⟩ ↞ std.uri.ParseQuery raw
    ⟨valid: request⟩ ↞ search std.web.form.Bind pairs
    rules ← [
        ("q" std.web.form.Length ⟨minimum: 1, maximum: 64, unit: "graphemes"⟩) ⋄
        ("limit" std.web.form.Range ⟨low: 1u8, high: 100u8⟩)
    ]
    rules std.web.form.Check request

"Repeated filters and a bare flag have distinct types" ⊨
    ⟨valid: x⟩ ↞ Read "q=tea&tag=a&limit=5&preview&tag=b"
    x.tag ≡ ("a"‿"b")@[tag]
    x.preview
    (Read "q=&limit=5&preview=false") ≡ ⟨invalid: [⟨field: "q", code: "length"⟩]⟩
```

| Field form | Accepted input |
| --- | --- |
| `text` | Decoded text, including an explicit empty assignment. |
| `flag` | `true`, `false`, or a bare query name for true. A form parser gives a bare name an empty value. |
| Integer or floating form supported by `std.math.number.Parse` | Whole input accepted at the requested width. Overflow is a field issue. |
| `std.calendar.date` | A valid Gregorian date in `YYYY-MM-DD` form. |

A successful bind yields `⟨valid: data⟩`. On failure it returns `⟨invalid: issues⟩` with at most one issue per field, capped at 128. Unknown keys fail the entire binding with `field: ""` and `code: "unknown"`. No submitted name or value appears in an issue. Missing or repeated scalars yield `required` or `duplicate`. A bare non-flag yields `value`. Conversion failures yield `number`, `flag` or `date`. A vector length mismatch yields `shape`. Constraints spanning fields are checked on the complete record and can produce a record-wide `shape` issue. Binding never returns a partially populated record.

Use `field std.web.form.Length ⟨minimum,maximum,unit⟩` for inclusive bounds in `"items"` on vectors or `"graphemes"`, `"scalars"` or UTF-8 `"bytes"` on text. Use `field std.web.form.OneOf choices` for a vector of permitted scalar values, and `field std.web.form.EqualTo other` for exact equality with another path. A missing comparison field fails a present confirmation. The codes are `length`, `oneOf` and `equalTo`. Pair each rule with `Required` when the field itself must be present.

## Records, relations and queries

```hapanta fragment
plans ← std.storage.db.Table ⟨name: "plans", row: here.domain.plan, key: _.id⟩
byVersion ← plans std.storage.db.Index ⟨name: "version", fields: [_.version], unique: 0⟩
```

[Schema binding](../../../library/packages/storage/relational/schema.hap) runs entirely in Hapanta before any database is opened. A row is a closed record form with a total scalar key or a declared composite key. Table and index names contain 1 through 63 ASCII letters, digits or underscores. Keys and indexes use 1 through 16 distinct orderable fields. A direct field view and its dotted name identify the same field. A schema admits up to 256 tables, with up to 128 orderable scalar columns per table.

`std.storage.db.Schema` checks the referenced definitions against the supplied tables, resolves indexes and foreign keys, and seals the result. Each dependency level is sorted by table name. Self-references stay local to the table. A cycle spanning several tables gives `cyclicRelations` during planning. A schema with no application tables can still install the queue and receipt tables.

Persistent keys are immutable. Declare exact storage codecs for integers, decimals, time, optional fields, alternatives and arrays. Preserve rank, named dimensions, extents including zero, and record boundaries. An array-valued cell is a single value until the schema explicitly normalizes it to children. Cross-row comparability and indexes require an admitted stable representation. Reject unsupported forms during planning.

| Operation | Meaning |
| --- | --- |
| `table std.storage.db.Index ⟨name,fields,unique⟩` | Nonempty ordered fields, explicit uniqueness and equality consistent with the admitted codecs. |
| `std.storage.db.Relation ⟨from,to,onDelete⟩` | Typed foreign key with matching field forms and a declared action. Reject accidental cascades and dangling references. |
| `std.storage.db.Schema ⟨version,tables,indexes,relations⟩` | Validate stable identities, field paths and external dependencies. A schema has one ordered history. |
| `field std.storage.db.Equal value`, `field std.storage.db.Between ⟨low,high⟩` | Parameterized pure predicates. Between includes endpoints. Optional fields require an explicit presence policy. |
| `std.storage.db.Order fields` | Supply field paths or `⟨field,direction⟩` rules. The default is `"asc"`. `"desc"` reverses one term. Duplicate fields are rejected. [Query planning](../../../library/packages/storage/relational/query.hap) appends missing primary-key terms in ascending order, with up to 16 terms in all. |
| `std.storage.db.Page ⟨size,after⟩` | Choose 1 through 1,000 rows. Start with unit or `⟨start: ⟨⟩⟩`, then pass the previous `next`. A changed query, order, pool or unrelated handle gives `invalidCursor`. A write to the same store invalidates that page with `staleCursor`. |

These descriptions allow a driver to project, filter and page before copying rows into an array. A general Hapanta verb stays on the application side unless equivalence can be proved. The typed query surface never accepts interpolated identifiers or silently executes an unrestricted scan to emulate an unsupported predicate. Use [scoped SQL](services.md#sql-sessions) for more complex joins. Arrays can use [ordinary table operations](arrays.md) after materialization.

## Read and change data

The left argument of each request below is a restricted database session or a borrowed transaction. Bind every identifier through the selected schema. A scoped transaction cannot escape to a background job.

| Request on `std.storage.db` | Contract |
| --- | --- |
| `Find ⟨table,key⟩` | `found` with one owned snapshot, `absent` with the requested key, or a store failure. No synthetic default row. |
| `Select ⟨table,where,order,page⟩` | A bounded page of rows and a next position or end. The query declares snapshot semantics. A position alone cannot preserve a snapshot across writes. |
| `Insert ⟨table,value⟩` | Create once. Return `inserted` with the row or `conflict` with the table name. Never silently replace. |
| `Replace ⟨table,key,field,expected,value⟩` | Compare and replace atomically. Reject key changes. `changed` carries false on absence or mismatch. Require monotonically advancing, never-reused revisions for concurrent editing. |
| `Remove ⟨table,key,field,expected⟩` | Conditional deletion with the same comparison and `changed` result. A reused user-facing key needs a distinct generation. |

`Find`, `Replace` and `Remove` take a scalar for a single key field. A composite key is a record containing exactly its selected leaves, including their nesting. For example, `key: [_.owner.code ⋄ _.id]` takes `⟨owner: ⟨code: "α"⟩, id: 8⟩`. Missing, extra or mistyped leaves return `invalidKey`. An absent lookup returns that same public key. The storage engine keeps full paths in its internal index.

Separate constraint failure, unavailable store, known rollback, conflict and uncertain commit. Within a transaction a successful statement is **provisional**. Prevent duplicate writes by leaving the final commit to the outer operation.

## Receipts for retryable writes

`⎕ db std.storage.db.Once ⟨owner,operation,key,input,run⟩` groups one application mutation and its receipt. A verified owner includes tenant and subject. The operation includes resource and contract revision. A key of 1 through 256 UTF-8 bytes identifies one intended action. Compare the canonical typed input, including array shape, against the originally admitted value. The standard policy retains a recorded response for 24 hours and allows 1,000 live receipts per owner. The stored identity covers the full owner and operation, including resource coordinates. Do not use this mechanism to disclose a previous response to a caller who has since lost access.

1. Within one database transaction, arbitrate the unique receipt identity. A committed match returns the recorded reply without calling `run`. Reusing the key with other input yields `keyConflict`. Concurrent deliveries wait within bounds or observe `pending`. They cannot both publish a result.
2. On the first attempt perform `run` with a borrowed transaction. `⟨commit: answer⟩` requests atomic persistence of the writes, any outbox entries and the response. Acknowledged commit yields the unwrapped `answer`. Any other declared application reply rolls back and is forwarded after confirmed rollback. Aborted attempts do not reserve a success receipt. Exclude network calls, independent transactions and nontransactional side effects from the callback.
3. On uncertain commit return `indeterminate` with the receipt identity. `⎕ db std.storage.db.Outcome ⟨owner,operation,key⟩` reconciles it using the authoritative store. Distinguish `recorded` with the reply, `pending`, confirmed `aborted`, `unknown` and `unavailable`. A missing row on a replica or an expired record cannot prove rollback. A new intention always receives a new key. Reuse an existing key only for the same verified input within its guarantee window.

Bound the reply size. For large writes store a stable result reference with a declared reconstruction policy. A receipt cannot guarantee delivery of an email, message or external payment. Use a committed outbox and a separately idempotent recipient.

## Schema changes and recovery

The operator receives a separate migration capability. `⎕ admin std.storage.db.Plan schema` inspects the actual history and produces an ordered plan with checksums, lock requirements, destructive steps, expected current identity and rollback or restore instructions. It writes nothing. A rename is explicit. Never infer one from a drop and an addition.

`Migrate` takes an approved plan under an exclusive migration lock. Recheck history, identity and provider capabilities. Refuse concurrent drift, missing backups for destructive changes and an unapproved non-atomic step. Record completion durably. A restart can distinguish completed, interrupted and untouched steps. Use expand, backfill, switch and contract across releases when old clients must coexist. A running service verifies compatibility before readiness. It never silently migrates.

`Backup` produces a consistent, access-controlled snapshot and manifest. `Restore` targets an isolated destination, verifies integrity, schema, constraints and application invariants and requires explicit activation. Qualify interrupted backup, a failed migration, a stale plan and a restore followed by replay. A database and its outbox recover together. Compare external delivery records before resuming consumers.

The [embedded engine](../guides/storage/recovery.md) enforces foreign keys during writes, admits one writer at a time and publishes a flushed commit through alternating headers. Backup reads a stable image. The PostgreSQL profile maps the same receipt and conditional update laws onto [documented isolation behavior](https://www.postgresql.org/docs/current/transaction-iso.html). Serialization failures and lock contention are observable. The operator supplies a PostgreSQL service. The wire client, schema integration and conformance tests ship in the distribution.

## Jobs, schedules and the outbox

`std.app.jobs.Task ⟨name,version,payload,run⟩` binds a stable task identity and closed input form to a handler. Queue entries contain data and version, never code or live handles. `task std.app.jobs.Every ⟨period,anchor,missed⟩` defines positive elapsed intervals from an instant with an explicit skip, coalesce or bounded catch-up policy. A unique scheduled occurrence is keyed by task and nominal instant. Persist progress across restarts. A local calendar schedule requires a separate time-zone contract.

| Request | Responsibility |
| --- | --- |
| `⎕ producer std.app.jobs.Enqueue item` | Persist one bounded `⟨task,key,payload⟩`. Return `enqueued` with an ID or a conflict, known rejection or uncertain acknowledgement. Deduplicate within the declared retention policy. |
| `⎕ tx std.app.jobs.EnqueueIn item` | Stage a versioned item inside the caller's transaction. No worker can observe it before commit. Fail preflight if the database and queue cannot participate in the same outbox. |
| `⎕ queue std.app.jobs.Run ⟨tasks,limit,lease,attempts⟩` | Claim due jobs atomically with bounded parallelism. Renew only a live lease. Require its fencing token for completion. Cancel work on loss. Return a drain report on stop. |
| `⎕ operator std.app.jobs.Inspect filter` | Read a redacted page in ascending job id order. Filter by `name` or `state`. The default `limit` is 100. Outside 1 through 1,000 the reply is `limit`. In `inspected`, `rows` excludes payloads and business keys. Pass a nonempty `next` as `after` on the next request, retaining the filters. An empty `next` marks the final page. |
| `⎕ operator std.app.jobs.Replay selection` | Require an authorized selection, expected state, reason and compatible handler. Record the intervention. Preserve the business identity across attempts. |

The [worker equations](../../../library/packages/application/jobs/worker.hap) validate the budget and schedules before a supervised application starts any component. The worker accepts 1 through 64 concurrent deliveries, 1 through 1,000 attempts and a lease from 30 milliseconds through one day. With `untilEmpty: true` it exits after draining currently due work. A handler can return `done`, `reject` or `retry` with a delay from zero through one day. Handler faults start at 100 milliseconds of backoff, doubling up to 60 seconds. A retry or fault at the attempt limit quarantines the delivery as `exhausted`.

Use `missed: "skip"` to skip a backlog, `"coalesce"` to run the most recent occurrence or `⟨catchUp: n⟩` to retain the last 1 through 1,000 occurrences in time order. Periods range from one nanosecond through 365 days. The anchor must be at or after the Unix epoch. Handlers receive unit or the nominal instant according to their payload form. The queue writes the new nominal position and scheduled jobs in one transaction. Between commits the live worker can skip schedule reads until the next period. A restarted worker consults the durable position.

The included provider relays committed outbox records and reconciles interrupted publication. Queue delivery is **at least once**. Retry transient faults under a bounded delay policy. Quarantine permanent failures, unknown payload versions and exhausted attempts. A crash between an external effect and its acknowledgement can repeat the effect unless the destination accepts the same business key. Exercise that exact crash. See the [transactional outbox pattern](https://docs.aws.amazon.com/prescriptive-guidance/latest/cloud-design-patterns/transactional-outbox.html).

## Bounded data pipelines

A pipeline processes arrays of rows, keeping the language's cell rules. Its source may be much larger than memory.

1. `std.data.pipeline.Csv ⟨columns,batch,limits⟩` describes an incremental decoder. Supply an ordered column schema, a positive row bound and per-field, row and byte ceilings. Keep quoting, UTF-8 and CRLF state across chunk boundaries. Report absolute byte and record positions. A single record over budget fails explicitly.
2. `std.data.pipeline.Stage ⟨name,apply⟩` describes one pure batch transform. Each stage has a unique, nonempty name. Optional `input` and `output` forms constrain whole batches. Return a vector of the same length, directly or inside `⟨batch: rows⟩`. A scalar `⟨reject: ⟨index: i, …⟩⟩` stops the pipeline at the zero-based row `i` in that batch. The default index is zero. A column named `batch` or `reject` is ordinary data.
3. `⎕ std.data.pipeline.Run ⟨source,stages,limit,consume⟩` owns the scoped pulls. Process at most `limit` batches concurrently under a total byte budget, resequence results and perform one consumer request at a time in input order. Stop pulling on failure. Join in-flight work. Return the committed prefix, read position and first failed record or a complete report. A source borrow ends before its file closes.
4. `⎕ db std.data.pipeline.Load ⟨stream,position,rows,write⟩` validates a stable source identity, schema and transform revision. Commit the batch and next record boundary together using the supplied transaction writer. Refuse gaps and changed source identities. A matching committed batch reports prior progress. Resolve uncertainty before moving beyond that boundary.

The [Hapanta planner](../../../library/packages/data/pipeline/plan.hap) checks the source, consumer, stages and optional decoder before the first pull. Supply a decoder as the first stage or in `decoder`. CSV column names are unique and contain 1 to 63 ASCII letters, digits or underscores. The decoder accepts 1 through 1,024 columns and 1 through 65,536 rows per batch. With no decoder, each input item is already a nonempty vector of rows.

Set `limit` from 1 through 64 and `bytes` from 4,096 through 1,073,741,824. The default is 32 MiB. The scheduler caps parallelism at the host's available concurrency and divides the budget into two slots per worker plus three for decoding and staging. The planner caps field and record limits at the slot size. The native scheduler bounds incoming chunks, retained rows and packed output. Arbitrary temporary allocations inside a caller's transform are outside this budget.

A consumer confirms a batch with `commit`, `committed` or `loaded`. Otherwise the interrupted reply includes the consumer's answer. The earliest failed batch in input order takes precedence over a later speculative failure. The [pipeline tests](../../../library/tests/cases/data/pipeline.hap) cover chunk boundaries, row offsets, form errors and durable checkpoint recovery. The [admission tests](../../../compiler/tests/app/pipeline_admission_test.go) check that invalid plans leave the source untouched.


## Admission, scheduling and work receipts

All clock inputs for a single policy use the same caller-selected unit. Serialize updates to each snapshot. An earlier time returns `invalid`. Keep the returned snapshot even on a refusal.

| Operation | Contract |
| --- | --- |
| `app.resilience.Create` | Positive `capacity`, consecutive failure `threshold` and `cooldown`. `Enter` reserves a slot or reports `open` or `busy`. Return the ticket exactly once to `Leave` with `ok` and `now`. Older epochs release capacity without resetting a newer circuit. One probe runs at the deadline. |
| `app.resilience.Retry` | Invoke `run` with a one-based attempt. Only `retry` results trigger `wait` and only between attempts. Start at `delay`, multiply by `factor` (at least one), and saturate at `cap`. The wait request must return `ready`. Return the last reply unchanged after 1 to 1000 attempts. |
| `app.ratelimit.Create` | Set positive `capacity` and `period` and a mode of `token`, `leaky` or `sliding`. `Take` charges one item at a time. `wait` is the minimum retry delay on rejection. For an accepted leaky-bucket item it is the delay before dispatch. Sliding windows exclude the left endpoint. |
| `app.schedule.Cron` | Up to 512 UTF-8 bytes. Minute, hour, day of month, month and weekday, with numeric lists, inclusive ranges, stars and positive steps. Months and weekdays also accept three-letter English names, ignoring ASCII case. Sunday is 0 or 7. A named Sunday ends a range at 7 after a weekday. Day-of-month and weekday use OR when neither field contains a star. With a star in either field, including a stepped star, both must match. `Next` searches strictly after a civil minute for 1 to 3660 days including its date. An empty search gives `absent`. Use `std.calendar.Resolve` separately to choose a zone and handle gaps and folds. |
| `app.cache.Aside` | Read a `std.collections.cache` snapshot. Invoke `load key` on a miss and insert only a `loaded` result. Expiration uses the write time. Keep `cache` alongside `value` and `hit`. |
| `app.feature.Enabled` | Check the enabled switch, exclusions, inclusions and then an integer percentage from 0 to 100. Use the first eight SHA-256 bytes of a length-prefixed flag name and subject modulo 100 for stable cohorts. |
| `app.discovery` | `Create` starts a local registry. `Register` replaces a service/id pair with an endpoint and positive TTL. `Remove` is idempotent. `Resolve` returns the next registry and all matching live instances in insertion order. |

### Borrow from a bounded pool

`⎕ resources std.app.pool.With ⟨use,run⟩` keeps a nonempty vector of caller-owned resources behind a scoped monitor. The client receives a `borrow` request accepting `⟨run⟩`. During a lease, the borrower calls the supplied port to run `resource use input`. A busy pool refuses immediately. The bracket revokes the port and releases the slot on exit. The caller owns construction and final disposal.

### Resume after a transaction

Give `std.app.idempotency.Request` a verified `owner`, `operation`, exactly one entry in `keys`, admitted `input` and a transaction callback `run`. Existing database receipt rules apply. Key reuse with different input cannot replay a successful result.

`std.app.workflow.Run` takes the same owner, an operation namespace, a business `key`, initial `input` and 1 to 256 boxed steps with distinct names. Each step runs with `⟨tx,input⟩` and returns `commit` with the next input or `abort`. Each commit is independent. A retry traverses the stored outputs in order. Use a reserved operation prefix and keep step definitions stable. The underlying receipt retention is 86,400 seconds. Resume inside that period. External effects need their own deduplication.

`std.app.outbox.Publish` stages 1 to 1000 job items on an open transaction. A `published` result contains the ordered ids. Delivery starts only after commit. Propagate `abort` to roll the transaction back if staging fails. Run the existing job worker for at-least-once delivery.
