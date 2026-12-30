# Requests and capabilities

A **request** describes an operation whose performance can observe or change the world. The description is a first-class value. A **request builder** is a verb that produces such a description. A **reply** is the result of performing it. Keeping these three concepts separate makes the time and multiplicity of an interaction visible in source.

## Construction and performance

Write `⎕` before an equation heading to declare a builder. Write `⎕` in an expression to perform the request on its right. A call to a builder first evaluates the argument expressions and selects an applicable equation. The resulting description retains the inputs and the selected behavior. Argument evaluation or selection can fail at construction. The request body is entered upon performance.

A performance requires one actual scalar request. It evaluates the selected body once and delivers its reply, subject to any [reply law](19-laws.md#request-reply-laws). A description can be saved, passed to another verb or discarded. Performing the same description twice starts two operations. Their replies can differ when a resource has changed. A subsequent performance is never an implicit lookup of the earlier reply.

```hapanta
⎕ Quote item ← ⟨price: item.qty × item.rate⟩
Prepare n ← Quote ⟨qty: n, rate: 7⟩

"A pure caller can construct a request" ⊨
    saved ← Prepare 3
    a ← ⎕ saved
    b ← ⎕ saved
    a ≡ ⟨price: 21⟩
    a ≡ b
```

Here the body reads only its captured arguments, so the two replies match. A concrete demonstration with different replies appears under [private state](25-concurrency.md#private-state).

## Where performance is permitted

A request body, an executing script entry, a prompt submission or a test can perform a request. A pure equation may construct or pass a description. It cannot perform one. Importing a module cannot start an interaction. A form query, a law, a dimension in a form and a seal declaration cannot perform work.

The Windows x64 profile permits one explicit performance per statement. A surrounding computation can use the reply, as in `total ← +/ ⎕ Read samples`. A second performance requires another statement or an explicit coordinating request. Parentheses, record fields and stack entries within the same statement do not introduce new performance boundaries.

```hapanta reject
⍝ outside a request equation
⎕ Fetch n ← n + 1
Bad n ← ⎕ Fetch n
```

```hapanta reject
⍝ only one ⎕ performance
⎕ Fetch n ← n + 1
pair ← (⎕ Fetch 3)‿(⎕ Fetch 5)
```

The following version makes both the order and the data dependency explicit. If the first operation faults, no second operation is reached.

```hapanta
⎕ Fetch n ← n + 1
⎕ Pair n ←
    a ← ⎕ Fetch n
    b ← ⎕ Fetch a
    a‿b

"One reply can determine the next request" ⊨
    pair ← ⎕ Pair 3
    pair ≡ 4‿5
```

## Whole arguments and batching

A request heading with a cell annotation requires the argument to supply that cell **without** a remaining frame. It never schedules one operation per frame coordinate. A vector input needs a heading accepting a vector, or a separately modeled batch with a policy for order, concurrency and failure. Mapping a pure constructor creates descriptions. The monad `⎕` cannot turn an array of descriptions into a sequence of performances.

```hapanta reject
⍝ requests cannot lift over a frame
⎕ One n∷ℤ ← n + 1
batch ← One 3‿4
```

An explicit operation such as `std.task.EachBounded` supplies a coordination policy. Different policies expose different completion and cancellation observations. See [tasks](25-concurrency.md).

## Capabilities and interfaces

A capability is a value through which an operation can be requested. It may be a resource handle, a builder closing over one, or a record of such builders. A caller can pass a narrower interface by selecting fields or constructing a new record. The builder still checks its input and any provider-specific conditions. An object returned by a provider can carry a shorter lifetime than the record containing it.

The form `A ⇝ B` describes a unary builder with input `A` and reply `B`. The pure arrow `A → B` describes a unary computation. A port can specify a request field alongside ordinary data. A caller can supply a local implementation to test the protocol without any external service.

```hapanta
⎕ Local key ←
    key ≡ "x" : ⟨found: 12⟩
    ⟨missing: key⟩

⎕ store Double key ←
    Read ← store.read
    ⟨found: amount⟩ ↞ ⎕ Read key
    ⟨found: 2 × amount⟩

"Use a supplied builder and preserve an absent reply" ⊨
    store ← ⟨read: Local⟩
    a ← ⎕ store Double "x"
    b ← ⎕ store Double "y"
    a ≡ ⟨found: 24⟩
    b ≡ ⟨missing: "y"⟩
```

The client operates on the passed record and has no rule for opening a database. The failed tag match returns the original reply through [tag propagation](26-error-handling.md#tag-propagation). The [launch contract](27-editions.md) describes how an application obtains its initial capabilities.

## Resource scopes

A scoped operation acquires a capability, invokes a supplied callback within its lifetime and releases the resource as the scope ends. A successful callback can return data derived from the resource. The scope ends on early return, failure or cancellation as well as ordinary completion. The provider defines how acquisition, processing and release failures are reported. Work that requires a live resource must finish inside its scope.

A test source allows the order to be observed without opening a file. Here the callback asks for exactly one item. The provider records acquisition, one pull and release. The provider requires a terminal event even though the second item and the end marker remain unconsumed.

```hapanta
⎕ First source ← ⎕ source std.task.stream.Next ⟨⟩

"Early return still releases the source" ⊨
    events ← (⊂ ⟨item: 12⟩)‿(⊂ ⟨item: 34⟩)‿(⊂ ⟨end: ⟨⟩⟩)
    spec ← ⟨events: events, run: First⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithSource spec
    session.reply ≡ ⟨item: 12⟩
    session.trace.event ≡ "acquire"‿"pull"‿"release"
```

Released resources cannot be made live again by retaining a request or closure. [Storage and lifetimes](24-memory-model.md) distinguishes retaining ordinary data from retaining authority. Already performed external changes may remain visible after a later failure. Only an operation with a specific commit or rollback contract has such semantics.
