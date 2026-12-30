# Workspace builds and library releases

[Implementation](README.md) · [Package walkthrough](../guides/packages.md) · [Module rules](../specification/06-modules.md)

An application can use the same import before and after the publisher releases a library. For example, `cost.invoice.Total` starts at the caller's `needs` field. The alias `cost` identifies `orchard/prices`. The workspace supplies exactly one provider of that name. Source resolution, checking and optimization continue from the provider's `invoice.hap`.

## Choosing the inputs

| Input | Owner | Lifetime |
| --- | --- | --- |
| `package.hap` | A local package | Its name, public modules, aliases and optional entry and test modules follow the source revision. |
| `workspace.hap` | The project | Members, launch capabilities, direct releases, build profiles and tasks are reviewed together. |
| `workspace.lock` | `hapanta fetch` | One entry per direct or transitive release, pinned by asset URL and SHA-256. Commit this file when using releases. |
| `.hapanta/libraries/` | A local checkout | A verified archive and its readable source view, keyed by digest. |
| `.hapanta/build/` | A local release build | Executables, archives and build receipts. Member paths keep equal entry filenames separate. Other profiles use `.hapanta/build-NAME/`. |
| `std` | The compiler distribution | One implementation of each public standard name for the entire build. |

The [reader](../../compiler/workspace/manifest.cpp) accepts literal data. Resolving a project never runs a project-supplied build script. A package beside the workspace file is an implicit member. Additional member names are relative directories. The [workspace map](../../compiler/workspace/discover.cpp) rejects duplicate names, conflicts with external libraries and member paths escaping the root. A package under another `workspace.hap` belongs to that nested workspace. The same choice applies when an IDE opens the member directly.

The [workspace driver](../../compiler/driver/workspace.cpp) uses the same project profiles and compiler as a single-package command. One [build session](../../compiler/workspace/session.hpp) discovers the member graph and verifies the installed release closure once. Targets share a [source snapshot](../../compiler/workspace/snapshot.cpp) that reads and parses each dependency on first use. Each target copies the syntax it needs, prunes its own imports and keeps its own grants. The next command reads a fresh set of inputs.

The explicit file `workspace.hap` selects all members by default. A directory with its own `package.hap` selects that package unless the command requests a workspace operation. In particular, `hapanta test . --profile integration` retains its package test semantics. A source file in a package with no dependencies can be compiled independently of workspace settings.

The [inspection driver](../../compiler/driver/inspection.cpp) also shares one verified graph across consecutive roots in the same workspace. The [package query](../../compiler/workspace/session.cpp) keeps the graph's file probes separate from each document's imports. A missing lock or archive stays in the failing document's dependencies, so a client can refresh its diagnostics after a restore. The next inspection reads a fresh graph. An unlisted package opened in the IDE can see the workspace members without becoming visible to them.

## Build design review

The original workspace loop already shared parsed files and verified releases. It visited every member in package-name order. A developer changing one library had to select individual commands by hand or rebuild the workspace. An existing executable required `--force` because the driver had no record of who produced it.

The [build walkthrough](../guides/builds.md) shows how the integrated planner addresses those gaps. The compiler keeps the existing resolver, launch profiles, library encoder and application packer. It can select a dependency closure, order independent work and recognize its own outputs across invocations. These are local builds. Restoring dependencies, signing applications and uploading releases remain explicit operations.

