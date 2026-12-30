# Library module index

[Library](README.md) · [Guides by task](guides/README.md) · [Package index](packages.md) · [Launch roles](guides/application/host.md) · [Source and data](sources.md)

Look up a public name by family. In `std.http.cookie.Parse`, the module is `std.http.cookie` and the operation is `Parse`. Open a module heading for its source or its package name for the manifest. The [package index](packages.md) follows the directory tree.

Follow **Contract** below a module for dependencies and access by operation. For example, the [testing contracts](catalog/practice.md) distinguish planning a suite from executing it. <!-- checkout -->

The mark `⎕` identifies a request. Use `hapanta standard std.http.cookie` to see valence, direct access and source lines.

<!-- stdlib:modules -->

[Algorithm](#algorithm) · [App](#app) · [Array](#array) · [Auth](#auth) · [Bytes](#bytes) · [Calendar](#calendar)

[CBOR](#cbor) · [Coap](#coap) · [Collections](#collections) · [Compress](#compress) · [Contacts](#contacts) · [Crypto](#crypto)

[Data](#data) · [DAV](#dav) · [Dev](#dev) · [Encoding](#encoding) · [Formats](#formats) · [Geo](#geo)

[Graph](#graph) · [Graphics](#graphics) · [Hardware](#hardware) · [HTTP](#http) · [Image](#image) · [IO](#io)

[Ipc](#ipc) · [Jmap](#jmap) · [JOSE](#jose) · [LDAP](#ldap) · [Mail](#mail) · [Math](#math)

[Media](#media) · [ML](#ml) · [Net](#net) · [Os](#os) · [Parse](#parse) · [Realtime](#realtime)

[Rpc](#rpc) · [SCIM](#scim) · [Storage](#storage) · [Task](#task) · [Telemetry](#telemetry) · [Text](#text)

[Time](#time) · [TUI](#tui) · [UI](#ui) · [URI](#uri) · [Web](#web)

## Algorithm

### [std.algorithm.alignment](../../library/packages/core/algorithms/alignment.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Align two vectors globally or locally with explicit scores and a cell budget.

`Global` · `Local`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.algorithm.combinatorics](../../library/packages/core/algorithms/combinatorics.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Count and unrank positional choices and Cartesian products on demand.

`Combinations` · `Permutations` · `Product` · `At`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.algorithm.diff](../../library/packages/core/algorithms/diff.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Find a longest common subsequence, compute shortest insertion and deletion edits, and check patches.

`LCS` · `Changes` · `Apply`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.algorithm.search](../../library/packages/core/algorithms/keysearch.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Find the first ordering tie and upper insertion boundary in ascending keys.

`Binary` · `UpperBound`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.algorithm.select](../../library/packages/core/algorithms/select.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Select ranks and stable top positions without rearranging the input.

`Partition` · `Nth` · `TopK`

[Contract](catalog/arrays.md) <!-- checkout -->

## App

### [std.app](../../library/packages/application/startup/app.hap)

[application/startup](../../library/packages/application/startup/package.hap)

Supervise service lifetimes, report readiness and coordinate shutdown.

`⎕ Supervise` · `Healthy` · `Unready` · `⎕ AwaitStop`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.cache](../../library/packages/application/caching/appcache.hap)

[application/caching](../../library/packages/application/caching/package.hap)

Load missing values into an expiring cache.

`⎕ Aside`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.cli](../../library/packages/application/startup/cli.hap)

[application/startup](../../library/packages/application/startup/package.hap)

Define options and nested commands, produce usage and dispatch invocations.

`Parse` · `Usage` · `Version` · `Command` · `Group` · `⎕ Run`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.app.config](../../library/packages/application/startup/config.hap)

[application/startup](../../library/packages/application/startup/package.hap)

Merge ordered layers and validate settings against a schema.

`Merge` · `Validate`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.app.deployment](../../library/packages/system/process/deployment.hap)

[system/process](../../library/packages/system/process/package.hap)

Stage a new application directory, run its local tools and publish without replacing an installation. The deploy grant authorizes software installation and persistent user PATH changes.

`⎕ Locations` · `⎕ Stage` · `⎕ Place` · `⎕ Run` · `⎕ Publish` · `⎕ Discard` · `⎕ AddPath` · `⎕ Scan`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.app.discovery](../../library/packages/application/registry/discovery.hap)

[application/registry](../../library/packages/application/registry/package.hap)

Publish expiring service endpoints and find active instances.

`Create` · `Register` · `Remove` · `Resolve`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.feature](../../library/packages/application/registry/feature.hap)

[application/registry](../../library/packages/application/registry/package.hap)

Decide explicit targeting and deterministic integer percentage rollout.

`Enabled`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.idempotency](../../library/packages/storage/relational/idempotency.hap)

[storage/relational](../../library/packages/storage/relational/package.hap)

Deduplicate admitted requests using actor-scoped receipts.

`⎕ Request`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.jobs](../../library/packages/application/jobs/jobs.hap)

[application/jobs](../../library/packages/application/jobs/package.hap)

Schedule work, enqueue inside a transaction, lease attempts and inspect delivery history.

`Task` · `Every` · `⎕ Enqueue` · `⎕ EnqueueIn` · `⎕ Run` · `⎕ Inspect` · `⎕ Replay`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.outbox](../../library/packages/application/jobs/outbox.hap)

[application/jobs](../../library/packages/application/jobs/package.hap)

Stage batches of events in an existing transaction.

`⎕ Publish`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.pool](../../library/packages/application/admission/pool.hap)

[application/admission](../../library/packages/application/admission/package.hap)

Borrow a resource from a caller-owned pool for one callback.

`⎕ With`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.process](../../library/packages/system/process/process.hap)

[system/process](../../library/packages/system/process/package.hap)

Run a granted executable with captured output or [scoped pipes](guides/system/operations.md#stdappprocess). Inspect arguments and supervise a child process with bounded input and output.

`⎕ Arguments` · `⎕ Run` · `⎕ WithPipes`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.app.ratelimit](../../library/packages/application/admission/ratelimit.hap)

[application/admission](../../library/packages/application/admission/package.hap)

Admit calls by token, sliding window or leaky bucket.

`Create` · `Take`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.resilience](../../library/packages/application/admission/resilience.hap)

[application/admission](../../library/packages/application/admission/package.hap)

Limit concurrency, fence circuit probes and retry explicitly transient results.

`Create` · `Enter` · `Leave` · `⎕ Retry`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.schedule](../../library/packages/application/scheduling/schedule.hap)

[application/scheduling](../../library/packages/application/scheduling/package.hap)

Compile five-field cron schedules with numeric or named months and weekdays and search civil dates.

`Cron` · `Next`

[Contract](catalog/application.md) <!-- checkout -->

### [std.app.workflow](../../library/packages/application/workflows/workflow.hap)

[application/workflows](../../library/packages/application/workflows/package.hap)

Resume a sequence of transactional steps from durable receipts.

`⎕ Run`

[Contract](catalog/application.md) <!-- checkout -->

## Array

### [std.array](../../library/packages/core/arrays/array.hap)

[core/arrays](../../library/packages/core/arrays/package.hap)

Work with named axes, split and join arrays, form overlapping windows and gather or scatter items. Compute rolling and segmented totals and build neighborhoods at each position.

`At` · `Fill` · `Windows` · `Axes` · `Rename` · `Permute` · `Unlabel` · `Pad` · `Chunks` · `Concat` · `Gather` · `Scatter` · `RollingSum` · `SegmentedSum` · `Neighborhoods`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.array.mask](../../library/packages/core/arrays/mask.hap)

[core/arrays](../../library/packages/core/arrays/package.hap)

Store just the observed cells with their validity flags and restore the original axes.

`WithMask` · `Valid` · `Coalesce`

[Contract](catalog/arrays.md) <!-- checkout -->

## Auth

### [std.auth](../../library/packages/security/identity/auth.hap)

[security/identity](../../library/packages/security/identity/package.hap)

Describe access policies and resolve identity within a request.

`public` · `signedIn` · `Require` · `For` · `All` · `Any` · `⎕ SignIn` · `⎕ SignOut` · `⎕ Current`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.auth.access](../../library/packages/security/identity/access.hap)

[security/identity](../../library/packages/security/identity/package.hap)

Evaluate role grants and attribute policies.

`Roles` · `Attributes`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.auth.dpop](../../library/packages/security/oauth/proofs/dpop.hap)

[security/oauth/proofs](../../library/packages/security/oauth/proofs/package.hap)

Create and verify OAuth proofs of possession and send bound resource requests. See [advanced OAuth](guides/security/advanced-oauth.md).

`⎕ Id` · `Thumbprint` · `Proof` · `Verify` · `Authorize` · `⎕ WithResource`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.hotp](../../library/packages/security/otp/hotp.hap)

[security/otp](../../library/packages/security/otp/package.hap)

Generate and verify counter-based one-time passwords. See [authentication and authorization](guides/security/authorization.md).

`Generate` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.kerberos](../../library/packages/security/kerberos/kerberos.hap)

[security/kerberos](../../library/packages/security/kerberos/package.hap)

Acquire Windows service tickets through a granted klist program.

`⎕ Acquire`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.oauth](../../library/packages/security/oauth/client/oauth.hap)

[security/oauth/client](../../library/packages/security/oauth/client/package.hap)

Prepare and exchange OAuth grants and handle credentials. See [authentication and authorization](guides/security/authorization.md) and [advanced OAuth](guides/security/advanced-oauth.md).

`Challenge` · `VerifyPkce` · `⎕ Begin` · `Callback` · `TokenRequest` · `RefreshRequest` · `ClientCredentials` · `TokenResponse` · `⎕ Exchange` · `Bearer` · `ParseBearer` · `Allows` · `MetadataRequest` · `Metadata` · `DeviceRequest` · `DeviceResponse` · `Poll` · `DeviceResult` · `Revoke` · `Introspect` · `Introspection` · `TokenExchange` · `ExchangeResponse` · `Resources` · `Push` · `Pushed` · `Issuer` · `ClientAssertion` · `VerifyClient` · `GrantAssertion` · `VerifyGrant` · `JwtGrant` · `Register` · `Registration`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.oidc](../../library/packages/security/oauth/client/oidc.hap)

[security/oauth/client](../../library/packages/security/oauth/client/package.hap)

Discover a pinned OpenID provider, start a code flow and verify signed ID tokens and access-token hashes.

`MetadataRequest` · `Metadata` · `Verify` · `⎕ Begin` · `TokenResponse`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.saml](../../library/packages/security/saml/saml.hap)

[security/saml](../../library/packages/security/saml/package.hap)

Build SAML 2.0 redirects and verify bearer assertions with a pinned key or trusted verifier.

`Redirect` · `Bearer`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.totp](../../library/packages/security/otp/totp.hap)

[security/otp](../../library/packages/security/otp/package.hap)

Generate and verify time-based one-time passwords. See [authentication and authorization](guides/security/authorization.md).

`Generate` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

### [std.auth.webauthn](../../library/packages/security/passkeys/webauthn.hap)

[security/passkeys](../../library/packages/security/passkeys/package.hap)

Enroll and verify same-origin Ed25519 or ES256 passkeys with user verification.

`Register` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

## Bytes

### [std.bytes](../../library/packages/core/bytes/bytes.hap)

[core/bytes](../../library/packages/core/bytes/package.hap)

Pack fixed-width values in either byte order. Read and write hex, canonical padded Base64 and unpadded URL Base64.

`ReadBig` · `ReadLittle` · `UnpackBig` · `UnpackLittle` · `PackBig` · `PackLittle` · `ReadBig16` · `ReadLittle16` · `WriteBig16` · `WriteLittle16` · `Hex` · `HexUpper` · `Unhex` · `Base64` · `Unbase64` · `Base64Url` · `Unbase64Url`

[Contract](catalog/values.md) <!-- checkout -->

### [std.bytes.hash](../../library/packages/core/hashing/bytehash.hap)

[core/hashing](../../library/packages/core/hashing/package.hap)

Hash bytes incrementally with SHA-256, SHA-384, SHA-512, SHA-3, BLAKE2s, BLAKE2b, BLAKE3, XXH32, XXH64, CRC or Adler-32.

`Start` · `Feed` · `Finish` · `Sum`

[Contract](catalog/values.md) <!-- checkout -->

## Calendar

### [std.calendar](../../library/packages/time/civil/calendar.hap)

[time/civil](../../library/packages/time/civil/package.hap)

Validate Gregorian dates, count days, shift months, resolve ambiguous local times and query pinned time zones.

`date` · `dateTime` · `AtOffset` · `InZone` · `Resolve` · `ParseDate` · `FormatDate` · `AddDays` · `AddMonths` · `DaysBetween` · `Weekday` · `MonthLength`

[Contract](catalog/values.md) <!-- checkout -->

### [std.calendar.icalendar](../../library/packages/formats/organizer/calendar/icalendar.hap)

[formats/organizer/calendar](../../library/packages/formats/organizer/calendar/package.hap)

Read and fold iCalendar content lines, check component nesting and handle calendar text and dates. See the [date and time guide](guides/time/calendars.md).

`ParseLine` · `FormatLine` · `Parse` · `Format` · `Escape` · `Unescape` · `ParseDateTime` · `EncodeParameter` · `DecodeParameter` · `Recurrence` · `Schedule` · `Availability`

[Contract](catalog/values.md) <!-- checkout -->

### [std.calendar.jcal](../../library/packages/formats/organizer/json/jcal.hap)

[formats/organizer/json](../../library/packages/formats/organizer/json/package.hap)

Convert iCalendar content lines to and from jCal JSON.

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.calendar.jscalendar](../../library/packages/formats/organizer/scheduling/jscalendar.hap)

[formats/organizer/scheduling](../../library/packages/formats/organizer/scheduling/package.hap)

Validate JSCalendar event, task and group documents while preserving extension properties. See the [date and time guide](guides/time/calendars.md).

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.calendar.xcal](../../library/packages/formats/organizer/xml/xcal.hap)

[formats/organizer/xml](../../library/packages/formats/organizer/xml/package.hap)

Convert iCalendar content lines to and from xCal XML.

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

## CBOR

### [std.cbor](../../library/packages/formats/cbor/codec/cbor.hap)

[formats/cbor/codec](../../library/packages/formats/cbor/codec/package.hap)

Read, inspect and write [CBOR items and sequences](guides/formats/interchange.md#cbor-items-and-sequences). Preserve non-text map keys, tags and binary data.

`Parse` · `ParseWithin` · `Kind` · `Raw` · `Value` · `Elements` · `Entries` · `Encode` · `Write` · `ParseSequence` · `WriteSequence`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.array](../../library/packages/formats/cbor/tags/cborarray.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Encode typed vectors or shaped arrays and recover element widths and layout.

`Encode` · `EncodeWith` · `Decode` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.cddl](../../library/packages/formats/cbor/schema/cddl.hap)

[formats/cbor/schema](../../library/packages/formats/cbor/schema/package.hap)

Compile [CDDL rules](guides/formats/interchange.md#validate-cbor-with-cddl) and validate a CBOR item against the first rule.

`ValidateWith` · `Parse` · `Validate`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.date](../../library/packages/formats/cbor/tags/cbordate.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Convert calendar dates to epoch days or full-date strings.

`Encode` · `Text` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.ip](../../library/packages/formats/cbor/tags/cborip.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Encode and decode IPv4 and IPv6 addresses, prefixes and zones.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.oid](../../library/packages/formats/cbor/tags/cboroid.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Read and write absolute, relative and enterprise object identifiers.

`Encode` · `Relative` · `Enterprise` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.problem](../../library/packages/network/coap/problem/cborproblem.hap)

[network/coap/problem](../../library/packages/network/coap/problem/package.hap)

Exchange concise problem details in CBOR.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.storage](../../library/packages/formats/cbor/tags/cborstorage.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Label CBOR items, sequences and external payloads and recover their content types.

`Wrap` · `Label` · `Envelope` · `Decode` · `ContentTag` · `ContentFormat`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.cbor.time](../../library/packages/formats/cbor/tags/cbortime.hap)

[formats/cbor/tags](../../library/packages/formats/cbor/tags/package.hap)

Read and write instants, durations and periods with exact fractions.

`Encode` · `Duration` · `Period` · `Decode` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

## Coap

### [std.coap](../../library/packages/network/coap/wire/coap.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Encode CoAP datagrams and drive confirmable exchanges.

`Encode` · `Decode` · `Options` · `Option` · `Uint` · `Number` · `ContentFormat` · `Respond` · `Start` · `Advance`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.block](../../library/packages/network/coap/wire/coapblock.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Split and reassemble Block1, Block2 and reliable BERT transfers.

`Encode` · `Decode` · `Split` · `Append`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.client](../../library/packages/network/coap/client/coapclient.hap)

[network/coap/client](../../library/packages/network/coap/client/package.hap)

Exchange CoAP requests on scoped UDP, TCP or TLS connections.

`⎕ OverUdp` · `⎕ OverTcp` · `⎕ OverTls`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.directory](../../library/packages/network/coap/discovery/corerd.hap)

[network/coap/discovery](../../library/packages/network/coap/discovery/package.hap)

Construct and apply CoRE Resource Directory operations.

`Register` · `Update` · `Remove` · `Lookup` · `Apply` · `Find`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.freshness](../../library/packages/network/coap/wire/coapfresh.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Handle Echo challenges and Request-Tag correlation.

`Challenge` · `Retry` · `Check` · `Tag`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.group](../../library/packages/network/coap/wire/coapgroup.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Correlate multicast responses and schedule group replies.

`Start` · `Collect` · `Reply`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.link](../../library/packages/network/coap/discovery/corelink.hap)

[network/coap/discovery](../../library/packages/network/coap/discovery/package.hap)

Read, write and filter CoRE Link Format descriptions.

`Parse` · `Write` · `Filter`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.observe](../../library/packages/network/coap/wire/coapobserve.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Track resource observations and notification freshness.

`Register` · `Notify` · `Cancel`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.oscore](../../library/packages/network/coap/security/oscore.hap)

[network/coap/security](../../library/packages/network/coap/security/package.hap)

Protect CoAP exchanges with OSCORE and enforce a replay window.

`Context` · `Protect` · `Unprotect`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.reliable](../../library/packages/network/coap/wire/coapstream.hap)

[network/coap/wire](../../library/packages/network/coap/wire/package.hap)

Frame CoAP over TCP, TLS and WebSocket binary messages and negotiate signaling.

`Frame` · `Read` · `WebSocket` · `UnwebSocket` · `Start` · `Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.coap.token](../../library/packages/network/coap/security/coaptoken.hap)

[network/coap/security](../../library/packages/network/coap/security/package.hap)

Bind transparent stateless client tokens to a peer and expiration time.

`Seal` · `Open`

[Contract](catalog/protocols.md) <!-- checkout -->

## Collections

### [std.collections.bimap](../../library/packages/core/collections/bimap.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Look up either side of a one-to-one mapping and update both directions atomically.

`Build` · `Lookup` · `Reverse` · `Entries` · `Put` · `Remove`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.bitset](../../library/packages/core/collections/bitset.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Pack flags in bytes and combine equal-sized bit sets.

`Empty` · `Test` · `Put` · `Count` · `Union` · `Intersect` · `Except`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.bloom](../../library/packages/core/collections/bloom.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Probe probable membership of byte strings using a packed Bloom filter.

`Create` · `Add` · `MayContain`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.cache](../../library/packages/core/collections/policycache.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Apply LRU or LFU eviction with optional expiry at caller-supplied times.

`Create` · `Put` · `Get` · `Prune` · `Invalidate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.deque](../../library/packages/core/collections/deque.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Push and pop from either end of a queue.

`Empty` · `PushFront` · `PushBack` · `PopFront` · `PopBack`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.fenwick](../../library/packages/core/collections/fenwick.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Maintain exact prefix and interval sums under point increments.

`From` · `Add` · `Prefix` · `Range`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.heap](../../library/packages/core/collections/heap.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Maintain a priority queue.

`Empty` · `Push` · `Pop`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.hyperloglog](../../library/packages/core/sketches/hyperloglog.hap)

[core/sketches](../../library/packages/core/sketches/package.hap)

Estimate distinct byte strings with mergeable HyperLogLog registers.

