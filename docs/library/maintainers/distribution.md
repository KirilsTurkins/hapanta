# What a default installation must include

[Library](../README.md) · [Maintenance](README.md) · [Application guide](../../guides/starters/README.md) · [Package graph](../packages.md#package-index) · [Release rules](evolution.md#qualification) · [Check a starter](checks.md)

**A framework-sized library package comes with its working implementation.** A new user must be able to choose a project, build it locally, run it, test it and inspect failures with no separately discovered Hapanta packages. A library declaration, generated skeleton, mock server or headless renderer alone cannot satisfy that promise.

Hapanta 1 targets Windows x64. The [installer](../../../tools/installer/README.md) supplies the three [starter templates](../../guides/starters/README.md#choose-a-starting-point). The [benchmarker suites](../../guides/starters/README.md#explore-the-benchmarker-suites) and release exercises live in the checkout. The tables below describe what to qualify for each host. Check [provider availability](../../guides/providers.md) before selecting a deployment profile.

A customer running a [single-file application](../../implementation/distribution.md) needs a different set of files. Its launcher contains the selected standard definitions and native support. See [offline launcher checks](../../implementation/launcher.md#clean-machine-acceptance).

## Three things to ship together

1. **Standard library sources and guides.** The installed `standard` tree supplies the modules reached through `std`, the catalog, package sources and guides. A workspace lists its own local and published dependencies in `needs`. See [installed sources](../sources.md).
2. **Compiler and platform support.** The [installer configuration](../../../tools/installer/kit.hap) selects the compiler and support files for the host. On Windows this includes the provisioner, finalizer, launcher template and support archives. Native providers supply access to operating-system facilities. See the [host guide](../guides/application/host.md).
3. **Project and development tools.** The payload includes account commands, starter templates, the release number and source for the optional companion tools. Setup builds the selected tools on the destination. A generated project remains ordinary source and data and can be built independently of the template.

The default starter path needs no third-party Hapanta packages or external database daemon. Network access at runtime is explicit, including loopback. A certificate and a verified identity policy for a public deployment are operator inputs.

## Default implementations

The following IDs identify supported implementations in this design. They are private installation labels. Code uses public contracts and launch arguments. `Needs` points to other bundled implementations, never to an application module. `Supplies` lists roles the implementation can satisfy. Nothing in that column grants a program access.

| Provider | Needs | Supplies | Included implementation and acceptance target |
| --- | --- | --- | --- |
| runtime | - | scope local lifecycle timer clock store | Process lifecycle, structured coordination, cancellation, clocks and isolated memory stores |
| system | runtime | system | Read-only Windows observations such as process and device information, resource measurements and exact installed font lookup |
| deployment | runtime | deploy | [Stage and install software](../catalog/execution.md#software-deployment) with an explicit grant. The installer can run staged programs and update the current user’s PATH. |
| process | runtime | env spawn | Read only selected environment entries and supervise the granted executable with per-stream bounds, a deadline and process-group cleanup |
| terminal | runtime | argv stdin stdout source sink terminal | Arguments, console streams, viewport dimensions and scoped raw key input |
| profile | runtime | user | Current Windows user, profile and known folder locations without file access |
| analysis | terminal | analysis | Local compiler snapshots and source client input |
| debugger | terminal | debug | One supervised debuggee with a separate control channel and event stream |
| communications | runtime | serial | Acquire the granted Windows COM port exclusively, bound reads and writes and restore the prior configuration on close |
| localipc | runtime | ipc | One granted local named pipe, mailslot, semaphore or shared mapping with callback-scoped handles |
| filesystem | runtime | files source sink | Rooted files, bounded reads, replacement and close on all exits |
| keys | runtime | entropy vault | OS random source and restricted references to credentials and keys |
| resolver | runtime | resolver | Resolve a single granted hostname through the system resolver. Other names return `denied` before lookup. |
| transport | keys | network secure | Scoped datagram and stream ports, verified TLS with explicit peer policy, HTTP framing, resource limits, cancellation and drain |
| ingress | transport | gateway server connection | Real HTTP listener, streaming, server events and WebSocket upgrade |
| outbound | transport | client exchange source sink | Origin-bound HTTP client with verified peers and streaming |
| accounts | keys | identity | Operator provisioning, verified sessions and resource grants |
| pages | ingress accounts | gateway | HTML form and screen submissions with session binding and CSRF protection |
| embedded | runtime | database source journal | Hapanta file-backed engine, typed codecs, transactions and recovery |
| postgres | transport | database source journal | First-party PostgreSQL connector for an explicitly provisioned service |
| schema | embedded | migrate | Local schema inspection, migration, backup and restore under a separate grant |
| pgschema | postgres | migrate | PostgreSQL schema planning, migration and operator recovery integration |
| queue | embedded | queue | Persistent local queue, leases, reconciliation and transactional outbox |
| pgqueue | postgres | queue | Shared database queue with the same delivery contract |
| operations | runtime | operator | Restricted queue inspection and replay attached to the selected queue |
| diagnostics | runtime | logger meter tracer | Structured local logs, health and metrics collection, trace propagation |
| sound | runtime | microphone speakers | Windows PCM16 recording and playback with separate directional grants and scoped cleanup |
| camera | runtime | camera | Media Foundation capture of one bounded frame from the first camera |
| display | runtime | screen | GDI capture of a rectangle within the primary display |
| windows | runtime | window | Native desktop event loop, controls, rendering, text input and accessibility |
| dialogs | windows | picker | Native file dialogs returning narrowed handles |
| pasteboard | windows | clipboard | Explicit clipboard reads and writes scoped to the UI session |

The basic web server and database can be used separately. The application packages do not depend on these private IDs. A complete distribution maintains a mapping per supported target. Two implementations of a role can coexist using explicitly named slots. A PostgreSQL deployment requires an operator-provided server. Its driver and migration integration ship with Hapanta. The default Hapanta engine stores data in a local `.hapdb` file.

The current reference target is **Windows x64**, matching the existing compiler target. Require a second independent qualification for Linux x64 services, workers, CLI and pipelines before advertising those targets. A desktop claim on another host requires its own renderer, window and accessibility suite. A browser displaying server-rendered HTML is a client of the compiled server. It does not execute a copied Hapanta application binary. Mobile, browser-native compilation and new OS targets each have separate backend requirements.

## Project matrix

Each `starters/NAME` row describes an entry package under [tools/starters/templates](../../../tools/starters/templates). Use `hapanta new` with the short template name. The [project checks](../../../compiler/tests/app/projects_test.go) also build and test library packages, which have no launch grants.

The [delivery check](../../../library/tests/catalog/delivery.hap) follows every selected contract, including indirect dependencies. A bundled project cannot select a trial (`+`), a test-only operation or `std.http.TestUser`. Run `hapanta standard --used tools/starters/templates/backend` to compare a project's actual members with its row. A successful local test alone cannot establish release eligibility.

The CLI picker uses `std.tui.Run` with `terminal` for console modes and input. Its byte sink is the existing `stdout` grant. A separate `sink` grant would route output to standard error in this profile.

A public page served with `std.web.site.Page` can use the listener alone. An interactive form mounted by `std.web.server.Run` requires the `pages` provider and both `gateway` and `identity`. Even an anonymous submission has a session-bound token. The [gateway](../../../runtime/standard/web/gateway.cpp) enforces this when it mounts a screen or submission.

| Project | Entry members | Bundled roots | Launch roles | Excluded providers |
| --- | --- | --- | --- | --- |
| starters/cli | std.app.cli.Command std.app.cli.Run std.io.console.Print std.app.process.Arguments std.ui.Bind std.ui.CommandPalette std.tui.Run | terminal | argv stdout terminal | ingress windows embedded |
| starters/desktop | std.ui.Run std.ui.App std.ui.Bind std.ui.Theme std.ui.Heading std.ui.Card std.ui.Button std.ui.Column std.ui.EmptyState std.ui.Flow std.ui.Shell std.ui.Switch std.ui.Segmented std.ui.Style std.ui.Container std.ui.Avatar | windows | window | ingress outbound embedded dialogs pasteboard |
| starters/backend | std.app.Healthy std.app.Unready std.auth.Current std.auth.Require std.auth.public std.auth.signedIn std.storage.db.Find std.storage.db.Insert std.storage.db.Order std.storage.db.Page std.storage.db.Replace std.storage.db.Select std.storage.db.Table std.telemetry.log.Emit std.text.Graphemes std.text.Trim std.text.Utf8 std.text.regex.Compile std.text.regex.Match std.web.api.Get std.web.api.Post std.web.api.Put std.web.api.Json std.web.api.Problem std.web.api.Redirect std.web.backend.Build std.web.backend.Probes std.web.server.Run std.web.site.Page | ingress accounts embedded diagnostics | gateway identity database logger | schema windows outbound queue |

A **launch role** is a required argument or launch slot, including intentional conveniences such as console output. A callback may receive a narrower inner role from a selected provider. For example, the file scope lends the pipeline its source. A source from a database cursor does not grant filesystem access. Requests for optional facilities, such as a file picker, require explicit opt-in and a compatible provider. Do not silently add an unrelated provider because it happens to be installed.

The [structural checker](checks.md) validates entry names, effect coverage, default provider closure and exclusion rules. It cannot certify a working renderer, operating database or network service. Those require the release exercises below. Check the reachable members again when an application introduces new callbacks.

## Storage profiles

| Storage | Database | Queue | Schema tools |
| --- | --- | --- | --- |
| local | embedded | queue | schema |
| postgres | postgres | pgqueue | pgschema |

The project matrix names the local roots. A deployment selecting PostgreSQL substitutes the corresponding roots together. The queue and schema tools must depend on their own profile's database. A worker using the queue does not automatically receive its database handle. SQL statements and outbox operations inside one transaction require the **same database identity**, even when two slots use the same driver.

Run the [backend catalog check](checks.md) to inspect the PostgreSQL dependency graph without connecting to a server. Select a different engine only for a project that uses storage. The schema tools are an independent operator entry, never a service dependency. The queue operator attaches to the selected queue under a separate grant. Test local and shared profiles with the same failure traces. A valid package graph cannot prove a particular isolation or durability guarantee.

## Build, bind and run

```text
Project entry → public library names → locked source packages → local code
       │
       └─ application profile → provider choices → granted launch record
                                                              │
                                    preflight → acquire → run → drain → release
```

The toolchain stages native source under `standard/native` and installs `tools/starters` and `tools/accounts` beside `standard`. The [generator](../../../tools/starters/generation/project.hap) copies workspaces from `tools/starters/templates`. The backend template includes the [database commands](../../../tools/starters/templates/backend/change.hap). The files under `tools/starters/operations` supply build exclusions and an empty account profile. The [benchmark suites](../../../tools/benchmarker/suites) stay in the checkout. A release provider manifest should name a port revision, accepted target, OS prerequisites, licenses, data identities, mandatory tests and any native dependencies. Its source depends on the public port contract. The port never imports that provider. Providers may use documented host libraries through explicit bindings. The release manifest accounts for every non-system dependency.

- **Build.** Resolve reachable names and project modes. Bind the required ports to compatible providers in a separate composition step. Keep unselected modules, libraries, renderer assets and fixtures out of generated code. Compile all Hapanta on the destination using the [local build protocol](../../implementation/host.md). Key compiled variants by the selected contracts, body identities and provider assumptions.
- **Preflight.** Check the target, role coverage, grants, certificate references, origins, schemas and limits before accepting traffic or exposing a window. An error names the entry, member, slot, missing requirement and safe remedy. No silent substitution of memory for disk, public binding for local binding, or a headless target for a visible one.
- **Acquire.** Assemble the entry's exact record. Give handlers only what they need. The holder of a server capability does not automatically receive arbitrary socket, filesystem or secret access. Explicit startup owns all opened resources.
- **Run.** Readiness follows successful startup of every mandatory component. On shutdown withdraw readiness, stop admission, drain under a declared bound, signal cancellation, join all children, finalize stores and release handles. Record unresolved commits for reconciliation. Never abandon a borrow to meet a deadline.
- **Upgrade.** Replace one provider using its port suite, application suite and host tests. Activate a locally built release atomically. Keep compatible recovery paths for old code and persisted data. A deployment that changes database engine must migrate its data separately.

## Authority is narrower than the installation

| Action | Required capability | Safe default |
| --- | --- | --- |
| Listen | Bound gateway with allowed interfaces, origin, limits and transport policy | Development uses loopback. A nonlocal bind requires explicit deployment policy. |
| Persist | Named database with permitted tables and operations | Project-owned local file. No administrative rights on the running service. |
| Migrate or recover | Separate migration capability bound to that database | Run before serving, explicitly, under an operator identity. Never on the first customer request. |
| Publish work | Transactional producer or queue producer | No queue inspection, replay or unrelated consumer privileges |
| Operate the queue | Restricted operator and an explicitly selected queue | No launch grant to the service or worker |
| Interact | Window, app identity, event source and renderer | No clipboard, file dialogs, unrestricted files or outbound origin |
| Call another service | Origin-bound HTTP exchange | No arbitrary redirect, cookies from unrelated contexts or listener |

A packaged implementation may need OS access to fulfill a narrower contract. It may never hand its own full credentials or native handles back to user code. The provider inventory describes what is available. The final launch record describes what is permitted. Independent capabilities that happen to be implemented by the same component stay independent.

## Proof before a starter can ship

On a clean qualifying host, install the default distribution with its declared system prerequisites, block package and build-time network access, clear all third-party package caches and create each project. Allow only the specific runtime interfaces under test. Record all externally loaded components and unexpected network attempts.

| Exercise | Count as a pass only when |
| --- | --- |
| Service | An independent client reaches a real listener, receives valid headers and JSON, observes rejection of malformed traffic, then sees the listener drain and close. A public deployment additionally passes TLS and identity checks. |
| Backend | A new user can initialize the database, sign in, register, query and update a profile. Records survive a restart. Two writers cannot both win against the same revision. A withheld role is denied. |
| Desktop | A real window opens, accepts keyboard and composed text input, preserves selection, handles resizing and assistive navigation, saves, and closes with no live task. |
| Site | A real browser with scripts disabled can navigate, validate a form, see errors, save with CSRF protection and refresh without a repeated write. |
| Worker | A job survives a process exit, an expired lease is reclaimed safely, an idempotent handler handles duplicate delivery and the operator can examine a poison job. |
| CLI and pipeline | Commands support redirected input and exit status. Import a dataset larger than memory with a configured batch bound, interrupt and resume without double-counting. |
| Installation integrity | Remove a required provider from a disposable install. Preflight must reject the affected starter with the dependency path. Unrelated pure code must still build. |

Run these gates with production implementations, then repeat applicable cases with the bundled test facilities. A provider with only fixture results cannot satisfy a real host gate. Pin versions and publish the supported target matrix. A third party may offer better choices later. Each starter must run with the bundled providers.