| Design question | Reference | Hapanta decision |
| --- | --- | --- |
| Which packages run first? | [Maven reactor ordering](https://maven.apache.org/guides/mini/guide-multiple-modules.html) | Order local providers before consumers. Mutual package aliases form a group. The module resolver checks actual import cycles. |
| What does a developer select? | [Cargo workspaces](https://doc.rust-lang.org/cargo/reference/workspaces.html) | Resolve the nearest workspace, then select roots by package name and optionally include their consumers. Preserve explicit single-package directory commands. |
| How can a team share build settings? | [CMake presets](https://cmake.org/cmake/help/latest/manual/cmake-presets.7.html) | Store named profiles in the literal workspace manifest. Give each profile its own output tree. |
| How can prerequisites and work be inspected? | [Gradle task graphs](https://docs.gradle.org/current/userguide/build_lifecycle.html) | Expand the selected tasks before execution, merge common jobs and expose the graph through `--plan --json`. |
| Which work can be reused? | [Gradle incremental builds](https://docs.gradle.org/current/userguide/incremental_build.html) | Record what the compiler read and verify input and product contents. Explicit checks, tests and user tools always run. |

### Planning and execution

The [task reader](../../compiler/workspace/tasks.cpp) validates all declarations during workspace discovery. The [planner](../../compiler/workspace/plan.cpp) computes the reverse closure of requested consumers before adding dependencies. Applying those operations in the other order would select siblings through every shared dependency. A package without tests passes its prerequisites on to its consumers. During verification, only the roots of a stage wait directly on the preceding stage. Their consumers inherit that ordering through the package graph. A second ordering pass accounts for edges introduced when several tasks request the same work.

When many independent steps must wait for the same set of predecessors, the planner inserts a single internal barrier. For example, the [planner test](../../compiler/tests/workspace.cpp) verifies 256 independent packages. Each transition between stages uses 256 edges into the barrier and 256 edges out. The [report writer](../../compiler/driver/workspace/report.cpp) omits barriers from step numbers and counts. It expands one JSON row at a time so clients see the actual prerequisite IDs.

The [scheduler](../../compiler/driver/workspace/execution.cpp) starts only ready steps and bounds concurrency with `--jobs`. Each target has a separate query over the same immutable package graph and synchronized source snapshot. Workers collect child output separately. Reports follow plan order even when execution finishes out of order. An explicitly authorized Hapanta tool runs by itself, then the scheduler opens a fresh snapshot and verifies the plan and manifests again before proceeding.

### Incremental builds and cleanup

The [cache](../../compiler/driver/workspace/cache.cpp) records logical owners and module names from the actual compiler query. A later invocation resolves these through the current local, installed and standard package maps. It hashes the current source bytes and package manifests, including private helpers. Imported library files must still match their verified archives. A changed import triggers compilation and replaces the old inventory. A separate query for probing the last build keeps removed imports out of the next receipt.

Each artifact has an adjacent `.hap-build` receipt. A library checked during a build has a `.library.hap-check` receipt. The [output manager](../../compiler/driver/workspace/outputs.cpp) checks paths, compares product digests and publishes complete receipt bytes only after a successful step. A workspace guard excludes competing writers. Products commit per step, so an independent failure can leave completed products available. Cleanup examines the selected member directories, preserves edited products and never follows a path stored in a receipt. Receipts are local build state. Release validation and dependency locking remain separate checks.

## Building an archive

`hapanta build DIRECTORY --library 1.5` assigns the release version once. Each exposed module must contain a shared declaration and pass the semantic checks for imported modules. The [publisher](../../compiler/pipeline/library.cpp) shares one dependency graph and source snapshot across these roots. It retains complete reachable files, including comments and private declarations. A developer should review the files as source before publishing.

A release includes its own reachable local helper packages. A consumer can directly import only the root package of a release declared in its workspace. When a helper needs another published library, the archive carries the exact dependency pin from the publisher's lock. Consumers resolve the complete graph together. Two pins for a name must agree, and a private member cannot silently bind to a consumer's package of the same name.

The [archive codec](../../compiler/workspace/archive.cpp) writes deterministic little-endian records. The current header is the six ASCII bytes `HAPLIB` followed by byte `0x1a` and a 32-bit format number of `1`. Counts and byte lengths use unsigned 32-bit integers. Text is UTF-8. Maps are written in key order.

| Record | Contents |
| --- | --- |
| Header | Magic, format, package name and exact version |
| Dependencies | Count, then name, release URL and SHA-256 for each external dependency |
| Members | Count, then each package name, alias table and module table |
| Alias table | Count, then local alias and destination package name |
| Module table | Count, then module stem, one visibility byte and source text |

The reader rejects trailing bytes, unsupported formats, duplicate entries, invalid module stems and unbound dependency names. Source files must be valid UTF-8 without embedded NULs. Limits include 64 MiB per archive, 8 MiB per source, 256 packages, 4,096 modules and 4,096 alias edges per archive. A workspace can restore up to 256 releases, 64 levels and 256 MiB of archives in total. The lock is limited to 1 MiB.

## Restoring a workspace

1. Read the [release declarations](../../compiler/workspace/pins.cpp) and existing lock. Each URL identifies a single tagged `.hlib` asset. A direct pin may additionally specify its digest before the first fetch.
2. Check local aliases and compare every direct pin with the lock before any downloads. Even the last pin in sort order can prevent earlier network requests when a locked restore is stale. Use an existing cached archive only after matching the lock and computing the digest. A missing cache entry under `--offline` is an error. A new or changed pin under `--locked` is an error.
3. For an uncached release, the [GitHub adapter](../../compiler/fetch/github.cpp) reads the [release by tag](https://docs.github.com/en/rest/releases/releases#get-a-release-by-tag-name). It requires a published [immutable release](https://docs.github.com/en/code-security/concepts/supply-chain-security/immutable-releases), the requested tag and an uploaded asset with the exact URL, size and digest. The [HTTPS transport](../../compiler/fetch/https.cpp) uses Windows TLS validation and limits redirects to the accepted GitHub asset hosts. Requests are anonymous by default.
4. Verify the received bytes against the digest and size. Decode the package name and version and match both against the request. Repeat for transitive pins. A cycle, incompatible exact selections or an identity collision fails the operation.
5. The [resolver](../../compiler/workspace/dependencies.cpp) writes verified bytes under `.hapanta/libraries/<sha256>/library.hlib`. Member folders are generated locally as `p0`, `p1` and so on. The archive cannot supply a destination path. A repeated restore can repair a modified or missing source view from the cached archive.
6. Serialize lock updates across processes. Check that the selected releases and existing lock still match the original inputs. Publish the new lock last by renaming a complete staged file. An interrupted or conflicting operation can leave unused cache entries. It never needs a partial lock.

With `fetch --github-auth` the adapter derives the [asset endpoint](https://docs.github.com/en/rest/releases/assets#get-a-release-asset) from the selected repository and a checked numeric asset ID. The transport reads `HAPANTA_GITHUB_TOKEN` for explicitly authenticated requests to `api.github.com`. The resolver receives no token. The transport accepts either a direct binary response or a redirect. Each redirect starts an anonymous request and Windows automatic authentication, redirects and cookies are disabled. The same size and digest checks apply to both paths.

The [development compiler](../../compiler/Driver.cmake) links the `hap_fetch` adapter, which uses WinHTTP and the Windows Runtime JSON parser. The native finalizer and applications have no dependency on this adapter. The normal source resolver has no network transport. Imported files must match the verified archive. The same check applies to completion probes for unfinished imports. When a user opens a module under `.hapanta/libraries/` directly, the compiler resolves it through the lock above that cache. Removing its generated `package.hap` or adding a nested workspace file cannot make the module a standalone input. A modified cache entry produces a diagnostic and an explicit restore repairs it. Fetching never executes library source. The lock and publisher identity are part of the project's trust decisions, so review new pins before using them.

## Inspection and distribution

The [CLI](../../compiler/driver/libraries.cpp) provides [JSON reports](../../compiler/driver/library_json.cpp) with `schema: 1` and `ok`.

| Command with `--json` | Available information |
| --- | --- |
| `workspace` | Local package directories, aliases, exposed modules, declared entries, tests and direct release declarations. |
| `fetch` | The lock path, whether it changed, resolved digests, materialized library directories, exposed modules and the `direct` and `downloaded` flags. Each library's `dependencies` names its immediate external dependencies, including those reached by private helpers. |
| `build DIRECTORY --library 1.5` | Archive name, exact version, output path, byte count, SHA-256 and counts of included packages and external libraries. |
| `inspect-library FILE.hlib` | Archive identity, size, digest and full package and dependency inventories. Each package identifies its aliases and modules. A module is `public` only if it is exposed by the root package. Each module has its own byte count and digest. |

Inspection validates the archive structure without extracting files, resolving dependencies or running a compiler pipeline. It makes no claim about the publisher's identity. Errors have `ok: false`, an `error` string and a nonzero process status. Located errors also carry a `diagnostic` record with `file`, `message`, zero-based `line`, scalar `column` and `utf16Column`. IDE clients can inspect declarations without network access, offer an explicit restore, then refresh affected files.

The [source resolver](../../compiler/workspace/packages.cpp) supplies ordinary modules to the binder. All user code can participate in cross-module optimization. For application distribution, `hapanta pack` records the used release versions and authenticates the standard library identity once in the [application HIR](release-format.md). The destination builds native code from the closed graph without access to the developer's checkout, library cache or GitHub.