`Create` · `Add` · `Estimate` · `Merge`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.intervaltree](../../library/packages/core/collections/intervaltree.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Index half-open intervals for overlap and point queries in original row order.

`Build` · `Overlaps` · `At`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.map](../../library/packages/core/collections/map.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Index unique keys with stable entry order, merge snapshots with a conflict policy and report their differences.

`Build` · `Lookup` · `Entries` · `Put` · `Remove` · `Merge` · `Diff`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.multimap](../../library/packages/core/collections/multimap.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Group repeated keys and preserve duplicate values in encounter order.

`From` · `Lookup` · `Add` · `Remove`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.multiset](../../library/packages/core/collections/multiset.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Count whole keys and adjust multiplicities in an immutable frequency map.

`From` · `Count` · `Adjust`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.ordered](../../library/packages/core/collections/keyorder.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Maintain sorted maps and sets with half-open range queries.

`From` · `Build` · `Lookup` · `Put` · `Remove` · `Range`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.persistent](../../library/packages/core/collections/persistent.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Branch immutable vectors by sharing unchanged subtrees across snapshots.

`From` · `At` · `Put` · `Append` · `Pop` · `Split` · `Concat` · `Items`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.quantile](../../library/packages/core/sketches/quantile.hap)

[core/sketches](../../library/packages/core/sketches/package.hap)

Summarize a stream with deterministic rank error and exact extrema.

`Create` · `Feed` · `Estimate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.ring](../../library/packages/core/collections/ring.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Keep a fixed number of the latest items in a circular buffer.

`Empty` · `Push` · `Pop` · `Items`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.rope](../../library/packages/core/collections/rope.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Join, slice and edit text by Unicode scalar offsets in a balanced rope.

`From` · `Concat` · `At` · `Slice` · `Replace` · `Text`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.segmenttree](../../library/packages/core/collections/segmenttree.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Fold half-open ranges in order and apply point or deferred range updates.

`Build` · `Query` · `Put` · `Update`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.set](../../library/packages/core/collections/set.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Collect distinct items and combine sets.

`From` · `Contains` · `Union` · `Intersect` · `Except` · `Items`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.sketch](../../library/packages/core/sketches/sketch.hap)

[core/sketches](../../library/packages/core/sketches/package.hap)

Accumulate nonnegative byte-key frequencies in a mergeable Count-Min Sketch.

`Create` · `Add` · `Estimate` · `Merge`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.spatial](../../library/packages/math/spatial/rtree.hap)

[math/spatial](../../library/packages/math/spatial/package.hap)

Index, query and edit closed boxes in an immutable R-tree. See [spatial indexes](guides/core/indexes.md#choose-the-boundary-rule).

`RTree` · `Overlaps` · `Containing` · `Insert` · `Update` · `Remove`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.suffix](../../library/packages/core/collections/suffix.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Build a suffix array with adjacent prefix lengths and find overlapping occurrences.

`Build` · `Find` · `LongestRepeated`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.trie](../../library/packages/core/collections/trie.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Store Unicode text in a prefix tree, complete prefixes and compile multi-pattern searches.

`Empty` · `Add` · `Remove` · `Contains` · `Complete` · `Compile` · `FindAll`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.collections.unionfind](../../library/packages/core/collections/unionfind.hap)

[core/collections](../../library/packages/core/collections/package.hap)

Partition zero-based positions into disjoint sets with union by size.

`Create` · `Find` · `Connected` · `Union` · `Groups`

[Contract](catalog/arrays.md) <!-- checkout -->

## Compress

### [std.compress](../../library/packages/compression/streams/compress.hap)

[compression/streams](../../library/packages/compression/streams/package.hap)

Encode or decode bounded records and native stream profiles incrementally. See [compression](guides/compression/codecs.md#bounded-streams).

`Start` · `Feed` · `Finish`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.brotli](../../library/packages/compression/brotli/brotli.hap)

[compression/brotli](../../library/packages/compression/brotli/package.hap)

Encode and decode Brotli (RFC 7932) byte streams.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.bzip2](../../library/packages/compression/bzip2/bzip2.hap)

[compression/bzip2](../../library/packages/compression/bzip2/package.hap)

Transform checksummed BZip2 blocks.

`Encode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.deflate](../../library/packages/compression/deflate/deflate.hap)

[compression/deflate](../../library/packages/compression/deflate/package.hap)

Encode and decode raw DEFLATE (RFC 1951) byte streams.

`Encode` · `Decode` · `DecodeWithin` · `EncodeWith` · `DecodeWith` · `DecodeWithWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.gzip](../../library/packages/compression/deflate/gzip.hap)

[compression/deflate](../../library/packages/compression/deflate/package.hap)

Encode and decode gzip (RFC 1952) byte streams.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.lz4](../../library/packages/compression/blocks/lz4.hap)

[compression/blocks](../../library/packages/compression/blocks/package.hap)

Compress raw LZ4 blocks and exchange framed LZ4 streams with checked lengths and XXH32 checksums.

`Encode` · `DecodeWithin` · `EncodeFrame` · `DecodeFrameWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.lzma](../../library/packages/compression/lzma/lzma.hap)

[compression/lzma](../../library/packages/compression/lzma/package.hap)

Encode and decode LZMA-Alone streams and LZMA2 payloads.

`Encode` · `DecodeWithin` · `EncodeChunks` · `DecodeChunksWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.sharedbrotli](../../library/packages/compression/brotli/sharedbrotli.hap)

[compression/brotli](../../library/packages/compression/brotli/package.hap)

Encode and decode Shared Brotli (RFC 9841) byte streams.

`Encode` · `Decode` · `DecodeWithin` · `EncodeDictionary` · `DecodeDictionary` · `Frame` · `Unframe`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.snappy](../../library/packages/compression/blocks/snappy.hap)

[compression/blocks](../../library/packages/compression/blocks/package.hap)

Encode and decode raw Snappy blocks with a length preamble.

`Encode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.xz](../../library/packages/compression/lzma/xz.hap)

[compression/lzma](../../library/packages/compression/lzma/package.hap)

Write and verify XZ streams carrying LZMA2 data.

`Encode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.zlib](../../library/packages/compression/deflate/zlib.hap)

[compression/deflate](../../library/packages/compression/deflate/package.hap)

Encode and decode zlib (RFC 1950) byte streams.

`Encode` · `Decode` · `DecodeWithin` · `EncodeWith` · `DecodeWith` · `DecodeWithWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.compress.zstd](../../library/packages/compression/zstandard/zstd.hap)

[compression/zstandard](../../library/packages/compression/zstandard/package.hap)

Encode and decode Zstandard (RFC 8878) byte streams.

`Encode` · `Decode` · `DecodeWithin` · `EncodeWith` · `DecodeWith` · `DecodeWithWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

## Contacts

### [std.contacts.jcard](../../library/packages/formats/organizer/json/jcard.hap)

[formats/organizer/json](../../library/packages/formats/organizer/json/package.hap)

Convert between vCard records and jCard JSON.

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.contacts.jscontact](../../library/packages/formats/organizer/contacts/jscontact.hap)

[formats/organizer/contacts](../../library/packages/formats/organizer/contacts/package.hap)

Read JSContact cards and convert vCard properties to and from JSContact 2.0.

`Parse` · `Write` · `FromVCard` · `ToVCard`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.contacts.vcard](../../library/packages/formats/organizer/cards/vcard.hap)

[formats/organizer/cards](../../library/packages/formats/organizer/cards/package.hap)

Read, fold and write vCard 4.0 records with groups, parameters and extended fields.

`Parse` · `Format` · `ParseAll` · `FormatAll` · `Values` · `Components`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.contacts.xcard](../../library/packages/formats/organizer/xml/xcard.hap)

[formats/organizer/xml](../../library/packages/formats/organizer/xml/package.hap)

Read and write xCard XML address books.

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

## Crypto

### [std.crypto](../../library/packages/security/cryptography/crypto.hap)

[security/cryptography](../../library/packages/security/cryptography/package.hap)

Authenticate and encrypt bytes, derive keys and sign messages. See [cryptographic inputs and results](sources.md#cryptographic-inputs-and-results).

`HmacSha256` · `FixedEqual` · `HkdfSha256` · `Argon2id` · `Argon2i` · `Argon2d` · `ChaCha20Poly1305Seal` · `ChaCha20Poly1305Open` · `Ed25519PublicKey` · `Ed25519Sign` · `Ed25519Verify`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.entropy](../../library/packages/security/host/entropy.hap)

[security/host](../../library/packages/security/host/package.hap)

Request bytes from the system random generator.

`⎕ Bytes`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.est](../../library/packages/security/certificates/est.hap)

[security/certificates](../../library/packages/security/certificates/package.hap)

Create signed enrollment requests and schedule renewal.

`Request` · `Prepare` · `Renewal` · `Response`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.pem](../../library/packages/security/encoding/pem.hap)

[security/encoding](../../library/packages/security/encoding/package.hap)

Read and write [PEM blocks](guides/security/certificates.md#pem).

`Encode` · `Decode`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.pkcs8](../../library/packages/security/keys/pkcs8.hap)

[security/keys](../../library/packages/security/keys/package.hap)

Read and write [asymmetric key envelopes and packages](guides/security/certificates.md#asymmetric-key-packages).

`Encode` · `Decode` · `Pack` · `Unpack`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.secret](../../library/packages/security/host/secret.hap)

[security/host](../../library/packages/security/host/package.hap)

Borrow the single credential selected by the vault grant.

`⎕ WithSecret`

[Contract](catalog/services.md) <!-- checkout -->

### [std.crypto.x509](../../library/packages/security/certificates/x509.hap)

[security/certificates](../../library/packages/security/certificates/package.hap)

Inspect certificates and CRLs, encode names and validate an [offline certificate path](guides/security/certificates.md#offline-validation).

`Certificate` · `Crl` · `Validate` · `CheckCrl` · `Policies` · `Domain` · `Mailbox` · `Unsigned`

[Contract](catalog/services.md) <!-- checkout -->

## Data

### [std.data.dataset](../../library/packages/data/pipeline/dataset.hap)

[data/pipeline](../../library/packages/data/pipeline/package.hap)

Group snapshots into partitions, prune by key and load one selected partition per immutable cursor step.

`Partition` · `Scan` · `Next`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.data.missing](../../library/packages/data/tables/missing.hap)

[data/tables](../../library/packages/data/tables/package.hap)

Carry compact observations in either direction and interpolate exact values between observations.

`ForwardFill` · `BackwardFill` · `Interpolate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.data.pipeline](../../library/packages/data/pipeline/pipeline.hap)

[data/pipeline](../../library/packages/data/pipeline/package.hap)

Transform and import streamed records in bounded batches with durable checkpoints.

`Stage` · `Csv` · `⎕ Run` · `⎕ Load`

[Contract](catalog/application.md) <!-- checkout -->

### [std.data.query](../../library/packages/data/pipeline/query.hap)

[data/pipeline](../../library/packages/data/pipeline/package.hap)

Plan pure partition scans and page transformed batches by offset and limit without overreading.

`Plan` · `Execute`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.data.schema](../../library/packages/data/tables/dataschema.hap)

[data/tables](../../library/packages/data/tables/package.hap)

Infer physical field kinds, check ordered schemas and align same-height defaults by name.

`Infer` · `Validate` · `Evolve`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.data.table](../../library/packages/data/tables/table.hap)

[data/tables](../../library/packages/data/tables/package.hap)

Group and order records, align dynamic columns and reshape complete frames. Bound pair expansion and retain unmatched rows as compact masks.

`GroupBy` · `Join` · `ExpandJoin` · `FromColumns` · `ToColumns` · `DistinctBy` · `OrderBy` · `CountBy` · `Summarize` · `GroupJoin` · `PartitionJoin` · `InnerJoin` · `LeftJoin` · `RightJoin` · `FullJoin` · `CrossJoin` · `AsOfJoin` · `Pivot` · `Unpivot` · `Explode` · `Flatten` · `Nest` · `Rename` · `Drop` · `SelectColumns` · `Reorder` · `Concat`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.data.uuid](../../library/packages/data/identifiers/uuid.hap)

[data/identifiers](../../library/packages/data/identifiers/package.hap)

Read and write network-order UUIDs, recover precise clocks and construct versions 1 and 3 through 8. Only NewV4 and NewV7 require entropy.

`Parse` · `Format` · `Version` · `Variant` · `V1` · `V3` · `V4` · `V5` · `V6` · `V7` · `V8` · `Timestamp` · `⎕ NewV4` · `⎕ NewV7`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.data.window](../../library/packages/data/tables/window.hap)

[data/tables](../../library/packages/data/tables/package.hap)

Rank ordered scalar observations, shift with compact masks and reduce complete windows or prefixes.

`Rank` · `DenseRank` · `Lag` · `Lead` · `Rolling` · `Expanding`

[Contract](catalog/arrays.md) <!-- checkout -->

## DAV

### [std.dav](../../library/packages/web/dav/core/webdav.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Construct WebDAV messages, parse lock conditions and inspect multistatus property outcomes.

`Request` · `MultiStatus` · `Reduce` · `Propfind` · `If` · `Extended`

[Contract](catalog/web.md) <!-- checkout -->

### [std.dav.acl](../../library/packages/web/dav/core/davacl.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Read and replace access control lists, evaluate ordered privileges and request principal reports.

`Parse` · `Set` · `Privileges` · `Restrictions` · `ParseReport` · `Allows` · `Replace` · `Report`

[Contract](catalog/web.md) <!-- checkout -->

### [std.dav.caldav](../../library/packages/web/dav/calendar/caldav.hap)

[web/dav/calendar](../../library/packages/web/dav/calendar/package.hap)

Create and query calendars, store objects, handle scheduling and reference time zones.

`Create` · `Query` · `Multiget` · `Put` · `FreeBusy` · `Schedule` · `Responses` · `Timezones`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.dav.carddav](../../library/packages/web/dav/contacts/carddav.hap)

[web/dav/contacts](../../library/packages/web/dav/contacts/package.hap)

Create address books, query contacts and prepare address object updates.

`Create` · `Query` · `Multiget` · `Put`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.dav.discovery](../../library/packages/web/dav/core/davdiscovery.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Locate CardDAV and CalDAV services, principals and home collections.

`Lookup` · `Resolve` · `Principal` · `Home`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.dav.order](../../library/packages/web/dav/core/davorder.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Create and reposition ordered collection members with atomic ORDERPATCH instructions.

`Create` · `Position` · `ParsePosition` · `Bind` · `Unbind` · `Patch` · `Parse` · `Apply`

[Contract](catalog/web.md) <!-- checkout -->

### [std.dav.sync](../../library/packages/web/dav/core/davsync.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Request WebDAV changes, parse synchronization tokens and merge collection updates.

`Report` · `Parse` · `Apply`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.dav.version](../../library/packages/web/dav/core/davversion.hap)

[web/dav/core](../../library/packages/web/dav/core/package.hap)

Construct DeltaV requests and reports, and manage immutable versions, checkouts and labels.

`Request` · `Report` · `Label` · `ParseLabel` · `ParseReport` · `Start` · `Apply`

[Contract](catalog/web.md) <!-- checkout -->

## Dev

### [std.dev.analysis](../../library/packages/development/protocols/analysis.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Inspect a batch of files with unsaved overlays and receive the client's input. Requires the [analysis grant](guides/application/host.md#grant-reference).

`⎕ Inspect` · `⎕ Receive`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.dev.bench](../../library/packages/development/benchmarks/bench.hap)

[development/benchmarks](../../library/packages/development/benchmarks/package.hap)

Time a request or indexed callback and retain each duration in order.

`⎕ Sample`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.contract](../../library/packages/development/testing/contract.hap)

[development/testing](../../library/packages/development/testing/package.hap)

Compare provider replies with named examples and retain assertion diagnostics.

`Verify`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.coordinates](../../library/packages/development/protocols/devcoordinates.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Translate file URIs, source spans and UTF-16 document edits.

`Lines` · `BomWidth` · `OnFirst` · `Selection` · `Statements` · `Range` · `ToScalar` · `Apply` · `Key` · `Path` · `Uri` · `Name`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.coverage](../../library/packages/development/instrumentation/coverage.hap)

[development/instrumentation](../../library/packages/development/instrumentation/package.hap)

Count hits and missed probes by statement, branch outcome and function.

`Report`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.debug](../../library/packages/development/protocols/debug.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Prepare a local program, control execution and receive input, output and checkpoint events. Requires the [debug grant](guides/application/host.md#grant-reference).

`⎕ Prepare` · `⎕ Control` · `⎕ Receive`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.dev.expect](../../library/packages/development/testing/expect.hap)

[development/testing](../../library/packages/development/testing/package.hap)

Collect labeled checks and explain mismatches in [test suites](guides/development/testing.md).

`Check` · `Equal` · `Near` · `Tag` · `Snapshot` · `All` · `Property`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.fixture](../../library/packages/development/generation/fixture.hap)

[development/generation](../../library/packages/development/generation/package.hap)

Generate indexed, boxed test data from independent random substreams.

`Build`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.frames](../../library/packages/development/protocols/devframes.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Read and write Content-Length frames for editor protocols.

`Extract` · `⎕ SendBytes` · `⎕ Send` · `⎕ Run`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.fuzz](../../library/packages/development/generation/fuzz.hap)

[development/generation](../../library/packages/development/generation/package.hap)

Alternate generated inputs and corpus mutations guided by observed probes.

`Run`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.lint](../../library/packages/development/protocols/lint.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Apply caller-defined rules to one source snapshot and check scalar spans.

`Check`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.memory](../../library/packages/development/instrumentation/memory.hap)

[development/instrumentation](../../library/packages/development/instrumentation/package.hap)

Measure explicit allocations, peak live bytes and retention by site.

`Analyze`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.message](../../library/packages/development/protocols/devmessage.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Decode editor messages with literal field names and heterogeneous arrays.

`empty` · `Key` · `Field` · `Default` · `Text` · `Integer` · `Flag` · `List` · `Decode`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.mutation](../../library/packages/development/testing/mutation.hap)

[development/testing](../../library/packages/development/testing/package.hap)

Run a test against the original and classify each supplied mutant.

`Run`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.peer](../../library/packages/development/testing/devpeer.hap)

[development/testing](../../library/packages/development/testing/package.hap)

Run framed editor protocol integration tests with child processes.

`Width` · `Frame` · `⎕ Run` · `⎕ Cli`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.profile](../../library/packages/development/benchmarks/profile.hap)

[development/benchmarks](../../library/packages/development/benchmarks/package.hap)

Measure process CPU and memory changes or aggregate instrumented intervals.

`⎕ Measure` · `Summarize`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.replay](../../library/packages/development/instrumentation/replay.hap)

[development/instrumentation](../../library/packages/development/instrumentation/package.hap)

Capture and replay deterministic transitions over recorded inputs.

`Record` · `Run`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.sbom](../../library/packages/development/release/inventory/sbom.hap)

[development/release/inventory](../../library/packages/development/release/inventory/package.hap)

Write a CycloneDX 1.5 JSON inventory with checked dependency references.

`CycloneDX`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.semver](../../library/packages/development/release/versions/semver.hap)

[development/release/versions](../../library/packages/development/release/versions/package.hap)

Parse semantic versions and compare their precedence.

`Parse` · `Compare`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.sources](../../library/packages/development/protocols/devsources.hap)

[development/protocols](../../library/packages/development/protocols/package.hap)

Walk Hapanta source trees in sorted order and report file errors.

`⎕ Error` · `⎕ Walk`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.spdx](../../library/packages/development/release/licenses/spdx.hap)

[development/release/licenses](../../library/packages/development/release/licenses/package.hap)

Read license expression syntax and prepare package metadata.

`Parse` · `Package`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.dev.test](../../library/packages/development/testing/test.hap)

[development/testing](../../library/packages/development/testing/package.hap)

Run [named test suites](guides/development/testing.md), generate and shrink inputs, and drive scoped fixtures.

`Cases` · `⎕ WithSource` · `⎕ WithSink` · `⎕ WithTime` · `⎕ WithServer` · `ForAll` · `Shrink` · `⎕ WithGateway` · `⎕ WithDatabase` · `⎕ WithQueue` · `⎕ WithWindow` · `⎕ WithBrowser` · `Plan` · `⎕ Run` · `Require` · `Summary` · `JUnit` · `⎕ Cli` · `⎕ WithSpy` · `⎕ Eventually` · `⎕ Command` · `⎕ WithSession` · `⎕ WithSteps` · `⎕ Step` · `⎕ Verify`

[Contract](catalog/practice.md) <!-- checkout -->

## Encoding

### [std.encoding.base32](../../library/packages/formats/encoding/base32.hap)

[formats/encoding](../../library/packages/formats/encoding/package.hap)

Use the standard and extended hexadecimal Base32 alphabets.

`Encode` · `Decode` · `EncodeHex` · `DecodeHex`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.encoding.punycode](../../library/packages/formats/encoding/punycode.hap)

[formats/encoding](../../library/packages/formats/encoding/package.hap)

