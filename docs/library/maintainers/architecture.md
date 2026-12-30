# Package ownership and dependency direction

[Library](../README.md) · [Maintenance](README.md) · [Compatibility](evolution.md) · [Dependency checks](checks.md)

**An application should keep the same Hapanta source when a library author splits a file, replaces a kernel, switches to a compatible database driver or adds a target.** The [working packages](../../../library/packages) and [compiled catalog](../../../common/standard.cpp) supply the names in the [module index](../modules.md). See the [source guide](../sources.md) for today's installation. The detailed layout, release locks and installation protocol below describe the longer-term design.

## Five decisions to make once

| Decision | Why keep this stable | What remains movable |
| --- | --- | --- |
| A single reserved root `std` and one identity per public module | `std.array.Windows` and `std.http.Json` already fit the resolver, the glyph notation and completion | Private source paths, number of files and package layout |
| A public member has one contract owner per edition | A verb's equations, law, form answer, effect, failure set and examples change together | Reference equations, native support, storage, generated specializations |
| Select explicit dependencies, then bind capabilities separately | Resolving names must not start work. A pure response builder needs no listener | Which services are installed, authorized or substituted for a test |
| Library packages obey user package rules | A new library feature must be possible to prototype as a normal library. There is one dependency graph and one visibility model | Whether a successful package later acquires a standard address |
| Freeze observations and migration rules | Destination compilation can exploit the actual CPU and operating system while preserving caller contracts | Kernel fusion, SIMD width, scheduling, register layout, object layout and cached build products |

An edition defines public addresses, contracts and required application capabilities. A distribution contains sources, data, [working default providers and starters](distribution.md). A **profile** is a tested set of facilities for a target. It never changes what an existing name means. A deployed application records its exact sources, selected providers, data and local build receipt.

## The shape of a name

```text
Application source     std.data.table.Join
                          │
Edition                 module table → hapanta/data/tables at one locked release
                          │
Package interface       table.Join → one equation family and its contract
                          │
Private organization    data.table.lookup → collections.map.index
                          │
Local build             resolved bodies + proven specializations + required runtime
```

- **Module** identifies the interface a caller uses. Each public module has one lower-case path, such as `std.text` or `std.http.cookie`. Verbs start uppercase. Form names and ordinary values start lowercase.
- **Package** answers “who owns it?” One package may own related public modules. One module has one owner. The catalog uses `core/arrays` for `hapanta/core/arrays`. Split a package internally before changing its public owner.
- **Slice** answers “which contracts does this use?” It is a row of related members with the same direct dependencies, introduction stage and access role. `data.table.lookup` is a planning label. It cannot appear in a program or lock as a public path. A row can split at any time. It neither forces an object file nor implies that all its members must be linked.
- **Provider** answers “who can carry out the request?” It supplies an ordinary record of verbs or an opaque capability under a published contract. It owns state, handles and external protocol details. No provider gets to define an extra equation for someone else's verb.
- **Data edition** answers “which tables and rules?” Unicode, zone rules and locale data can evolve differently from a compiler or executable. A versioned data choice follows the operation, never the developer's ambient workstation.

Running `std.data.table.Join` can require `std.collections.map` semantics. That dependency is private. Users do not need an alias for the author's implementation choice. A user dependency called `tables` remains an unrelated local root unless it explicitly selects the same package identity.

## Dependency direction

Read arrows as “uses”. Each row shows one direction of reuse. The [catalog pages](../catalog/README.md) hold the complete edge list.

```text
Application composition  → domain packages + adapters + selected providers
Domain logic             → value contracts and caller-defined ports
Adapters                 → pure formats + narrow request contracts
Providers                → port contracts + platform boundary
Library contracts       → declared lower contracts + language primitives
```

