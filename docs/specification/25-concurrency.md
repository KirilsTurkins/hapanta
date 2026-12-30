# Cells, monitors and tasks

Visible coordination is explicit. An implementation can parallelize a pure expression only while preserving its [observations](01-introduction.md#programs-and-observations). A program using several requests can instead admit multiple orders of events. A **versioned cell** below is a shared location with conditional publication. The unrelated term [array cell](14-cells.md) names the input consumed by one use of a verb.

## Private state

`initial ⍠ Step` constructs a fresh monadic request builder with its own current value. The seed must be immutable publication data. Calling the builder captures a message. Performing the resulting request invokes `state Step message` once, with the current state at that performance. If the step returns a request, the operation performs it to obtain the transition.

| Transition | State afterwards | Caller receives |
| --- | --- | --- |
| `⟨reply: x⟩` | Unchanged | `x` |
| `⟨next: v, reply: x⟩` | `v` | `x` |

The record must have exactly the stated fields. The next state must pass the same publication check as the seed, but its form may change. The replacement and reply must be ready before publication. A failing step leaves the previous state in place. Earlier external effects may remain visible. There is no automatic retry.

```hapanta
s Adjust n ←
    n = 0 : ⟨reply: s⟩
    next ← s + n
    ⟨next: next, reply: next⟩

"Repeated performance observes the current state" ⊨
    Balance ← 10 ⍠ Adjust
    Alias ← Balance
    Other ← 10 ⍠ Adjust
    later ← Alias ¯3
    a ← ⎕ Balance 0
    b ← ⎕ later
    c ← ⎕ later
    d ← ⎕ Other 0
    a‿b‿c‿d ≡ 10‿7‿4‿10
```

Aliases share a single active caller. An overlapping performance, including recursive entry, fails. A scoped monitor provides a waiting protocol for clients that need serialized access.

## Versioned cells

All operations using `⍞` construct requests. Each explicit performance of a creation request allocates a different cell. A read description can be reused to observe the current snapshot at successive performance points.

| Description | Effect of performance |
| --- | --- |
| `⍞ v` | Create a cell using the concrete form of `v` |
| `T ⍞ v` | Create a cell whose initial value and replacements must satisfy `T` |
| `c ⍞ ⟨⟩` | Obtain a snapshot with fields `value` and `revision` |
| `c ⍞ ⟨revision: r, value: v⟩` | Attempt one conditional replacement |
| `c ⍞ ⟨after: r⟩` | Wait until the current revision differs from `r` |

An implicit form fixes the initial extents. A declared form such as `i32[·]` allows the length to vary. An untyped empty initial array needs an explicit element description. The initial data must be concrete. A creation with an invalid contract is a fault.

A snapshot observes a value and its revision together. There is one publication point for a successful replacement. A concurrent read may observe the old or the new snapshot, never a mixture. Revisions compare by identity. Every successful publication creates a fresh revision, including a write of exactly the value that was there before. A retained revision alone is insufficient to read previous data.

## Conditional publication

A proposal must have the two fields `revision` and `value`. An ill-shaped operation record is a protocol fault. Once the operation has that shape, test the proposal in the following order.

1. If the ticket is malformed or belongs to another cell, return `⟨rejected: ⟨⟩⟩`.
2. If the ticket belongs to this cell but is already stale, return `⟨conflict: ⟨⟩⟩`. This check precedes checking the supplied value against the publication contract.
3. Check eligibility and membership in the cell's form. An unsuitable value gives `⟨rejected: ⟨⟩⟩`.
4. Publish only if the expected revision is still current. An intervening winner gives `⟨conflict: ⟨⟩⟩`. Otherwise return `⟨committed: snapshot⟩` with the value and fresh revision actually published.

Argument expressions have already been evaluated before this protocol runs. A later write can supersede the returned snapshot before the caller uses it. No failure response publishes the proposed value.

```hapanta
"Distinguish a stale edit from an invalid replacement" ⊨
    c ← ⎕ i32[·] ⍞ []
    read ← c ⍞ ⟨⟩
    old ← ⎕ read
    edit ← c ⍞ ⟨revision: old.revision, value: [7i32]⟩
    ⟨committed: fresh⟩ ↞ ⎕ edit
    again ← ⎕ edit
    bad ← ⎕ c ⍞ ⟨revision: fresh.revision, value: [7]⟩
    latest ← ⎕ read
    again ≡ ⟨conflict: ⟨⟩⟩
    bad ≡ ⟨rejected: ⟨⟩⟩
    (≢ old.value) ≡ 0
    latest ≡ fresh
    fresh.value ≡ [7i32]
    old.revision ≢ fresh.revision
```

A writer using `c std.task.Update Change` reads, applies a pure monad to the snapshot value and proposes the answer. It recomputes after conflict and returns any other response. The computation can run more than once. Callers must avoid treating an individual invocation of `Change` as a committed event. Competing writers have no promised order of success.

## Waiting for a revision

A valid ticket from the same cell waits only while it is current. A stale ticket returns immediately. Success gives `⟨changed: snapshot⟩` with a later publication. A malformed or foreign ticket gives `⟨rejected: ⟨⟩⟩`. Registration must not lose a change between observing the ticket and beginning to wait. Several changes can coalesce. A waiting task can be cancelled.

```hapanta
"Restoring a value still advances its revision" ⊨
    c ← ⎕ ⍞ 4
    old ← ⎕ c ⍞ ⟨⟩
    wait ← c ⍞ ⟨after: old.revision⟩
    up ← ⎕ c std.task.Update {⍵ + 1}
    down ← ⎕ c std.task.Update {⍵ - 1}
    ⟨changed: seen⟩ ↞ ⎕ wait
    up.committed.value ≡ 5
    seen ≡ down.committed
    seen.value ≡ old.value
    seen.revision ≢ old.revision
```

## Eligible values and directories

A plain cell accepts immutable data, including records, boxes, sealed data and revision tickets whose contents meet the publication rules. The check descends through the contained values. A verb, request, view, open resource or another cell cannot be hidden in a plain cell. The `shareable` field of [inspection](07-type-system.md#inspecting-a-description) applies this plain-data test to a value.

An explicit form can mention cell handles. Give a plain cell level zero. Give a cell with a handle-bearing form one more than the highest cell level mentioned in its form, including inside empty collections. Each handle it stores must have strictly lower level. This ordering prevents a cycle even if different tasks update different cells concurrently.

```hapanta
"A directory fixes the handles, each child has its own revision" ⊨
    child ← ⎕ ⍞ 5
    directory ← ⎕ (∷ child)[·] ⍞ []
    ⟨committed: d⟩ ↞ ⎕ directory std.task.Update {⍵ , [child]}
    changed ← ⎕ child std.task.Update {⍵ + 1}
    member ← d.value[0]
    now ← ⎕ member ⍞ ⟨⟩
    same ← ⎕ directory ⍞ ⟨⟩
    now ≡ changed.committed
    now.value ≡ 6
    same.revision ≡ d.revision
```

Reading the parent fixes which handles were present at its revision. It gives no simultaneous snapshot of their separate contents. Performing cell operations and private state changes inside a replayable database write is prohibited. Such operations would be independently visible across retries.

## Coordinating tasks

The library task interface builds explicit requests. `std.task.All` takes a positional collection of requests and validates the descriptions before starting them. `std.task.EachBounded` takes positional `items`, a builder `run` and a positive concurrency `limit`. The provider may run fewer jobs at once. In both operations, successful replies occupy their input positions, regardless of completion order. This does not impose that order on independent external effects.

```hapanta
⎕ Square n ← n × n

"Retain the input ordering of independent work" ⊨
    jobs ← [(Square 4) ⋄ (Square 1) ⋄ (Square 3)]
    a ← ⎕ std.task.All jobs
    spec ← ⟨items: 4‿1‿3, run: Square, limit: 2⟩
    b ← ⎕ std.task.EachBounded spec
    a ≡ 16‿1‿9
    a ≡ b
```

A tagged error returned as data is still a reply. A fault can request cancellation of sibling work. The coordinator joins the children it started before leaving the scope. The Windows provider reports recorded child faults in input order. Cancellation may prevent a later job from starting. No program can infer the scheduling order from the reply vector.

**Choosing a reply**

`std.task.Race` returns the first ordinary reply, including a tagged error. When callers have a success rule, `std.task.FirstSuccess` applies their pure predicate to each reply. A winner cancels siblings. Both operations join every child they start. With no accepted reply, `FirstSuccess` returns the rejected replies in input order. Each group admits one through 64 requests so that blocked contenders cannot prevent the last contender from starting.

```hapanta
⎕ Lookup n ←
    n < 0 : ⟨missing: n⟩
    ⟨found: n⟩

"Ignore a missing result and keep the original position" ⊨
    jobs ← [(Lookup ¯1) ⋄ (Lookup 7)]
    Found r ← ("found" ⍙ r).exists
    answer ← ⎕ std.task.FirstSuccess ⟨jobs: jobs, accept: Found⟩
    answer ≡ ⟨index: 1, reply: ⟨found: 7⟩⟩
```

For sequential attempts, `timer std.task.Retry` takes an attempt limit, a request builder, a success predicate and a backoff verb. For shared initialization, `std.task.Once` lends a builder that performs its work at most once in the callback. The `library/tests/cases/concurrency/coordination.hap` examples cover both patterns.

## Monitors and channels

`initial std.task.WithMonitor spec` lends a unary builder through `port.use` for the duration of `spec.run`. The monitor serializes the pure `spec.step` transition. A step can reply with the old state retained, publish a new state and reply, or return `⟨wait: ⟨⟩⟩`. A waiting operation can try its step again after publication. It must not monopolize the monitor while waiting. A program whose waiting conditions cannot become true needs a deadline or another way to end the wait.

```hapanta
balance Apply delta ←
    next ← balance + delta
    next < 0 : ⟨wait: ⟨⟩⟩
    ⟨next: next, reply: next⟩

⎕ Work port ←
    Change ← port.use
    ⎕ std.task.All [(Change ¯1) ⋄ (Change 1)]

"A withdrawal waits for a deposit if necessary" ⊨
    result ← ⎕ 0 std.task.WithMonitor ⟨step: Apply, run: Work⟩
    result ≡ 0‿1
```

The deposit is the only transition that can succeed initially. Its reply is one. The withdrawal then publishes zero. The order of the reply vector is the job order.

The scoped channel interface uses a positive capacity and one consistent message form established by the first accepted item. A send waits for space. A receive waits for an item while the channel is open. Accepted messages are delivered in order. Closing rejects further sends with `closed`. A receiver can drain accepted messages before receiving `closed`. A change of message form on an open channel is a fault.

```hapanta
⎕ Drain q ←
    sent ← ⎕ q std.task.channel.Send 17
    stop ← ⎕ q std.task.channel.Close ⟨⟩
    first ← ⎕ q std.task.channel.Receive ⟨⟩
    last ← ⎕ q std.task.channel.Receive ⟨⟩
    ⟨sent: sent, first: first, last: last⟩

"Closing preserves accepted messages" ⊨
    r ← ⎕ std.task.channel.WithChannel ⟨capacity: 1, run: Drain⟩
    r.sent ≡ ⟨sent: ⟨⟩⟩
    r.first ≡ ⟨item: 17⟩
    r.last ≡ ⟨closed: ⟨⟩⟩
```

`TrySend` and `TryReceive` return `full` and `empty` when their blocking counterparts would wait. `std.task.channel.Select` waits for a receive on any supplied queue. It returns the zero-based queue index and the reply. A losing queue stays untouched. A closed queue is ready even after the last item has been drained.

## Deadlines and cancellation

`timer std.task.Within spec` applies a monotonic deadline to `spec.work`. Nonpositive duration gives `⟨expired: ⟨⟩⟩` without starting the work. Success before the deadline gives `⟨completed: reply⟩`. Expiry requests cancellation and joins the work. Cancellation is cooperative, so cleanup can extend elapsed time. Expiry is neither a rollback nor proof that no external action took place.

```hapanta
⎕ Timed t ←
    work ← t.timer std.time.Sleep ⟨nanoseconds: 20⟩
    budget ← ⟨nanoseconds: 5⟩
    ⎕ t.timer std.task.Within ⟨duration: budget, work: work⟩

"Use a logical timer to test a deadline" ⊨
    spec ← ⟨start: ⟨unixNanoseconds: 0⟩, run: Timed⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime spec
    session.reply ≡ ⟨expired: ⟨⟩⟩
```