Encode and decode raw Punycode labels.

`Encode` · `Decode`

[Contract](catalog/encodings.md) <!-- checkout -->

## Formats

### [std.formats.arrow](../../library/packages/formats/columnar/arrow.hap)

[formats/columnar](../../library/packages/formats/columnar/package.hap)

Exchange nested Arrow IPC batches and dictionaries, read indexed files and locate original buffers without decoding payloads.

`Encode` · `Decode` · `View`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.asn1](../../library/packages/formats/asn1/asn1.hap)

[formats/asn1](../../library/packages/formats/asn1/package.hap)

Validate low-tag ASN.1 values, normalize BER lengths and emit definite DER.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.avro](../../library/packages/formats/serialization/avro.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Exchange ordered primitive fields as binary Avro record data.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.bson](../../library/packages/formats/serialization/bson.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Exchange BSON documents with ordered keys and typed values.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.capnp](../../library/packages/formats/serialization/capnp.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Read Cap’n Proto segment tables and pointer trees, emit a single segment and pack words.

`Encode` · `Decode` · `Read` · `Text` · `AsText` · `Pack` · `Unpack`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.css](../../library/packages/formats/markup/css.hap)

[formats/markup](../../library/packages/formats/markup/package.hap)

Read CSS style rules and select elements by type, id, class and descendant combinators.

`Parse` · `Select`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.csv](../../library/packages/formats/csv/csv.hap)

[formats/csv](../../library/packages/formats/csv/package.hap)

Read and write typed records or text matrices, including quoted fields split across byte chunks. Use `std.formats.csv.Start` for text batches or `row std.formats.csv.StartRecords limits` for typed batches with original byte offsets.

`ParseStrict` · `Fragment` · `Parse` · `Write` · `Start` · `Feed` · `Finish` · `Records` · `Decode` · `Encode` · `StartRecords`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.docx](../../library/packages/data/archives/docx.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Write WordprocessingML paragraphs and read text runs from the main part.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.dotenv](../../library/packages/formats/properties/dotenv.hap)

[formats/properties](../../library/packages/formats/properties/package.hap)

Read literal environment assignments without expanding variables or modifying the process.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.edn](../../library/packages/formats/literals/edn.hap)

[formats/literals](../../library/packages/formats/literals/package.hap)

Read one EDN value with keywords, symbols, lists, vectors and maps.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.epub](../../library/packages/data/archives/epub.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Build EPUB 3 publications and extract the fixed single-chapter XHTML profile.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.flatbuffers](../../library/packages/formats/columnar/flatbuffers.hap)

[formats/columnar](../../library/packages/formats/columnar/package.hap)

Navigate checked offsets and read fields in little-endian FlatBuffers tables.

`Root` · `Field` · `Indirect` · `String`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.gguf](../../library/packages/formats/gguf/gguf.hap)

[formats/gguf](../../library/packages/formats/gguf/package.hap)

Read and write little-endian GGUF v3 metadata, dense weights and selected packed blocks. See [model files](guides/formats/models.md).

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.hcl](../../library/packages/formats/properties/hcl.hap)

[formats/properties](../../library/packages/formats/properties/package.hap)

Read HCL assignments and nested unlabelled or quoted-label blocks with literal JSON values.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.hdf5](../../library/packages/formats/scientific/hdf5.hap)

[formats/scientific](../../library/packages/formats/scientific/package.hap)

Exchange HDF5 groups, numeric or complex arrays and attributes with chunk indexes, shuffle, DEFLATE and Fletcher32.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.html](../../library/packages/formats/markup/html.hap)

[formats/markup](../../library/packages/formats/markup/package.hap)

Parse balanced HTML into navigable XML cursors and serialize HTML with void elements.

`Parse` · `Element` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.ini](../../library/packages/formats/properties/ini.hap)

[formats/properties](../../library/packages/formats/properties/package.hap)

Read ordered INI settings with section names.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.ion](../../library/packages/formats/literals/ion.hap)

[formats/literals](../../library/packages/formats/literals/package.hap)

Read one Amazon Ion text value with symbols, lists, S-expressions and structs.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.json](../../library/packages/formats/json/json.hap)

[formats/json](../../library/packages/formats/json/package.hap)

Read and write typed JSON. A bounded reader checks bytes, depth, items and digits. Project known fields or inspect an unknown document with immutable cursors. Distinguish missing fields from JSON null.

`Encode` · `Decode` · `DecodeWithin` · `DecodeCanonicalWithin` · `ProjectWithin` · `ParseWithin` · `Kind` · `Raw` · `At` · `Entries` · `Elements` · `As` · `null` · `Unpack` · `Parse` · `Pointer` · `Fragment` · `Patch` · `MergePatch` · `Path` · `Canonicalize` · `ParseSequence` · `WriteSequence`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.json5](../../library/packages/formats/json/json5.hap)

[formats/json](../../library/packages/formats/json/package.hap)

Read finite JSON5 values with comments, ASCII keys, single quotes and trailing commas.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.jsonc](../../library/packages/formats/json/jsonc.hap)

[formats/json](../../library/packages/formats/json/package.hap)

Read JSON with line and block comments while preserving strict comma rules.

`Parse`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.jsonschema](../../library/packages/formats/json/jsonschema.hap)

[formats/json](../../library/packages/formats/json/package.hap)

Validate a JSON cursor against a closed subset of JSON Schema assertions.

`Validate`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.latex](../../library/packages/formats/publishing/latex.hap)

[formats/publishing](../../library/packages/formats/publishing/package.hap)

Generate a UTF-8 LaTeX article from literal text paragraphs.

`Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.markdown](../../library/packages/formats/markup/markdown.hap)

[formats/markup](../../library/packages/formats/markup/package.hap)

Parse and edit positioned Markdown blocks and inline spans, query links and heading hierarchy or render escaped HTML.

`Parse` · `Inline` · `Write` · `Headings` · `Links` · `Slug` · `Render`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.mat](../../library/packages/formats/scientific/mat.hap)

[formats/scientific](../../library/packages/formats/scientific/package.hap)

Exchange named numeric, logical and complex arrays in MATLAB Level 4, Level 5 and HDF5-based 7.3 files.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.msgpack](../../library/packages/formats/serialization/msgpack.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Encode and decode MessagePack scalar, array and map values.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.ndjson](../../library/packages/formats/json/ndjson.hap)

[formats/json](../../library/packages/formats/json/package.hap)

Read individual JSON lines and write newline-delimited documents.

`Parse` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.netcdf](../../library/packages/formats/scientific/netcdf.hap)

[formats/scientific](../../library/packages/formats/scientific/package.hap)

Exchange NetCDF CDF-1, CDF-2 or CDF-5 variables, named axes, attributes and interleaved records.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.npy](../../library/packages/formats/scientific/npy.hap)

[formats/scientific](../../library/packages/formats/scientific/package.hap)

Exchange NumPy arrays, nested record fields and fixed subarrays with explicit padding in C or Fortran order.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.npz](../../library/packages/data/archives/npz.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Pack and unpack named NumPy arrays using the in-memory ZIP archive owner.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.odp](../../library/packages/data/archives/odp.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Exchange OpenDocument slides with one text frame per page.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.ods](../../library/packages/data/archives/ods.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Exchange a single rectangular OpenDocument sheet of literal text cells.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.odt](../../library/packages/data/archives/odt.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Package plain OpenDocument paragraphs and extract paragraph text.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.onnx](../../library/packages/formats/onnx/onnx.hap)

[formats/onnx](../../library/packages/formats/onnx/package.hap)

Exchange inline ONNX inference graphs with typed values, initializers, attributes and operator sets. See [model files](guides/formats/models.md).

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.orc](../../library/packages/formats/columnar/orc.hap)

[formats/columnar](../../library/packages/formats/columnar/package.hap)

Exchange nullable ORC stripes, text dictionaries and compressed streams. Project fields and seek row ranges through row indexes.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.parquet](../../library/packages/formats/columnar/parquet.hap)

[formats/columnar](../../library/packages/formats/columnar/package.hap)

Exchange Parquet row groups with list offsets, validity masks, logical types and compressed dictionary or PLAIN pages. Read structs, maps, delta and byte-stream split pages.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.pdf](../../library/packages/formats/publishing/pdf.hap)

[formats/publishing](../../library/packages/formats/publishing/package.hap)

Write styled multipage PDF with embedded Unicode text, vector paths, raster images, links and outlines.

`Encode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.plist](../../library/packages/formats/xml/plist.hap)

[formats/xml](../../library/packages/formats/xml/package.hap)

Read XML property lists as nested boxed dictionaries, arrays and typed scalar values.

`Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.pptx](../../library/packages/data/archives/pptx.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Generate text slides and read PowerPoint slides in presentation relationship order.

`Encode` · `DecodeWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.properties](../../library/packages/formats/properties/properties.hap)

[formats/properties](../../library/packages/formats/properties/package.hap)

Read, overlay and write [Java properties](guides/formats/properties.md) with UTF-8 or ISO-8859-1.

`Parse` · `Decode` · `DecodeLatin1` · `Format` · `Encode` · `EncodeLatin1` · `Lookup` · `Merge`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.formats.protobuf](../../library/packages/formats/serialization/protobuf.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Exchange [Protocol Buffers](guides/formats/interchange.md#protocol-buffers) with nested messages, maps, oneofs and binary descriptor sets.

`Encode` · `Decode` · `Descriptor`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.rtf](../../library/packages/formats/publishing/rtf.hap)

[formats/publishing](../../library/packages/formats/publishing/package.hap)

Exchange flat RTF paragraphs with signed UTF-16 escapes.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.safetensors](../../library/packages/formats/safetensors/safetensors.hap)

[formats/safetensors](../../library/packages/formats/safetensors/package.hap)

Read and write named dense tensors with checked data intervals and string metadata. See [model files](guides/formats/models.md).

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.sbe](../../library/packages/formats/serialization/sbe.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Encode a little-endian Simple Binary Encoding header and one fixed block.

`Encode` · `Decode`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.senml](../../library/packages/formats/senml/senml.hap)

[formats/senml](../../library/packages/formats/senml/package.hap)

Exchange SenML measurements and project numeric series onto arrays.

`Resolve` · `Features` · `Columns` · `Pack` · `Json` · `ParseJson` · `Cbor` · `ParseCbor` · `Xml` · `ParseXml`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.thrift](../../library/packages/formats/serialization/thrift.hap)

[formats/serialization](../../library/packages/formats/serialization/package.hap)

Exchange nested Thrift structs, sets, lists and maps using Binary and Compact Protocol.

`Encode` · `Decode` · `EncodeCompact` · `DecodeCompact`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.toml](../../library/packages/formats/properties/toml.hap)

[formats/properties](../../library/packages/formats/properties/package.hap)

Parse and format [TOML settings](guides/formats/interchange.md#toml-settings) with nested tables, array elements, multiline strings and civil times.

`Parse` · `Format`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.xdr](../../library/packages/formats/xdr/xdr.hap)

[formats/xdr](../../library/packages/formats/xdr/package.hap)

Encode and read External Data Representation values using a type description.

`Encode` · `Decode` · `Read`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.xlsx](../../library/packages/data/archives/xlsx.hap)

[data/archives](../../library/packages/data/archives/package.hap)

Exchange XLSX workbooks with typed cells, shared text, cached formulas, styles, civil dates and bounded worksheet ranges.

`Encode` · `ReadSheetWithin`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.xml](../../library/packages/formats/xml/xml.hap)

[formats/xml](../../library/packages/formats/xml/package.hap)

Read XML under explicit limits, match names across namespace prefixes, bind typed values and write escaped UTF-8.

See the [XML contract](catalog/formats.md#xml) and [delivery guide](../guides/xml.md). <!-- checkout -->

`Parse` · `ParseWithin` · `Document` · `Kind` · `Name` · `Position` · `Raw` · `Text` · `Attributes` · `Attribute` · `Namespaces` · `Children` · `Elements` · `Select` · `Descendants` · `Chars` · `CData` · `Comment` · `Instruction` · `Element` · `Write` · `Encode` · `Decode` · `DecodeWithin` · `As`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.formats.yaml](../../library/packages/formats/yaml/yaml.hap)

[formats/yaml](../../library/packages/formats/yaml/package.hap)

Load typed settings, parse JSON-compatible values or write normalized block YAML.

See the [YAML contract and examples](catalog/formats.md#yaml) for syntax and resource limits. <!-- checkout -->

`MediaType` · `ParseStream` · `Fragment` · `Parse` · `ParseWithin` · `Decode` · `DecodeWithin` · `Write` · `Encode`

[Contract](catalog/formats.md) <!-- checkout -->

## Geo

### [std.geo.json](../../library/packages/formats/geo/geojson.hap)

[formats/geo](../../library/packages/formats/geo/package.hap)

Read, validate and write [GeoJSON](guides/formats/interchange.md#geospatial-data) geometries, features and collections using JSON cursors.

`Parse` · `Valid` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.geo.sequence](../../library/packages/formats/geo/geosequence.hap)

[formats/geo](../../library/packages/formats/geo/package.hap)

Parse and frame GeoJSON text sequences or recover individual records after errors.

`Parse` · `Read` · `Write`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.geo.uri](../../library/packages/formats/geo/geouri.hap)

[formats/geo](../../library/packages/formats/geo/package.hap)

Read, write and compare geographic URIs and convert between WGS-84 locations and GeoJSON Points.

`Parse` · `Format` · `Equivalent` · `Point` · `FromPoint`

[Contract](catalog/formats.md) <!-- checkout -->

## Graph

### [std.graph](../../library/packages/math/graphs/graph.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Build directed or undirected graphs on vertex keys and convert between edge columns, adjacency lists and sparse or dense matrices. See [graph analysis](guides/math/graphs.md).

`FromEdges` · `FromMatrix` · `FromAdjacency` · `Edges` · `Adjacency` · `Transpose` · `Neighbors` · `Matrix` · `Sparse`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.centrality](../../library/packages/math/graphs/centrality.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Rank vertices by weighted PageRank, betweenness or outward closeness.

`Betweenness` · `Closeness` · `PageRank`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.components](../../library/packages/math/graphs/graphparts.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Partition a graph into weakly or strongly connected components.

`Connected` · `Strong`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.dag](../../library/packages/math/graphs/graphdag.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Order dependencies, resolve targets and return cycle witnesses.

`Topological` · `Cycle` · `Resolve`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.flow](../../library/packages/math/graphs/graphflow.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Compute a maximum flow and extract a minimum cut.

`MinCut` · `MaxFlow`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.matching](../../library/packages/math/graphs/matching.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Find maximum bipartite matchings and minimum-cost rectangular assignments.

`Assignment` · `Bipartite`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.path](../../library/packages/math/graphs/graphpath.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Find shortest paths, reconstruct routes and report negative cycles.

`Dijkstra` · `BellmanFord` · `FloydWarshall` · `AStar` · `Route`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.spatial](../../library/packages/math/spatial/spatial.hap)

[math/spatial](../../library/packages/math/spatial/package.hap)

Build balanced KD-trees and search by distance or bounding box. See [spatial queries](guides/math/graphs.md#search-a-point-cloud).

`KDTree` · `Nearest` · `Within` · `Range`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.traversal](../../library/packages/math/graphs/graphwalk.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Explore a graph in breadth-first or depth-first order and test reachability.

`BFS` · `DFS` · `Reachable`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.graph.tree](../../library/packages/math/graphs/spanning.hap)

[math/graphs](../../library/packages/math/graphs/package.hap)

Compute minimum spanning trees or forests of undirected graphs.

`Kruskal` · `Prim`

[Contract](catalog/arrays.md) <!-- checkout -->

## Graphics

### [std.graphics.camera](../../library/packages/graphics/geometry/camera.hap)

[graphics/geometry](../../library/packages/graphics/geometry/package.hap)

Construct right-handed binary64 view and projection matrices. See [audio, video and graphics](guides/media/audiovisual.md).

`LookAt` · `Perspective` · `Project`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.canvas](../../library/packages/graphics/drawing/canvas.hap)

[graphics/drawing](../../library/packages/graphics/drawing/package.hap)

Paint RGBA8 primitives and compound Bézier paths with clipping and compositing. See [audio, video and graphics](guides/media/audiovisual.md).

`Create` · `Rectangle` · `Line` · `Path` · `Circle` · `Gradient`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.font](../../library/packages/graphics/fonts/font.hap)

[graphics/fonts](../../library/packages/graphics/fonts/package.hap)

Find installed fonts, load and shape private faces, inspect OpenType tables and subset TrueType outlines. See [audio, video and graphics](guides/media/audiovisual.md).

`⎕ Lookup` · `Load` · `Shape` · `Inspect` · `Metrics` · `Glyphs` · `Advances` · `Coverage` · `Embedding` · `Subset` · `Fallback`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.layout](../../library/packages/graphics/layout/graphiclayout.hap)

[graphics/layout](../../library/packages/graphics/layout/package.hap)

Position blocks and tables and choose page breaks with configurable constraints.

`Paginate` · `Columns` · `Table` · `Flow`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.mesh](../../library/packages/graphics/geometry/mesh.hap)

[graphics/geometry](../../library/packages/graphics/geometry/package.hap)

Check indexed triangle geometry, gather vertices and simplify meshes by clustering. See [audio, video and graphics](guides/media/audiovisual.md).

`Create` · `Triangles` · `Simplify`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.render](../../library/packages/graphics/drawing/render.hap)

[graphics/drawing](../../library/packages/graphics/drawing/package.hap)

Draw indexed triangles with depth testing and a fragment program. See [audio, video and graphics](guides/media/audiovisual.md).

`Target` · `Draw`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.shader](../../library/packages/graphics/drawing/shader.hap)

[graphics/drawing](../../library/packages/graphics/drawing/package.hap)

Apply a Hapanta kernel or compile checked RGBA8 programs with texture reads, uniforms and channel masks. Eligible maps can run on a GPU. See [audio, video and graphics](guides/media/audiovisual.md).

`Compile` · `Apply` · `Invert` · `SwapRB`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.texture](../../library/packages/graphics/drawing/texture.hap)

[graphics/drawing](../../library/packages/graphics/drawing/package.hap)

Sample RGBA8 with nearest or bilinear filtering. See [audio, video and graphics](guides/media/audiovisual.md).

`Create` · `Sample`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.graphics.vector](../../library/packages/graphics/drawing/vector.hap)

[graphics/drawing](../../library/packages/graphics/drawing/package.hap)

Evaluate cubic Béziers, stroke polylines and fill polygons by parity or winding. See [audio, video and graphics](guides/media/audiovisual.md).

`Bezier` · `Fill` · `Stroke`

[Contract](catalog/encodings.md) <!-- checkout -->

## Hardware

### [std.hardware.bacnet](../../library/packages/system/hardware/bacnet/bacnet.hap)

[system/hardware/bacnet](../../library/packages/system/hardware/bacnet/package.hap)

BACnet/IP discovery and unsegmented property reads and writes, multiple access and scoped change-of-value subscriptions.

`Encode` · `Decode` · `Match` · `⎕ Call` · `⎕ WithSubscription` · `⎕ Receive`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.bluetooth](../../library/packages/system/hardware/buses/bthci.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

Frame Bluetooth HCI commands and events and split LE advertising data.

`Command` · `Event` · `Advertising`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.can](../../library/packages/system/hardware/industrial/canframe.hap)

[system/hardware/industrial](../../library/packages/system/hardware/industrial/package.hap)

Exchange Linux little-endian SocketCAN classic data frames.

`Encode` · `Parse`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.gpio](../../library/packages/system/hardware/buses/digitalpins.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

Read and drive logical GPIO lines with explicit active-low polarity.

`⎕ Read` · `⎕ Write`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.hid](../../library/packages/system/hardware/buses/hidreport.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

Handle fixed-size HID reports with a leading report ID.

`Report` · `Parse`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.i2c](../../library/packages/system/hardware/buses/twowire.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

Perform seven-bit I2C transfers with an optional repeated start.

`⎕ Transfer`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.modbus](../../library/packages/system/hardware/industrial/modbus.hap)

[system/hardware/industrial](../../library/packages/system/hardware/industrial/package.hap)

Frame Modbus TCP and RTU, match replies and exchange coils and register values.

`Tcp` · `ParseTcp` · `Rtu` · `ParseRtu` · `ReadHolding` · `ReadCoils` · `ReadDiscrete` · `ReadInputs` · `WriteCoil` · `WriteRegister` · `WriteCoils` · `WriteRegisters` · `MaskWrite` · `ReadWrite` · `Reply` · `⎕ Call`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.opcua](../../library/packages/system/hardware/opcua/opcua.hap)

