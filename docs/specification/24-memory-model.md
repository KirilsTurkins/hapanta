# Storage, sharing and lifetimes

A program can observe the contents of ordinary values, the identities and lifetimes of resources, and effects at specified synchronization points. It cannot observe an allocation strategy for ordinary data. In particular, assigning another name to an array creates no writable alias through which a subsequent calculation may change the first value.

## Values and aliases

Consider a live binding as retaining everything needed to reproduce its observations. If two bindings refer to the same ordinary data, each must continue to give the same contents after any update derived from either binding. This guarantee applies transitively through record fields, boxes, selection results, captured environments and saved request arguments.

```hapanta
Remember t ←
    Read i ← t.samples[i]
    Read

"Changes leave every reachable earlier observation intact" ⊨
    original ← ⟨samples: 2‿3‿5, note: "first"⟩
    alias ← original
    saved ← ⊂ original
    Old ← Remember original
    part ← original.samples[1…3]
    newer ← {⍵ + 100}⌾_.samples[1] original
    newer.samples ≡ 2‿103‿5
    alias.samples ≡ 2‿3‿5
    (⊃ saved) ≡ alias
    (Old 1) ≡ 3
    part ≡ 3‿5
```

An implementation may share all the storage in this example until a new value needs different contents. It may keep `part` as a view over the old data, copy that part, or compute its elements on demand. Any strategy must preserve the bounds checks and the source order of faults.

## Representation independence

An array of records can be stored in columns. A permutation can change strides without moving elements. A repeated scalar can be represented by one value and a count. These choices must preserve the following observations.

- A shape or field query exposes the same rank, labels, extents and element description, even at zero volume.
- Traversal, grouping, stable ordering and numeric operations use their specified logical order. Access to an empty field or an out-of-range index obeys its own rule regardless of layout.
- A [structural update](15-selection.md#replacement-constraints) validates every destination and replacement. Any failure leaves every observable input unchanged.
- Materializing a value for an operation that needs contiguous data cannot change the identity of a seal, handle or revision inside that value.

A previously allocated buffer may be reused when no observation of its earlier contents can be affected. A last textual use of a local name alone is insufficient proof. An enclosing record, an overlapping slice, a retained callback or a concurrent reader may still need the old contents.

## Captures and request arguments

A reachable verb retains its lexical dependencies after the enclosing call returns. A saved request retains its argument values even if a later statement produces new values from the same source. The program has no obligation to keep the original local bindings in scope.

```hapanta
⎕ ReadAt item ← item.data[item.index]
Plan xs ← ReadAt ⟨data: xs, index: 1⟩

"Perform with the value captured at construction" ⊨
    xs ← 3‿4‿5
    ticket ← Plan xs
    transformed ← {9}⌾_[1] xs
    earlier ← ⎕ ticket
    later ← ⎕ Plan transformed
    earlier ≡ 4
    later ≡ 9
```

The guarantee concerns the argument itself. If that argument is a handle, it retains its link to the same underlying resource and any observations that a later performance can make through it. A saved read of a [versioned cell](25-concurrency.md) can see a publication that occurred after the read was described.

## Identity and revocation

A resource handle represents an identity with a protocol. Copying a handle, capturing it in a verb or enclosing it in a record does not acquire a second resource. Operations through aliases can share a cursor, state or permission. Explicit closure or the end of a scope can revoke access for **all** aliases. Keeping a description reachable cannot extend the provider's authorized lifetime.

The test clock below supplies a scoped capability. The callback constructs a request referring to that clock, then returns. The test scope releases the clock before the request is performed. The saved description remains a value, but its performance fails.

```hapanta fault
⍝ outside its scope
⎕ Defer t ← ⟨later: t.clock std.time.Now ⟨⟩⟩
epoch ← ⟨unixNanoseconds: 0⟩
spec ← ⟨start: epoch, run: Defer⟩
session ← ⎕ std.dev.test.WithTime spec
result ← ⎕ session.observed.reply.later
```

Ordinary data obtained during the scope can survive it. For example, a record containing a timestamp continues to hold that timestamp after the clock is released. Operations such as `std.task.Using` place release at a defined scope boundary. The timing of memory reclamation cannot stand in for that release.

## Publication and retention

Immutable values can be shared across computations without an ordering dependency on their physical copies. Publishing new shared state requires the explicit protocol of a [cell, monitor or task](25-concurrency.md). A reader that retains a snapshot can keep using its earlier data. A revision ticket alone conveys the identity needed to test freshness. It confers no operation for reconstructing an earlier value.

A value's eligibility for a plain cell is a property of the contained data. Wrapping a request in a box or hiding a resource in a seal does not make it ordinary publishable data. Likewise, a successful in-memory publication does not imply a durable encoding. The provider of a persistent store defines its own accepted values and commit protocol.

## Native lifetime boundary

Native callers own the storage that they pass through the [kernel interface](28-interoperability.md). A procedure can borrow an input while computing its result. A language-level binding or view cannot transfer the caller's ownership. Conversely, an embedding must keep every required range valid throughout the call and respect the aliasing conditions of the selected entry. An internal runtime handle is outside that buffer interface and cannot serve as a portable pointer to a language value.
