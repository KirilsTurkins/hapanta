# Total a paginated API

[Guides](README.md) · [HTTP clients](../library/catalog/backend.md#responses-and-clients)

A supplier returns a list of quantities and a cursor for the next page. The cursor is ordinary text. It can contain a plus sign, a slash or another character with a special meaning in a URL. Pass it as a typed query field and let the client encode it once.

Save this program as `orders.hap`. The two tests use a gateway in memory. Running the program uses the same contract against an HTTP service. The client locks the query to the `after` cursor and bounds the scheduled wait per page.

```hapanta
shipment ← ⟨units: u32[·], next: text⟩
ok ← ⊂ ⟨status: 200, content: ⟨json: shipment⟩⟩
orders ← ⟨
    name: "orders", method: "GET", path: "/orders/{shop}", access: std.auth.public,
    params: ⟨shop: text⟩, query: ⟨after: text⟩, headers: ⟨label: text⟩,
    body: ⟨none: ⟨⟩⟩, replies: [ok]
⟩

Sum page ←
    batch ← page.reply.content.json
    total ← page.state + +/ ⊥ batch.units
    batch.next ≡ "" : ⟨finished: total⟩
    ⟨continue: ⟨state: total, query: ⟨after: batch.next⟩⟩⟩

first ← ⟨path: ⟨shop: "A B"⟩, query: ⟨after: "start"⟩, headers: ⟨label: "weekly"⟩⟩
plan ← ⟨operation: orders, input: first, step: Sum, initial: 0, limit: 3, cursorField: "after"⟩

Sample request ←
    after ← request.query.after
    after ≡ "start" : 200 std.web.api.Json ⟨units: 2u32‿3u32, next: "A+B/λ?"⟩
    after ≡ "A+B/λ?" : 200 std.web.api.Json ⟨units: [4294967295u32], next: ""⟩
    ↯ "unknown cursor"
routes ← [orders std.web.api.Get ⟨respond: Sample⟩]

⎕ Full client ← ⎕ client std.web.api.FoldPages plan
⎕ FirstPage client ← ⎕ client std.web.api.FoldPages plan ∪ ⟨limit: 1⟩

"The cursor round trips and the sum can exceed a single quantity" ⊨
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithGateway ⟨routes: routes, run: Full⟩
    session.reply ≡ ⟨finished: 4294967300⟩
    2 = ≢ ⍸ session.trace.event = "handler"

"A page limit leaves the next cursor untouched" ⊨
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithGateway ⟨routes: routes, run: FirstPage⟩
    session.reply.limit ≡ ⟨count: 1, state: 5, query: ⟨after: "A+B/λ?"⟩⟩
    1 = ≢ ⍸ session.trace.event = "handler"

⎕ Main env ⇐
    delays ← [⟨nanoseconds: 20000000⟩]
    retry ← ⟨timer: env.timer, delays: delays, maxWait: ⟨nanoseconds: 20000000⟩⟩
    result ← ⎕ env.exchange std.web.api.FoldPagesWithRetry plan ∪ ⟨retry: retry⟩
    ("limit" ⍙ result).exists : ⟨status: 2, diagnostic: "More than three pages"⟩
    ¬ ("finished" ⍙ result).exists : ⟨status: 2, diagnostic: "Cannot read orders"⟩
    _ ← ⎕ std.io.console.Print result.finished
    0
```

## Run the tests

```powershell
hapanta test orders.hap
```

The first page contributes five units. The second page ends the sequence with an empty cursor. A page may contain zero quantities and still have a continuation. The tests need neither a network grant nor a timer.

## Connect to a service

If a service implements this contract at `http://127.0.0.1:8080`, run the program with a bounded exchange grant.

```powershell
hapanta run orders.hap --grant "exchange=http://127.0.0.1:8080;bytes=65536;ms=2000" --grant timer
```

It requests `/orders/A%20B?after=start` with the header `label: weekly`. Supply a JSON response such as `{"units":[2,3],"next":"A+B/λ?"}` with media type `application/json`. A second page of `{"units":[4294967295],"next":""}` gives a total of `4294967300`.

An immediately repeated cursor fails the fold. Longer cycles stop at the three-page limit. The schedule permits one extra attempt per page after a definite connection failure, with 20 ms of scheduled sleep. A response, even an unsuccessful one, ends retries. A dropped response also ends the attempt. The exchange grant separately bounds transport time. The [client contract](../library/catalog/backend.md#read-a-page-at-a-time) explains how to resume from a checkpoint and handle a declared application error.