[system/hardware/opcua](../../library/packages/system/hardware/opcua/package.hap)

UA Binary values, UA-TCP framing and OPC UA discovery, attribute, browsing, method, monitoring and subscription services.

`NodeId` · `ParseNodeId` · `Variant` · `ParseVariant` · `Encode` · `Decode` · `Request` · `Reply` · `⎕ Discover` · `⎕ WithSession` · `⎕ Call`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.serial](../../library/packages/system/hardware/ports/uart.hap)

[system/hardware/ports](../../library/packages/system/hardware/ports/package.hap)

Open one granted serial port for bounded serial reads and writes.

`⎕ WithPort`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.spi](../../library/packages/system/hardware/buses/spiduplex.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

Exchange full-duplex SPI bytes with a single chip-select interval.

`⎕ Exchange`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.hardware.usb](../../library/packages/system/hardware/buses/usbcontrol.hap)

[system/hardware/buses](../../library/packages/system/hardware/buses/package.hap)

List USB devices, split descriptors and issue control transfers through a device port.

`⎕ List` · `Descriptor` · `Setup` · `⎕ Control`

[Contract](catalog/execution.md) <!-- checkout -->

## HTTP

### [std.http](../../library/packages/web/http/core/http.hap)

[web/http/core](../../library/packages/web/http/core/package.hap)

Read an ASCII field section, construct HTTP responses, send requests, stream exchanges and serve low-level routes. The [fixture implementation](../../library/packages/web/http/core/visitors.hap) checks exact grants in Hapanta. An anonymous listener receives an empty list. The gateway establishes its own identity.

See the [web protocol guide](guides/web/http.md) for wire examples and implementation limits.

`TestUser` · `Can` · `Json` · `ParseFields` · `Get` · `Put` · `Post` · `Delete` · `⎕ Send` · `⎕ Serve` · `⎕ WithExchange` · `Method` · `Values` · `Date` · `Preconditions` · `Range` · `Negotiate`

[Contract](catalog/services.md) <!-- checkout -->

### [std.http.altsvc](../../library/packages/web/http/metadata/altsvc.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Read and select origin-authorized alternative endpoints.

`Parse` · `Write` · `Select` · `Frame` · `Read`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.auth](../../library/packages/web/http/auth/httpauth.hap)

[web/http/auth](../../library/packages/web/http/auth/package.hap)

Read challenges, encode Basic credentials and compute client Digest responses.

`Basic` · `ParseBasic` · `Challenge` · `Digest`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.bhttp](../../library/packages/web/http/binary/bhttp.hap)

[web/http/binary](../../library/packages/web/http/binary/package.hap)

Encode and decode known-length and indeterminate-length Binary HTTP messages.

`Request` · `Response` · `Parse`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.cache](../../library/packages/web/http/state/cache.hap)

[web/http/state](../../library/packages/web/http/state/package.hap)

Store response metadata, calculate current age and apply conditional revalidation.

`Directives` · `Store` · `Lookup` · `Revalidate` · `Invalidate`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.cookie](../../library/packages/web/http/state/cookie.hap)

[web/http/state](../../library/packages/web/http/state/package.hap)

Maintain an explicit cookie jar with domain, path, expiry, transport and site checks.

`Parse` · `Set` · `Store` · `Select` · `Header`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.digest](../../library/packages/web/http/signatures/digest.hap)

[web/http/signatures](../../library/packages/web/http/signatures/package.hap)

Generate and verify HTTP digest fields and negotiate algorithms.

`Make` · `Check` · `Want` · `Choose`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.hpack](../../library/packages/web/http/compression/hpack.hap)

[web/http/compression](../../library/packages/web/http/compression/package.hap)

Compress HTTP/2 field sections using static and dynamic entries and the HPACK Huffman code.

`Start` · `Encode` · `Decode` · `Huffman` · `Unhuffman`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.link](../../library/packages/web/http/metadata/link.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Read and write ordered Web Linking values with target references and parameters.

`Parse` · `Write`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.linktemplate](../../library/packages/web/http/metadata/linktemplate.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Expand link target and anchor templates against a base URI.

`Parse` · `Expand`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.metadata](../../library/packages/web/http/metadata/httpmeta.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Process retirement dates, internationalized parameters, filenames and well-known paths.

`Lifecycle` · `Dates` · `Encode` · `Decode` · `Disposition` · `Attachment` · `WellKnown`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.multipart](../../library/packages/web/http/content/multipart.hap)

[web/http/content](../../library/packages/web/http/content/package.hap)

Exchange binary form fields, repeated names and file parts.

`Parse` · `Write`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.ohttp](../../library/packages/web/http/oblivious/ohttp.hap)

[web/http/oblivious](../../library/packages/web/http/oblivious/package.hap)

Encapsulate requests and responses with single-use Oblivious HTTP contexts.

`Config` · `Keys` · `Open` · `Unseal` · `⎕ Gateway` · `⎕ Encapsulate` · `⎕ Respond`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.prefer](../../library/packages/web/http/metadata/prefer.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Negotiate HTTP preferences and WebDAV response behavior.

`Parse` · `Write` · `Applied` · `Dav`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.priority](../../library/packages/web/http/priority/priority.hap)

[web/http/priority](../../library/packages/web/http/priority/package.hap)

Read priorities and exchange HTTP/2 and HTTP/3 PRIORITY_UPDATE frames.

`Parse` · `Write` · `Update` · `Read`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.problem](../../library/packages/web/http/content/problem.hap)

[web/http/content](../../library/packages/web/http/content/package.hap)

Preserve JSON extensions when reading HTTP Problem Details.

`Parse` · `Write`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.qpack](../../library/packages/web/http/compression/qpack.hap)

[web/http/compression](../../library/packages/web/http/compression/package.hap)

Maintain directional HTTP/3 compression tables and exchange encoder instructions and decoder feedback.

`Start` · `Encode` · `Decode` · `Insert` · `Receive` · `Feedback`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.signature](../../library/packages/web/http/signatures/httpsig.hap)

[web/http/signatures](../../library/packages/web/http/signatures/package.hap)

Construct HTTP signature bases and authenticate selected message components.

`Base` · `Sign` · `Verify`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.status](../../library/packages/web/http/metadata/httpstatus.hap)

[web/http/metadata](../../library/packages/web/http/metadata/package.hap)

Interpret intermediary diagnostics, status codes, replay precautions and early hints.

`Cache` · `Proxy` · `Write` · `Code` · `EarlyData` · `EarlyHints`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.structured](../../library/packages/web/http/structured/structured.hap)

[web/http/structured](../../library/packages/web/http/structured/package.hap)

Parse and serialize typed HTTP field items, lists and dictionaries.

`Parse` · `Write`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.v1](../../library/packages/web/http/v1/http1.hap)

[web/http/v1](../../library/packages/web/http/v1/package.hap)

Read and write framed HTTP/1.1 messages and check protocol transitions.

`ParseRequest` · `ParseResponse` · `WriteRequest` · `WriteResponse` · `Transition`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.v2](../../library/packages/web/http/v2/http2.hap)

[web/http/v2](../../library/packages/web/http/v2/package.hap)

Frame HTTP/2 messages, track header continuations and borrow one duplex TLS request stream.

`Preface` · `Frame` · `Read` · `Start` · `Receive` · `Headers` · `Request` · `⎕ WithStream` · `⎕ Send` · `⎕ Next`

[Contract](catalog/web.md) <!-- checkout -->

### [std.http.v3](../../library/packages/web/http/v3/http3.hap)

[web/http/v3](../../library/packages/web/http/v3/package.hap)

Process HTTP/3 control and request frames on QUIC streams.

`Frame` · `Read` · `Start` · `Receive` · `Headers` · `Request`

[Contract](catalog/web.md) <!-- checkout -->

## Image

### [std.image](../../library/packages/media/images/image.hap)

[media/images](../../library/packages/media/images/package.hap)

Bridge packed RGBA8 rasters and named height, width and channel arrays.

`Pixels` · `FromPixels` · `Metadata`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.color](../../library/packages/media/processing/imgcolor.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Convert RGB triples and use D65 matrix color profiles.

`ToHsv` · `FromHsv` · `ToHsl` · `FromHsl` · `ToXyz` · `FromXyz` · `ToLab` · `FromLab` · `Convert`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.compose](../../library/packages/media/processing/imgcompose.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Combine straight-alpha layers and coverage masks.

`Over` · `Mask` · `Composite`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.features](../../library/packages/media/processing/imgfeatures.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Label connected regions and find local corner responses.

`Components` · `Corners`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.filter](../../library/packages/media/processing/imgfilter.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Apply spatial kernels and Sobel edge detection to packed rasters.

`Convolve` · `Blur` · `Sharpen` · `Edges`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.histogram](../../library/packages/media/processing/imghistogram.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Measure and remap byte-valued intensities.

`Count` · `Equalize` · `Contrast`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.morphology](../../library/packages/media/processing/imgmorphology.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Apply square structuring elements to grayscale planes.

`Erode` · `Dilate` · `Open` · `Close`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.image.transform](../../library/packages/media/processing/imgtransform.hap)

[media/processing](../../library/packages/media/processing/package.hap)

Resample packed RGBA8 images in pixel coordinates.

`Resize` · `Rotate` · `Crop` · `Flip` · `Affine`

[Contract](catalog/encodings.md) <!-- checkout -->

## IO

### [std.io](../../library/packages/system/files/io.hap)

[system/files](../../library/packages/system/files/package.hap)

Read bounded streams or individual frames, decode lines lazily with a per-line byte budget, copy bytes, write text and flush a sink.

`⎕ WithLines` · `⎕ Write` · `⎕ Flush` · `⎕ WriteLine` · `⎕ Copy` · `⎕ ReadAll` · `⎕ Hash` · `⎕ ReadText` · `⎕ WithReader` · `⎕ ReadExactly` · `⎕ ReadUntil` · `⎕ SkipExactly`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.archive](../../library/packages/system/archives/archive.hap)

[system/archives](../../library/packages/system/archives/package.hap)

Build deterministic ZIP files with optional stored members and extract bounded entries. See [system operations](guides/system/operations.md#stdioarchive).

`Create` · `Extract` · `Create64`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.console](../../library/packages/system/terminal/console.hap)

[system/terminal](../../library/packages/system/terminal/package.hap)

Read text or numbers and print values. See [terminal controls](guides/system/operations.md#stdioconsole).

`⎕ ReadLine` · `⎕ ReadI32` · `⎕ ReadF32` · `⎕ Print` · `⎕ Dimensions` · `⎕ ReadRaw` · `Color` · `Cursor`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.cpio](../../library/packages/system/archives/cpio.hap)

[system/archives](../../library/packages/system/archives/package.hap)

Read and write newc and checksummed CPIO archives.

`Create` · `CreateCrc` · `Extract`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.fs](../../library/packages/system/files/fs.hap)

[system/files](../../library/packages/system/files/package.hap)

Create, link, inspect and synchronize files beneath a granted directory. Query identity, extended attributes and capacity, manage sparse ranges and watch directory changes. Lend temporary files and directories, byte-range locks and memory mappings. Move a tree without replacement or stage several replacements with rollback. See [filesystem operations](guides/system/operations.md#stdiofs).

`⎕ WithRead` · `⎕ WithReplace` · `⎕ List` · `⎕ Metadata` · `⎕ ReadBytes` · `⎕ Hash` · `⎕ ReadText` · `⎕ ReplaceBytes` · `⎕ ReplaceText` · `⎕ WithTempDirectory` · `⎕ ReplaceMany` · `⎕ CreateDirectory` · `⎕ CreateDirectories` · `⎕ Remove` · `⎕ RemoveAll` · `⎕ Rename` · `⎕ Move` · `⎕ CopyFile` · `⎕ Append` · `⎕ Truncate` · `⎕ WithFile` · `⎕ Seek` · `⎕ ReadAt` · `⎕ WriteAt` · `⎕ Walk` · `⎕ Glob` · `⎕ Watch` · `⎕ Permissions` · `⎕ WithTempFile` · `⎕ WithLock` · `⎕ WithMapping` · `⎕ WithCreate` · `⎕ Sync` · `⎕ Sparse` · `⎕ Zero` · `⎕ Identity` · `⎕ SameFile` · `⎕ Canonical` · `⎕ Capacity` · `⎕ HardLink` · `⎕ SymbolicLink` · `⎕ ReadLink` · `⎕ Attribute` · `⎕ SetAttribute`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.path](../../library/packages/system/paths/path.hap)

[system/paths](../../library/packages/system/paths/package.hap)

Validate relative paths with scalar error offsets. Split names, change extensions and render a slash-separated path. Resolve references without traversing beyond the grant root.

`Relative` · `Parts` · `Append` · `Name` · `Parent` · `Stem` · `Extension` · `WithExtension` · `Render` · `Resolve`

[Contract](catalog/values.md) <!-- checkout -->

### [std.io.sevenzip](../../library/packages/system/archives/sevenzip.hap)

[system/archives](../../library/packages/system/archives/package.hap)

Write 7z Copy folders and read plain headers, including single LZMA and LZMA2 files.

`Create` · `Extract`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.io.tar](../../library/packages/system/archives/tar.hap)

[system/archives](../../library/packages/system/archives/package.hap)

Read regular TAR, USTAR and local PAX files and emit POSIX archives.

`Create` · `Extract`

[Contract](catalog/execution.md) <!-- checkout -->

## Ipc

### [std.ipc.bus](../../library/packages/system/ipc/ipcbus.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Authenticate a D-Bus peer with EXTERNAL and the expected GUID. Encode argument-free method calls and split bounded messages in either byte order. See [local communication](guides/system/operations.md#stdipc).

`⎕ Authenticate` · `Method` · `Parse`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.local](../../library/packages/system/ipc/ipclocal.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Delimit local byte-stream messages with a four-byte network-order length.

`Frame` · `Parse`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.pipe](../../library/packages/system/ipc/ipcpipe.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Exchange byte streams on one explicitly granted local pipe.

`⎕ WithServer` · `⎕ WithClient`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.queue](../../library/packages/system/ipc/ipcqueue.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Send and receive bounded datagrams through one granted local queue.

`⎕ WithReceiver` · `⎕ Send`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.rpc](../../library/packages/system/ipc/ipcrpc.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Exchange typed local calls and replies with explicit codecs and correlation IDs.

`⎕ Call` · `⎕ Reply`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.semaphore](../../library/packages/system/ipc/ipcsemaphore.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Try to acquire one permit in a named local semaphore.

`⎕ WithPermit`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.ipc.shared](../../library/packages/system/ipc/ipcshared.hap)

[system/ipc](../../library/packages/system/ipc/package.hap)

Create or borrow a named shared memory region with bounded byte access.

`⎕ WithRegion`

[Contract](catalog/execution.md) <!-- checkout -->

## Jmap

### [std.jmap](../../library/packages/messaging/jmap/core/jmap.hap)

[messaging/jmap/core](../../library/packages/messaging/jmap/core/package.hap)

Read JMAP sessions, build method batches, resolve result references and apply changes. See [JMAP](guides/messaging/mail.md#jmap).

`Session` · `Endpoint` · `Call` · `Request` · `Parse` · `Response` · `Reply` · `Resolve` · `Patch` · `QueryChanges` · `Changes` · `StateChange`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.jmap.blob](../../library/packages/messaging/jmap/blob/jmapblob.hap)

[messaging/jmap/blob](../../library/packages/messaging/jmap/blob/package.hap)

Compose blob uploads, read ranges and digests, and map blobs to related records.

`Call` · `Source` · `Assemble` · `Read` · `Lookup` · `Receipt`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.jmap.client](../../library/packages/messaging/jmap/client/jmapclient.hap)

[messaging/jmap/client](../../library/packages/messaging/jmap/client/package.hap)

Prepare session discovery and API requests, transfers and authenticated, bounded HTTP exchanges.

`Discover` · `Plan` · `Events` · `⎕ Exchange`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.jmap.mail](../../library/packages/messaging/mail/clients/jmapmail.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Build mail, submission and vacation methods, prepare drafts and import Internet messages.

`Call` · `Draft` · `Submit` · `Import` · `Mailbox` · `Email`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.jmap.sharing](../../library/packages/messaging/jmap/sharing/jmapsharing.hap)

[messaging/jmap/sharing](../../library/packages/messaging/jmap/sharing/package.hap)

Read principals, account ownership and sharing notifications and construct permission changes.

`Call` · `Principal` · `Owner` · `Notification` · `Share`

[Contract](catalog/messaging.md) <!-- checkout -->

## JOSE

### [std.jose.jwa](../../library/packages/security/jose/jwa.hap)

[security/jose](../../library/packages/security/jose/package.hap)

Sign and verify octets with an explicit JOSE algorithm. See [authentication and authorization](guides/security/authorization.md).

`Sign` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

### [std.jose.jwe](../../library/packages/security/jose/jwe.hap)

[security/jose](../../library/packages/security/jose/package.hap)

Encrypt and authenticate compact JSON Web Encryption messages. See [authentication and authorization](guides/security/authorization.md).

`⎕ Encrypt` · `Decrypt`

[Contract](catalog/services.md) <!-- checkout -->

### [std.jose.jwk](../../library/packages/security/jose/jwk.hap)

[security/jose](../../library/packages/security/jose/package.hap)

Import and export JSON Web Keys and select a key from a local set. See [authentication and authorization](guides/security/authorization.md).

`Encode` · `Decode` · `Select`

[Contract](catalog/services.md) <!-- checkout -->

### [std.jose.jws](../../library/packages/security/jose/jws.hap)

[security/jose](../../library/packages/security/jose/package.hap)

Authenticate compact and detached JSON Web Signatures. See [authentication and authorization](guides/security/authorization.md).

`Sign` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

### [std.jose.jwt](../../library/packages/security/jose/jwt.hap)

[security/jose](../../library/packages/security/jose/package.hap)

Issue and verify typed, signed JSON Web Tokens. See [authentication and authorization](guides/security/authorization.md).

`Issue` · `Verify`

[Contract](catalog/services.md) <!-- checkout -->

## LDAP

### [std.ldap](../../library/packages/directory/ldap/protocol/ldap.hap)

[directory/ldap/protocol](../../library/packages/directory/ldap/protocol/package.hap)

Frame LDAPv3 requests, replies and controls, including paging, StartTLS and password changes.

`Encode` · `Decode` · `Page` · `ReadPage` · `NextPage` · `PasswordModify` · `ReadPassword` · `PasswordResponse` · `StartTLS`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.auth](../../library/packages/directory/ldap/protocol/ldapauth.hap)

[directory/ldap/protocol](../../library/packages/directory/ldap/protocol/package.hap)

Track LDAP message IDs, authentication and StartTLS negotiation.

`Start` · `Send` · `Receive` · `Secured`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.client](../../library/packages/directory/ldap/client/ldapclient.hap)

[directory/ldap/client](../../library/packages/directory/ldap/client/package.hap)

Run a bounded LDAP operation on an authenticated TLS channel.

`⎕ OverTls`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.dn](../../library/packages/directory/ldap/syntax/ldapdn.hap)

[directory/ldap/syntax](../../library/packages/directory/ldap/syntax/package.hap)

Parse and render distinguished names with multi-valued RDNs and binary values.

`Parse` · `Format` · `Escape` · `Unescape` · `Parent`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.filter](../../library/packages/directory/ldap/syntax/ldapfilter.hap)

[directory/ldap/syntax](../../library/packages/directory/ldap/syntax/package.hap)

Convert between LDAP filter text, structured assertions and BER.

`Parse` · `Format` · `Escape` · `Encode` · `Decode`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.ldif](../../library/packages/directory/ldap/ldif/ldif.hap)

[directory/ldap/ldif](../../library/packages/directory/ldap/ldif/package.hap)

Read and write LDIF entry and change records.

`Parse` · `Format`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.match](../../library/packages/directory/ldap/schema/ldapmatch.hap)

[directory/ldap/schema](../../library/packages/directory/ldap/schema/package.hap)

Prepare internationalized strings, check syntaxes and evaluate search filters with three-valued logic.

`Prepare` · `Valid` · `Compare` · `Evaluate`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.schema](../../library/packages/directory/ldap/schema/ldapschema.hap)

[directory/ldap/schema](../../library/packages/directory/ldap/schema/package.hap)

Inspect the standard directory schema and check entries.

`Description` · `Attribute` · `ObjectClass` · `Definitions` · `Validate`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.ldap.url](../../library/packages/directory/ldap/url/ldapurl.hap)

[directory/ldap/url](../../library/packages/directory/ldap/url/package.hap)

Read and write LDAP URLs and derive search requests.

`Parse` · `Format` · `Search`

