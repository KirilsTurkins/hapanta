# Assemble a web service and page through resources

[Library](../../README.md) · [Guides](../README.md) · [std.web](../../modules.md#web) · [Web packages](../../packages.md#web)

Use `std.web.backend.Build` to assemble a service plan. Use `std.web.resource` to serve an ordered page or select a representation. Assembly, probes and request validation belong to the application framework. The caller supplies the authorized data and the gateway that will serve it.

[Web protocols](http.md) · [HTTP headers](advanced-http.md) · [Host grants](../application/host.md)

[Route contracts](../../catalog/backend.md#requests-and-routes) · [Request validation](../../catalog/backend.md#validate-a-decoded-request) · [Follow an update](../../../guides/starters/README.md#follow-an-update) · [Service tests](../../../../library/tests/cases/web/framework.hap) <!-- checkout -->

## Assemble routes

1. Give each module a `prefix`, an `access` policy and a nonempty vector of API `routes`. The [builder](../../../../library/packages/web/backend/application/backend.hap) accepts up to 4,096 modules and 4,096 routes in total, including optional documentation and extra routes.
2. Put shared request processing in the module's `layers` vector. A layer can define `before`, `after` or both. `std.web.api.Validate` builds a layer from form rules. A failed validation returns a 422 problem without echoing rejected values.
3. For an OpenAPI endpoint, supply `openapi` with `path`, `access`, `title` and `version`. Operation names must be unique. Check the build result before using its `service` field.
4. Put non-API endpoints in `extra`. They stay outside module middleware. Give each endpoint its own access policy.

For operational checks, `std.web.backend.Probes` takes `live` and `ready` paths, an `access` policy and a vector of `checks`. The live endpoint does no dependency work. Readiness runs checks in order and returns status 503 on the first unhealthy result. The public response omits internal diagnostics.

## Test a service without opening a socket

Run this file with `hapanta test`. The client and the listener use the same service value.

```hapanta
Language _ ← ⟨next: ⟨language: "en"⟩⟩
Hello request ← 200 std.web.api.Json ⟨language: request.locals.language⟩
route ← "/hello" std.web.api.Get ⟨access: std.auth.public, respond: Hello⟩
group ← ⟨prefix: "/v1", access: std.auth.public, routes: [route], layers: [⟨before: Language⟩]⟩
plan ← std.web.backend.Build ⟨modules: [group]⟩
⎕ Visit client ← ⎕ client std.http.Send ⟨method: "GET", path: "/v1/hello", body: b""⟩

"Mount the module and read its request-local value" ⊨
    ⟨service: service⟩ ↞ plan
    ⟨observed: result⟩ ↞ ⎕ std.dev.test.WithGateway ⟨service: service, run: Visit⟩
    result.reply.received.status = 200
    result.reply.received.body ≡ std.formats.json.Encode ⟨language: "en"⟩
```

With a gateway grant, serve the same plan from an entry point using `⎕ env.gateway std.web.server.Run plan.service`. The [backend starter](../../../../tools/starters/templates/backend/main.hap) adds identity, storage, revision checks and application logs. It serves a private contract at `/openapi.json`. Its `/health` probe checks the database, so `/live` can still succeed while the database is down.

See [service policies](../../catalog/backend.md#host-an-application) for admission, request size, concurrency, timeouts and drain. <!-- checkout -->

## What runs on a request

* The gateway selects a route and checks access. `access std.web.api.Protect routes` combines module and route requirements. A public module preserves every existing requirement. Authorization failures skip the module completely.
* Once input binding succeeds, up to 64 layers enter in declaration order. `layer std.web.api.Use routes` applies a single outer layer. Return `⟨next: fields⟩` from `before` to extend `request.locals` for inner layers and the handler. Later fields replace earlier names. Choose separate names for unrelated data. Use the gateway policy for authorization.
* Return `⟨reply: response⟩` to skip the handler and remaining layers. Each entered layer, including the one returning early, can transform the reply with `after`. It receives `⟨request, response⟩` in reverse order, with the locals visible at that layer. These hooks run on normal returns. Use scoped resource operations for cleanup on faults.
* Pure `respond` handlers need pure hooks. A `run` handler also supports hooks returning requests. Use closures for application dependencies. With a declared response contract, include each middleware response, such as a 422 problem for `std.web.api.Validate` using a rule on `"body.units"`.
* Optional `observe` receives only `⟨operation, method, pattern, status, bytes⟩` after middleware returns. For short routes the operation label is the method. The observer runs inline, before the gateway validates and sends the reply. Its failures can fail a request. Count actual delivery, faults and transport rejections at the gateway.
* Optional `identity` and `policies` pass to the service planner. An OpenAPI endpoint requires full named operation contracts throughout the modules. Its contents exclude itself and `extra`. Treat publication as an explicit access decision. Mount pages, static assets, streams and WebSockets through `extra` with independent policies.

`Build` returns `service`, `invalid` for assembly errors or the exporter's `unsupported` result for unsupported schemas. Supply well-formed route values. Invalid route patterns or overlapping paths can raise a route contract error during grouping. The host checks the complete service, including asset expansion, before listening.

Readiness checks are records such as `⟨check: CheckDatabase⟩`. The verb receives a request and returns `std.app.Healthy details` or `std.app.Unready reason`, directly or through a request. An empty check list is ready. Keep checks bounded and include only dependencies whose failure should stop traffic.

## Page through an ordered result

Apply authorization and ordering before paging. Keep the same snapshot between calls. Use the returned `next` as the next offset and stop when `more` is false.

```hapanta
"Stop at the end of a page and reject an excessive limit" ⊨
    rows ← "A"‿"B"‿"C"
    q ← ⟨offset: 0, limit: 2, maximum: 2⟩
    ⟨page: first⟩ ↞ q std.web.resource.Page rows
    first.items ≡ "A"‿"B"
    first.more
    ⟨page: last⟩ ↞ (q ∪ ⟨offset: first.next⟩) std.web.resource.Page rows
    last.items ≡ ["C"]
    ¬ last.more
    ⟨invalid: ⟨⟩⟩ ≡ (q ∪ ⟨limit: 3⟩) std.web.resource.Page rows
```

An offset equal to the row count yields an empty final page. A negative offset, an offset past the end or a limit outside 1 through `maximum` yields `invalid`.

## Conditional reads and writes

Opt in with `representation: true` on the handler record. Pass `request.representation` as the left argument to `Reply` or `CheckWrite`. It contains the method and repeated `Accept`, `Range`, `If-Range`, `If-Match`, `If-None-Match`, `If-Modified-Since` and `If-Unmodified-Since` fields. The gateway omits cookies and authorization fields from this projection.

For a read, [`std.web.resource.Reply`](../../../../library/packages/web/backend/api/webresource.hap) selects a representation before evaluating preconditions and a byte range. Give each variant a distinct media type and a distinct strong entity tag. Supply 1 to 64 records with `media`, byte `body`, `etag` and `modified` in Unix seconds. A single satisfiable GET range yields 206. Multiple ranges or a date in `If-Range` fall back to a full response. The gateway handles body suppression for HEAD requests.

For PUT, PATCH and DELETE, `std.web.resource.CheckWrite` evaluates preconditions against a snapshot. A missing `If-Match` returns a 428 reply. An existing resource needs a strong quoted ETag of at most 256 bytes. A failed precondition, including an If-Match against an absent resource, returns 412. A `proceed` result carries the entity tag. Recheck that revision in the storage transaction that commits the change, since a writer can update the resource after the first check.

[Resource operations](../../../../library/packages/web/backend/api) · [Storage and transactions](../storage/recovery.md)

## Framework design choices

| Source | Useful pattern | Tradeoff and decision for Hapanta |
| --- | --- | --- |
| [FastAPI routers](https://fastapi.tiangolo.com/tutorial/bigger-applications/) and [dependencies](https://fastapi.tiangolo.com/tutorial/dependencies/) | Mount reusable operations with a prefix and shared requirements. | Inherited requirements can be hard to see at the call site. Combine access rules in the mounted operation and export that effective policy. Pass dependencies through closures. |
| [Django middleware](https://docs.djangoproject.com/en/5.2/topics/http/middleware/) and [ASP.NET Core middleware](https://learn.microsoft.com/en-us/aspnet/core/fundamentals/middleware/?view=aspnetcore-10.0) | Nested processing lets a layer reject input early and still process the response. | Order affects which layers see a response. Keep authorization at the gateway, define the unwind order and exercise it through the test client. |
| [Fastify hooks](https://fastify.dev/docs/latest/Reference/Hooks/) and [Express error handling](https://expressjs.com/en/guide/error-handling.html) | Scoped hooks and explicit failure paths separate transport work from business logic. | Continuations introduce opportunities to advance twice or forget to advance. The wrapper owns dispatch. A hook returns one decision. |
| [Spring Boot Actuator](https://docs.spring.io/spring-boot/reference/actuator/endpoints.html) | Independent health groups let operators distinguish process failure from dependency failure. | Restarting healthy replicas during a shared outage can make recovery harder. Keep liveness dependency-free and omit readiness diagnostics from public responses. |
| [OWASP REST guidance](https://cheatsheetseries.owasp.org/cheatsheets/REST_Security_Cheat_Sheet.html) and [HTTP conditions](https://www.rfc-editor.org/rfc/rfc9110#section-13) | Check access per operation, limit exposed errors and compare validators before applying changes. | A snapshot can become stale between validation and commit. Require the storage operation to enforce the same revision. |

## Limit admission before running a handler

These operations use integer ticks from the caller. Serialize requests against the latest state for each client. An allowed token costs one unit. A rejected request includes the wait until another unit becomes available. A sliding window releases a request exactly one period after it arrived.

When using a circuit breaker, keep the full ticket returned by `std.app.resilience.Enter`. Pass it to `std.app.resilience.Leave` exactly once. A late reply from an earlier epoch releases its slot without changing the current failure count. A fabricated epoch or an already released ticket is invalid.

```hapanta
"Wait for a token" ⊨
    spec ← ⟨mode: "token", capacity: 1, period: 10⟩
    ⟨state: initial⟩ ↞ std.app.ratelimit.Create spec
    first ← initial std.app.ratelimit.Take 3
    first.allowed
    blocked ← first.state std.app.ratelimit.Take 5
    ¬ blocked.allowed
    blocked.wait = 8
    (blocked.state std.app.ratelimit.Take 13).allowed
```

Use `std.web.middleware.Compose` to wrap one handler. Supply a vector of up to 64 layers. Box the elements when the records have different fields. The service builder validates a module’s layers once before attaching them to its routes. Use `std.web.api.Use` to attach a single layer to a route group.

A `before` hook can contribute `next` fields to `request.locals` or return an early `reply`. Each `after` hook receives the request as it left that layer and the reply returned from inside. A rejecting layer still runs its own `after` hook. The remaining hooks unwind in reverse order.

When a client calls the same typed operation repeatedly, validate it once with `std.web.api.Prepare`. Use the resulting `prepared` value as `operation` in `Call`, `ReadWithRetry`, `FoldPages` or `FoldPagesWithRetry`. The client still validates every input and reply. A failed preparation returns `invalidInput` before a transport is borrowed. For a complete set of typed request and reply records, see the [backend contracts](../../../../tools/starters/templates/backend/controllers/contracts.hap).

For code that consumes an OpenAPI JSON document, supply `⟨send: Send⟩ std.web.openapi.Client bytes`. Call the returned client's `call` member with an operation ID, path parameters, optional query fields and a body. For example, `⟨id: "find", params: ⟨id: "a/b"⟩, query: ⟨tag: "red"‿"a+b"⟩, body: b""⟩` for `/items/{id}` with a form array named `tag` sends `/items/a%2Fb?tag=red&tag=a%2Bb`. The transport chooses the destination and authentication.

## Build a page fragment

```hapanta
"Add escaped text to a paragraph" ⊨
    attrs ← [⟨name: "class", value: "notice"⟩]
    ⟨parsed: node⟩ ↞ "p" std.formats.html.Element ⟨text: "A & B", attributes: attrs⟩
    (std.formats.html.Write node) ≡ b"<p class=\"notice\">A &amp; B</p>"
```

Use `std.formats.css.Select` for selectors. For positional edits, use `std.web.dom.At` and pass the same child-index path to `std.web.dom.Replace` with the replacement element. Text and comments count as children.
