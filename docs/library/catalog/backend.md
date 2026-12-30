# Backend framework

[Library](../README.md) · [Catalog](README.md) · [Index of names](../modules.md#web) · [Starter projects](../../guides/starters/README.md) · [Assemble and test a service](../guides/web/backend.md) · [Follow an update](../../guides/starters/README.md#follow-an-update)

[HTTP primitives](services.md#http-primitives) · [Database and jobs](application.md) · [Site UI](interfaces.md#server-rendered-sites)

An endpoint is a **value**. A vector of endpoints is the input to a listener, a test client and a contract check. Keep route selection, access policy, forms and response construction inspectable before opening a socket. Give the same endpoint to an in-process test or a production host. No class discovery, global route table, generated base type or import-time registration is involved.

| Slice | Package | Stage | Uses | Access | Members |
| --- | --- | :---: | --- | --- | --- |
| web.middleware.operations | web/backend/api | B | - | pure | Compose |
| web.session.operations | web/backend/sessions | B | crypto.compare bytes.hash.operations | pure | Create Touch Rotate Revoke |
| auth.access.operations | security/identity | B | - | pure | Roles Attributes |
| web.openapi.operations | web/backend/api | D | formats.json.document formats.json.interchange text.fields text.units text.case text.search text.join uri.parts uri.fields | pure | Parse Client |
| auth.policy | security/identity | D | text.join | pure | public signedIn Require For All Any |
| auth.session | security/identity | D | - | identity | SignIn SignOut Current |
| web.api.reply | web/backend/api | D | http.json web.api.response | pure | Json |
| web.api.response | web/backend/api | D | formats.json.write uri.reference | pure | Empty Problem Redirect Bytes |
| web.api.route | web/backend/api | D | uri.reference auth.policy text.show web.api.response | pure | Get Delete |
| web.api.input | web/backend/api | D | web.api.route formats.json.limited web.form.check | pure | Post Put Patch |
| web.api.define | web/backend/api | D | web.api.route text.join uri.parts | pure | Group Describe Prepare |
| web.api.spec | web/backend/api | D | web.api.define formats.json.write text.join text.units | pure | OpenApi |
| web.api.call | web/backend/api | D | web.api.define http.exchange formats.json.limited io.read uri.fields text.fields | exchange | Call |
| web.api.pages | web/backend/api | D | web.api.call | exchange | FoldPages |
| web.api.retry | web/backend/api | D | web.api.call time.timer | exchange | ReadWithRetry |
| web.api.recovery | web/backend/api | D | web.api.pages web.api.retry | exchange | FoldPagesWithRetry |
| web.api.layers | web/backend/api | D | web.api.route auth.policy | pure | Use Protect |
| web.api.validation | web/backend/api | D | web.form.check web.api.response | pure | Validate |
| web.resource.page | web/backend/api | B | - | pure | Page |
| web.resource.conditions | web/backend/api | D | http.semantics web.api.response text.units | pure | CheckWrite |
| web.resource.reply | web/backend/api | D | web.resource.conditions text.show text.join | pure | Reply |
| web.backend.assembly | web/backend/application | D | web.api.layers web.api.spec | pure | Build |
| web.backend.probes | web/backend/application | D | web.api.route web.api.reply | pure | Probes |
| web.server.policy | web/backend/server | D | web.api.define time.scale | pure | Limit Timeout Cors |
| web.server.assets | web/backend/server | D | web.api.route io.path.relative | pure | Static |
| web.server.run | web/backend/server | D | web.server.policy web.websocket.handshake web.websocket.frames formats.json.canonical web.form.bind | gateway | Run |
| web.server.live | web/backend/server | D | web.api.route | pure | Events Socket |
| web.server.session | web/backend/server | D | text.show text.join text.search | connection | Receive Send Close |

## Example · Keep transport and domain errors distinct

Construct a failure response for a syntactically valid request that names a missing order. Neither a listener nor a live database is required to test the representation.

```hapanta
"Expose a stable error code and a display title" ⊨
    detail ← ⟨code: "noOrder", title: "Unknown order"⟩
    answer ← 404 std.web.api.Problem detail
    answer.status = 404
    answer.media ≡ "application/problem+json"
    doc ← ⟨code: text, status: ℤ, title: text⟩
    ⟨decoded: body⟩ ↞ doc std.formats.json.Decode answer.body
    body.code ≡ "noOrder"
    body.status = answer.status
```

A client can branch on `code` while displaying a localized title. A failed connection has no such response body. Test it separately using a client fixture.

## One endpoint, two ways to call it

The [backend starter](../../../tools/starters/templates/backend/README.md) connects user registration and contact updates to a gateway, a verified principal and a durable repository. Its tests exercise access rules and revision checks through the service.

An independent HTTP client can call `GET /hello` after the entry performs `⎕ env.gateway std.web.server.Run routes`. For an application handler use `run` in place of `respond`. Its verb takes the decoded request and builds one request description. The host performs it once for this delivery. A pure responder receives the same input but returns its reply directly. There is no automatic retry of either path. Captured database or logging ports must be explicit, for example `run: {db Edit ⍵}`.

A package used by both client and service exports a **contract** containing a stable operation name, path, method, access requirement, input forms and response cases. Bind a handler in the server entry only. `Describe` projects a bound route back to public metadata, excluding executable code, captured resources, credentials and private policy details. This separation lets a desktop client import an operation without importing its implementation.

## Requests and routes

| Construction | Meaning |
| --- | --- |
| `path std.web.api.Get ⟨access,respond⟩`, `path std.web.api.Delete ⟨access,run⟩` | No body. Both handler forms are available. An empty set of required grants must be explicitly public. |
| `path std.web.api.Put ⟨access,body,run⟩` | Decode one bounded JSON value into the named form. `Post` and `Patch` follow the same rule. A patch declares an explicit edit form. Missing fields never mean assignment of a default. |
| `prefix std.web.api.Group routes` | Prefix the paths of an ordered vector, retain each access policy and reject overlap for the same method. |
| `std.web.api.Describe routes` | Export the operation vector without invoking the handlers. A minimal route supplies its method, path, text captures and any declared input. Its empty reply list identifies a dynamic response. |
| `contract std.web.api.Get handler` and the parallel write headings | Bind a fully described operation to `⟨respond⟩` or `⟨run⟩`. The method must match. Preflight checks input and return forms against the contract. |
| `std.web.api.OpenApi description` | Export a checked OpenAPI 3.1.1 document for representable routes or a list of precise unsupported positions. Never silently omit a route, widen exact integers or flatten a named dimension. |
| `std.web.api.Prepare operation` | Validate a full operation and return `⟨prepared: value⟩` or `⟨invalidInput: ⟨⟩⟩`. The sealed value retains schemas and path segments. It contains no transport or authenticated principal. |
| `⎕ client std.web.api.Call ⟨operation,input⟩` | Supply a full operation or its prepared value. Encode and validate this input. Make one exchange with the client's admitted origin. Check status, media type, limits and result form before returning `received` with the declared case. |

The full operation record is `⟨name,method,path,access,params,query,headers,body,replies⟩`. A no-body marker is `⟨none: ⟨⟩⟩`. JSON uses `⟨json: form⟩`. Replies are a vector of `⟨status,content⟩` with the same content convention plus an explicit problem or byte representation. A wire profile with a named adapter can preserve nulls, empty shapes or integers outside a peer's range. Declare that adapter and its errors on both sides. A contract has no origin, cookie, open resource or closure.

The handler input has `⟨path,query,headers,body,context⟩`. A path such as `"/plans/{id}/day"` binds `path.id`. A placeholder is one nonempty segment. A short heading uses text captures, empty query, no application headers and unit for an absent body. A full heading declares exact forms for captures, query and accepted headers. Repeated inputs are legal only for declared vectors. Decode once. Reject ambiguous percent encoding, invalid UTF-8, separators hidden inside segments, duplicate scalar fields and overlapping patterns for a method. A literal branch and a capture that could both accept the same target are ambiguous even if registration order would hide it. Validate the entire vector before acquiring a listener.

Route matching has bounded cost in path length and number of segments. Precompute literal branches and bindings. An unrecognized path yields 404. A recognized path with the wrong method yields 405 and its admitted methods. Define HEAD projection and CORS preflight in the service policy. They cannot invoke a write handler. Validate media type, wire size, decoded size, depth, field count and time. Choose 415 for media type, 413 for a body above budget, 400 for malformed or unbindable inputs and 422 for well-formed edits that fail domain rules. [JSON limits](formats.md) and [shared form rules](application.md#forms-and-validation) apply identically in tests.

### Validate a decoded request

`std.web.api.Validate rules` builds a pure `before` layer for `Use` or a backend module. Supply the same ordered rule vector as [form validation](application.md#forms-and-validation). Rules see the decoded request, including paths such as `"body.units"`. Only a required rule rejects an absent field. The empty vector admits every request. On success the layer returns `⟨next: ⟨⟩⟩`, leaving the request and its authority unchanged.

On failure the layer returns a 422 problem with code `invalidInput` and title `Request validation failed`. Declare that problem in the operation's replies. The response is prepared once when the layer is built. No submitted value, field name, rule code or fault text is copied into it. Rejection skips the enclosed handler. Already entered outer layers still unwind. Rule faults are programming errors. A failed rule has the same cost as the form check, including the bounded issue list. Keep predicates pure and bound input lengths during decoding.

This distinction between binding errors and semantic rejection follows [HTTP 422](https://www.rfc-editor.org/rfc/rfc9110.html#section-15.5.21). The fixed response follows the disclosure guidance in [RFC 9457, section 5](https://www.rfc-editor.org/rfc/rfc9457.html#section-5).

### Publishing a contract

`std.web.api.Describe` and the listener use the same [operation checker](../../../library/packages/web/backend/contracts/operations.hap). Description groups routes by method and number of segments, then checks literal and capture overlap. Live dispatch uses a [route index](../../../runtime/standard/web/route_index.cpp) under the listener’s authority. An application can use the description locally without sending or receiving a request.

The typed client and gateway preserve signed and unsigned 8-, 16-, 32- and 64-bit integers in path, query, header and JSON fields. They reject out-of-range values before dispatch. URL and header integers require canonical decimal spelling. A JSON integer must use an integer token. The [gateway examples](../../../library/tests/cases/web/backend.hap) send a maximum `u64` identifier and check that invalid numeric parameters never reach the handler.

Pass the vector returned by `std.web.api.Describe` to `std.web.api.OpenApi` for the default title `Hapanta service` and version `1`. To supply your own metadata, pass `⟨title: "Orders", version: "2.0", operations: descriptions⟩`. Both strings must be nonempty. The service version appears under `info.version`. The exporter sets the document's `openapi` field to `3.1.1`.

The [registration checks](../../../library/packages/web/backend/api/registration.hap) validate the routes, names and path templates. An invalid declaration keeps its original position in the error report. The [Hapanta exporter](../../../library/packages/web/backend/api/openapi.hap) reads the forms, lists path, query and header parameters, and writes the document. For example, `i32[2,·]` describes an outer array of exactly two arrays with unconstrained inner lengths. A zero extent constrains the length to zero. Several media types can share a status code.

Every fixed-width integer has exact decimal `minimum` and `maximum` bounds in the document. The two signed forms `i32` and `i64` also carry `int32` and `int64` formats. An unsigned value can exceed the range of the signed form with the same width. Agree on a text adapter when the peer cannot preserve the complete range.

Every operation must have a public representation. If any fail, `unsupported` contains one record per rejected operation in input order. Each record supplies its zero-based `position`, `field` and `reason`. Dynamic replies, unbounded integers, named or shared dimensions and repeated header lines need an adapter. Resource policies that select a path field retain that selector. A fixed resource identifier has no public path binding, so the exporter reports `access` as unsupported even if the policy is nested. It never writes the fixed identifier into the document.

## Authority and identity

`std.auth.public` is an explicit opt-in. `std.auth.signedIn` requires a verified subject. `std.auth.Require "plan.read"` checks a named right. `std.auth.For ⟨right: "plan.write", resource: _.path.id⟩` checks the canonical resource within the verified tenant. The selector must be a total focus on a bound path. Do not select an authority from a caller-supplied body, hidden form field or display name. `All` and `Any` compose nonempty vectors of policies. Reject missing policy, empty combinators and unsatisfiable bindings at startup. A protected route cannot bind without an identity provider.

1. Establish limits, validate framing, bind the path and authenticate using the configured transport and session mechanism. Check the policy **before** accepting a large body or calling application code. Missing or invalid authentication receives an appropriate challenge. A denied right receives 403 or the service's consistently configured concealment response.
2. `⎕ identity std.auth.Current context` returns `signedIn` with a stable `⟨tenant,subject⟩` or `anonymous`. An untrusted or expired context cannot be promoted. Provider failure denies access and yields `unavailable`. A trusted context is opaque and scoped to the request. A [fixture principal](services.md#values) cannot cross that boundary.
3. Restrict store capabilities and queries to the same tenant. Check resource membership against current data inside a modifying transaction when it can change. Revocation between requests must take effect. Public descriptions expose required authentication and rights, never the active grant set.
4. `⎕ identity std.auth.SignIn proof` accepts a short-lived proof from the configured verifier. Establish a fresh session or return a uniform refusal. `⎕ identity std.auth.SignOut session` revokes the session and expires the client binding. The provider owns rotation, expiry, replay protection, throttling and server-side invalidation. Failure to confirm revocation must be visible.

Ship a local account administration tool, a sign-in screen and a first-party verifier integration for the qualified OS. An operator explicitly links accounts and grants. No shared credentials, password sent through command arguments, fabricated network principal or default administrator. A browser session uses protected cookies, an explicit same-site policy and a request-bound anti-forgery check for unsafe operations. A native client uses a grant restricted to its selected origin. Do not use a permissive CORS configuration to solve sign-in.

Review [authentication](https://cheatsheetseries.owasp.org/cheatsheets/Authentication_Cheat_Sheet.html), [authorization](https://cheatsheetseries.owasp.org/cheatsheets/Authorization_Cheat_Sheet.html), [session management](https://cheatsheetseries.owasp.org/cheatsheets/Session_Management_Cheat_Sheet.html) and [CSRF defenses](https://cheatsheetseries.owasp.org/cheatsheets/Cross-Site_Request_Forgery_Prevention_Cheat_Sheet.html) during qualification. Use maintained security providers. Application code never designs a credential protocol.

## Responses and clients

| Constructor | Observable result |
| --- | --- |
| `status std.web.api.Json value` | Use the same body semantics as `std.http.Json`. Wrap the result in a framework response with explicit media metadata and a body appropriate to the status. |
| `std.web.api.Empty status` | A response with no body. A JSON value in a no-content response is a construction error. |
| `status std.web.api.Problem ⟨code,title⟩` | A bounded [problem response](https://www.rfc-editor.org/rfc/rfc9457.html) with a stable public code, safe text and matching status. The host can attach a diagnostic correlation ID. |
| `std.web.api.Redirect path` | 303 to a validated same-origin target. Reject an authority, control character or ambiguous path. |
| `status std.web.api.Bytes ⟨media,body⟩` | Owned bytes, explicit admitted media type and a known length. Large assets use the scoped static route. |

A framework reply carries more information than the `⟨status,body⟩` record returned by `std.http.Json`. Keep the two forms distinct. A full endpoint may return `⟨reply,headers⟩` with a declared vector of header pairs. Reject invalid names, control characters, attempts to supply transport framing, and conflicts with host-owned security and session headers. Preserve legal repetitions. A handler cannot write bytes to the socket behind the host's back.

A declared 409 is a normal result of `Call`. Unknown status or a malformed response yields `unexpected` with bounded diagnostics. A transport failure before sending yields `unavailable`. A possibly applied mutation without a trustworthy result yields `indeterminate` with the application's operation key when provided. An unexpected reply to a write also requires reconciliation. Never change origins, replay a body, blindly follow a redirect or issue a second write on a timeout. [HTTP retry semantics](https://www.rfc-editor.org/rfc/rfc9110.html#section-9.2.2) and the [OpenAPI document format](https://spec.openapis.org/oas/v3.1.1.html) set interoperability constraints. The conservative replay policy is a Hapanta choice.

### Read a page at a time

Follow [the client guide](../../guides/pages.md) to add up quantities from a service and run the same contract against a gateway fixture.

`⎕ client std.web.api.FoldPages ⟨operation,input,initial,limit,step⟩` runs a typed GET with a query. The nonnegative page limit bounds the number of exchanges. The client keeps the operation, path and headers fixed. The step supplies only the next query. Each page uses the same input and response checks as `Call`.

A pure `step` receives `⟨index,query,state,reply⟩`. The index starts at zero on each fold. A declared status, including a declared problem, reaches the step. The step returns one of the following results.

| Return from the step | Effect |
| --- | --- |
| `⟨finished: value⟩` | Return that result, even if the last page used the whole budget. |
| `⟨stop: reason⟩` | End with a caller-defined reason. |
| `⟨continue: ⟨state,query⟩⟩` | Use the new state and a replacement query for the next page. |

When the budget runs out, `⟨limit: ⟨count,state,query⟩⟩` carries the **next** query. The client makes no extra request. A limit of zero returns the initial checkpoint. Resume with its state as `initial` and its query in `input`. Treat the checkpoint as application data. The query can contain a private cursor. The service defines how long a cursor remains valid and whether the underlying data is a snapshot.

A page that fails input validation, transport or response checks returns `⟨failed: ⟨count,state,cause⟩⟩`. The count and state cover completed pages only. The cause is the original result, for example `⟨invalidInput: ⟨⟩⟩`. The step never sees a failed page. A missing initial query gives `invalidInput`. A negative budget gives `invalidPolicy`.

Optional `cursorField` names one top-level field of the initial query. An unknown name returns `invalidPolicy` before connecting. Each continuation must supply the same set of fields. All other values must equal the initial filters. The cursor must keep its form and differ from the immediately preceding cursor. This makes the common [AIP-158 pagination convention](https://google.aip.dev/158) explicit. The client treats a token as opaque. An empty page can still have a continuation.

Check this restriction even at the last page, before publishing a checkpoint. A violation returns `failed` with cause `invalidInput`, the updated state and the count including the successfully reduced page. No rejected query is returned. Without `cursorField`, the step may replace the whole query and the next attempted read performs ordinary input validation. A step must choose exactly one alternative. An ambiguous decision is a precondition fault.

After each continuation the count increases by one. At most `limit` replies reach the step, regardless of repeated tokens or empty pages. The guard checks only the previous token and initial filters. It keeps no unbounded token history. Longer cycles are bounded by the page count. The caller owns the size of the accumulator. The response stream stays inside the exchange callback and is released before the step or any subsequent wait.

### Retry a failed connection

`⎕ client std.web.api.ReadWithRetry ⟨operation,input,retry⟩` accepts a bodyless typed GET. The `retry` record supplies a `timer` and a vector of `delays` in `std.time.duration`. An empty schedule makes one attempt. A negative duration anywhere in the vector returns `invalidPolicy` before connecting.

The only result that starts another attempt is `⟨unavailable: ⟨phase: "connect", possiblyApplied: false⟩⟩`. The client waits for the next duration, then reuses the already checked message. It returns the last result when it exhausts the schedule. An unsuccessful wait ends with `timerUnavailable`. A write is rejected before the first exchange. A status such as 429 or 503, a timeout, a lost response and an unknown failure phase all end the attempt sequence.

Optional `retry.maxWait` is a nonnegative `std.time.duration`. Use the longest prefix of the schedule whose cumulative nanoseconds fit the bound. Equality is allowed. Stop at the first unaffordable delay, even if a later delay would fit. A zero delay still consumes an attempt. A negative bound or any negative delay, including one in a discarded suffix, yields `invalidPolicy`. Exhaustion returns the last connection failure. This budget limits requested sleep only. Bound exchange time separately on the transport grant.

`⎕ client std.web.api.FoldPagesWithRetry` takes the same fields as `FoldPages` plus `retry`. Validate and trim the schedule once. Each page restarts at the first retained delay with a fresh sleep budget. For a retained prefix of length `k`, one read can make at most `1 + k` attempts and `k` waits. A fold can therefore make at most `limit × (1 + k)` attempts. Each retry advances the delay index, reusing the checked message. It neither runs the reducer nor advances the page count. Cancellation propagates through the existing timer and exchange scopes. Ordinary `Call` and `FoldPages` require no timer and make no retries.

Schedule validation and prefix selection require linear work and at most linear temporary storage in the supplied schedule. The server cannot enlarge that schedule. [RFC 9110, section 9.2.2](https://www.rfc-editor.org/rfc/rfc9110.html#section-9.2.2) cautions against repeating a failed automatic retry. Prefer a single retry. Longer schedules are an explicit caller choice for confirmed pre-send failures. A response carrying `Retry-After` still ends this operation.

The `web/backend/api` package owns these four stage D operations. A transport change must preserve the one-response rule and the failure tags.

The [gateway](../../../library/tests/cases/web/api-pages.hap), [inventory](../../../library/tests/cases/web/api-read-policy.hap) and [loopback](../../../compiler/tests/app/pages_test.go) checks exercise independent handlers, attempted exchanges and simulated waits. <!-- checkout -->

## Host an application

`⎕ gateway std.web.server.Run routes` supplies the default service. Pass `⟨routes: routes, policies: policies⟩` directly to `Run` for an explicit plan. A plan may also provide `identity`. A launch profile specifies listening addresses and trust, finite budgets, allowed origins and named dependencies. Defaults allow local development only. Production preflight requires verified transport or an explicitly qualified trusted ingress, known origins and a configured secret provider where needed. A private endpoint is not made public by compiling a release build.

The [service planner](../../../library/packages/web/backend/server/service.hap) accepts 1 through 4,096 routes, counting each static file as one route. It scans the declaration sizes before expanding manifests and reports the first declaration that would exceed the limit. Supply each policy kind at most once. Limit an interval to at most 1,000,000 requests, concurrency to 64, the queue to 4,096 and the byte limit to 128 MiB. Durations must be positive and no longer than a day. Static asset keys are nonempty and relative to their prefix. Expanding one manifest can mount many files, all with the access policy of that declaration. A rejected route keeps its original zero-based position.

`std.web.server.Run` and `std.http.Serve` return the listener request directly. Under `std.app.Supervise` an invalid listener fails preflight before any part starts. The [startup tests](../../../compiler/tests/app/service_admission_test.go) exercise both kinds of listener. Host enforcement includes origin parsing, transport and identity checks, route conflicts and the configured resource bounds.

| Policy | Constraint |
| --- | --- |
| `std.web.server.Limit ⟨requests,interval,inFlight,queued,bytes⟩` | Positive per-principal and fallback peer bounds, a global ceiling and finite queues. Reject excess load before allocating an unbounded body. Limit expanded input independently. |
| `std.web.server.Timeout ⟨read,handle,write,drain⟩` | Positive durations. Apply a monotonic deadline to each phase, propagate earlier bounds, join work and reconcile uncertain writes. |
| `std.web.server.Cors origins` | A vector of exact validated origins. No cross-origin access by default. Credentialed requests require explicit policy. CORS cannot grant application rights. |
| `prefix std.web.server.Static ⟨assets,access⟩` | A manifest of immutable resources with media types and content identities. Use normalized keys, support validators and conditional reads. No arbitrary filesystem traversal or directory listing. |

Scopes can only tighten launch policy. Reject inconsistent limits, ambiguous routes, unbound dependencies and incompatible wire forms with member paths at preflight. Run the common host stages in this order.

1. Bound admission, request ID, deadline and transport checks. Resolve the route. Apply rate limits, origin checks, authentication, authorization and anti-forgery policy in the applicable order.
2. Decode and validate once. Apply application wrappers as ordinary request builders with narrowed inputs. A wrapper cannot bypass mandatory policy, silently duplicate the continuation or start detached work.
3. Build and perform the selected request. Map its declared reply, finalize headers and stream within bounds. On a fault before commitment return a generic 500. After commitment terminate the stream and record the failure. Never emit a second response.
4. Emit one completion record for admitted work, with route template, status and elapsed time. Redact by default. Health and metrics endpoints require their own operator policy. Withdraw readiness before draining.

`Run` returns `stopped` after drain, `invalidRoutes` with positions or `unavailable` for a host failure. A client disconnect is a cancellation signal, never proof that a transaction rolled back. The default installation must include a real HTTP/1.1 server and client and verified TLS integration. The [compact HTTP server](services.md#requests) and the framework can share transport work. The narrow compact request record cannot express the full gateway contract.

## Live connections

`path std.web.server.Events ⟨access,run⟩` opens a one-way server event stream. `path std.web.server.Socket ⟨access,run⟩` negotiates a WebSocket session. The handler borrows one connection for the duration of the request. The gateway checks Origin and access before switching protocols. The [WebSocket codec](../guides/web/http.md) checks the handshake and client mask, assembles fragments, answers pings and echoes close messages. A receive accepts up to 4096 frames and the smaller of the service byte limit and 1 MiB per message, under one read deadline.

- `⎕ connection std.web.server.Receive ⟨⟩` yields one bounded message, a peer close or a failure. Only a duplex connection can receive application messages.
- `⎕ connection std.web.server.Send event` accepts one message under bounded backpressure or returns a close, limit or failure. Acceptance does not acknowledge the peer's application of the event. Preserve message order. Never let a slow subscriber stall all clients.
- `⎕ connection std.web.server.Close reason` begins orderly closure. Reject later sends. Apply idle, message, queue and drain bounds even on a silent peer. Revalidate live authority and close revoked sessions.

Declare an event ID and retention policy before supporting resume. A missing retained position forces a resync. A reconnected client can see duplicates. Exercise partial messages, fragmented text, cancellation, a slow reader, changed permissions and a disconnect after an edit. Use the [server event format](https://html.spec.whatwg.org/multipage/server-sent-events.html), [WebSocket protocol](https://www.rfc-editor.org/rfc/rfc6455.html) and [WebSocket security guidance](https://cheatsheetseries.owasp.org/cheatsheets/WebSocket_Security_Cheat_Sheet.html) as reference points.


## Server-side state and authorization

`std.web.session.Create` takes a principal, a fresh random 32-byte token, a nonnegative `now`, positive `idle` and positive `lifetime`. Use exact integer ticks in the same unit for all three. Use the system entropy source. Store the returned snapshot server-side. `Touch` returns `invalid` for malformed tokens or a backwards clock, `expired` for revocation or either exclusive deadline and `denied` for a digest mismatch. A successful touch updates only the idle deadline. `Rotate` requires the old token and a distinct fresh one. Persist each result atomically, removing the previous lookup on rotation or `Revoke`. No cookie, transport, clock or database is implicit.

`std.web.middleware.Compose` accepts a vector of zero through 64 API layers and a single handler. Box dissimilar layer records. Only `before` and `after` hooks are allowed. The first layer enters first and exits last. A rejecting layer processes its own early reply. The existing `std.web.api.Use` attaches a single layer to routes.

`std.web.openapi.Parse` reads OpenAPI 3.0 or 3.1 JSON with unique nonempty operation IDs. Limits are 1 MiB, depth 48, 32,768 items and 64 digits. Each path item and operation accepts up to 128 parameters, unique by name and location. Operation declarations override inherited pairs. Each whole-segment placeholder must have a required path parameter, with no unused path declarations. Paths with the same literal hierarchy and different placeholder names conflict. Parameters may repeat in a path. Paths are limited to 8,192 UTF-8 bytes and 64 segments of up to 1,024 bytes each. Path items, parameters and their supported schemas may use up to eight successive local JSON Pointer references. Cycles, external references and unsupported serialization styles fail before a request is sent.

`Client` generates a callable `call` member from that table and a supplied `send` request. Supply `id`, a text-valued `params` record for whole path segments, optional `query` and `body`. Use wire text for scalars and text vectors for arrays of scalar values. Form queries encode each name and value separately. Arrays repeat their name unless `explode` is false, which joins the escaped items with commas. A missing or extra path argument, an empty or dot path value, a missing required query field, an empty required vector or an undeclared query name returns `invalid`. A slash in a supplied value becomes `%2F`. The transport owns the origin, headers, cookies, authentication and response decoding. This profile does not validate values against full JSON Schema constraints.

`std.auth.access.Roles` matches a nonempty role, right and resource exactly. `Attributes` evaluates boxed rules with an `effect` of allow or deny and a nonempty `when` record. All fields must match. A matching deny overrides every allow. Supply verified attributes and reject missing required context before evaluating a policy.