[Contract](catalog/protocols.md) <!-- checkout -->

## Mail

### [std.mail](../../library/packages/messaging/mail/message/mail.hap)

[messaging/mail/message](../../library/packages/messaging/mail/message/package.hap)

Read and write Internet messages with ordered UTF-8 headers, address groups and byte-preserving bodies.

See the [email and messaging guide](guides/messaging/mail.md) for MIME, mail access, delivery, syslog and IRC examples.

`Fields` · `WriteFields` · `Values` · `Address` · `Addresses` · `Parse` · `Write`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.aggregate](../../library/packages/messaging/mail/reports/aggregate.hap)

[messaging/mail/reports](../../library/packages/messaging/mail/reports/package.hap)

Read and emit DMARC aggregate XML, including bounded gzip transport and MIME attachments. See [DMARC reports](guides/messaging/mail.md#dmarc-reports).

`Write` · `Parse` · `Compress` · `Read` · `Attachment`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.authresults](../../library/packages/messaging/mail/authentication/authresults.hap)

[messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap)

Parse ordered authentication assessments and remove untrusted claims at a receiving boundary.

`Parse` · `Write` · `Remove`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.dkim](../../library/packages/messaging/mail/authentication/dkim.hap)

[messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap)

Sign original message octets and validate selector keys, canonicalization, header coverage and body hashes.

`Query` · `Key` · `Body` · `Sign` · `Verify`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.dmarc](../../library/packages/messaging/mail/authentication/dmarc.hap)

[messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap)

Discover organizational domains by DNS tree walk, align authenticated identities and authorize reporting destinations. See [email authentication](guides/messaging/mail.md#email-authentication).

`Parse` · `Queries` · `Discover` · `Evaluate` · `Authorize` · `Destinations`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.failure](../../library/packages/messaging/mail/reports/failure.hap)

[messaging/mail/reports](../../library/packages/messaging/mail/reports/package.hap)

Select DMARC failure notifications and exchange redacted authentication failure reports.

`Requested` · `Write` · `Parse`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.imap](../../library/packages/messaging/mail/clients/imap.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Read IMAP4rev2 responses and sequence sets, send tagged operations and coordinate continuations.

`Command` · `Read` · `Start` · `Send` · `Receive` · `Sequence` · `Mailbox`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.mediatype](../../library/packages/messaging/mail/mime/mediatype.hap)

[messaging/mail/mime](../../library/packages/messaging/mail/mime/package.hap)

Parse and write media types and extended parameters, query the IANA snapshot and check local registration proposals.

`Parse` · `Write` · `Lookup` · `Register` · `Parameters` · `FormatParameters`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.mime](../../library/packages/messaging/mail/mime/mime.hap)

[messaging/mail/mime](../../library/packages/messaging/mail/mime/package.hap)

Encode transfer bodies and encoded words, parse MIME entities, open multipart children and process text or disposition reports.

`Encode` · `Decode` · `EncodeWord` · `DecodeWords` · `Parse` · `Write` · `Multipart` · `Parts` · `Text` · `Flowed` · `Unflow` · `Fragment` · `Disposition` · `Check`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.mtasts](../../library/packages/messaging/mail/clients/mtasts.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Read MTA-STS discovery and policy records, retain unexpired policies and assess MX delivery.

`Discover` · `Parse` · `Apply` · `Refresh`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.pop3](../../library/packages/messaging/mail/clients/pop3.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Select POP services, process dot blocks and track authorization and deletion state.

`Command` · `Read` · `Start` · `Send` · `Receive` · `Discover`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.smtp](../../library/packages/messaging/mail/clients/smtp.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Frame SMTP transactions, check transport upgrades, negotiate internationalized envelopes and map enhanced email authentication failures to SMTP replies.

`Reply` · `Command` · `Data` · `Unstuff` · `Start` · `Send` · `Receive` · `Secured` · `AuthStatus`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.spf](../../library/packages/messaging/mail/authentication/spf.hap)

[messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap)

Evaluate envelope authentication against supplied DNS answers with bounded recursion and lookup budgets.

`Parse` · `Evaluate`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.submission](../../library/packages/messaging/mail/clients/submission.hap)

[messaging/mail/clients](../../library/packages/messaging/mail/clients/package.hap)

Select registered mail service ports and authenticated transport requirements.

`Plan`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.tlsrpt](../../library/packages/messaging/mail/reports/tlsrpt.hap)

[messaging/mail/reports](../../library/packages/messaging/mail/reports/package.hap)

Read TLS reporting destinations and exchange SMTP TLS report JSON.

`Record` · `Write` · `Parse`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.mail.unsubscribe](../../library/packages/messaging/mail/authentication/unsubscribe.hap)

[messaging/mail/authentication](../../library/packages/messaging/mail/authentication/package.hap)

Construct one-click list headers and prepare a consented, DKIM-covered HTTPS POST.

`Fields` · `Request`

[Contract](catalog/messaging.md) <!-- checkout -->

## Math

### [std.math](../../library/packages/math/functions/math.hap)

[math/functions](../../library/packages/math/functions/package.hap)

Use radians for trigonometry and pass the vertical coordinate first in `y std.math.Atan2 x`. All eight operations have Hapanta definitions for binary32 and binary64, including stable functions near zero and a scaled hypotenuse.

`Sin` · `Cos` · `Tan` · `Atan2` · `SinCos` · `Expm1` · `Log1p` · `Hypot`

[Contract](catalog/values.md) <!-- checkout -->

### [std.math.autodiff](../../library/packages/math/calculus/autodiff.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Differentiate a graph of real scalar operations by the chain rule. Push tangents forward or pull output weights back across shared nodes. See [automatic differentiation](guides/math/autodiff.md).

`Linearize` · `JVP` · `VJP` · `Gradient` · `Jacobian`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.combinatorics](../../library/packages/core/algorithms/counting.hap)

[core/algorithms](../../library/packages/core/algorithms/package.hap)

Count factorials and binomial coefficients with exact integers.

`Factorial` · `Binomial`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.complex](../../library/packages/math/functions/complex.hap)

[math/functions](../../library/packages/math/functions/package.hap)

Calculate with binary64 complex numbers in rectangular and polar coordinates.

`Add` · `Multiply` · `Divide` · `Conjugate` · `Polar` · `Rectangular` · `Exp` · `Log` · `Sqrt` · `Sin` · `Cos` · `Power`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.constraint](../../library/packages/math/programming/constraint.hap)

[math/programming](../../library/packages/math/programming/package.hap)

Find a finite-domain assignment with a predicate on partial solutions.

`Solve`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.decimal](../../library/packages/math/arithmetic/fixeddecimal.hap)

[math/arithmetic](../../library/packages/math/arithmetic/package.hap)

Round exact arithmetic to a declared number of decimal places.

`Quantize` · `Calculate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.differentiate](../../library/packages/math/calculus/differentiate.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Approximate derivatives on binary64 points with centered differences.

`Derivative` · `Jacobian` · `Hessian`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.distribution](../../library/packages/math/statistics/distribution.hap)

[math/statistics](../../library/packages/math/statistics/package.hap)

Probability laws for binary64 observations and reproducible inverse-transform sampling.

`PDF` · `CDF` · `Quantile` · `Sample`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.fft](../../library/packages/math/signals/fft.hap)

[math/signals](../../library/packages/math/signals/package.hap)

Compute complex multidimensional Fourier transforms and packed real spectra.

`Forward` · `Inverse` · `Real` · `Restore`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.finiteelement](../../library/packages/math/calculus/finiteelement.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Solve a one-dimensional Dirichlet Poisson problem on a nonuniform mesh.

`Poisson`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.geometry](../../library/packages/math/algebra/geometry.hap)

[math/algebra](../../library/packages/math/algebra/package.hap)

Compute vector products, planes, affine transforms, planar partitions and box intersections.

`Cross` · `Normalize` · `Plane` · `Intersect` · `Transform` · `Hull` · `Delaunay` · `Voronoi` · `Bounds` · `Clip` · `Contains` · `Ray` · `Overlap`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.integrate](../../library/packages/math/calculus/integrate.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Integrate samples or a pure callback with fixed or adaptive quadrature.

`Trapezoid` · `Simpson` · `Adaptive`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.interpolate](../../library/packages/math/calculus/interpolate.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Interpolate strictly ordered sample knots with linear and cubic curves.

`Linear` · `Cubic` · `Spline`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.interval](../../library/packages/math/arithmetic/interval.hap)

[math/arithmetic](../../library/packages/math/arithmetic/package.hap)

Enclose arithmetic and absolute errors with closed, exact rational bounds.

`Bounds` · `Calculate` · `Error`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.linalg](../../library/packages/math/algebra/linalg.hap)

[math/algebra](../../library/packages/math/algebra/package.hap)

Solve systems, decompose matrices and contract tensors. See [scientific computing](guides/math/scientific.md).

`SolveTriangular` · `Solve` · `Factor` · `LeastSquares` · `Trace` · `Determinant` · `Inverse` · `Power` · `QR` · `Cholesky` · `Eigen` · `SVD` · `Pseudoinverse` · `Rank` · `Condition` · `Norm` · `Exponential` · `Einsum`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.linearprogram](../../library/packages/math/programming/linearprogram.hap)

[math/programming](../../library/packages/math/programming/package.hap)

Solve rational linear programs in inequality form with two-phase simplex.

`Maximize`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.montecarlo](../../library/packages/math/statistics/montecarlo.hap)

[math/statistics](../../library/packages/math/statistics/package.hap)

Simulate scalar outcomes and integrate over boxes with reproducible streams.

`Simulate` · `Integrate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.number](../../library/packages/math/numbers/number.hap)

[math/numbers](../../library/packages/math/numbers/package.hap)

Convert and classify numbers, parse integers and floats, and round ties to even or away from zero. A two-term `∑` contraction in Hapanta supplies fused multiply-add.

`Fma` · `Convert` · `Parse` · `Round` · `Classify` · `Next`

[Contract](catalog/values.md) <!-- checkout -->

### [std.math.numbertheory](../../library/packages/math/arithmetic/numbertheory.hap)

[math/arithmetic](../../library/packages/math/arithmetic/package.hap)

Compute common divisors and elementary arithmetic functions on exact integers.

`Divisors` · `Totient` · `Mobius` · `GCD` · `LCM`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.ode](../../library/packages/math/calculus/ode.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Advance scalar and vector initial value problems with explicit time steps.

`Solve`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.optimize](../../library/packages/math/calculus/optimize.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Bracket roots and minima, follow unconstrained or projected gradients and fit nonlinear least squares.

`Root` · `Minimize` · `Descent` · `Projected` · `LeastSquares`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.pde](../../library/packages/math/calculus/pde.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Advance the one-dimensional heat equation with fixed endpoint temperatures.

`Heat`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.polynomial](../../library/packages/math/calculus/polynomial.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Work with polynomial coefficients in order of increasing degree.

`Evaluate` · `Differentiate` · `Interpolate` · `Roots`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.precision](../../library/packages/math/arithmetic/precision.hap)

[math/arithmetic](../../library/packages/math/arithmetic/package.hap)

Compute binary floating-point values with a caller-selected significand width.

`Quantize` · `Calculate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.quaternion](../../library/packages/math/algebra/quaternion.hap)

[math/algebra](../../library/packages/math/algebra/package.hap)

Compose and interpolate scalar-first rotations and apply rigid transforms.

`AxisAngle` · `Slerp` · `Multiply` · `Transform`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.random](../../library/packages/math/random/random.hap)

[math/random](../../library/packages/math/random/package.hap)

Generate repeatable sequences, shuffle, sample and feed a reservoir from an explicit state.

`Seed` · `Take` · `Split` · `Choice` · `Shuffle` · `Sample` · `Weighted` · `Reservoir` · `Feed`

[Contract](catalog/values.md) <!-- checkout -->

### [std.math.sequence](../../library/packages/math/calculus/recurrences.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Generate finite recurrences and sum a convergent series under a term budget.

`Recurrence` · `Series`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.signal](../../library/packages/math/signals/signal.hap)

[math/signals](../../library/packages/math/signals/package.hap)

Filter, resample, correlate and inspect real signals.

`Convolve` · `Correlate` · `Autocorrelation` · `Filter` · `Smooth` · `Peaks` · `Resample` · `Window` · `Spectrum`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.sparse](../../library/packages/math/algebra/sparse.hap)

[math/algebra](../../library/packages/math/algebra/package.hap)

Store coordinate or compressed entries with zero-based integer positions, combine matrices, factor and solve sparse systems.

`FromEntries` · `Entries` · `Dense` · `Multiply` · `Transpose` · `Add` · `Compress` · `Expand` · `Cholesky` · `Iterate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.special](../../library/packages/math/functions/special.hap)

[math/functions](../../library/packages/math/functions/package.hap)

Evaluate real gamma, beta, error and cylindrical Bessel functions.

`LogGamma` · `Gamma` · `Beta` · `Erf` · `BesselJ`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.stats](../../library/packages/math/statistics/stats.hap)

[math/statistics](../../library/packages/math/statistics/package.hap)

Compute means, exact variance from samples or frequency tables, quantiles and moving averages. Estimate covariance, fit regressions, update probabilities, resample, test hypotheses and estimate survival and density.

`Mean` · `Variance` · `Quantile` · `Median` · `WeightedMean` · `Covariance` · `FitLine` · `RollingMean` · `Describe` · `StandardDeviation` · `Correlation` · `Mode` · `Moments` · `Outliers` · `Regression` · `PolynomialRegression` · `MeanTest` · `Confidence` · `Bayes` · `ANOVA` · `ChiSquare` · `MannWhitney` · `KaplanMeier` · `Density` · `Adjust` · `Bootstrap` · `Permutation`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.symbolic](../../library/packages/math/calculus/symbolic.hap)

[math/calculus](../../library/packages/math/calculus/package.hap)

Simplify and differentiate exact multivariate polynomial expression trees.

`Simplify` · `Differentiate` · `Evaluate`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.timeseries](../../library/packages/math/statistics/timeseries.hap)

[math/statistics](../../library/packages/math/statistics/package.hap)

Aggregate observations, forecast, filter noisy measurements and detect changes in the mean.

`Lag` · `Lead` · `Resample` · `EMA` · `ARIMA` · `Kalman` · `ChangePoint`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.units](../../library/packages/math/measurement/units.hap)

[math/measurement](../../library/packages/math/measurement/package.hap)

Convert physical quantities through SI base dimensions and compose units.

`Quantity` · `Convert` · `Add` · `Multiply` · `Divide`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.math.wavelet](../../library/packages/math/signals/wavelet.hap)

[math/signals](../../library/packages/math/signals/package.hap)

Decompose, reconstruct and denoise signals with orthonormal Haar wavelets.

`Forward` · `Inverse` · `Denoise`

[Contract](catalog/arrays.md) <!-- checkout -->

## Media

### [std.media.aac](../../library/packages/media/audio/aac.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Split one AAC ADTS frame. See [audio, video and graphics](guides/media/audiovisual.md).

`Frame`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.aiff](../../library/packages/media/audio/aiff.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Exchange integer PCM in AIFF files. See [audio, video and graphics](guides/media/audiovisual.md).

`Encode` · `Decode`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ambisonics](../../library/packages/media/audio/ambisonics.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Ambisonic channel numbering, mappings and Q15 demixing.

`Layout` · `Acn` · `Component` · `Mapping` · `Demix`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.audio](../../library/packages/media/audio/audio.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Mix, scale, linearly resample and delay interleaved PCM16 tracks. See [audio, video and graphics](guides/media/audiovisual.md).

`Mix` · `Normalize` · `Resample` · `Echo` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.avi](../../library/packages/media/containers/transport/avi.hap)

[media/containers/transport](../../library/packages/media/containers/transport/package.hap)

Inspect a RIFF AVI file and its media chunks. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.avif](../../library/packages/media/images/avif.hap)

[media/images](../../library/packages/media/images/package.hap)

Inspect AVIF primary items and exchange AV1 still images. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin` · `Pack`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.bmp](../../library/packages/media/images/bmp.hap)

[media/images](../../library/packages/media/images/package.hap)

Read Windows bitmaps and write alpha-preserving V4 bitmaps. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.capture](../../library/packages/media/devices/capture.hap)

[media/devices](../../library/packages/media/devices/package.hap)

Capture a bounded camera frame or a region of the primary screen. See [audio, video and graphics](guides/media/audiovisual.md).

`⎕ Camera` · `⎕ Screen`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.cur](../../library/packages/media/portable/cur.hap)

[media/portable](../../library/packages/media/portable/package.hap)

Exchange single PNG-backed CUR files.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.dds](../../library/packages/media/textures/dds.hap)

[media/textures](../../library/packages/media/textures/package.hap)

Exchange uncompressed RGBA8 two-dimensional DDS textures.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.devices](../../library/packages/media/devices/devices.hap)

[media/devices](../../library/packages/media/devices/package.hap)

Borrow a PCM16 microphone or playback stream. See [audio, video and graphics](guides/media/audiovisual.md).

`⎕ WithMicrophone` · `⎕ WithSpeakers`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ebml](../../library/packages/media/containers/matroska/ebml.hap)

[media/containers/matroska](../../library/packages/media/containers/matroska/package.hap)

EBML variable-length integers, element headers and payloads.

`Vint` · `ReadVint` · `Read` · `Element` · `Encode` · `Decode` · `Unsigned` · `Integer`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.exif](../../library/packages/media/images/exif.hap)

[media/images](../../library/packages/media/images/package.hap)

Read an EXIF application segment and its first TIFF directory. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.exr](../../library/packages/media/scientific/openexr.hap)

[media/scientific](../../library/packages/media/scientific/package.hap)

Exchange scanline OpenEXR FLOAT channels.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.fits](../../library/packages/media/scientific/fits.hap)

[media/scientific](../../library/packages/media/scientific/package.hap)

Exchange unsigned byte FITS primary images.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.flac](../../library/packages/media/audio/flac.hap)

[media/audio](../../library/packages/media/audio/package.hap)

FLAC metadata and interleaved little-endian PCM.

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.gif](../../library/packages/media/images/gif.hap)

[media/images](../../library/packages/media/images/package.hap)

Read GIF frames and write indexed GIF89a images. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.gltf](../../library/packages/media/models/gltf.hap)

[media/models](../../library/packages/media/models/package.hap)

Read glTF 2.0 documents and exchange aligned GLB binary chunks. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse` · `Pack`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.hdr](../../library/packages/media/scientific/rgbe.hap)

[media/scientific](../../library/packages/media/scientific/package.hap)

Exchange Radiance RGBE data.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.heif](../../library/packages/media/images/heif.hap)

[media/images](../../library/packages/media/images/package.hap)

Exchange a primary HEVC still and decode through installed HEIF support.

`Parse` · `Pack` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.hls](../../library/packages/media/streaming/hls/hls.hap)

[media/streaming/hls](../../library/packages/media/streaming/hls/package.hap)

Read, write and compare HLS playlists, select variants and resolve segment URIs.

`Parse` · `Write` · `Attributes` · `Select` · `Resolve` · `Reload`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.media.ico](../../library/packages/media/portable/ico.hap)

[media/portable](../../library/packages/media/portable/package.hap)

Exchange single PNG-backed ICO files.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.id3](../../library/packages/media/metadata/id3.hap)

[media/metadata](../../library/packages/media/metadata/package.hap)

Inspect ID3v2.3 and ID3v2.4 frame data. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.jpeg](../../library/packages/media/images/jpeg.hap)

[media/images](../../library/packages/media/images/package.hap)

Inspect JPEG marker streams and convert photographic pixels. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.jxl](../../library/packages/media/images/jxl.hap)

[media/images](../../library/packages/media/images/package.hap)

Read JPEG XL canvas dimensions and exchange encoded codestreams.

`Parse` · `Pack`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ktx](../../library/packages/media/textures/ktx.hap)

[media/textures](../../library/packages/media/textures/package.hap)

Exchange uncompressed RGBA8 two-dimensional KTX textures.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ktx2](../../library/packages/media/textures/ktx2.hap)

[media/textures](../../library/packages/media/textures/package.hap)

Exchange uncompressed RGBA8 two-dimensional KTX2 textures.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.matroska](../../library/packages/media/containers/matroska/matroska.hap)

[media/containers/matroska](../../library/packages/media/containers/matroska/package.hap)

Matroska tracks, clusters, timestamps and laced blocks.

`Parse` · `Decode` · `Encode` · `Block` · `ReadBlock`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.movie](../../library/packages/media/containers/iso/movie.hap)

[media/containers/iso](../../library/packages/media/containers/iso/package.hap)

