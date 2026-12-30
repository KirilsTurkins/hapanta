# One contract for each public name

[Library](../README.md) · [Maintenance](README.md) · [Dependency model](architecture.md) · [How to qualify a release](evolution.md#qualification)

A reader should be able to predict four things before opening the source. What does one call consume? What does it produce on values and on forms? Can it interact with the outside world? How can it fail? The answers are part of the public interface even when only the implementation changes.

## The review card

Use this card for a public verb, a form, a port or a new case of an existing verb. A catalog row gives it a home. A reviewed card and its examples qualify it for release.

| Field | Author must specify | Example for `std.array.Windows` |
| --- | --- | --- |
| Identity | Public name, owner, introduction and stability | `std.array.Windows`, `hapanta/core/arrays`, Hapanta 1, stable |
| Heading | Valence, roles, cell forms, constraints and disjoint equations | Left width `ℤ`, right positional vector of any one element form |
| Prediction | Known extents, unknowns, labels, frame agreement and empty laws | For a bound nonnegative width `w` and length `n`, produce `max(0,n+1−w)` by `w` of the same element form |
| Semantics | Order, identity, equality, rounding, encoding, policy choices | Starts and offsets in increasing order. Zero width counts boundaries. |
| Effects | Value, description or performance, direct dependencies and required capabilities | Pure. No authority. |
| Lifetime | Owners, borrows, retained snapshots, callback and release points | Immutable observation of the input, even if a private view shares storage |
| Failure | Alternatives with payloads, faults, cleanup, cancellation and replay | Negative width violates the count precondition. Short input has zero rows. |
| Cost | Output bound, auxiliary storage, work order, streaming and allocation obligations | Expanded output has `rows × w` elements. A fused consumer may avoid materialization. |
| Evidence | Positive, negative, empty, law, provider and equivalence cases | [Array tests](../../../compiler/tests/regression/workspace/arrays/tests.hap), width zero, short row, multiple rows and fused versus ordinary evaluation |
| Evolution | Changes that require a new name, data edition, provider revision or major edition | Partial final windows or a different result orientation require a separate contract |

A public form additionally states exact fields and comparable parts. A port states every request and its effect and lifecycle. A codec states the accepted wire profile and round-trip domain. A numerical operation states its reference order and error budget. An operation with an opaque native fast path still needs a portable behavioral specification.

## Calling and predicting

1. **Use language-native roles.** Verbs start uppercase, values and form bindings start lowercase. A monad accepts one value. A dyad puts the stable subject, policy or target on the left when that improves reading. A record carries related named inputs. Use exact field sets. Represent defaults by a separate constructor or a differently named convenience verb. An omitted or extra field is never silently accepted.
2. **Choose the smallest meaningful cell.** State whether an operation consumes one scalar, a vector, a matrix or the entire value. Pure equations agree and lift by [language rules](../../specification/14-cells.md). Named axes carry semantic roles. They do not prove row-key alignment. A zero outer frame still has a result form. Use a scalar record field or `⊂` when inner lengths vary.
3. **Predict honestly.** A form query preserves relationships it can prove, including named order and repeated extents. A data-dependent answer includes all reachable cases. Preserve the distinction between an unknown length and zero. Bind a width before asking for the shape of windows. A target form supplied to a decoder is data. No query performs a request, opens a resource, materializes a dummy input or samples the first row.
4. **Preserve order and identity.** Numeric equality, structural identity, stable grade, record identity, text units, input order and tie policy are separate decisions. A map and a relational join agree on keys. A target changing vector width cannot change ties, errors or floating-point results promised exact by the contract.
5. **Leave room for user algorithms.** Pass pure verbs and request builders as record fields. A package can specialize them through normal form laws and binding. A new interpretation belongs in a new local verb. No foreign case injection or inheritance registry. See the [invoice policy](../../guides/packages.md#how-to-extend-a-dependency).

## Four outcomes, four obligations

| Situation | Representation | Example |
| --- | --- | --- |
| Expected alternative | Closed set of single-field records. A tag has one payload form. Unit is a real payload. | `found` with a value, `absent` with unit |
| Violated precondition | Contract fault with site and logical position. Check before exposing a result. | A negative width, an incompatible frame, a checked arithmetic overflow |
| External failure with known outcome | Operation-specific ordinary reply when recoverable, plus scoped cleanup | `openFailed` before any read, `changed: false` after comparison |
| Interrupted or uncertain work | Cancellation exits a scope after joining. A published uncertainty tag or reconciliation rule covers externally visible work. | The peer may have committed even if the answer never arrived. |

A provider can also be statically missing. A mandatory facility missing from a selected target is a composition or installation diagnostic. It is different from denial, disconnection or exhausted quota at runtime. Resource exhaustion is not a generic recoverable tag unless the relevant operation explicitly offers a bounded alternative.

### Naming alternatives

- `found` and `absent` distinguish a successful lookup from a miss. The memory and journal providers for `std.storage.kv` use `present` and `absent` for stored snapshots. A successful lookup can legitimately contain unit or an empty array.
- A decode failure does not imply a missing field default. A conversion failure does not imply saturation. A transaction conflict does not imply permission to retry. Keep semantic failures distinguishable.
- `⟨success: payload⟩ ↞ expr` forwards the **entire** unmatched alternative. Use it only when every forwarded tag and payload belongs in the enclosing answer. Otherwise put an explicit translation at the adapter. See [the missing plan](trials.md#dispatch-with-an-absent-plan).
- Keep tags machine-actionable and payloads minimal. Diagnostic text can vary and be localized. Never branch on translated error strings. A provider detail or stack trace is private unless the contract specifically makes it public.

## Access vocabulary

The catalog's Access column means the **direct** role needed to perform this slice. Follow Uses for additional roles. Every role except `pure` identifies a request builder. Construction is quiet. Roles are obligations on a caller or provider, never ambient permissions. Missing direct grants are reported by composition path. A structured callback may need further capabilities and can supply other roles within its scope.

| Access | Source | Exact scope |
| --- | --- | --- |
| pure | value | No performance. A returned description or view retains the lifetimes of its captured inputs. |
| local | scope | Create isolated state or a fixture. No external authority acquired. |
| scope | scope | Coordinate explicitly supplied operations, child work and cancellation. |
| stdin | launcher | Launch input slot only |
| stdout | launcher | Launch output slot only |
| argv | launcher | Snapshot of argument texts only |
| source | port | Pull from one supplied cursor |
| sink | port | Write or flush one supplied sink |
| files | port | Restricted directory and operation grant, with provider-side containment |
| ipc | port | One named local pipe, queue, semaphore or memory mapping |
| serial | port | One Windows COM port |
| system | port | Machine and process platform facts |
| user | port | Current account identity and home directory |
| terminal | port | Console dimensions and scoped raw input |
| microphone | port | Read bounded blocks of PCM from the default input device |
| speakers | port | Play PCM blocks through the default output device |
| screen | port | Capture a region on the primary display |
| camera | port | Capture a frame on the first video input device |
| clock | port | Wall time |
| timer | port | Monotonic intervals, elapsed time and deadlines |
| store | port | One in-memory store handle |
| client | port | One bounded HTTP origin and its policies |
| server | port | Route admission on a supplied HTTP listener |
| window | port | One supplied UI session |
| logger | port | One configured event sink |
| env | port | Allowed process environment keys |
| spawn | port | Restricted child-process launcher |
| deploy | port | Stage, execute and publish software as the current user, with permission to update that user’s PATH |
| analysis | port | Source inspection through the local compiler and the client's input channel |
| debug | port | One supervised local program, its checkpoint channel and the client's input channel |
| journal | port | Durable revisioned storage |
| database | port | Restricted session, statement and transaction capabilities |
| resolver | port | Name lookup with a defined policy |
| network | port | Restricted connection or listener capability |
| secure | port | Verified transport provider and explicit peer policy |
| exchange | port | Bounded streaming HTTP exchange |
| entropy | port | Approved system source of unpredictable bytes |
| vault | port | Access to a named secret for a bounded operation |
| meter | port | Configured metrics instruments |
| tracer | port | Explicit trace parent and recording policy |
| lifecycle | port | Stop signal and process lifetime for a hosted application |
| migrate | port | Plan, migrate, back up or restore an explicitly named database under operator control |
| queue | port | A selected durable queue with separate producer and consumer grants |
| operator | port | Inspect or replay jobs in a specific queue |
| identity | port | Verified identity and session management for the bound application |
| gateway | port | A policy-bound service host with full request, response and drain semantics |
| connection | port | One admitted streaming or upgraded connection inside its handler |
| picker | port | A user-mediated file selection, scoped to a window |
| clipboard | port | Explicit window-scoped clipboard operations |

The [distribution](distribution.md) supplies working implementations for supported profiles. A role groups related operations for architectural review. An implementation must still distinguish read from write, one path from another, client from listener and the precise rights of a supplied store. `source` on the path from `WithLines` is satisfied by the file scope itself. The launcher supplies only the files capability for that operation. `server` can be supplied by a test implementation with no sockets. A role list can never replace an authorization policy.

## Data inputs

The same contract can need both code and versioned reference data. Reach only the data attached to selected slices. A public data family is a compatibility obligation, while its internal table layout and compression are private. Pin source identity, edition, license, derivation and conformance vectors. Select a consistent Unicode release across families. The table covers static semantic data, excluding live user inputs, credentials and host trust decisions.

| Data | Slices | Pinned content |
| --- | --- | --- |
| unicode.bidi | text.bidi.operations | Unicode 18 bidirectional classes, paired brackets and mirroring glyphs |
| encoding.indexes | text.encoding.operations | WHATWG single-byte and East Asian indexes and GB18030 ranges pinned by the [table generator](../../publishing.md#refresh-offline-data) |
| unicode.casing | text.case | Unicode 18 full default upper, lower and title mappings with case context properties |
| unicode.word | text.segment.words | Unicode 18 word break and extended pictographic properties |
| unicode.sentence | text.segment.sentences | Unicode 18 sentence break properties |
| unicode.cells | text.width.cells | Unicode 18 East Asian width, emoji and nonspacing cell properties |
| locale.display | text.locale.display text.locale.plural | Explicit number, currency, Gregorian date and cardinal category profiles in the language package |
| locale.order | text.collation.order | Primary language tailoring and secondary accent weights |
| locale.roman | text.transliterate.latin | Greek and Cyrillic Latin spelling tables |
| unicode.spaces | text.words | Unicode White_Space properties for trimming and tokenization |
| unicode.graphemes | text.clusters | Grapheme break properties, emoji properties and segmentation rules |
| unicode.transforms | text.unicode | Normalization decompositions, composition, combining classes and full case-fold mappings |
| locale.preferred | text.locale.tag | Preferred subtags, grandfathered tags and deprecated whole-tag mappings from the IANA Language Subtag Registry |
| zones.rules | calendar.zones | Versioned time-zone transition rules supplied for civil lookup |

UTF-8 conversion, literal matching and binary copying do not need a segmentation database. Resolving a named time zone requires rules. Applying an explicit numeric offset does not. A future locale-specific formatter must declare its data or accept a fully specified locale value from its caller. Package explicit host data as an input when the contract requires reproducible results. Never fetch it during a form query.

## Scope exit

A scope owns a finite set of resources and child work. A callback receives a borrow valid only through that invocation. A pure closure, view, request description or delayed iterator capturing the borrow has the same limit. It cannot be returned, hidden inside a box, placed in long-lived storage or handed to escaping work. An explicitly copied value snapshot may survive. The [runtime design](../../implementation/runtime.md#ownership-and-change) can choose how to enforce this.

```text
Acquire → lend → perform callback → stop admitting work → join → release → publish reply
    │                   │                                  ↑
    └─ failed           └─ stop, fault or cancel → signal children first
       no callback
```

1. On failed acquisition, no callback runs. Release any already-acquired siblings in reverse acquisition order. Do not close a resource that never opened.
2. On normal completion, early return, failed pattern propagation, fault or cancellation, stop new work. Cancel outstanding children when needed, join **before** invalidating their inputs, then finalize resources in reverse acquisition order exactly once. Nested scopes finish inside out.
3. For callback scopes forwarding the user's reply, ordinary clean exit returns it unchanged. If cleanup fails after a normal callback reply, return `⟨closeFailed: ⟨reply,reason⟩⟩`. The original reply remains available and does not masquerade as success. Reserve scope-owned tags such as `openFailed` and `closeFailed`. Translate collisions before entering the scope.
4. A contract fault or cancellation remains primary. Attach cleanup failures as ordered secondary diagnostics. Cancellation transfers control to the enclosing scope. Catch it only at a documented coordinator such as a timeout. No destructor retries a business operation.
5. A commit-like operation defines its own decision point. A known pre-commit abort, an acknowledged commit and an unknown outcome require different behavior. After acknowledgement preserve that fact through cleanup failure. Carry an operation identity or reconciliation rule across cancellation when external work may already have taken effect.

| File callback | Close | Observable result |
| --- | --- | --- |
| Never entered, open denied | None | `openFailed` |
| `⟨finished: 0⟩` on empty input | Succeeds | `⟨finished: 0⟩` |
| `⟨badLine: 2⟩` | Succeeds | `⟨badLine: 2⟩`, no demand for line 3 |
| `⟨badLine: 2⟩` | Fails | `closeFailed` containing the original `badLine` reply and a diagnostic reason |
| Fault in step 2 | Fails | Fault in step 2 with cleanup diagnostic |
| Parent cancellation | Succeeds | Children joined, owner released, cancellation observed outside |

For design precedents see [owned and borrowed resources in WIT](https://component-model.bytecodealliance.org/design/wit.html) and [structured task groups](https://docs.python.org/3/library/asyncio-task.html#task-groups). No foreign runtime or new syntax is implied.

## What a provider owes

A provider implements an owned contract. The [port experiments](../../guides/providers.md) show how its public field set constrains callers. Publish a manifest identity, supported host profile and data versions, required grants, accepted sizes, concurrency and cancellation behavior, lifecycle diagram, failures, test vectors and rollback procedure. State if concurrent uses are serialized, rejected or independent. A connection, cursor and transaction cannot all inherit the same sharing policy by accident.

- **Construct.** Selection and form checks touch no external service. Explicit startup acquires authority. A record of verbs can narrow a larger capability. A value that merely looks like a handle cannot forge it.
- **Perform.** Validate boundaries, preserve input order or document permitted concurrency, bound buffers and record which effects have been acknowledged. No implicit retries, global configuration reads, telemetry exports or fallback to a stronger grant.
- **Return.** Translate provider-specific conditions into the complete port reply set. Sanitize diagnostics. Denial, absence and unknown commit must remain distinct whenever clients must act differently.
- **Retire.** Cancel registrations, join work, release borrows and close owned resources once. State what survives process loss. Verify old and new providers can serve the same callers before changing a default.

These are API and lifetime obligations. A native extension with direct operating-system access remains a trust boundary. Capability-shaped arguments alone do not sandbox arbitrary native code.
