# Writing a provider as a normal package

[Guides](README.md) · [Architecture](../library/maintainers/architecture.md) · [Contract rules](../library/maintainers/contracts.md) · [Execution](../library/catalog/execution.md) · [HTTP](../library/catalog/services.md#http-primitives)

Ports are where the library design meets other people's packages. The most useful constraint is **exact record shape**. A field added for one caller changes the form seen by every caller matching that record. Keep the public portion narrow. Let the composition code own extra facilities and private state.

Save all five Hapanta blocks in order in `providers.hap`. Run `hapanta test providers.hap`. Expect two passes. The form names are local aliases. The consumer sees the operations declared in its input record. A provider can retain private state outside that record.

## A pull protocol

```hapanta
readFailure ← ⟨readFailed: ⟨position: ℤ, reason: text⟩⟩
endReply ← ⟨end: unit⟩
line ← ⟨number: ℤ, text: text⟩

byteReply ← ⟨item: u8[·]⟩ ∪ endReply ∪ readFailure
lineReply ← ⟨item: line⟩ ∪ endReply ∪ readFailure

byteSource ← ⟨next: unit ⇝ byteReply⟩
lineSource ← ⟨next: unit ⇝ lineReply⟩
```

The `next` field holds a verb taking unit. Its reply tells the consumer whether there is an item. A line source and a byte source have different item forms. A user can express one for a domain event with the same end and read-failure cases. An empty chunk is forbidden in a byte source, while an empty line is data. Empty *input* begins with `end`. A read failure carries the number of items already delivered by this source. Line numbers belong to a different coordinate system.

## Write only what is granted

```hapanta
uncertain ← ⟨uncertain: ℤ⟩
writeFailure ← ⟨writeFailed: ⟨accepted: ℤ, reason: text⟩⟩
writeReply ← ⟨written: ℤ⟩ ∪ writeFailure ∪ uncertain
flushReply ← ⟨flushed: unit⟩ ∪ ⟨flushFailed: text⟩ ∪ uncertain

writer ← ⟨write: u8[·] ⇝ writeReply⟩
sink ← ⟨write: u8[·] ⇝ writeReply, flush: unit ⇝ flushReply⟩
```

`writer` is sufficient for an action that can submit bytes. `sink` includes explicit flushing. In the `std.io` contract, `Write` and `WriteLine` can each have two disjoint headings for these two field sets. `Flush` requires the complete sink. `Copy` can be given the narrow writer. A component that must not control flushing receives only the write operation.

## A bounded client

```hapanta
outbound ← ⟨method: text, path: text, body: u8[·]⟩
response ← ⟨status: ℤ, body: u8[·]⟩
sendReply ← ⟨received: response⟩ ∪ ⟨unavailable: unit⟩
client ← ⟨send: outbound ⇝ sendReply⟩
```

Only a limited HTTP exchange is represented here. The selected origin, transport and credentials live inside the admitted client. The consumer sees a request verb, never a set of connection settings to reinterpret. An application can also narrow further to a business port with only `submit: change ⇝ reply`. That port cannot send arbitrary methods and paths. Use [`std.http.WithExchange`](../library/guides/web/http.md) when the consumer needs headers or a streamed body. For examples of selecting a provider at setup, see [database, broker and RPC contracts](../library/guides/messaging/brokers.md#provider-contracts).

## Two small experiments

```hapanta
⎕ End ⟨⟩ ← ⟨end: ⟨⟩⟩
⎕ Fail ⟨⟩ ← ⟨readFailed: ⟨position: 0, reason: "closed"⟩⟩

⎕ Observe input∷lineSource ←
    Read ← input.next
    ⎕ Read ⟨⟩

"Two ports, one consumer" ⊨
    (⎕ Observe ⟨next: End⟩) ≡ ⟨end: ⟨⟩⟩
    (⎕ Observe ⟨next: Fail⟩) ≡ ⟨readFailed: ⟨position: 0, reason: "closed"⟩⟩
```

```hapanta
OnlyWrite target∷sink ← ⟨write: target.write⟩

⎕ Record bytes∷u8[·] ← ⟨written: ≢ bytes⟩
⎕ Finish ⟨⟩ ← ⟨flushed: ⟨⟩⟩

⎕ Report out∷writer ←
    Send ← out.write
    ⎕ Send b"OK"

"A caller chooses the narrower port" ⊨
    output ← ⟨write: Record, flush: Finish⟩
    (⎕ Report OnlyWrite output) ≡ ⟨written: 2⟩
```

The first test establishes substitution on the two paths shown. The second explicitly constructs a narrower record. Replace `⎕ Report OnlyWrite output` with `⎕ Report output`. The test fails with `no matching equation for ⟨flush: verb, write: verb⟩`. The extra field matters even though the consumer never uses it. This is why a library port cannot grow arbitrary optional fields in place.

A successful shape match is only one part of qualification. The `Record` fixture returns a byte count and does not persist data. It cannot certify persistence. A foreign function might satisfy a signature and still violate ordering, cancellation, memory or security rules.

## How two vendors coexist

Suppose a local store and a network service both support reading plans. The application defines the plan and the required read reply. One dependency adapts the memory handle. Another adapts a remote service. Neither provider modifies the other's package, the application port or the `std` root.

```text
Application entry
  ├─ read-only report → read port
  ├─ editor           → read and conditional commit port
  └─ wiring
       ├─ local adapter  → admitted in-memory handle
       └─ remote adapter → admitted client and versioned wire codec
```

1. Give each provider an owner-qualified release and its own dependency alias. Keep both in the same graph if the application needs both. Reject global registration, load-order selection and type-based discovery of arbitrary packages.
2. Select a provider at the entry point with a closed, validated configuration. Explicit startup acquires its handle. Wrap it in the required narrow record. Both providers can serve different callers in the same process.
3. Translate native forms and failures at that edge. If a durable write can return an unknown outcome, require a port exposing that possibility or a documented conservative mapping. Do not select a provider that cannot meet a required guarantee.
4. Exercise the same domain tests twice, then the provider-specific tests. Verify the denied path, shutdown, borrow escape rejection, timeout before submission, lost response after submission and clean restart.
5. Introduce a new port beside the old one when a new capability is needed. A read-only adapter can project a write-capable port to a single field. The reverse requires an actual writer. Never fabricate a no-op implementation.

## What must be structural and what can stay opaque

| Expose structurally | Keep private or opaque |
| --- | --- |
| Request and reply fields, units, axis names, alternatives and order | Native handles, object layout, queue internals, thread affinity and credentials |
| Small records of operations a caller can supply | Platform authorization tokens and trusted resource identities |
| Data values that can cross a wire using a documented codec | Borrowed stream cursors, active transactions and captured request descriptions |
| Observable guarantees, including when a write is acknowledged | Driver retries of purely internal steps that cannot duplicate or reorder an observable effect |

For a callback whose result depends on the supplied verb, state the relationship in an equation and a form law. A single catch-all untyped success value would lose the shape and alternative set needed for composition. Exact record forms can always be named locally. Promote a commonly repeated form alias under its owning module only when its field set and use across unrelated packages are stable.
