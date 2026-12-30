# Deciding where a new library feature belongs

[Library](../README.md) · [Maintenance](README.md) · [Package rules](../../guides/packages.md#dependency-and-release-rules)

A developer should be able to write a large application, publish its dependencies and replace a single provider without teaching the compiler a new domain. The [application frameworks](../../guides/starters/README.md) and their [working defaults](distribution.md) belong in the default installation. Keep lower layers small enough for a pure array package to stand alone. A library can be maintained by the Hapanta project, documented alongside the library edition and shipped in a distribution while retaining an independent release cycle.

## Where to start a new feature

| Home | Admission rule | Who can change it |
| --- | --- | --- |
| Language | Necessary for parsing, forms, agreement, request semantics, observation or a primitive | Language process |
| Library edition | Portable meaning, broad recurring need, small dependency surface, stable contract | One package owner under edition review |
| Library framework | Needed to finish a common application from a fresh installation. Composes existing contracts and ships with a real provider, a fixture and a starter. | A library package owner with host and tooling maintainers |
| Library port | Two independent providers can satisfy one useful, testable boundary | Contract owner. Providers evolve separately. |
| Maintained companion package | High value but specialized, data-heavy, platform-specific or moving faster than the edition | Its package maintainers |
| External package | Vendor, specialized framework, industry or product policy | Its publisher |
| Application | Local business rules, credentials, deployment policy and composition | The application team |
| Toolchain | Compiling, formatting, dependency selection, local installation, editor integration | Tool maintainers consuming the same contract metadata |

Use existing [package manifests](../../../compiler/tests/regression/workspace/orders/package.hap) and [ordinary aliases](../../../compiler/tests/regression/workspace/shop/package.hap) for companions. A candidate is first published under an owner-qualified package name. There is no wildcard import, automatic promotion or special experimental namespace under `std`. No package or provider mentioned here is being registered.

## Domain coverage

Use the [catalog](../catalog/README.md) to check the available public names. Use the linked guides below to check the actual profile before proposing a package. A parser, a live session and an application with a recovery policy have different responsibilities.

| Proposed change | Inspect first | Boundary to preserve |
| --- | --- | --- |
| A range query, grouped reduction or outer join | [Collections and algorithms](../catalog/arrays.md#collection-snapshots-and-sequence-algorithms) and [table joins](../guides/data/engineering.md) | State the ordering and duplicate policy. A sorted view cannot change the traversal order of an existing map. |
| A solver, distribution or signal transform | [Scientific computing](../guides/math/scientific.md) and [numerical contracts](../catalog/arrays.md#scientific-computing) | Specify precision, shape, empty inputs and error bounds. Keep a domain model and its units in the consuming package. |
| An array file or columnar transport | [Data engineering](../guides/data/engineering.md) and [interchange](../guides/formats/interchange.md) | Preserve validity separately from stored values. Keep decoding independent of how bytes arrive. |
| A new script, locale or calendar | [Text processing](../guides/text/processing.md), [calendar data](../guides/time/calendars.md) and [data provenance](../sources.md#reference-data) | Identify the data revision. Keep system locale and current time explicit. |
| A database or broker | [Provider contracts](../guides/messaging/brokers.md#provider-contracts) and [storage](../guides/storage/recovery.md) | Keep planning separate from network or process grants. Specify what a lost acknowledgement means before allowing retries. |
| A service integration | [HTTP](../guides/web/http.md), [identity](../guides/security/authorization.md) and [service contracts](../catalog/backend.md) | Separate the protocol from credential selection and application authorization. |
| A streaming format or real-time session | [Media](../guides/media/formats.md), [streaming](../guides/media/streaming.md) and [real-time communication](../guides/network/realtime.md) | Bound the parser independently of the session. Identify which layers still require an external transport or codec. |
| A system operation or native interface | [System operations](../guides/system/operations.md), [host grants](../guides/application/host.md) and [native callers](../../guides/embedding.md) | Define resource ownership, cancellation and lifetimes. A new platform requires its own [qualification](evolution.md#qualification). |
| An editor, dashboard or application workflow | [UI contracts](../catalog/interfaces.md) and [project starters](../../guides/starters/README.md) | Keep model changes testable independently of window handles and rendering. |
| A collector or inspection tool | [Telemetry](../guides/network/telemetry.md) and [developer tools](../catalog/practice.md) | Keep the collection destination and disclosure policy explicit. |

## Growth within the same modules

A new operation belongs beside the code that owns its behavior. A new result shape or authority needs a separate contract row. For example, an ordered index can support range queries while ordinary maps keep insertion order. A KV caller can use an absent revision with [compare-exchange](../catalog/services.md#beyond-memory) to insert only if a key is missing.

Check [package impact](layout.md#find-the-owner) before adding a dependency. If a capability needs a vendor runtime, a separate release schedule or application-specific decisions, document that boundary in the provider and keep it out of the pure contract.

## Admission

Promote a candidate only after answering these questions with artifacts a reviewer can run.

1. Can an existing glyph, normal equation, record of verbs or independently versioned package solve it cleanly? What lasting interoperability problem does a library name solve?
2. Do unrelated applications actually use the same contract? Show at least two consumers with different data and failure paths. A port also needs two providers, one of which exercises the real boundary.
3. Is there one owner and a [complete review card](contracts.md#the-review-card)? Can a developer understand the forms, failure set, cost and authority without reading the implementation?
4. Is the dependency direction valid at all three scales? Can the smallest pure client omit providers and optional data? Can a user package substitute an implementation without changing foreign equations?
5. Are reference results, compatibility vectors, legal optimizations, malicious input limits, platform gaps and maintenance costs documented? Is there a responsible maintainer for fixes, data provenance, licenses and eventual retirement?
6. Can an existing application stay on its current resolution, migrate explicitly, qualify the new release and roll back safely? Does the proposal need a new verb or a new port revision?

A `+` mark in the [module index](../modules.md) identifies an installed trial. Call it without the mark. A proposal that has no public declaration is separate from those trials. An independent package can stay outside the edition even after a successful evaluation.

Long-term maintenance cost matters. [PEP 594](https://peps.python.org/pep-0594/) documents the effort involved in retiring a large set of existing library modules. Hapanta should make the admission case before accepting that obligation.