| Starting operation | Declared path | What stays outside |
| --- | --- | --- |
| `std.array.Windows` | `array.cells` | Collections, file I/O, task scheduling and providers |
| `std.data.table.Join` | `data.table.lookup → collections.map.index` | SQL, CSV, HTTP and logging |
| `std.http.Json` | `http.json → formats.json.write` | JSON decoder, client, server, credentials, DNS and sockets |
| `std.http.Serve` | `http.server → http.route → uri.reference → text.units` | An installed web server, authentication policy and response serialization are separate choices |
| `std.io.WithLines` | `io.lines → io.fs.read → io.path.relative → text.units`, plus `task.stream.pull`, `task.stream.views`, `task.using` and direct text decoding | Directory enumeration, writes, process execution, console and network |
| `std.io.Copy` | `io.copy → task.stream.pull` and `io.bytes` | Text codecs, paths, files and a particular sink provider |
| `std.ui.Run` | `ui.loop → ui.groups → ui.nodes` | Storage, transport and a particular desktop toolkit |
| `std.web.api.Call` | `web.api.call → web.api.define`, `http.exchange` and `formats.json.limited` | A listener, database and native window |
| `std.ui.desktop.Run` | `ui.desktop.loop → ui.desktop.app`, then transition and layout values | Clipboard, file dialogs, database and network |
| `std.web.site.Page` | `web.site.page → web.api.route` and `web.site.output` | A window, identity verifier and active listener until launch |
| `std.app.jobs.EnqueueIn` | `app.jobs.outbox → app.jobs.work` and `storage.sql.transaction` | Queue consumer, operator and server |
| `std.time.ParseInstant` | `time.wire → time.scale` and `text.units` | A clock and zone database |

Design rules apply **both** to individual slices and to the graph after grouping them by public module and by owner package. Reject a cycle at any of the three scales. Splitting a file is no fix for a circular release dependency. Even apparently unrelated slices in packages A and B cannot introduce both A → B and B → A.

1. Pure rows can reach only pure rows. They can accept values describing future work. They cannot perform it. Local fixtures may coordinate their own operations through a scope. The complete dependency graph of a local fixture may use only pure, local and scope operations.
2. Keep a bridge on the consuming side. JSON has no dependency on HTTP. File decoding composes a byte source and a text decoder in `io`. The source protocol never imports a file package.
3. Put shared meaning at its narrowest useful owner. A byte vector is already a language form. There is no need for a universal `common`, `util`, `runtime`, `prelude` or `errors` package.
4. Production source dependencies exclude test helpers and benchmarks. The host binds drivers separately. Applications that need a logger select one explicitly. A test of package A may depend on a fixture that itself uses A. The fixture lives in a separate test graph.
5. The graph describes the library code only. A supplied callback, server or storage adapter has its own dependencies and capabilities. Include all of those when checking the final application. A pure row having no access requirements does not certify arbitrary caller code.

## A source layout that can grow

The [layout guide](layout.md) covers the directory hierarchy, the public declarations and the generated indexes. The source of the installed tree is [library/](../../../library). Each public package owns a `public.def` next to its manifest. The [provider registry](../../../common/providers.def) names private native operations. The [staging target](../../../cmake/Library.cmake) copies the source into the toolchain. A change to a staged file affects only that installation. Read [source and platform data](../sources.md) for the rebuild boundary.

| Change | Edit first | Check |
| --- | --- | --- |
| New private helper for a module | Its owning [package](../../../library/packages). Use `←` for one file or a shared helper in a private sibling. | Public member listing and access remain unchanged. |
| Public operation | Exposed module, package-local `public.def` and the corresponding [catalog slice](../catalog/README.md) | Source selection, valence, reply, reachable roles and compatibility |
| Template behavior | [Starter](../../../tools/starters), its tests and its [guide](../../guides/starters/README.md) | The generated copy in a fresh directory, including its launch profile |
| Platform implementation | Appropriate [runtime service](../../../runtime/standard) and binding | The declaration, domain error, scope and release behavior |

For example, the [civil date package](../../../library/packages/time/civil/package.hap) owns the public `std.calendar` module. Its `gregorian` peer is available to [clock operations](../../../library/packages/time/clock/time.hap) through `dates.gregorian`. A program cannot import `std.gregorian`. Within [XML](../../../library/packages/formats/xml/package.hap), `characters` is private even to other library packages.