Inspect MP4 and QuickTime MOV boxes, movie timing and track handlers. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.mp3](../../library/packages/media/audio/mp3.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Read MPEG Layer III frame lengths and timing. See [audio, video and graphics](guides/media/audiovisual.md).

`Frame`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.mpegts](../../library/packages/media/containers/transport/mpegts.hap)

[media/containers/transport](../../library/packages/media/containers/transport/package.hap)

Read and frame 188-byte MPEG transport packets. See [audio, video and graphics](guides/media/audiovisual.md).

`Packet` · `Encode`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.obj](../../library/packages/media/models/obj.hap)

[media/models](../../library/packages/media/models/package.hap)

Read position and face geometry from Wavefront OBJ text. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ogg](../../library/packages/media/containers/ogg/ogg.hap)

[media/containers/ogg](../../library/packages/media/containers/ogg/package.hap)

Ogg pages, packets, content types and Opus encapsulation.

`Read` · `Page` · `Encode` · `Decode` · `Packets` · `MediaType` · `OpusHead` · `ReadOpusHead` · `OpusTags` · `ReadOpusTags` · `MuxOpus` · `DemuxOpus`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.opus](../../library/packages/media/audio/opus.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Opus packet framing, PCM encoding and stateful decoding.

`Parse` · `Pack` · `Encode` · `EncodePackets` · `Decode` · `DecodePackets`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.pbm](../../library/packages/media/portable/pbm.hap)

[media/portable](../../library/packages/media/portable/package.hap)

Read plain and raw PBM maps and write binary maps.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.pgm](../../library/packages/media/portable/pgm.hap)

[media/portable](../../library/packages/media/portable/package.hap)

Read plain and raw PGM maps and write binary maps.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.png](../../library/packages/media/images/png.hap)

[media/images](../../library/packages/media/images/package.hap)

Read and write PNG images with checked chunks and bounded inflation. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.ppm](../../library/packages/media/portable/ppm.hap)

[media/portable](../../library/packages/media/portable/package.hap)

Read plain and raw PPM maps and write binary maps.

`Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.qoi](../../library/packages/media/images/qoi.hap)

[media/images](../../library/packages/media/images/package.hap)

Read and write QOI 1.0 RGBA images. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.rtp](../../library/packages/media/streaming/rtp/rtp.hap)

[media/streaming/rtp](../../library/packages/media/streaming/rtp/package.hap)

Encode and decode RTP datagrams and packetize Opus, H.264 and HEVC.

`Encode` · `Decode` · `Opus` · `H264` · `ReadH264` · `H265` · `ReadH265` · `Packetize` · `Reassemble`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.media.rtsp](../../library/packages/media/streaming/rtsp/rtsp.hap)

[media/streaming/rtsp](../../library/packages/media/streaming/rtsp/package.hap)

Read and write RTSP 2.0 messages and interleaved frames and track playback sessions.

`Read` · `Write` · `Interleave` · `Transport` · `Session` · `Range` · `Start` · `Transition`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.media.sdp](../../library/packages/media/streaming/sdp/sdp.hap)

[media/streaming/sdp](../../library/packages/media/streaming/sdp/package.hap)

Read and write SDP sessions, media sections, attributes and RTP format mappings.

`Parse` · `Write` · `Attributes` · `Formats`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.media.srtp](../../library/packages/media/streaming/rtp/srtp.hap)

[media/streaming/rtp](../../library/packages/media/streaming/rtp/package.hap)

Protect RTP and RTCP with AES-GCM or AES-CM and HMAC, rollover and replay protection. See [telephony](guides/network/telephony.md).

`Derive` · `Start` · `Protect` · `Unprotect`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.media.svg](../../library/packages/media/vector/svg.hap)

[media/vector](../../library/packages/media/vector/package.hap)

Read, render and write static SVG rectangles and circles.

`Parse` · `Write` · `RenderWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.tiff](../../library/packages/media/images/tiff.hap)

[media/images](../../library/packages/media/images/package.hap)

Read classic TIFF directories and write RGBA strips. See [image formats](guides/media/formats.md).

`Parse` · `Encode` · `Decode` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.video](../../library/packages/media/video/video.hap)

[media/video](../../library/packages/media/video/package.hap)

Split AVC, HEVC, AV1 and VP9 elementary units and decode supported video tracks. See [audio, video and graphics](guides/media/audiovisual.md).

`AnnexB` · `Av1` · `Vp9` · `DecodeWithin`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.vorbis](../../library/packages/media/containers/ogg/vorbis.hap)

[media/containers/ogg](../../library/packages/media/containers/ogg/package.hap)

Extract a Vorbis logical stream from Ogg. See [audio, video and graphics](guides/media/audiovisual.md).

`Demux`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.wav](../../library/packages/media/audio/wav.hap)

[media/audio](../../library/packages/media/audio/package.hap)

Exchange integer PCM in RIFF/WAVE files. See [audio, video and graphics](guides/media/audiovisual.md).

`Encode` · `Decode`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.webp](../../library/packages/media/images/webp.hap)

[media/images](../../library/packages/media/images/package.hap)

Inspect WebP images and animations and round-trip straight RGBA with a portable lossless literal codec.

`Parse` · `Encode` · `Decode` · `DecodeWithin` · `Write`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.media.xmp](../../library/packages/media/metadata/xmp.hap)

[media/metadata](../../library/packages/media/metadata/package.hap)

Read XMP RDF descriptions using expanded XML names. See [audio, video and graphics](guides/media/audiovisual.md).

`Parse`

[Contract](catalog/encodings.md) <!-- checkout -->

## ML

### [std.ml.activation](../../library/packages/ml/training/activation.hap)

[ml/training](../../library/packages/ml/training/package.hap)

Apply elementwise activations and stable final-axis probabilities. See [training](guides/ml/training.md).

`ReLU` · `GELU` · `Sigmoid` · `Softmax`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.classification](../../library/packages/ml/supervised/classification.hap)

[ml/supervised](../../library/packages/ml/supervised/package.hap)

Classify continuous features by neighbors, a binary decision tree or Gaussian naïve Bayes.

`KNN` · `DecisionTree` · `NaiveBayes` · `Predict`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.clustering](../../library/packages/ml/unsupervised/clustering.hap)

[ml/unsupervised](../../library/packages/ml/unsupervised/package.hap)

Partition observations by centroids, density or agglomerative linkage. See [fitting models](guides/ml/models.md).

`KMeans` · `Predict` · `DBSCAN` · `Hierarchical`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.decomposition](../../library/packages/ml/unsupervised/decomposition.hap)

[ml/unsupervised](../../library/packages/ml/unsupervised/package.hap)

Project observations onto principal or independent components, or fit nonnegative factors.

`PCA` · `ICA` · `NMF` · `Project`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.loss](../../library/packages/ml/training/loss.hap)

[ml/training](../../library/packages/ml/training/package.hap)

Evaluate mean losses together with their prediction gradients.

`MSE` · `Huber` · `CrossEntropy`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.metrics](../../library/packages/ml/evaluation/metrics.hap)

[ml/evaluation](../../library/packages/ml/evaluation/package.hap)

Score classification results with label-aware counts and tie-aware binary ROC curves.

`Accuracy` · `Confusion` · `F1` · `ROC` · `AUC`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.optimizer](../../library/packages/ml/training/optimizer.hap)

[ml/training](../../library/packages/ml/training/package.hap)

Advance explicit parameter and moment arrays by one training step.

`Start` · `SGD` · `Adam` · `AdamW` · `RMSProp`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.preprocessing](../../library/packages/ml/preparation/preprocessing.hap)

[ml/preparation](../../library/packages/ml/preparation/package.hap)

Fit column statistics, transform held-out observations, normalize rows and encode categories. See [preparing data](guides/ml/evaluation.md).

`Standardize` · `Transform` · `Normalize` · `Categorical` · `OneHot`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.regression](../../library/packages/ml/supervised/regression.hap)

[ml/supervised](../../library/packages/ml/supervised/package.hap)

Fit linear or binary responses with an unpenalized intercept. See [fitting models](guides/ml/models.md).

`Logistic` · `Ridge` · `Lasso` · `Predict`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.tensor](../../library/packages/ml/tensors/tensor.hap)

[ml/tensors](../../library/packages/ml/tensors/package.hap)

Contract axes, decompose tensors and apply strided spatial filters to batches. See [training](guides/ml/training.md).

`Contract` · `Pool` · `Convolve` · `HOSVD`

[Contract](catalog/arrays.md) <!-- checkout -->

### [std.ml.validation](../../library/packages/ml/evaluation/validation.hap)

[ml/evaluation](../../library/packages/ml/evaluation/package.hap)

Split observation indices reproducibly and score held-out folds. See [evaluation](guides/ml/evaluation.md).

`TrainTestSplit` · `KFold` · `CrossValidate`

[Contract](catalog/arrays.md) <!-- checkout -->

## Net

### [std.net](../../library/packages/network/transport/net.hap)

[network/transport](../../library/packages/network/transport/package.hap)

Parse and print IP addresses, resolve an allowed name and borrow TCP connections. The [Internet protocols](guides/network/protocols.md) use paths such as `std.net.ip` and `std.net.tcp`.

`ParseAddress` · `FormatAddress` · `⎕ Resolve` · `⎕ WithConnection` · `⎕ WithListener`

[Contract](catalog/services.md) <!-- checkout -->

### [std.net.amqp](../../library/packages/messaging/amqp/v1/amqp.hap)

[messaging/amqp/v1](../../library/packages/messaging/amqp/v1/package.hap)

Encode AMQP 1.0 values, performatives, SASL and message sections. See [database and broker protocols](guides/messaging/brokers.md#amqp).

`Header` · `Protocol` · `Encode` · `Decode` · `Write` · `Read` · `Data` · `Message` · `Publish`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.amqp091](../../library/packages/messaging/amqp/v091/amqp091.hap)

[messaging/amqp/v091](../../library/packages/messaging/amqp/v091/package.hap)

Frame AMQP 0-9-1 channels, exchange field tables and assemble content deliveries. See [database and broker protocols](guides/messaging/brokers.md#amqp091).

`Header` · `Write` · `Read` · `Table` · `Fields` · `Method` · `Content` · `Assemble`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.cdns](../../library/packages/network/telemetry/dns/cdns.hap)

[network/telemetry/dns](../../library/packages/network/telemetry/dns/package.hap)

Store DNS transactions, address events and malformed messages in [C-DNS blocks](guides/network/telemetry.md).

`Encode` · `Decode`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.dhcpv4](../../library/packages/network/configuration/dhcpv4.hap)

[network/configuration](../../library/packages/network/configuration/package.hap)

Exchange DHCPv4 address and stateless configuration messages for an Ethernet client.

`Encode` · `Decode` · `Discover` · `Request` · `Lease` · `Renew` · `Decline` · `Release` · `Inform` · `Parameters`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.dhcpv6](../../library/packages/network/configuration/dhcpv6.hap)

[network/configuration](../../library/packages/network/configuration/package.hap)

Encode DHCPv6 and relay messages, track address and prefix leases and schedule transmissions.

`Encode` · `Decode` · `Unwrap` · `Association` · `ParseAssociation` · `Solicit` · `Match` · `Select` · `Request` · `Lease` · `Confirm` · `Renew` · `Rebind` · `Release` · `Decline` · `InformationRequest` · `Parameters` · `Transmission`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.dns](../../library/packages/network/dns/dns.hap)

[network/dns](../../library/packages/network/dns/package.hap)

Encode questions, read DNS sections and exchange a query over UDP, TCP, TLS or HTTPS.

`Query` · `Decode` · `Frame` · `Unframe` · `⎕ OverUdp` · `⎕ OverTcp` · `⎕ OverTls` · `⎕ OverHttps`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.dnssd](../../library/packages/network/dns/dnssd.hap)

[network/dns](../../library/packages/network/dns/package.hap)

Browse services, advertise an instance and correlate PTR, SRV, TXT and address records.

`Browse` · `Announce` · `Attributes` · `Resolve` · `⎕ Discover`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.dtls](../../library/packages/network/dtls/dtls.hap)

[network/dtls](../../library/packages/network/dtls/package.hap)

Exchange authenticated datagrams using the [DTLS 1.3 PSK profile](guides/network/protocols.md#dtls-13).

`⎕ Client` · `⎕ Server` · `Finish` · `Protect` · `⎕ Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ftp](../../library/packages/network/transfer/ftp/ftp.hap)

[network/transfer/ftp](../../library/packages/network/transfer/ftp/package.hap)

Encode FTP commands, parse replies and listings, and transfer files over plain FTP or FTPS.

`Command` · `Reply` · `Passive` · `Features` · `Listing` · `Entry` · `⎕ Transfer` · `⎕ TransferTls` · `⎕ WithClient` · `⎕ WithTls` · `⎕ Call`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.icmp](../../library/packages/network/packets/icmp.hap)

[network/packets](../../library/packages/network/packets/package.hap)

Construct echo requests and replies and validate ICMPv4 and ICMPv6 messages.

`Encode` · `Decode` · `Echo` · `⎕ Ping`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ip](../../library/packages/network/packets/ip.hap)

[network/packets](../../library/packages/network/packets/package.hap)

Check Internet checksums and encode or validate IP datagrams. Use `std.net` for address literals.

`Checksum` · `Encode` · `Decode`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ipfix](../../library/packages/network/telemetry/flow/ipfix.hap)

[network/telemetry/flow](../../library/packages/network/telemetry/flow/package.hap)

Manage IPFIX templates, encode and decode messages and aggregate flows. See [telemetry](guides/network/telemetry.md).

`Element` · `Field` · `Unsigned` · `Number` · `Template` · `Options` · `Withdraw` · `Data` · `Session` · `Encode` · `Decode` · `Unframe` · `Flows` · `Aggregate`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ipp](../../library/packages/network/printing/ipp/ipp.hap)

[network/printing/ipp](../../library/packages/network/printing/ipp/package.hap)

Encode IPP messages, manage print jobs and contact printers using HTTP or HTTPS. See [printing](guides/network/protocols.md#printing).

`Attribute` · `Value` · `Encode` · `Decode` · `Values` · `Operation` · `Request` · `Respond` · `Check` · `Printer` · `Jobs` · `Advance` · `Endpoint` · `Plan` · `⎕ Exchange`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.irc](../../library/packages/messaging/irc/irc.hap)

[messaging/irc](../../library/packages/messaging/irc/package.hap)

Read IRC messages, maintain channels and server links, and route messages to local users and downstream peers.

`Read` · `Write` · `Fold` · `Channel` · `Start` · `Receive` · `Route`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.kafka](../../library/packages/messaging/kafka/kafka.hap)

[messaging/kafka](../../library/packages/messaging/kafka/package.hap)

Exchange Kafka record batches and consumer offsets and assign topic partitions to group members. See [database and broker protocols](guides/messaging/brokers.md#kafka).

`Request` · `Read` · `Response` · `Reply` · `Versions` · `Metadata` · `Produce` · `Fetch` · `Offsets` · `Commit` · `Join` · `Assign` · `Sync` · `Heartbeat` · `Batch` · `Records` · `Results` · `Publish`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.matrix](../../library/packages/messaging/matrix/matrix.hap)

[messaging/matrix](../../library/packages/messaging/matrix/package.hap)

Matrix client-server requests, room timelines, event inspection and HTTPS exchanges.

`Request` · `Event` · `Reply` · `⎕ Call`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.mdns](../../library/packages/network/dns/mdns.hap)

[network/dns](../../library/packages/network/dns/package.hap)

Read multicast records and issue a one-shot question on the local link.

`Query` · `Decode` · `⎕ Lookup`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.membership](../../library/packages/network/coordination/membership/membership.hap)

[network/coordination/membership](../../library/packages/network/coordination/membership/package.hap)

Track peer incarnations, scheduled and manual probes, refutations and failure deadlines.

`Start` · `Leave` · `Encode` · `Decode` · `Probe` · `Receive` · `Schedule` · `Tick` · `Admit`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.mqtt](../../library/packages/messaging/mqtt/mqtt.hap)

[messaging/mqtt](../../library/packages/messaging/mqtt/package.hap)

Exchange MQTT 5 control packets and track acknowledgements, subscriptions and QoS delivery. See [database and broker protocols](guides/messaging/brokers.md#mqtt).

`Write` · `Read` · `Matches` · `Start` · `Advance` · `Publish`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.nats](../../library/packages/messaging/nats/nats.hap)

[messaging/nats](../../library/packages/messaging/nats/package.hap)

Exchange core NATS commands, binary publications and server deliveries. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Connect` · `Subscribe` · `Publish` · `Read`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.netconf](../../library/packages/network/management/netconf/netconf.hap)

[network/management/netconf](../../library/packages/network/management/netconf/package.hap)

Negotiate NETCONF, frame base 1.0 or 1.1 messages correlate replies and consume event subscriptions.

`Hello` · `Request` · `Frame` · `Unframe` · `Negotiate` · `Reply` · `Subscription` · `Notification` · `⎕ Receive` · `⎕ Call` · `⎕ WithClient`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.nfs](../../library/packages/network/filesystems/nfs/nfs.hap)

[network/filesystems/nfs](../../library/packages/network/filesystems/nfs/package.hap)

Build NFSv3 and MOUNT calls, decode their results and transfer files over scoped TCP or exchange single calls over TCP or UDP.

`Request` · `Frame` · `Unframe` · `Reply` · `⎕ OverTcp` · `⎕ OverUdp` · `⎕ WithConnection` · `⎕ Call` · `⎕ Read` · `⎕ Write` · `⎕ List`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ntp](../../library/packages/network/time/ntp.hap)

[network/time](../../library/packages/network/time/package.hap)

Encode NTPv4 packets, resolve timestamp eras and compute clock offset and round-trip delay. See the [date and time guide](guides/time/calendars.md).

`Timestamp` · `Instant` · `Encode` · `Decode` · `Request` · `Sample` · `⎕ Exchange` · `Authenticate` · `Verify` · `Interleave` · `InterleavedSample`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.nts](../../library/packages/network/time/nts.hap)

[network/time](../../library/packages/network/time/package.hap)

Build NTS key negotiation messages and authenticate NTP exchanges with supplied session keys. See the [date and time guide](guides/time/calendars.md).

`⎕ Establish` · `KeyRequest` · `KeyResponse` · `Exporter` · `Protect` · `Open`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.printermib](../../library/packages/network/printing/mib/printermib.hap)

[network/printing/mib](../../library/packages/network/printing/mib/package.hap)

Identify Printer MIB v2 instances and interpret device, alert and consumable readings. See [printing](guides/network/protocols.md#printing).

`Object` · `Instance` · `Resolve` · `Errors` · `Subunit` · `Supply` · `Alert` · `Changes`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.proxy](../../library/packages/network/proxy/proxy.hap)

[network/proxy](../../library/packages/network/proxy/package.hap)

Use SOCKS5 CONNECT, BIND and UDP ASSOCIATE or an HTTP/1.1 CONNECT tunnel.

