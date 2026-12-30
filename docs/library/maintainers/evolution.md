# Evolving an edition without reorganizing applications

[Library](../README.md) · [Maintenance](README.md) · [Dependency checks](checks.md) · [Release and deployment rules](../../guides/packages.md#dependency-and-release-rules)

Hapanta 1 supplies one standard library to the whole workspace. Review public changes against the [contract catalog](../catalog/README.md) and document any migration the caller must make.

## Versions that move independently

| Identity | Example | What changes it |
| --- | --- | --- |
| Language and compiler | Hapanta 1 | Grammar, primitives, analysis, backend, toolchain behavior |
| Standard library | Toolchain catalog digest | Public vocabulary and the approved implementations |
| Workspace package | `shop/prices` | Source revision, dependencies and public modules |
| Published library | `acme/openapi` at `v1.5` | New immutable release URL and archive digest |
| Public contract | The value and form laws for `std.array.Windows` | A visible change to observations or supported use |
| Provider agreement | Scoped files, HTTP client, UI renderer | Facility requirements, effects, failure, cancellation, limits or host expectations |
| Data edition | Unicode segmentation, calendar rules, locale tables | Updated versioned tables and conformance vectors |
| Application protocol | A wire version for an edit or persisted record | A schema, migration or business decision made by the application |
| Native ABI and local receipt | One local build of an exported entry | ABI, object writer, toolchain, hardware assumptions or selected object inputs |

The toolchain supplies the [installed library](../../specification/27-editions.md#selecting-an-edition). The [source tests](../../../compiler/tests/app/sources_test.go) check the same public vocabulary across packages. [Catalog stages](../catalog/README.md#stages) track dependency order.

### Resolving one edition for an application

1. Record the compiler distribution and workspace revision. Each local package has a unique name. There is no package version or per-package edition.
2. Select external libraries by exact GitHub release URL in `workspace.hap`. Only `hapanta fetch` contacts GitHub. It verifies immutable assets and their transitive pins and writes `workspace.lock` after the whole graph succeeds.
3. Reject conflicting releases for one identity. Two callers choosing `v1.5` and `v1.5.0` have selected different releases. A new alias changes no selection. Align the releases and publish updated consumers as needed.
4. Commit the lock alongside the workspace. Require `hapanta fetch --locked` in CI. The [library tests](../../../compiler/tests/app/libraries_test.go) exercise offline restores, tampering, private helpers, transitive pins and independent application releases.
5. The application's HIR carries its selected module graph and the trusted standard library identity. The [host receipt](../../implementation/host.md#deployment-protocol) records relevant local capabilities. Keep credentials outside both artifacts.

A security or trust policy may invalidate an otherwise reproducible deployment. Never pin a revoked credential or obsolete trust decision just to recreate a historical run. Make that refusal explicit, record the affected policy and qualify a replacement. Reproducible computational data, live trust policy and user-provided mutable state have different lifetimes.

## Compatibility decisions

| Change | Default treatment | Necessary evidence |
| --- | --- | --- |
| Faster body with identical semantics | Rebuild the toolchain with the updated library | Differential values, forms, errors, traces and invalidation of dependent optimized bodies |
| Split private files or change a private representation | Internal change, new package contents | Same exposed identities, no new grants, no new public dependency |
| New independent public member | Additive edition after review | No new ambiguous equation, alias collision, dependency cycle or change to existing answers |
| Add a case to an existing verb | Review as potentially breaking | Disjoint calls, unchanged form predictions and higher-order selection for every previously accepted use |
| Add a record field, reply tag or new required argument | Breaking | New verb, new port or parallel wire version, adapter and migration example |
| Change axis order, key equality, tie order, rounding, overflow, evaluation, empties or fault position | Breaking | Document the changed semantics and qualify affected callers in the next release |
| Change request order, buffering guarantee, required grant, lifetime or retry policy | Breaking | Explicit replacement contract and provider requalification |
| Pin new Unicode or zone data | Record the data revision and review behavior | Compare conformance vectors, explain changed results and retain the matching toolchain and data if replay is required |
| Move a public member to a new owner | Keep a single public address | Move the declaration with the implementation, update package imports and verify that the same public name resolves to one owner |
| Retire or replace unsafe behavior | Document the exception and affected releases | Advisory, safe migration, regression case and explicit handling of deployments that cannot continue |

Programs should branch on documented tags. Diagnostic wording, internal native layouts and performance heuristics may change. For an incompatible change, document the affected callers, replacement, semantic differences and any required edits. Update the examples and test both successful and failing cases.

### Two examples from HTTP

**Moving implementation details.** [HTTP core](../../../library/packages/web/http/core/package.hap) and [HTTP/1](../../../library/packages/web/http/v1/package.hap) import the same [field rules](../../../library/packages/web/http/headers). A framing rule specific to one protocol belongs with that protocol. Extract a shared helper when two consumers require the same behavior. The caller still uses `std.http` and `std.http.v1`.

**Exposing response headers.** A caller of [`std.http.Send`](../../../library/packages/web/http/core/http.hap) can match the exact fields `⟨status,body⟩` of a successful `received` result. Adding a third field could break that match. `std.http.WithExchange` exposes the response head, a streaming body and trailers within a callback. The two operations have distinct contracts and lifetimes.

## Compatibility regressions

Check public behavior at the point where a library acquires authority or an application interprets a reply.

- **Installed names.** Adding a file must neither shadow a registered member nor introduce an unregistered one. The [installed source suite](../../../compiler/tests/app/sources_test.go) checks resolution in an isolated installation. Follow the [resolution rules](architecture.md#one-way-to-resolve-a-name) when moving a native body into source.
- **Missing records.** The store returns `⟨absent: ⟨⟩⟩`. Dispatch translates that result at the application boundary and returns HTTP 404. The [Dispatch tests](../../../compiler/tests/regression/workspace/dispatch/tests.hap) cover the translation. See the [service trace](trials.md#service-acceptance-trace) for the expected reads and writes.

## Build order

Follow the [catalog stages](../catalog/README.md#stages) and the [source graph](../packages.md#package-index). Within a stage, qualify prerequisites before their consumers. For example, test pure form checks before calling them from a body decoder. Record the reference result and failure cases before optimizing a definition.

## Stage D is a shipping requirement

Test the application frameworks together on the host being qualified. Use the [starter matrix](distribution.md#project-matrix) for required roles and exclusions, and the [acceptance exercises](trials.md) for additional workflows. A passing headless test alone cannot qualify a native renderer.

- For services, exercise a real client, invalid requests, streaming and shutdown. Test competing writes, uncertain commits, recovery and authorization for persistent records.
- For interactive applications, verify window lifecycle, input and accessibility. For browser pages, test secure form submission with scripts disabled.
- For operations, test command-line redirection, durable job recovery and a resumable import. Check the [backend starter](../../guides/starters/README.md#follow-an-update) against stale revisions and unauthorized edits.

Archive the toolchain identity, host profile, provider and data versions, test inputs, logs, measurements and known limitations. Test one upgrade and rollback with compatible persisted data, including outstanding receipts and versioned queue payloads. A source-compatible change can still break wire, storage or accessibility contracts.

## Qualification

Profiles are test promises, never nested import roots. Combine them for a deployment. A small host can qualify a subset without changing numeric rules or quietly stubbing a facility.

| Profile | Must demonstrate | Can be absent |
| --- | --- | --- |
| Pure computation | Forms, cells, numbers, arrays, collections and declared data tables | Clock, files, console, network, scheduler for requests, window |
| Embedded entry | Explicit fixed-width boundary, lifetime, ownership, symbol and fault checks on the host | Application launcher and unrequested providers |
| Command line | Argument snapshot, chosen streams, restricted files and diagnostics with exit behavior | Listener, database and UI |
| Service | Bounded requests, authentication boundary, cancellation, conditional commit, observability and shutdown | Window, interactive terminal, particular database brand |
| Stateful application | Durable schema, migrations, authorized conditional writes, receipts, outbox, retries, recovery and scheduled work | A window unless selected |
| Browser site | Independent browser, scripts disabled, accessible navigation, secure form submission and refresh | Native window and UI input grants on the server |
| Interactive | Model and ordered events, accessibility, input, rendering and lifecycle | HTTP and persistence unless the application asks for them |
| Provider test | Same behavioral suite on independent implementations, scripted faults, limits and cleanup | External infrastructure when explicitly running in-memory cases |

**Release evidence**

- [Public address comparison](checks.md#inspect-a-dependency-or-release), contract diff, newly reachable modules and authority, owner and data changes, reverse dependencies, passed negative cases, migration notes and API examples with status.
- Per-operation reference checks for values, forms, empty frames, unknowns, rank mismatches, bad inputs, failure order, rollback, resource leaks and request traces. Include recorded failure seeds and shrinking decisions for generated cases.
- Differential native code and provider results. Compare constrained and feature-rich profiles, single and multiple workers, compatible and deliberately missing providers. Run a real service round trip, concurrent write conflict, cancelled operation and UI shutdown on every profile claiming them.
- Build fresh on each supported destination. Require source integrity, local receipts, independent launcher checks, ABI tests at foreign boundaries, bounded performance evidence and an explicit fallback. No cross-host reuse of Hapanta machine code.
- Record dependencies, provenance, licenses, test vectors, known limitations, owner and response plan for security or maintenance issues. Rehearse staged activation and rollback without replacing the previous known-good generation. A database migration needs its own recovery plan. Rolling back an executable cannot reverse data changes.

Check the [release targets](../../implementation/README.md#release-targets) before claiming support for a platform or provider. The qualification criteria above apply separately to each target.
