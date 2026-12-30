# Runtime, storage and library boundaries

[Architecture](README.md) · [Native sources and tests](../../runtime/README.md) · [Compiler rules](compiler.md) · [SIMD](simd.md) · [Source packages](../guides/packages.md)

The source compiler resolves module references. A [published application](distribution.md) brings its checked graph to the [local compiler](host.md), which generates native control flow for the destination. The runtime supplies services needed by that code, including value storage and host requests. Running a compiled equation does not require resolving source packages or interpreting the source.

For a memory issue, start with [value representations](#one-logical-value-several-representations) and [ownership](#ownership-and-change). For a call across a boundary, see [requests](#requests) and [separate compilation](#separate-compilation).

## Responsibilities

| Facility | Initial contract |
| --- | --- |
| Allocation and ownership | Checked sizes, buffer lifetimes, views, reclamation and failure cleanup |
| Value support | Text storage, arrays, immutable records, alternatives, closures and exact numbers |
| Faults | Typed failure records with source identity, logical position and reason |
| Native calls | Function entries, captured environments, capability handles and ABI adapters |
| Optional services | Worker scheduling, cancellation, clocks, files, network, UI and diagnostics |

Start with an ordinary native library for the process primitives. Keep higher-level library modules in Hapanta wherever possible. The [array module specimen](../../compiler/tests/regression/workspace/arrays/array.hap) illustrates how far ordinary equations can go. Link optional facilities only when referenced. A native program can have a runtime without interpreting instructions for the source language.

## One logical value, several representations

A checked form describes data independently of their physical layout. Use direct scalars and fixed-size aggregates for known small values. A module can pass a static rank's lengths and strides as ordinary parameters. At a generic boundary a descriptor supplies the same facts explicitly. A descriptor walk is a loop over data.

| Source value | Candidate representation |
| --- | --- |
| `f32`, `i32`, `flag` | Native scalar at a call boundary. Unboxed lanes within a kernel. Logical flags are distinct from numeric arrays. |
| `ℤ`, `ℚ` | Exact native arithmetic support with inline small values or widened storage as required. A proved bounded array may have a compact internal layout. |
| Text | Shared immutable backing with a byte span. Unicode scalar and grapheme operations are explicit library choices. |
| Record | Fixed logical field set. Store a small record directly, or expose several logical fields as separate columns in a batch. |
| Closed alternative | Stable logical tag and associated payload. Preserve the distinction between an empty case and a missing field. |
| Box or recursive value | Owner reference to a separately shaped payload. Keep recursive forms finite through indirection. |
| Verb or request | Native entry and immutable captured environment. A direct, known call can avoid both an indirect branch and a heap allocation. |

The initial general array format is a dense row-major buffer or a view over an owned span. Other layouts are private optimizations. A vector of order records can be represented as quantity and price columns. A batch that only flows from `Priced` through `Cost` to `Bill` may never need physical record storage. If an external consumer asks for a particular packed layout, the adapter must materialize it and account for that cost.

An [exact integer](../../runtime/core/exact.hpp) stores its sign separately from its 64 low magnitude bits. Only larger magnitudes need an array of additional 32-bit digits. Both parts of a rational use this representation. Arithmetic reserves space for the result, drops the extra digits when the magnitude fits inline again and releases excess space after large cancellations. The growing decoders track capacity locally.

### Short calls and buffer ownership

A [single unconstrained equation](../../runtime/core/call.cpp) can take its arguments directly. It still enters a call frame, checks nesting depth and supports a tail restart. If its body creates exactly one fresh handle and returns it, ownership passes straight to the caller. A parameter, a capture or another borrowed result still needs a distinct handle.

For a pure [scalar observation](../../compiler/x64/methods.cpp), a closure can also carry a direct method. One eligible case is a complete checked loop that comes first, makes no recursive calls and returns one unnamed scalar. A method can use private workspace with the [same checked dimensions](../../compiler/ir/loop.cpp) as its ordinary entry. Scratch belongs to the invocation, even when two calls use the same arguments. A vector or record result needs its ordinary publication checks. A descriptor in the object contains a relative relocation to the generated loop and the required fields in name order. The [runtime](../../runtime/array/loop.cpp) can scan a small record once and put each argument in its original slot. The [closure builder](../../runtime/core/call.cpp) checks for an unconstrained signature when installing a method. Calls still verify arity and the presence of a single rule. Extending an equation set therefore disables this entry. Each invocation borrows fresh arguments and checks their fields, forms and shapes before running the loop. A direct column method reserves just its input frame. Only the general path sets up temporary array owners. A caller that accepts an [integer slot](backend.md#exact-scalar-arithmetic-between-calls) receives an exact signed integer or a checked `i32` directly. A failed check, a debugger or a near-limit call depth keeps the ordinary equation path. [Tests](../../compiler/tests/app/native_methods_test.go) exercise both arities, repeated calls with changing inputs and precise fallback diagnostics. [Storage tests](../../compiler/tests/app/storage_methods_test.go) alternate independent reductions and check that vector outputs keep their ordinary entry.

The same call convention serves [joint statistics](../../runtime/array/statistics.cpp) and [bounded polynomial sums](../../compiler/tests/app/sum_methods_test.go). A statistics method uses the same projections, dimension checks, constant bounds and final overflow checks as its ordinary entry. A bounded sum must consume exactly a vector or a single field with an anonymous `i32[·]` check. The compiler verifies the entire equation, including the final return, and requires a polynomial kernel available on the local CPU. An additional check or a fixed length such as `i32[64]` prevents the shortcut. Each call reads the current data, respecting the starting offset of a borrowed slice. A failed bound resumes the ordinary equation with its original diagnostics.

A [thread's handle stack](../../runtime/core/value.hpp) uses stable pages. A rewind keeps at most two spare pages. When the stack empties after a large call, it also discards a page directory larger than 8 KiB. When the last owner of a scalar integer leaves that stack, the runtime can destroy the number and keep the empty allocation for another scalar on the same thread. At most 32 such allocations survive. Shared values and array views never enter this pool.

A value handle groups its kind and form flag alongside the shape and shared payload. Only [storage](../../runtime/core/value.hpp) that carries an element prototype allocates a separate immutable handle for it. Copies can share that prototype. Changing the element form replaces the reference in the edited owner. At a proven last use, [retiring a temporary](../../runtime/core/native.cpp) releases both its payload and its axis metadata while preserving the address of the stack slot.

A [compiled loop](../../runtime/array/loop.cpp) can borrow its input columns without constructing temporary vectors. Checked integer conversions and private arrays create their owners on demand. The verifier requires a separate private buffer for each vector result. After all checks succeed, each typed output can take ownership of its buffer, including several columns in the same nested record. A short prefix of a much larger buffer is copied to keep the retained capacity small.

The runtime lends immutable handles for small numeric literals. For `i32` and `i64` it reserves 32 entries per type for values from −16 through 15. Each payload is initialized only on first use and shared across threads. Larger signed fixed-width literals use the ordinary call scope.

### Lifetime of short-lived values

For the compiler's side of this boundary, see [value lifetimes](value-methods.md#keeping-values-alive) and [request recovery](value-methods.md#resuming-after-a-request).

The [temporary value region](../../runtime/values/space.hpp) reserves up to 128 KiB on the first participating call in a thread. Nested calls borrow only the unused part. A pure child that returns a scalar, an older handle or a view of older bytes releases its scratch immediately. A borrowed view points at a live argument, an immutable literal or bytes in that region. An inner method shares its caller's region. A returned string, vector, box or record becomes an owned value before the region can be reused. Aliased subrecords can expand into a much larger result, so the conversion also limits the number and depth of visits. Running out of space transfers control to ordinary execution.

A pure method can call an ordinary operation that allocates temporary handles. If the method declines, the [dispatcher](../../runtime/values/continuations.cpp) and [direct call sites](../../compiler/x64/value_entry.cpp) rewind the handle stack to the child's starting height before retrying. This preserves the caller's inputs. A successful answer can still borrow one of those handles. A saved request or scheduled tail call keeps its recovery data until it has resumed. The [retry tests](../../compiler/tests/app/temporary_values_test.go) exercise a numeric decoder after a committed line read.

A [captured environment](../../runtime/values/environment.cpp) can keep descriptors for immutable scalar text and positional byte vectors alongside the original cells. The environment retains their storage for the lifetime of those descriptors. The runtime reserves the descriptor array before recording any pointers into it. A labelled vector retains its full handle so a positional check cannot lose the label.

A [vector of strings](../../runtime/values/space.hpp) stores a complete 16-byte text descriptor for each item. Selection and elementwise calls borrow that item. An [enumeration](../../runtime/values/records.cpp) of a record can also attach a private link to the source record and member. Reading `row.(name)` can follow the link only for that very record. The [generated guard](../../compiler/x64/value_access.cpp) checks the text descriptor and the full extent of the linked projection against the live storage boundary before comparing the owner. `guarded projected reads=` counts these sites. A different record or a reconstructed name uses normal lookup. Scalar views rebuilt across a release point lose the link. Publication preserves only the text.

Consider a loop that enumerates 32 keys and adds one named field at a time. Copying all prior fields would copy 496 entries. The first field can reserve the width of the enumeration. Each visible record keeps its own length. The builder tracks the original owner while it receives consecutive keys starting at ordinal zero. Those keys already have a unique, sorted position. A skipped key, a different source or a reconstructed spelling ends this proof, and the next append compares the actual names. An ascending append to the longest version writes only to a previously unused slot, so a saved prefix cannot change. Branching from an earlier version, replacing a key, inserting out of order or exhausting the reservation takes the ordinary copying path. The [prefix tests](../../compiler/tests/app/value_records_test.go) cover simultaneous versions and recovery after a write.

### Nested requests and cancellation

See [request recovery](value-methods.md#resuming-after-a-request) for the code generated at each checkpoint.

A nested request normally gets the unused tail of the same region and its own recovery point. A [terminal request](value-methods.md#resuming-after-a-request) with no intermediate effect can borrow the caller's region directly. A temporary result that refers to that tail keeps it live in the parent. The [immediate call path](../../runtime/core/immediate_call.hpp) can perform a native operation without allocating a delayed request. It keeps the operation's scope and lifetime checks. A saved request that escapes its scope still expires.

[Scoped ports](../../runtime/values/port.hpp) may lend a message directly to a compiled transition. The [resource provider](../../runtime/standard/system/resource.cpp) still acquires the weak lease and the exclusive lock, verifies that the resource is live and polls for cancellation. A [private stateful step](../../runtime/core/stateful.cpp) also checks for recursive use and keeps the previous state alive while a reply can refer to it. Only a validated immutable replacement becomes the next state. Monitor waits and delayed requests keep their ordinary calling convention.

Every [task poll](../../runtime/standard/data/scope.hpp) checks the stop token, including polls on a compiled tail call. Only a finite monotonic deadline needs a clock read. A scope with a logical clock still observes cancellation through its worker group. Nested scopes restore the previous token and deadline on exit.

### State snapshots

A [private snapshot](../../runtime/values/snapshot.cpp) can retain an immediate scalar or up to eight primitive fields separately. It owns every field name and backing handle. When a step borrows the state, the snapshot copies the names into the receiving region and pins the handles until that reply expires. A nested graph, form or resource takes the full publication path, including the immutability check.

When a reader advances its offset, the compiled step can return a record with the exact buffer it borrowed. If the names match and the only changes are immediate scalars, the snapshot updates those scalars and retains every other field. The whole update must pass before any change becomes visible. A change to a long name compares the complete spelling.

A step can also return a smaller span of the same positional bytes or scalar text. The snapshot keeps an offset and a length relative to its own handle. It copies the span when less than half the original buffer remains. For example, a four-byte window can still share an eight-byte buffer. A three-byte window gets its own copy. For repeated single-byte drops the copied sizes then form a decreasing geometric series, so total copying is linear in the original size. The owner of a nonempty window holds at most twice its visible length. Old replies pin their own storage independently. Changing a second field, such as a label, does not force another copy of a reusable span. The [snapshot tests](../../runtime/tests/snapshot.cpp) check backing addresses, the exact threshold, old replies and failure atomicity.

### Borrowing buffers across native calls

The [borrowed byte entry](../../runtime/values/owned.cpp) accepts two positional byte vectors for a pure [provider](../../common/byte_pair.hpp) with a predicate or a fixed output width. The caller reserves the entire destination first. The ordinary and borrowed entries call the same [provider functions](../../runtime/standard/security/security.cpp), including the system HMAC operation and the complete scan of equal-length inputs. No provider retains a pointer to a caller's buffer. Unsupported shapes resume at the ordinary entry with its original checks.

A [stream](../../runtime/standard/system/streams.cpp) has one cursor or writer across all ways of calling it. An immediate write can lend the bytes of a positional vector until the writer returns. A saved request owns its bytes and checks the same lease when performed. Immediate console output can likewise borrow one text scalar, including embedded zero bytes. Both paths use the same newline and flush operation.

A device or connection can return a byte chunk or a successful write count directly to the [stream adapter](../../runtime/standard/system/streams.hpp). The adapter constructs the tagged reply in temporary storage when possible. It copies incoming bytes so another read can reuse the device buffer without changing a previous reply. If there is no space left it publishes the already completed result as an owned value. Errors and the sticky end state keep their original representation. A one-field record can be compared with a captured tag by checking the field name first. Distinct names decide the comparison immediately. When the names match, only simple comparable payloads use the short path. Nested records and values that can raise a diagnostic still use [structural equality](../../compiler/tests/app/value_records_test.go). [Stream tests](../../compiler/tests/app/immediate_test.go) interleave reads, delayed writes and overflow after output, checking all bytes including zero.

[Console requests](../../runtime/platform/console.cpp) hold the [CRT stream lock](https://learn.microsoft.com/en-us/cpp/c-runtime-library/reference/lock-file?view=msvc-170) for one line. The input and output streams have separate locks. A read preserves embedded zero bytes, empty lines and a final nonempty line without a newline. A short immediate reply fits in the caller's scratch region. If the region fills up during a read, the caller keeps the original text in an owned value. The [line tests](../../compiler/tests/app/immediate_test.go) force recovery after reading more than 128 KiB and check that concurrent tasks receive and write whole lines.

On Windows the [TCP connection](../../runtime/standard/network/sockets.cpp) enables `TCP_NODELAY`. A reader submits one [overlapped receive](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsarecv) at a time and polls the task deadline while waiting. The connection owns the input buffer and completion event. When cancellation interrupts a pending read, the last owner requests [cancellation](https://learn.microsoft.com/en-us/windows/win32/fileio/canceling-pending-i-o-operations) and waits for [completion](https://learn.microsoft.com/en-us/windows/win32/api/winsock2/nf-winsock2-wsagetoverlappedresult) before releasing either. The [transport checks](../../compiler/tests/app/transport_bounds_test.go) cover a timeout with no data followed by a fresh connection, a delimiter split over several sends, the exact body and a half-close.

### Boxed vectors and publication

A [boxed vector](../../runtime/values/rows.cpp) remembers its original element prototype separately from its contents. An empty slice and the left operand of a heterogeneous join both keep that prototype. Byte partitions use the variable-length byte vector form even when all observed parts happen to have the same size.

The [literal entry points](../../runtime/core/native.cpp) can retain handles for short immutable text and form constants from the executable. The table is bounded and local to the thread. Both the constant address and the kind must match. Dynamic text, request content and the results of operations never enter this table.

The [array operations](../../runtime/values/arrays.cpp) keep unlabelled text vectors and small collections of boxed byte slices local. Pair reductions preserve the breadth-first evaluation order and carry an unpaired final element to the next level. [Byte operations](../../runtime/values/bytes.cpp) reuse the verified kernel address and its descriptor. A named frame, an unexpected kind or a missing shape proof keeps the general array operation responsible for the result.

For a small boxed key index the [record comparison](../../runtime/values/records.cpp) can inspect up to sixteen keys with one to eight scalar fields apiece. It checks the stored element description and each key against the query, even after finding the first equal row. Names and kinds must agree. Nested or heterogeneous keys take the ordinary index path. Both paths use the [same projection](../../runtime/array/indexed.cpp) with the original source frame. A caller that needs the position for replacement or removal can use that same index directly. A miss and a declined optimization are distinct. A miss returns `absent`. A decline restores the full lookup, including its original diagnostic.

[Publication](../../runtime/values/publication.cpp) converts temporary descriptions to independently owned values. A saved request checks that every input can be published before it commits. The [ordinary operations](../../runtime/values/owned.cpp) for constructing a sealed value, replacing an indexed cell or checking the first duplicate can consume those values and return a durable handle. They always select the non-consuming entry. An index that escapes in a returned record owns a copy of the equation's captures, including the original keys. The [map tests](../../compiler/tests/app/value_records_test.go) look up earlier versions after insertion, replacement, deletion and reinsertion.

The [process state](../../runtime/platform/process.hpp) holds the argument list and requested exit status independently of the executable entry point. Standalone native tests can link console operations without providing a Hapanta program symbol.

### Compact integer columns

When a checked conversion from `i64`, `u32` or `u64` to `i32` sees between 64 and 2,147,483,647 cells, it can store an arithmetic progression in three words. The first two terms determine the step. The last must match and every interior value must equal the corresponding term in the original width. The two endpoints bound all intermediate values. The proof covers increasing, decreasing and constant columns. A contiguous slice uses the term at its starting offset as its own first value.

The [single-round reduction](../../runtime/array/single_round.cpp) can read nonempty vector progressions directly. For `n` terms with endpoint sums `X` and `Y` and steps `a` and `b`, the sum of the first column is `nX/2` and their dot product is `n(3XY + (n² − 1)ab)/12`. This follows by centering the indices on `(n−1)/2`. Exact integer arithmetic keeps the dot product valid even beyond 64 bits. Axis and shape checks precede both formulas.

For other columns the same conversion with at least 4,096 cells can choose [immutable byte or word storage](../../runtime/core/compact.cpp). The first 64 values suggest a layout. Every element must then fit the chosen unsigned width. A wider cell can require another pass with larger storage. Negative values in an irregular column use the full signed representation. If a value does not fit `i32`, the ordered conversion still reports the first offending position. The logical type, checked arithmetic and external encoding remain `i32`.

A [paired reduction](optimizations.md#widths-from-checked-numeric-conversion) may consume the narrow data in place. Type tests and single-cell reads avoid widening the column. A [range copy](../../runtime/core/slice.cpp) widens just the requested cells. For owners with at least 4,096 cells, a nonempty slice covering at most a quarter of the column gets its own progression or a view of the same narrow lanes. It can release the original descriptor and any full-width buffer attached to that descriptor.

The first request for a contiguous `i32` pointer expands the corresponding descriptor once, even with concurrent readers. Larger overlapping slices share that expansion. A unique writer can take over the expanded buffer. A writer sharing a frozen descriptor with a different owner obtains a private copy. Either write discards the edited column's old range proof. The [layout](../../runtime/tests/layout.cpp) and [ownership](../../runtime/tests/memory.cpp) tests cover concurrent readers, slices, endpoints and edits.

### What a strided descriptor must establish

Record the owner and accessible byte span, element layout and size, byte offset of the logical origin, rank, extents and signed byte strides in logical axis order. Include axis identities when the call cannot recover them from its static form. Module-local name table indices cannot be compared directly across separately built packages.

For a nonempty view of a buffer, the byte address of an element is the base plus `offset + Σ index[i] × stride[i]`. For each axis compute `delta[i] = (extent[i] − 1) × stride[i]`. Add all negative deltas to the origin for the minimum reachable offset and all positive deltas for the maximum. Require a nonnegative minimum and a maximum plus element size within the accessible span. Do the arithmetic with checked or widened intermediates before forming a native address. Verify each required alignment.

For a zero extent, retain the rank and all dimensions, validate structural constraints and perform no element access. Never subtract one from a zero unsigned extent to manufacture a range. A scalar has one value even though its shape has no axes. The backing buffer for an empty array can be absent. A zero-byte transfer must not rely on dereferencing an empty span.

A negative stride can reverse a dimension. A zero stride can reuse a single immutable value. An in-bounds span may still have overlapping logical elements. Writable destinations require an independent disjointness argument.

### Sharing extents across checks

[Dimension binding](../../runtime/core/extents.cpp) gives each `⊩` call a private copy of the dimension assignments in its left argument. The same form matcher that checks calls and laws tentatively extends these assignments. Only a successful match publishes the resulting lengths as an ordinary record. The [configuration library](../../library/packages/application/startup/config.hap) uses this operation inside a tail-recursive walk. The order of field checks, provenance, error collection and rule evaluation all live in Hapanta.

## Ownership and change

Hapanta manages immutable values automatically. There is no tracing collector. Each thread keeps a [stack of temporary handles](../../runtime/core/value.hpp). A scope records its starting position and unwinds to that position on return or fault. Generated code can also use registers, stack slots and the [short-lived value region](#lifetime-of-short-lived-values).

An escaping value retains its storage through reference counting. A small slice or a captured variable can therefore keep a whole array alive. When the last owner releases a buffer, the runtime can reclaim it or keep it in a [bounded per-thread cache](../../runtime/core/recycle.hpp) for reuse. Dropping a large tree of values can involve substantial work on the releasing thread. A shared mutable external resource travels as an explicit capability with its own synchronization rules.

The [ownership tests](../../runtime/tests/memory.cpp) use weak references to check when the last owner disappears. The [recovery tests](../../runtime/tests/recovery.cpp) check the stack height across declined calls, and the [compiler test](../../compiler/tests/app/temporary_values_test.go) checks the generated retry sites. Measure peak and idle memory separately. The system allocator can keep pages resident after every value on them has been destroyed.

Pure immutable records and boxes have no user operation for tying a mutable reference cycle. Recursive function groups can share an environment containing captured data and refer to sibling code by entry identity. Avoid a strong self-reference in the closure representation. Host resource graphs and event subscriptions need explicit teardown and cancellation. Reference counts alone cannot reclaim arbitrary host cycles.

For example, a [test journal](../../runtime/standard/storage/fixture.hpp) may contain a request that captured the journal itself. Closing the fixture revokes the lease and detaches the events, including during fault unwinding. A successful report takes ownership of that trace. Saved [window requests](../../runtime/standard/desktop/window_fixture.cpp) and [fixture clients](../../runtime/standard/application/dispatch.cpp) hold weak references to their window or service. A live call pins its target while it runs. A live window keeps only outstanding jobs and marks superseded replies as retired. Per-key history is limited to fixtures with bounded traces.

Use a distinct fresh destination first. Later allow buffer reuse if the old result is dead, no alias can observe the update, reads finish before conflicting writes, every destination is distinct and earlier failure cannot publish a partial update. A reference count of one alone does not establish that a slice is disjoint from another borrowed view. If the proof is unavailable, materialize a fresh result.

Consider the [dispatch edit](../../compiler/tests/regression/workspace/dispatch/domain.hap).

```hapanta
Column ← _.loads[day: edit.day]
candidate ← {edit.units}⌾Column saved
room ← candidate.capacity cap.period.Remaining candidate.loads
```

The preview still has access to `saved`. Changing its storage in place could corrupt the screen's original snapshot. A safe first implementation copies the affected array while sharing unchanged values. A later plan may read the proposed column from `edit.units` and all other days from `saved.loads` during validation, materializing the new plan only after success. This is legal only if all checks, arithmetic order and failure behavior are preserved. The same source can therefore avoid copying an entire rejected plan.

The [MLIR bufferization documentation](https://mlir.llvm.org/docs/Bufferization/) and [Futhark's discussion of uniqueness](https://futhark-lang.org/blog/2022-06-13-uniqueness-types.html) illustrate why reuse needs information about lifetimes and aliases. Hapanta's starting point keeps those obligations inside the compiler.

## Requests

Executing an action is an explicit event. A native request value holds the chosen entry and its captured arguments. Performing it creates a control-flow step with a reply. This representation permits a direct call when a description is built and immediately performed, while preserving the distinction between constructing work and doing it.

For an adjacent single-use import and performance, [the optimizer](../../compiler/transform/requests.cpp) can pass the live arguments directly to [the system adapter](../../runtime/standard/system/system.cpp). When a [known equation](../../compiler/semantics/forward.hpp) only widens the integer payload of a successful tag and wraps it in another tag, the adapter can construct the final reply in one step. The reading still occurs once, at the same point in program order. Logical observations, expired resources, unsuccessful results, transactions and deferred requests keep their original handling. [Import tests](../../compiler/tests/app/imports_test.go) check the machine imports, fixture trace and diagnostics.

When the caller immediately projects that same tag with `↞`, the [code generator](../../compiler/x64/application.cpp) reserves a separate slot for a rejected reply. A successful physical read can return the widened integer directly. A rejected reply returns intact from the original caller. The compiler checks the complete effect wrapper, its argument patterns and the exact tag before removing the intermediate record. An issued read that reports failure continues through the captured mapper exactly once.

When a projected value feeds [local arithmetic](backend.md#exact-scalar-arithmetic-between-calls), a physical read can fill a machine word in the caller's stack frame. A logical value or an unsigned reading above the signed limit keeps its full representation. The operating system call stays at the position of the original request. A later overflow can repeat an arithmetic operation without repeating the request. The [effect tests](../../compiler/tests/app/integer_slots_test.go) check the order and number of reads around an intervening operation.

When two signed queries in one straight-line region share their import, capability, argument and wrapper, a still-live machine word can witness that the earlier read used a physical timer without a lease. The [machine pass](../../compiler/machine/integers.cpp) allows the later site to reuse this type check only. Both sites recheck the dynamic scope and make their own calls. A logical timer still sees each request, a different argument needs a fresh check and a failed import resumes the original outcome handler. The [object test](../../compiler/tests/app/immediate_clock_test.go) counts both direct calls and verifies a logical trace around a sleep.

The [submission service](../../compiler/tests/regression/workspace/dispatch/service.hap) has these observable paths.

| Input or reply | Required work | Forbidden shortcut |
| --- | --- | --- |
| Construct `store Submit edit` | Capture the request | Opening storage or performing a read |
| `missing`, `invalidPlan` or `unavailable` from the read | One read, return that reply | Invoking the commit operation |
| `full` or another failed revision | One read and the pure domain work | Scheduling a speculative write |
| Valid revision | Read, compute, attempt one conditional commit | Replacing a conditional write with an unconditional write |
| Another editor wins | Return `stale` from the failed comparison | Repeating the entire request automatically |

A synchronous native call suffices for the first implementation. A suspension-capable adapter can later lower the same control flow to native continuation functions with explicit state and cleanup. Waiting for I/O need not occupy a numerical worker. A continuation outliving its caller retains the captured owners it needs. It cannot retain a lexical borrow into an expired stack frame.

`std.task.Both` and bounded stream work create explicit child scopes. All paths join or cancel children and release borrowed resources before leaving. A scope that owns a file must close it on success, a propagated alternative, a fault and cancellation. Cancellation cannot promise to undo an external write. A returned `unavailable` after a write may require application-level reconciliation.

### Three distinct outcomes

- A domain alternative is a normal value. `↞` tests its tag, performs the successful continuation or returns the other alternative unchanged.
- A contract fault is a failed language obligation such as an out-of-range index or a checked overflow. It includes a source site and logical position. Native code can use a status return plus a cold error path and deterministic cleanup. A failed operation cannot expose scratch data as its successful result.
- Host failure or cancellation follows the relevant operation's documented reply and cleanup contract. Process exhaustion is not a normal domain tag unless a specific API offers recoverable allocation. There is no implicit catch-all conversion of a programming error into a successful response.

## Separate compilation

Hapanta compiles an entire application from a local source graph or a [verified HIR release](release-format.md). A publisher can include private package bodies and standard-library definitions in that graph. The destination needs no source files to compile it. The optimizer can still inspect the bodies across module boundaries. The application cannot import a second `.hir` file as a dependency.

A [published library](../guides/packages.md#dependency-and-release-rules) is source, manifests and fixed dependencies. Consumers build those sources with their application. The workspace lock identifies external releases. It neither supplies precompiled library objects nor selects the local machine instructions.

### Boundary between native modules

For an independently built caller on Windows x64, export a supported pure computation with `hapanta kernels`. The [buffer contract](../specification/28-interoperability.md#buffer-contract) defines storage, extent and lifetime requirements. Use the actual declarations in [abi.h](../../include/hapanta/abi.h) and the [embedding example](../guides/embedding.md) to check symbols and results.

The caller supplies input and output buffers and checks the [execution domain](../specification/28-interoperability.md#execution-domain-and-floating-environment). The internal descriptors used by ordinary Hapanta functions can change with the compiler. Passing one to an independent native library would expose layout and ownership assumptions outside the supported interface.

### Incremental builds

A caller specialized using another module's body depends on that body even when the public signature stays identical. Follow the [invalidation table](host.md#reuse-and-invalidation) when deciding whether a result can be reused. The [launcher](launcher.md) validates and activates a complete application generation.

The C++ runtime separates public adapters from private providers. An implementation that defines a public native entry includes [exports.hpp](../../runtime/standard/data/exports.hpp) for the call modes in `adapters.def`, [generated](../../cmake/StandardCatalog.cmake) from the `HAP_ADAPTER` declarations in the public packages. A private provider includes [providers.hpp](../../runtime/standard/data/providers.hpp) for the modes in [providers.def](../../common/providers.def). A file with both kinds includes both. The [common helpers](../../runtime/standard/data/library.hpp) depend on neither table. Changing the public catalog leaves unrelated runtime translation units alone. Each exported entry still has a distinct symbol and a call mode selected at compile time.

For object symbols and relocations, see the [backend](backend.md#object-layout-and-abi). To inspect a live program, build with debug information and follow the [checkpoint guide](analysis.md#debug-checkpoints).