`Greeting` · `Request` · `Reply` · `Datagram` · `DecodeDatagram` · `Login` · `HttpRequest` · `⎕ WithTunnel` · `⎕ WithRelay` · `⎕ Send` · `⎕ Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.psamp](../../library/packages/network/telemetry/flow/psamp.hap)

[network/telemetry/flow](../../library/packages/network/telemetry/flow/package.hap)

Apply primitive and composite selectors and exchange [PSAMP reports](guides/network/telemetry.md).

`Select` · `Cascade` · `Report` · `Inspect`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.quic](../../library/packages/network/quic/quic.hap)

[network/quic](../../library/packages/network/quic/package.hap)

Inspect invariant headers, encode variable-length integers and exchange one bidirectional stream.

`EncodeInteger` · `DecodeInteger` · `Inspect` · `⎕ Exchange`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.raft](../../library/packages/network/coordination/raft/raft.hap)

[network/coordination/raft](../../library/packages/network/coordination/raft/package.hap)

Elect Raft leaders, replicate logs, confirm reads, change voters by joint consensus and install snapshots.

`Start` · `Encode` · `Decode` · `Tick` · `Receive` · `Propose` · `ReadIndex` · `Reconfigure` · `Compact`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.restconf](../../library/packages/network/management/restconf/restconf.hap)

[network/management/restconf](../../library/packages/network/management/restconf/package.hap)

Build RESTCONF resources, check XML or JSON replies and exchange them over HTTPS.

`Path` · `Request` · `Reply` · `⎕ Call`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.sftp](../../library/packages/network/remote/sftp/sftp.hap)

[network/remote/sftp](../../library/packages/network/remote/sftp/package.hap)

SFTP version 3 file, directory, link and attribute requests over SSH.

`Request` · `Reply` · `⎕ WithClient` · `⎕ Call` · `⎕ Get` · `⎕ Put`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.smb](../../library/packages/network/filesystems/smb/smb.hap)

[network/filesystems/smb](../../library/packages/network/filesystems/smb/package.hap)

Exchange SMB 2.1 requests on direct TCP and lend a signed disk share using caller-provided GSS tokens.

`Request` · `Frame` · `Unframe` · `Reply` · `⎕ WithConnection` · `⎕ WithShare` · `⎕ Call`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.snmp](../../library/packages/network/management/snmp/snmp.hap)

[network/management/snmp](../../library/packages/network/management/snmp/package.hap)

Exchange SNMP messages, walk OID subtrees and receive authenticated notifications.

`Localize` · `Encode` · `Decode` · `Reply` · `Notification` · `Accept` · `⎕ Receive` · `⎕ Exchange` · `⎕ Discover` · `⎕ Synchronize` · `⎕ Walk`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ssdp](../../library/packages/network/discovery/ssdp.hap)

[network/discovery](../../library/packages/network/discovery/package.hap)

Read and write SSDP searches, advertisements, withdrawals and search responses.

`Search` · `Announce` · `Decode` · `⎕ Discover`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.ssh](../../library/packages/network/remote/ssh/ssh.hap)

[network/remote/ssh](../../library/packages/network/remote/ssh/package.hap)

SSH-2 with pinned Ed25519 host keys, ECDH P-256, AES-GCM, key rotation and flow-controlled session channels.

`Proposal` · `CheckProposal` · `⎕ Execute` · `⎕ WithSubsystem` · `⎕ WithShell` · `⎕ Resize` · `⎕ EndInput` · `⎕ Send` · `⎕ Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.stomp](../../library/packages/messaging/stomp/stomp.hap)

[messaging/stomp](../../library/packages/messaging/stomp/package.hap)

Frame STOMP 1.2 commands, preserve ordered headers and negotiate heartbeats. See [database and broker protocols](guides/messaging/brokers.md#stomp).

`Write` · `Read` · `Heartbeats` · `Publish`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.syslog](../../library/packages/network/telemetry/syslog/syslog.hap)

[network/telemetry/syslog](../../library/packages/network/telemetry/syslog/package.hap)

Convert structured log events and exchange Syslog over [TLS and UDP](guides/network/telemetry.md).

`Parse` · `Write` · `Priority` · `FromEvent` · `Frame` · `Unframe` · `Datagram` · `⎕ ReadFrame` · `⎕ WriteFrame` · `⎕ WithClient` · `⎕ WithServer` · `⎕ SendUdp` · `⎕ ReceiveUdp`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.tcp](../../library/packages/network/packets/tcp.hap)

[network/packets](../../library/packages/network/packets/package.hap)

Read and write TCP segments. Use `std.net` for scoped streams and listeners.

`Encode` · `Decode`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.tftp](../../library/packages/network/transfer/tftp/tftp.hap)

[network/transfer/tftp](../../library/packages/network/transfer/tftp/package.hap)

Read and write TFTP packets and transfer bounded octet and netascii files over scoped UDP.

`Encode` · `Decode` · `Netascii` · `Local` · `Negotiate` · `⎕ Download` · `⎕ Upload`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.tls](../../library/packages/network/transport/tls.hap)

[network/transport](../../library/packages/network/transport/package.hap)

Borrow TLS 1.3 byte streams and optionally require a specific client ALPN identifier.

`⎕ WithClient` · `⎕ WithServer`

[Contract](catalog/services.md) <!-- checkout -->

### [std.net.udp](../../library/packages/network/packets/udp.hap)

[network/packets](../../library/packages/network/packets/package.hap)

Verify datagrams, share a UDP socket across transactions or borrow a listener with scoped replies and multicast membership.

`Encode` · `Decode` · `⎕ Exchange` · `⎕ WithPeer` · `⎕ Send` · `⎕ WithListener` · `⎕ Join` · `⎕ Leave` · `⎕ Receive` · `⎕ Reply`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.net.unix](../../library/packages/network/transport/unix.hap)

[network/transport](../../library/packages/network/transport/package.hap)

Borrow a local stream or listener at a launcher-selected Unix-domain socket path.

`⎕ WithConnection` · `⎕ WithListener`

[Contract](catalog/services.md) <!-- checkout -->

### [std.net.xmpp](../../library/packages/messaging/xmpp/xmpp.hap)

[messaging/xmpp](../../library/packages/messaging/xmpp/package.hap)

Client XML streams, stanzas, delivery extensions and SASL PLAIN or SCRAM-SHA-256 over direct TLS or mandatory STARTTLS. See [messaging](guides/messaging/chat.md).

`Jid` · `Open` · `Read` · `Message` · `Presence` · `Iq` · `Manage` · `Advance` · `⎕ WithClient` · `⎕ Send` · `⎕ Receive`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.net.zmq](../../library/packages/messaging/zmq/zmq.hap)

[messaging/zmq](../../library/packages/messaging/zmq/package.hap)

Frame ZMTP 3.1 NULL handshakes, commands and multipart messages. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Greeting` · `Handshake` · `Ready` · `Write` · `Publish` · `Read`

[Contract](catalog/messaging.md) <!-- checkout -->

## Os

### [std.os](../../library/packages/system/host/information/os.hap)

[system/host/information](../../library/packages/system/host/information/package.hap)

Read the platform, host and process architecture, logical CPU count, memory totals, uptime and estimated boot time. See [system operations](guides/system/operations.md#stdos).

`⎕ Info` · `⎕ Timing`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.device](../../library/packages/system/host/information/osdevice.hap)

[system/host/information](../../library/packages/system/host/information/package.hap)

Enumerate raw input devices and their reported capabilities without opening input streams.

`⎕ List`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.directory](../../library/packages/system/host/identity/osdirectory.hap)

[system/host/identity](../../library/packages/system/host/identity/package.hap)

Locate per-user Windows configuration, data, cache and runtime directories.

`⎕ Standard`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.environment](../../library/packages/system/process/osenvironment.hap)

[system/process](../../library/packages/system/process/package.hap)

Read a granted snapshot and expand percent-delimited names in explicit records.

`⎕ Read` · `Expand`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.mount](../../library/packages/system/host/information/osmount.hap)

[system/host/information](../../library/packages/system/host/information/package.hap)

List assigned Windows drive roots. Query space through a granted file root.

`⎕ List`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.permission](../../library/packages/system/files/ospermission.hap)

[system/files](../../library/packages/system/files/package.hap)

Inspect a file security descriptor or probe access under the supplied directory grant.

`⎕ Descriptor` · `⎕ Check`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.power](../../library/packages/system/host/information/ospower.hap)

[system/host/information](../../library/packages/system/host/information/package.hap)

Inspect battery and AC status and detect transitions between observations.

`⎕ Status` · `Changes`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.process](../../library/packages/system/process/osprocess.hap)

[system/process](../../library/packages/system/process/package.hap)

Enumerate process identifiers, parent links, names and thread counts. Read current process use.

`⎕ List` · `⎕ Usage`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.resource](../../library/packages/system/host/information/osresource.hap)

[system/host/information](../../library/packages/system/host/information/package.hap)

Sample processor time and job limits. Compute interval utilization and sampled load.

`⎕ Sample` · `⎕ Limits` · `Utilization` · `Load`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.service](../../library/packages/system/host/signals/osservice.hap)

[system/host/signals](../../library/packages/system/host/signals/package.hap)

Run a foreground service until cooperative shutdown, with scoped cleanup.

`⎕ Run`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.signal](../../library/packages/system/host/signals/ossignal.hap)

[system/host/signals](../../library/packages/system/host/signals/package.hap)

Observe shutdown signals or request a cooperative stop for one lifecycle. See [system operations](guides/system/operations.md#stdossignal).

`⎕ Wait` · `⎕ Notify`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.os.user](../../library/packages/system/host/identity/osuser.hap)

[system/host/identity](../../library/packages/system/host/identity/package.hap)

Inspect the current token identity and profile directory. See [system operations](guides/system/operations.md#stdosuser).

`⎕ Current`

[Contract](catalog/execution.md) <!-- checkout -->

## Parse

### [std.parse.ast](../../library/packages/text/parsing/ast.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Construct ordered syntax trees and enumerate nodes in preorder.

`Node` · `Walk`

[Contract](catalog/values.md) <!-- checkout -->

### [std.parse.combinator](../../library/packages/text/parsing/combinator.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Build ordered parser expressions for the PEG interpreter.

`Literal` · `Ref` · `Sequence` · `Choice` · `Many`

[Contract](catalog/values.md) <!-- checkout -->

### [std.parse.diagnostic](../../library/packages/text/parsing/diagnostic.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Locate Unicode scalar offsets and render a source line and caret.

`Position` · `Render`

[Contract](catalog/values.md) <!-- checkout -->

### [std.parse.grammar](../../library/packages/text/parsing/grammar.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Read EBNF productions with ordered alternatives and PEG predicates.

`Parse`

[Contract](catalog/values.md) <!-- checkout -->

### [std.parse.lexer](../../library/packages/text/parsing/lexer.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Scan source text into tokens with half-open scalar spans.

`Scan`

[Contract](catalog/values.md) <!-- checkout -->

### [std.parse.peg](../../library/packages/text/parsing/peg.hap)

[text/parsing](../../library/packages/text/parsing/package.hap)

Match one expression or grammar against a complete input and capture rule spans.

`Parse`

[Contract](catalog/values.md) <!-- checkout -->

## Realtime

### [std.realtime.datachannel](../../library/packages/network/realtime/channels/datachannel.hap)

[network/realtime/channels](../../library/packages/network/realtime/channels/package.hap)

Negotiate data channels and map user messages to SCTP payloads. See [real-time communication](guides/network/realtime.md).

`Start` · `Receive` · `Send` · `Close` · `Map` · `ParseMap` · `Negotiate`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.dcep](../../library/packages/network/realtime/channels/dcep.hap)

[network/realtime/channels](../../library/packages/network/realtime/channels/package.hap)

Encode and decode data channel OPEN and ACK messages. See [real-time communication](guides/network/realtime.md).

`Open` · `Ack` · `Parse`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.ice](../../library/packages/network/realtime/traversal/ice.hap)

[network/realtime/traversal](../../library/packages/network/realtime/traversal/package.hap)

Schedule connectivity checks, authenticate requests and nominate pairs. See [real-time communication](guides/network/realtime.md).

`⎕ Credentials` · `Priority` · `PairPriority` · `Start` · `Next` · `Update` · `Check` · `Accept` · `Validate`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.icesdp](../../library/packages/network/realtime/signaling/icesdp.hap)

[network/realtime/signaling](../../library/packages/network/realtime/signaling/package.hap)

Read and write UDP candidates and ICE generations in SDP. See [real-time communication](guides/network/realtime.md).

`Candidate` · `Format` · `Read` · `Write` · `Restart`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.jsep](../../library/packages/network/realtime/signaling/jsep.hap)

[network/realtime/signaling](../../library/packages/network/realtime/signaling/package.hap)

Create and apply JSEP descriptions and trickle candidates. See [real-time communication](guides/network/realtime.md).

`Start` · `Offer` · `Answer` · `SetLocal` · `SetRemote` · `AddCandidate` · `Close`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.sip](../../library/packages/network/realtime/sip/sip.hap)

[network/realtime/sip](../../library/packages/network/realtime/sip/package.hap)

Exchange SIP messages, register contacts, authenticate requests, route dialogs and advance transactions. See [SIP and media](guides/network/telephony.md).

`ParseUri` · `Parse` · `Read` · `Write` · `Registration` · `Bindings` · `Authorize` · `Cancel` · `Respond` · `Match` · `Dialog` · `Acknowledge` · `InDialog` · `Start` · `Advance` · `⎕ OverUdp` · `⎕ OverTcp` · `⎕ OverTls`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.sipws](../../library/packages/network/realtime/sip/sipws.hap)

[network/realtime/sip](../../library/packages/network/realtime/sip/package.hap)

Negotiate the SIP WebSocket subprotocol and frame SIP messages. See [real-time communication](guides/network/realtime.md).

`Upgrade` · `Verify` · `Frame` · `Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.stun](../../library/packages/network/realtime/traversal/stun.hap)

[network/realtime/traversal](../../library/packages/network/realtime/traversal/package.hap)

Encode, authenticate and retry STUN transactions on a UDP peer. See [real-time communication](guides/network/realtime.md).

`⎕ Transaction` · `Attribute` · `Values` · `Encode` · `Decode` · `XorAddress` · `Address` · `LongTerm` · `Binding` · `Mapped` · `⎕ Transact`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.turn](../../library/packages/network/realtime/traversal/turn.hap)

[network/realtime/traversal](../../library/packages/network/realtime/traversal/package.hap)

Track TURN allocations, permissions, channel bindings and relayed datagrams. See [real-time communication](guides/network/realtime.md).

`Request` · `Response` · `Channel` · `Unchannel` · `Indication` · `Start` · `Apply` · `Send` · `Receive`

[Contract](catalog/protocols.md) <!-- checkout -->

### [std.realtime.webrtc](../../library/packages/network/realtime/signaling/webrtc.hap)

[network/realtime/signaling](../../library/packages/network/realtime/signaling/package.hap)

Classify packets on a shared transport and report connection readiness. See [real-time communication](guides/network/realtime.md).

`Classify` · `State`

[Contract](catalog/protocols.md) <!-- checkout -->

## Rpc

### [std.rpc](../../library/packages/messaging/rpc/client/rpc.hap)

[messaging/rpc/client](../../library/packages/messaging/rpc/client/package.hap)

Send a bounded unary HTTP call using an application-selected provider. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`⎕ Call`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.capnp](../../library/packages/messaging/rpc/capnp/capnprpc.hap)

[messaging/rpc/capnp](../../library/packages/messaging/rpc/capnp/package.hap)

Frame two-party Cap’n Proto RPC and borrow a bootstrap capability on a TCP or TLS session.

`Write` · `Read` · `Reply` · `⎕ WithConnection` · `⎕ WithTls` · `⎕ Call`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.connect](../../library/packages/messaging/rpc/connect/connectrpc.hap)

[messaging/rpc/connect](../../library/packages/messaging/rpc/connect/package.hap)

Connect unary and streaming messages, metadata, typed errors and duplex HTTP/2 streams.

`End` · `ParseEnd` · `Request` · `Write` · `Read` · `Parse` · `Response` · `Reply` · `⎕ Call` · `⎕ WithStream` · `⎕ Send` · `⎕ Receive`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.grpc](../../library/packages/messaging/rpc/grpc/grpc.hap)

[messaging/rpc/grpc](../../library/packages/messaging/rpc/grpc/package.hap)

Serve gRPC message streams and run unary, client, server and bidirectional streaming calls over TLS and HTTP/2. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Write` · `Read` · `Request` · `Reply` · `Start` · `Accept` · `Send` · `Receive` · `Finish` · `⎕ Call` · `⎕ WithStream`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.jsonrpc](../../library/packages/messaging/rpc/json/jsonrpc.hap)

[messaging/rpc/json](../../library/packages/messaging/rpc/json/package.hap)

Encode and correlate JSON-RPC 2.0 calls, notifications and errors. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Request` · `Parse` · `Reply`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.thrift](../../library/packages/messaging/rpc/thrift/thriftrpc.hap)

[messaging/rpc/thrift](../../library/packages/messaging/rpc/thrift/package.hap)

Frame Apache Thrift calls and correlate binary and compact results or exceptions.

`Write` · `Read` · `Reply` · `⎕ OverTcp` · `⎕ OverTls`

[Contract](catalog/messaging.md) <!-- checkout -->

### [std.rpc.xmlrpc](../../library/packages/messaging/rpc/xml/xmlrpc.hap)

[messaging/rpc/xml](../../library/packages/messaging/rpc/xml/package.hap)

Encode XML-RPC method calls and decode structured responses or faults. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Request` · `Reply`

[Contract](catalog/messaging.md) <!-- checkout -->

## SCIM

### [std.scim](../../library/packages/directory/scim/core/scim.hap)

[directory/scim/core](../../library/packages/directory/scim/core/package.hap)

Validate, provision, filter and page [SCIM resources](guides/directory/scim.md).

`Parse` · `Write` · `Schema` · `ResourceType` · `Config` · `Filter` · `Matches` · `Create` · `Replace` · `Patch` · `Apply` · `RunBulk` · `Search` · `Next` · `Request` · `Bulk` · `BulkResponse` · `Error`

[Contract](catalog/services.md) <!-- checkout -->

### [std.scim.events](../../library/packages/directory/scim/events/scimevents.hap)

[directory/scim/events](../../library/packages/directory/scim/events/package.hap)

Issue and verify [SCIM security events](guides/directory/scim.md#security-events) and correlate asynchronous completions.

`Event` · `Issue` · `Verify` · `Accepted` · `Transaction`

[Contract](catalog/services.md) <!-- checkout -->

## Storage

### [std.storage.cassandra](../../library/packages/storage/cassandra/cassandra.hap)

[storage/cassandra](../../library/packages/storage/cassandra/package.hap)

Prepare CQL v4 startup and query frames and correlate server replies. Decode a single scalar result set with ordered names and boxed rows. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Startup` · `Query` · `Read` · `Rows`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.clickhouse](../../library/packages/storage/clickhouse/clickhouse.hap)

[storage/clickhouse](../../library/packages/storage/clickhouse/package.hap)

Build ClickHouse HTTP queries and validate JSONColumns responses. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Query` · `Columns`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.db](../../library/packages/storage/relational/db.hap)

[storage/relational](../../library/packages/storage/relational/package.hap)

Declare tables and relations, select and update records, deduplicate commands and manage recovery.

`Table` · `Index` · `Relation` · `Schema` · `Equal` · `Between` · `Order` · `Page` · `⎕ Find` · `⎕ Select` · `⎕ Insert` · `⎕ Replace` · `⎕ Remove` · `⎕ Once` · `⎕ Outcome` · `⎕ Plan` · `⎕ Migrate` · `⎕ Backup` · `⎕ Restore`

[Contract](catalog/application.md) <!-- checkout -->

### [std.storage.duckdb](../../library/packages/storage/embedded/duckdb.hap)

[storage/embedded](../../library/packages/storage/embedded/package.hap)

Prepare a DuckDB CLI query with JSON output and safe mode. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Query`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.embedded](../../library/packages/storage/embedded/embedded.hap)

[storage/embedded](../../library/packages/storage/embedded/package.hap)

Read JSON row sets and run an explicitly granted database CLI with bounded output. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Result` · `⎕ Run`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.kv](../../library/packages/storage/keyvalue/kv.hap)

[storage/keyvalue](../../library/packages/storage/keyvalue/package.hap)

Access memory stores and compare revisions in a persistent journal.

`⎕ Memory` · `⎕ Get` · `⎕ ReplaceIf` · `⎕ Read` · `⎕ CompareExchange`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.mongodb](../../library/packages/storage/mongodb/mongodb.hap)

[storage/mongodb](../../library/packages/storage/mongodb/package.hap)

Encode and decode ordered BSON documents and MongoDB OP_MSG frames. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Document` · `Encode` · `Command` · `Read`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.mssql](../../library/packages/storage/mssql/mssql.hap)

[storage/mssql](../../library/packages/storage/mssql/package.hap)

Frame TDS SQL batches and reassemble response token streams. Decode a single scalar result set with ordered names and boxed rows. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Query` · `Read` · `Rows`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.mysql](../../library/packages/storage/mysql/mysql.hap)

[storage/mysql](../../library/packages/storage/mysql/package.hap)

Exchange MySQL classic packets, negotiate protocol 4.1 and decode text and prepared statement results. See [database and broker protocols](guides/messaging/brokers.md#mysql).

`Packet` · `Read` · `Join` · `Length` · `Field` · `Greeting` · `Authenticate` · `Login` · `Command` · `Reply` · `Row` · `Column` · `Execute` · `Result` · `Query`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.redis](../../library/packages/storage/redis/redis.hap)

[storage/redis](../../library/packages/storage/redis/package.hap)

Exchange RESP2 and RESP3 commands, pipelines, transactions and channel events. Execute runs one pipeline on a scoped TCP connection, negotiating HELLO for RESP3. See [database and broker protocols](guides/messaging/brokers.md#redis).

`Command` · `Write` · `Read` · `Publish` · `Pipeline` · `Replies` · `Subscription` · `⎕ Execute`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.s3](../../library/packages/storage/s3/s3.hap)

[storage/s3](../../library/packages/storage/s3/package.hap)

Sign S3 object requests for a bucket authority and send them over scoped TLS. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Sign` · `⎕ Exchange`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.sql](../../library/packages/storage/relational/sql.hap)