Resolve the [exact package graph](evolution.md#resolving-one-edition-for-an-application) first. It can include unused dependencies. Starting at the program entries and exported callbacks, select the reachable members, data and capabilities. A dependency by itself neither starts a service nor forces all of its code into the application.

### From declarations to installed names

The [package manifest](../../../library/packages/formats/xml/package.hap) exposes modules to other packages. Its [public declarations](../../../library/packages/formats/xml/public.def) select names for applications. A package that only supplies helpers to its peers needs no `public.def`. Follow the [declaration format](layout.md#add-a-public-operation) when adding a member.

[Configuration](../../../cmake/StandardCatalog.cmake) checks the syntax and the unique owner of each module, then builds two tables under `edition/common` in the build directory. The compiler derives its public and source indexes from `standard.def`. Only native entry points consume `adapters.def`. Adding an ordinary Hapanta member leaves the adapter table unchanged. Rebuild the toolchain to publish a declaration. Editing an installed file cannot introduce a public name.

A public source module can select an accelerator for an existing pure Hapanta operation. Use a private definition such as `Hash ← native.platform.Select ⟨provider: native.crypto.Digest, portable: here.digests.Digest⟩`. The loader records both imports and looks up the compiled symbol before pruning. Linux and macOS use the runtime archive’s generated provider index. Windows ships the full provider surface. A missing provider selects the Hapanta verb. Only registered pure providers are eligible. The portable branch must agree on every input the caller passes. An error from the chosen provider propagates normally. See [byte hashing](../../../library/packages/core/hashing/bytehash.hap) and run the cross-platform digest cases after changing either branch.

The [independent catalog check](../../../library/tests/catalog/registry.hap) compares the package declarations, Hapanta definitions, same-name native calls, contract tables and both installed tables. Use `hapanta test tools/publisher/tests/library` to check the declaration reader and `ctest --preset verify -R "^standard[.]catalog$"` to check the built distribution.

## Trace a dependency

Use the [module index](../modules.md) to open the contract for a public call. Follow the **Uses** column for the guarantees that operation relies on. For the actual imports and local aliases, follow the owner into the [package index](../packages.md#package-index). A helper package can appear there without exposing a public module.

For example, [`std.http.Json`](../../../library/packages/web/http/core/http.hap) uses the JSON writer through `wire.json.Encode`. Its manifest selects the JSON package. The compiler selects the equations needed for this call. Production packages never acquire dependencies on their test suites. A test of `web/http/core` can use `development/testing` even though the fixture uses HTTP.

## One way to resolve a name

1. Look up the complete public name in the compiler's catalog. The entry identifies the owner and target. A matching filename, private helper or workspace definition cannot add a member to `std`.
2. Resolve the registered export and its imports. A missing definition in the selected installation is an error. For a known operation, follow its checked binding through aliases and calls. A user-defined `Fma` does not gain a trusted optimization by spelling alone.
3. Check what the selected equations require. Trace a missing facility from the entry through the caller to the member and provider. Use the member's reply contract to handle a request denied at runtime.
4. For a published application, verify the [HIR and standard library identity](../../implementation/release-format.md) before [compiling for the host](../../implementation/host.md). A specialized implementation must preserve the [observable contract](performance.md).

The build generates an [edition index](../../../compiler/release/edition_index.cpp) from the catalog, host imports, provider declarations, native adapters, module imports and fingerprints of non-test definitions. The compiler and finalizer use that trusted identity when admitting a release. The Markdown catalog explains the contracts to readers. Editing a table cannot grant native access.

## Where a feature goes

| Question | Preferred home | Example |
| --- | --- | --- |
| Must the parser, agreement rules or request semantics understand it? | Language and compiler | `∷`, `¨`, `⎕`, `↞`, named axes |
| Is the issue representing any value or preserving a language invariant? | Runtime substrate behind a narrow contract | Exact values, ownership, earliest fault, handle lifetime |
| Is it a reusable calculation with portable semantics? | Ordinary source package, possibly standardized | Checked selection, grouping, exact means, decoding |
| Is it a narrow external action? | A library port where multiple implementations can agree | Clock, file scope, request/response transport |
| Is it needed to finish a supported application on a clean machine? | Library application package and bundled provider | SQL driver, backend host, native and HTML renderers |
| Does it depend on a specialized vendor or a distinct product policy? | Separately released package or provider | Cloud API, proprietary document store or alternative game engine |
| Does it say what this business allows? | Application/domain package | When an edit is stale, which users may save |

The [optimizer](../../implementation/optimizations.md) can recognize equivalent computations in application and library equations. A native fast path needs evidence of equivalent behavior and a measured benefit. Keep implementation choices behind one public operation.