[storage/relational](../../library/packages/storage/relational/package.hap)

Use scoped database sessions, transactions, prepared statements and row cursors.

`⎕ WithSession` · `⎕ Transaction` · `⎕ WithRows` · `⎕ Execute`

[Contract](catalog/services.md) <!-- checkout -->

### [std.storage.sqlite](../../library/packages/storage/embedded/sqlite.hap)

[storage/embedded](../../library/packages/storage/embedded/package.hap)

Inspect SQLite 3 images and records and prepare read-only CLI queries. See [provider contracts](guides/messaging/brokers.md#provider-contracts).

`Query` · `Header` · `Record`

[Contract](catalog/services.md) <!-- checkout -->

## Task

### [std.task](../../library/packages/concurrency/tasks/task.hap)

[concurrency/tasks](../../library/packages/concurrency/tasks/package.hap)

Join or race requests, limit parallel work, retry with backoff and initialize once within a scope.

`⎕ Both` · `⎕ EachBounded` · `⎕ All` · `⎕ Within` · `⎕ Using` · `⎕ Update` · `⎕ WithMonitor` · `⎕ Race` · `⎕ FirstSuccess` · `⎕ Retry` · `⎕ Once`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.task.channel](../../library/packages/concurrency/tasks/channel.hap)

[concurrency/tasks](../../library/packages/concurrency/tasks/package.hap)

Exchange values through scoped bounded queues, try without waiting or select a ready receiver.

`⎕ WithChannel` · `⎕ Send` · `⎕ Receive` · `⎕ Close` · `⎕ TrySend` · `⎕ TryReceive` · `⎕ Select`

[Contract](catalog/execution.md) <!-- checkout -->

### [std.task.stream](../../library/packages/concurrency/streams/stream.hap)

[concurrency/streams](../../library/packages/concurrency/streams/package.hap)

Pull, transform and batch streams on demand. Merge and timed grouping lend a cursor while producers run. Broadcast feeds bounded channels and parallel mapping preserves input order.

`⎕ Next` · `Unfold` · `⎕ FoldUntil` · `Map` · `Take` · `Filter` · `Batch` · `⎕ Collect` · `From` · `Drop` · `Enumerate` · `TakeWhile` · `DropWhile` · `Zip` · `Concat` · `Scan` · `⎕ Merge` · `⎕ Broadcast` · `⎕ Debounce` · `⎕ Throttle` · `⎕ Window` · `⎕ ParallelMap`

[Contract](catalog/execution.md) <!-- checkout -->

## Telemetry

### [std.telemetry.log](../../library/packages/application/telemetry/log.hap)

[application/telemetry](../../library/packages/application/telemetry/package.hap)

Validate named events and emit bounded fields.

`Event` · `⎕ Emit`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.telemetry.metric](../../library/packages/application/telemetry/metric.hap)

[application/telemetry](../../library/packages/application/telemetry/package.hap)

Publish counters, gauges and observations with a limited set of labels.

`⎕ Count` · `⎕ Observe` · `⎕ Set`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.telemetry.otlp](../../library/packages/application/export/otlp/otlp.hap)

[application/export/otlp](../../library/packages/application/export/otlp/package.hap)

Export OTLP traces, logs and metrics over HTTP or gRPC, with explicit collector outcomes.

`Encode` · `Request` · `Response` · `Reply` · `⎕ Export` · `⎕ ExportGrpc`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.telemetry.prometheus](../../library/packages/application/telemetry/prometheus.hap)

[application/telemetry](../../library/packages/application/telemetry/package.hap)

Parse and render Prometheus text exposition and build cumulative histogram series.

`Parse` · `Write` · `Histogram`

[Contract](catalog/practice.md) <!-- checkout -->

### [std.telemetry.trace](../../library/packages/application/telemetry/trace.hap)

[application/telemetry](../../library/packages/application/telemetry/package.hap)

Validate propagation headers and measure a child span.

`Parse` · `Format` · `⎕ WithSpan`

[Contract](catalog/practice.md) <!-- checkout -->

## Text

### [std.text](../../library/packages/text/unicode/text.hap)

[text/unicode](../../library/packages/text/unicode/package.hap)

Move between scalars, UTF-8 and grapheme clusters. Normalize, fold, match literals, split lines and join text. Replace all matches or only the first few from the left. Apply default Unicode casing and pad to a minimum grapheme count.

`Show` · `Join` · `Scalars` · `FromScalars` · `Utf8` · `FromUtf8` · `Words` · `Trim` · `Graphemes` · `Normalize` · `FoldCase` · `Split` · `Find` · `Replace` · `StartsWith` · `EndsWith` · `Cut` · `Lines` · `FindAll` · `Upper` · `Lower` · `Title` · `PadLeft` · `PadRight` · `Repeat` · `RemovePrefix` · `RemoveSuffix` · `SplitN`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.bidi](../../library/packages/text/unicode/bidi.hap)

[text/unicode](../../library/packages/text/unicode/package.hap)

Resolve single-line bidirectional runs and visual scalar indices.

`Reorder`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.collation](../../library/packages/text/language/collation.hap)

[text/language](../../library/packages/text/language/package.hap)

Compare and stably sort normalized text with explicit language tailoring.

`Compare` · `Sort`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.distance](../../library/packages/text/distance/distance.hap)

[text/distance](../../library/packages/text/distance/package.hap)

Compare Unicode scalar sequences by edit distance or prefix-weighted similarity.

`Levenshtein` · `DamerauLevenshtein` · `JaroWinkler`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.encoding](../../library/packages/text/codecs/encoding.hap)

[text/codecs](../../library/packages/text/codecs/package.hap)

Transcode legacy character sets and explicit-endian UTF-32 with checked offsets.

`Encode` · `Decode`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.format](../../library/packages/text/formatting/format.hap)

[text/formatting](../../library/packages/text/formatting/package.hap)

Display integers, decimal quantities and interpolated values.

`Integer` · `Decimal` · `Template`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.text.fuzzy](../../library/packages/text/distance/fuzzy.hap)

[text/distance](../../library/packages/text/distance/package.hap)

Rank candidates by folded scalar edit distance with stable ties.

`Rank`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.glob](../../library/packages/text/patterns/glob.hap)

[text/patterns](../../library/packages/text/patterns/package.hap)

Match literal text, single-scalar wildcards and arbitrary runs.

`Match`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.iregexp](../../library/packages/text/patterns/iregexp.hap)

[text/patterns](../../library/packages/text/patterns/package.hap)

Check an I-Regexp pattern and match a whole string or substring.

`Valid` · `Match` · `Search`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.text.layout](../../library/packages/text/layout/textlayout.hap)

[text/layout](../../library/packages/text/layout/package.hap)

Measure proportional runs, wrap and align text using caller-supplied advances.

`Measure` · `Breaks` · `Wrap` · `Align` · `Fit` · `Ellipsize`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.locale](../../library/packages/text/language/locale.hap)

[text/language](../../library/packages/text/language/package.hap)

Validate language tags, apply preferred spellings and select local display and plural rules.

`Parse` · `Format` · `Canonicalize` · `Number` · `Currency` · `Date` · `Plural`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.markup](../../library/packages/formats/markup/markup.hap)

[formats/markup](../../library/packages/formats/markup/package.hap)

Escape HTML text and sanitize a balanced HTML subtree with a fixed allowlist.

`Escape` · `Sanitize`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.text.regex](../../library/packages/text/patterns/regex.hap)

[text/patterns](../../library/packages/text/patterns/package.hap)

Compile patterns and return numbered captures, substitutions and split fields.

`Compile` · `Match` · `Search` · `Replace` · `Split`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.text.search](../../library/packages/text/language/fulltext.hap)

[text/language](../../library/packages/text/language/package.hap)

Build a positional word index and rank documents matching every query term.

`Index` · `Find`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.segment](../../library/packages/text/unicode/segment.hap)

[text/unicode](../../library/packages/text/unicode/package.hap)

Preserve every scalar when dividing text at Unicode word and sentence boundaries.

`Words` · `Sentences`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.stem](../../library/packages/text/language/stem.hap)

[text/language](../../library/packages/text/language/package.hap)

Reduce English inflections with conservative suffix rules.

`English`

[Contract](catalog/values.md) <!-- checkout -->

### [std.text.template](../../library/packages/text/formatting/texttemplate.hap)

[text/formatting](../../library/packages/text/formatting/package.hap)

Render escaped fields, conditional branches and repeated record sections.

`Render`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.text.transliterate](../../library/packages/text/language/transliterate.hap)

[text/language](../../library/packages/text/language/package.hap)

Romanize Greek and Cyrillic text or apply an ordered transliteration table.

`Latin` · `Map`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.utf16](../../library/packages/text/codecs/utf16.hap)

[text/codecs](../../library/packages/text/codecs/package.hap)

Read and write UTF-16 with a signature or explicit byte order.

`Encode` · `Decode` · `EncodeBig` · `EncodeLittle` · `DecodeBig` · `DecodeLittle`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.utf8](../../library/packages/text/codecs/utf8.hap)

[text/codecs](../../library/packages/text/codecs/package.hap)

Validate a complete UTF-8 byte vector. Use `std.text` for conversion.

`Valid`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.text.width](../../library/packages/text/unicode/width.hap)

[text/unicode](../../library/packages/text/unicode/package.hap)

Measure terminal cells and wrap lines at grapheme boundaries.

`Measure` · `Wrap`

[Contract](catalog/values.md) <!-- checkout -->

## Time

### [std.time](../../library/packages/time/clock/time.hap)

[time/clock](../../library/packages/time/clock/package.hap)

Parse, format and compare instants, convert Unix milliseconds and measure elapsed time with explicit clocks.

`instant` · `duration` · `Add` · `Difference` · `ParseInstant` · `FormatInstant` · `⎕ Now` · `⎕ Frequency` · `⎕ Counter` · `⎕ Measure` · `⎕ Sleep` · `FromUnixMilliseconds` · `UnixMilliseconds`

[Contract](catalog/values.md) <!-- checkout -->

### [std.time.maildate](../../library/packages/time/internet/maildate.hap)

[time/internet](../../library/packages/time/internet/package.hap)

Read and write Internet message dates with weekday and zone checks. See the [date and time guide](guides/time/calendars.md).

`Parse` · `Format`

[Contract](catalog/values.md) <!-- checkout -->

### [std.time.timestamp](../../library/packages/time/internet/timestamp.hap)

[time/internet](../../library/packages/time/internet/package.hap)

Parse and format Internet timestamps with exact fractions, UTC offsets and optional zone and calendar annotations. See the [date and time guide](guides/time/calendars.md).

`Parse` · `Format` · `Instant` · `ParseExtended` · `FormatExtended`

[Contract](catalog/values.md) <!-- checkout -->

### [std.time.tzif](../../library/packages/time/zones/tzif.hap)

[time/zones](../../library/packages/time/zones/package.hap)

Read and write TZif files and adapt transition tables to the calendar module. See the [date and time guide](guides/time/calendars.md).

`Decode` · `Encode` · `Rules`

[Contract](catalog/values.md) <!-- checkout -->

## TUI

### [std.tui](../../library/packages/ui/tui/tui.hap)

[ui/tui](../../library/packages/ui/tui/package.hap)

Compose, test and run [terminal interfaces](guides/ui/terminal.md) with shared UI views, virtual rows and incremental output.

`Rows` · `Columns` · `Paragraph` · `Grid` · `Window` · `Start` · `Step` · `Snapshot` · `Diff` · `Decode` · `⎕ Run`

[Contract](catalog/interfaces.md) <!-- checkout -->

## UI

### [std.ui](../../library/packages/ui/views/ui.hap)

[ui/views](../../library/packages/ui/views/package.hap)

Build native windows with application icons and themed, responsive interfaces with collapsible navigation, keyed controls, forms, searchable checklists, reorderable lists, filtered collections, selectable tables and interactive charts. See the [interface guide](guides/ui/interfaces.md).

`App` · `Bind` · `Text` · `Heading` · `Badge` · `Avatar` · `Divider` · `Space` · `Button` · `Counter` · `Grid` · `Column` · `List` · `⎕ Run` · `Row` · `Panel` · `Container` · `Tiles` · `Flow` · `Card` · `Callout` · `Scroll` · `Split` · `Stack` · `Tabs` · `TextField` · `SearchField` · `TextArea` · `NumberField` · `CheckBox` · `Select` · `Switch` · `RadioGroup` · `Segmented` · `CheckList` · `Slider` · `Disclosure` · `Accordion` · `ColorPicker` · `DateField` · `TimePicker` · `Menu` · `Toolbar` · `Dialog` · `Link` · `Breadcrumbs` · `Shell` · `Steps` · `Progress` · `Table` · `Tree` · `Enabled` · `Error` · `Live` · `Focus` · `Palette` · `Theme` · `Style` · `Calendar` · `Metric` · `EmptyState` · `Icon` · `iconNames` · `Image` · `Chart` · `Sparkline` · `AxisControls` · `CommandPalette` · `Form` · `Wizard` · `Collection` · `ReorderList` · `Validated` · `Pager`

[Contract](catalog/interfaces.md) <!-- checkout -->

### [std.ui.chart](../../library/packages/ui/charts/chart.hap)

[ui/charts](../../library/packages/ui/charts/package.hap)

Prepare series, heatmaps, box plots, contour segments and navigable axis ranges.

`Line` · `Bars` · `Scatter` · `Histogram` · `Heatmap` · `BoxPlot` · `Contours` · `Navigate`

[Contract](catalog/interfaces.md) <!-- checkout -->

### [std.ui.desktop](../../library/packages/ui/desktop/desktop.hap)

[ui/desktop](../../library/packages/ui/desktop/package.hap)

Manage windows, application icons, transitions, delayed work, selected files and clipboard text on desktop hosts.

`Stay` · `Next` · `Later` · `Cancel` · `Window` · `Program` · `⎕ Run` · `⎕ PickFile` · `⎕ SaveFile` · `⎕ ReadClipboard` · `⎕ WriteClipboard`

[Contract](catalog/interfaces.md) <!-- checkout -->

### [std.ui.history](../../library/packages/ui/views/history.hap)

[ui/views](../../library/packages/ui/views/package.hap)

Keep a bounded undo and redo history of application values, independent of the current text selection.

`Start` · `Record` · `Undo` · `Redo`

[Contract](catalog/interfaces.md) <!-- checkout -->

## URI

### [std.uri](../../library/packages/network/uri/uri.hap)

[network/uri](../../library/packages/network/uri/package.hap)

Resolve references, escape components, and read and write ordered query or form fields.

`Parse` · `Render` · `Resolve` · `Escape` · `Unescape` · `ParseQuery` · `FormatQuery` · `ParseForm` · `FormatForm`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.uri.iri](../../library/packages/network/uri/iri.hap)

[network/uri](../../library/packages/network/uri/package.hap)

Map between Unicode and ASCII references and resolve relative IRIs.

`Parse` · `Render` · `ToUri` · `FromUri` · `Resolve`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.uri.template](../../library/packages/network/uri/template.hap)

[network/uri](../../library/packages/network/uri/package.hap)

Expand Level 4 URI templates with scalar, list and map variables.

`Expand`

[Contract](catalog/encodings.md) <!-- checkout -->

### [std.uri.urn](../../library/packages/network/uri/urn.hap)

[network/uri](../../library/packages/network/uri/package.hap)

Parse and compare URN assigned names.

`Parse` · `Render` · `Equivalent`

[Contract](catalog/encodings.md) <!-- checkout -->

## Web

### [std.web.api](../../library/packages/web/backend/api/api.hap)

[web/backend/api](../../library/packages/web/backend/api/package.hap)

Define typed operations, validate requests, produce replies and export OpenAPI documents. Call services and fold pages with optional cursor and retry bounds. See the [backend guide](guides/web/backend.md).

`Json` · `Empty` · `Problem` · `Redirect` · `Bytes` · `Get` · `Delete` · `Post` · `Put` · `Patch` · `Group` · `Protect` · `Use` · `Validate` · `Describe` · `Prepare` · `OpenApi` · `⎕ Call` · `⎕ FoldPages` · `⎕ ReadWithRetry` · `⎕ FoldPagesWithRetry`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.backend](../../library/packages/web/backend/application/backend.hap)

[web/backend/application](../../library/packages/web/backend/application/package.hap)

Assemble versioned API modules, optional OpenAPI publication and operational probes. See the [backend guide](guides/web/backend.md).

`Build` · `Probes`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.dom](../../library/packages/formats/markup/dom.hap)

[formats/markup](../../library/packages/formats/markup/package.hap)

Traverse and replace parsed document subtrees.

`At` · `Replace`

[Contract](catalog/formats.md) <!-- checkout -->

### [std.web.form](../../library/packages/web/forms/form.hap)

[web/forms](../../library/packages/web/forms/package.hap)

Bind ordered request fields to a typed record. Check presence, inclusive or exclusive ranges, lengths, choices and relationships between fields.

`Required` · `Range` · `Rule` · `Check` · `Bind` · `Length` · `OneOf` · `EqualTo`

[Contract](catalog/application.md) <!-- checkout -->

### [std.web.graphql](../../library/packages/web/graphql/graphql.hap)

[web/graphql](../../library/packages/web/graphql/package.hap)

Prepare GraphQL POST bodies and preserve partial response data alongside errors. See [RPC and events](guides/messaging/brokers.md#rpc-and-events).

`Request` · `Reply`

[Contract](catalog/services.md) <!-- checkout -->

### [std.web.middleware](../../library/packages/web/backend/api/middleware.hap)

[web/backend/api](../../library/packages/web/backend/api/package.hap)

Wrap a handler with ordered entry and exit hooks.

`Compose`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.openapi](../../library/packages/web/backend/api/openclient.hap)

[web/backend/api](../../library/packages/web/backend/api/package.hap)

Read OpenAPI 3 JSON with local parameter references and operation overrides. Generate a client that escapes path segments and serializes form queries.

`Parse` · `Client`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.resource](../../library/packages/web/backend/api/webresource.hap)

[web/backend/api](../../library/packages/web/backend/api/package.hap)

Paginate ordered results and serve negotiated, conditional byte representations. See the [backend guide](guides/web/backend.md).

`Page` · `Reply` · `CheckWrite`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.securitytxt](../../library/packages/web/discovery/securitytxt.hap)

[web/discovery](../../library/packages/web/discovery/package.hap)

Parse and write unsigned security.txt, then check the download URI and expiry. See [disclosure information](guides/web/advanced-http.md#publish-disclosure-information).

`Parse` · `Write` · `Check`

[Contract](catalog/web.md) <!-- checkout -->

### [std.web.server](../../library/packages/web/backend/server/server.hap)

[web/backend/server](../../library/packages/web/backend/server/package.hap)

Combine routes, timeouts, admission limits, cross-origin policy, assets and live sessions.

`Limit` · `Timeout` · `Cors` · `Static` · `⎕ Run` · `Events` · `Socket` · `⎕ Receive` · `⎕ Send` · `⎕ Close`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.session](../../library/packages/web/backend/sessions/websession.hap)

[web/backend/sessions](../../library/packages/web/backend/sessions/package.hap)

Keep server-side bearer digests, enforce deadlines and rotate or revoke sessions.

`Create` · `Touch` · `Rotate` · `Revoke`

[Contract](catalog/backend.md) <!-- checkout -->

### [std.web.site](../../library/packages/web/site/site.hap)

[web/site](../../library/packages/web/site/package.hap)

Render HTML pages and validate form submissions without a client script.

`Render` · `Page` · `Submit` · `Screen`

[Contract](catalog/interfaces.md) <!-- checkout -->

### [std.web.sse](../../library/packages/web/events/sse.hap)

[web/events](../../library/packages/web/events/package.hap)

Parse server-sent events incrementally and deliver events from a scoped HTTP exchange. See [RPC and events](guides/messaging/brokers.md#rpc-and-events).

`Start` · `Feed` · `Parse` · `Request` · `⎕ Listen`

[Contract](catalog/services.md) <!-- checkout -->

### [std.web.websocket](../../library/packages/web/websocket/websocket.hap)

[web/websocket](../../library/packages/web/websocket/package.hap)

Check HTTP upgrades, construct extended CONNECT, process frames and compress messages.

`Accept` · `Upgrade` · `Verify` · `Connect` · `Frame` · `Read` · `Start` · `Receive` · `Compress` · `Expand` · `Extensions` · `Uri`

[Contract](catalog/web.md) <!-- checkout -->

<!-- /stdlib:modules -->
