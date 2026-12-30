# Modules and packages

A module is a source file. A package gives a set of modules an identity and an external interface. A workspace groups local packages and selects exact external library releases. A consumer chooses its own dependency aliases.

## File and module identity

The selected source file is the root module. The containing directory determines its package. When `package.hap` is absent a standalone module has a local directory, sibling imports and the toolchain's standard library. It has no declared external dependency aliases.

A package reference consists of a root, a module name and a member. For example, in `here.measure.Area` the module name denotes `measure.hap` in the referring package. Access to `Area` requires a shared declaration even when the two files are siblings.

| Qualified name | Where to look | Visibility requirement |
| --- | --- | --- |
| `here.measure.Area` | Referring package directory | Member shared with `⇐` |
| `geo.measure.Area` | Package selected by the local alias `geo` | Module in `exposes` and member shared |
| `std.array.At` | Installed library edition | Public member of a root module |
| `std.http.cookie.Parse` | Installed library edition | Public member of a child module |

The reserved root `std` accepts a public module path with one or two lower-case components, followed by a member. The edition catalog assigns exactly one path to each public module. A family may own operations directly and also have children. For example, `std.http.Method` and `std.http.cookie.Parse` resolve to different modules. A child cannot share a name with a member of its parent.

A namespace alone is not a value. A file stem, package directory or private helper does not grant another spelling. An absent path or member is a resolution error. After selecting a member, ordinary field selections act on its value. These rules also apply when binding a verb as a value, for example `ReadCookie ← std.http.cookie.Parse`.

A direct record projection such as `rect.width` involves no module lookup. A local alias such as `Area ← geo.measure.Area` creates a local verb name. It cannot append cases to the remote equation set.

## Manifest language

A metadata file consists of one literal record expression. The supported literal subset uses fixed field labels, text, numbers, records, stacks and strands. The reader can obtain metadata before resolving any verb. Calls, computed keys, local definitions and performed requests are invalid in a manifest.

| Package field | Meaning |
| --- | --- |
| `name` | Required nonempty text identifying this package. The leading `$` is reserved for internal identities. |
| `needs` | Optional record mapping each local alias to the exact package name, for example `⟨geo: "fields/planar"⟩`. Defaults to `⟨⟩`. |
| `exposes` | Optional list of distinct module names. Defaults to `[]`. |
| `entry` | Optional application entry in the form `module.Main`, for example `"main.Main"`. |
| `tests` | Optional test module name, for example `"checks"`. Defaults to `"tests"` when present. |
| `resources` | Optional record of [bundled files](27-editions.md#bundled-resources) for a package with an application entry. |

These are the complete fields of `package.hap`. A local package has a name and no version. A release command or task supplies the application or library version. The compiler supplies one standard library to the whole build.

A directory invocation selects the requested entry or test module. Applications conventionally use `main.hap` and `entry: "main.Main"`. In `entry: "report.Main"` the module is `report.hap`. A library can omit `entry`. Module names in both fields omit the `.hap` suffix. The launcher accepts up to 96 ASCII letters, digits or underscores for the module component. An ordinary import additionally requires a spelling expressible in a qualified source name.

The optional fields of `workspace.hap` are `members` for local package directories, `libraries` for exact releases, `development` for local [launch capabilities](27-editions.md#launch-capabilities), `profiles` for build settings and `tasks` for named operations. Build settings and tasks do not change module visibility or grant access to host services.

When present, `profiles` and `tasks` are nonempty lists of records. Each record has a unique `name` within its list. Names start with a lowercase ASCII letter and contain up to 64 lowercase ASCII letters, digits, hyphens or underscores.

- A profile may specify `base` and `cpu`. The built-in bases are `release` (default), `dev` and `debug`. They are reserved profile names. CPU selection defaults to `native`. The diagnostic choices `scalar`, `sse2` and `max256` restrict instruction selection on the build host.
- A task may depend on other tasks through `depends`. Dependencies must exist and form an acyclic graph. The task names `check`, `test`, `build`, `verify` and `clean` are reserved. An aggregate task contains `name`, `depends` and optionally `description`.
- Any task may include a nonempty, single-line `description` without ASCII control characters. It appears in target listings and workspace metadata and has no effect on scheduling.
- A task with an `action` may select a `profile` and local package names in `packages`. The actions `check`, `test` and `build` can select multiple packages. Only `run` accepts `args`. It requires one application and explicit permission to execute it.
- A `library` action requires one or more packages with exposed modules. A `pack` action requires one application and its `id`. Both require an exact `version` for the published artifact. Other actions omit `version`.

## Local resolution

1. Search for `workspace.hap` from the entry package directory up to the filesystem root. Stop at the nearest file. The package beside it is implicit. Each additional member names one directory in `members`. Omit the list when there are no other members. An explicitly opened package can refer to these members. To make it available to its peers, list it.
2. Build the map from package identity to package. Reject duplicate identities and conflicts with declared libraries. The aliases `std`, `here` and `native` are reserved.
3. For each referenced alias, look up the exact name in the referring package's `needs`. A local package always uses the source in this workspace. An external name must be a direct library in `workspace.hap`. Only the publisher's own code can follow a private or transitive dependency edge in its archive.
4. Check external exposure for the named module. Resolve its file inside the selected package directory. Require the requested shared declaration. A private helper can participate in that declaration without becoming importable.
5. Follow the dependency's own references in its own package environment. A return to an active module is a dependency cycle. An already completed module is reused. Two aliases leading to one module do not create two module identities.

A member names a directory relative to the workspace. Separate components with `/`. For example, `"domain"` and `"domain/tickets"` can each name a package. A member path has one or more nonempty components. Absolute paths, drive prefixes, colons, backslashes, NUL characters, `.` and `..` components and a trailing slash are invalid. After resolving filesystem links the directory must remain strictly below the workspace directory and outside its reserved `.hapanta` cache. An outer workspace cannot list a member whose nearest `workspace.hap` belongs to a nested workspace.

Listing a directory neither includes its descendants nor grants them access to the parent. Each package keeps its own manifest. A consumer's qualified reference always uses `alias.module.member` regardless of directory depth.

## Published libraries

An optional `libraries` list in `workspace.hap` binds each external package name to one GitHub release asset. Access credentials belong to the fetch process and are never manifest fields. Every item has `name`, `release` and an optional `sha256`. A published library name has at least two components, for example `acme/openapi`. Separate components with `/`. Each consists of 1–100 ASCII letters, digits, hyphens, underscores or periods, excluding `.` and `..`. The full name has at most 200 characters. The release is the full HTTPS URL of a `.hlib` asset. The tag is an exact numeric `major.minor` or `major.minor.patch` with an optional leading `v`. Components are unsigned 32-bit decimal integers with no leading zeroes except zero itself. The tag `v1.5` requires archive version `1.5`. `1.5.0` is a different release. Ranges, moving aliases, branch URLs and automatic upgrades are invalid.

`hapanta fetch` resolves the direct libraries and their pinned dependencies. For a new asset it checks the published immutable release and verifies the asset URL, length, SHA-256 digest, package name and version. A declared digest is 64 lowercase hexadecimal digits and must match. Every occurrence of a library identity must agree on the exact URL and digest. A conflicting selection, a cycle between releases or a collision with a local package is an error.

Library builds validate each exposed module as an import. Each must contain a declaration shared with `⇐`. A top-level executable expression cannot appear in an exposed module. The source archive includes reachable local files, including private helpers within those files, and exact external release pins. Application entry points, development profiles and test selection are local project settings.

`workspace.lock` records the resulting graph as a sorted list of exact names, release URLs and digests. Only a successful fetch can update it. A workspace of local packages needs no lock. Ordinary compilation and inspection use the lock and verified local contents without network access. A missing, stale or damaged input is a diagnostic. `hapanta inspect-library FILE.hlib` lists the bundled sources, their visibility and the exact dependency pins without running library code.

## A complete workspace

Place the following five files under a common parent. The workspace names directories, the consumer names a package identity, and the source uses only the consumer's alias. The example uses different spellings for all three.

`workspace.hap`

```hapanta file workspace.hap
⟨members: "domain/geometry"‿"apps/yard"⟩
```

`domain/geometry/package.hap`

```hapanta file domain/geometry/package.hap
⟨name: "fields/planar", exposes: ["measure"]⟩
```

`domain/geometry/measure.hap`

```hapanta file domain/geometry/measure.hap
Scale width ← width × 100
Area rect ⇐ (Scale rect.width) × Scale rect.height
```

`apps/yard/package.hap`

```hapanta file apps/yard/package.hap
⟨name: "fields/yard", needs: ⟨geo: "fields/planar"⟩⟩
```

`apps/yard/tests.hap`

```hapanta file apps/yard/tests.hap
"Square centimetres" ⊨
    rect ← ⟨width: 2, height: 3⟩
    (geo.measure.Area rect) ≡ 60000
```

Running `hapanta test apps/yard/tests.hap` from the common parent checks the import and performs the test. The consumer finds the workspace above `apps`. It selects the package named `fields/planar` in `domain/geometry` under the local alias `geo`. The result uses both conversions to centimetres. Changing `geo.measure.Area` to `geo.measure.Scale` fails visibility. Removing `"measure"` from the exposure list makes even `Area` inaccessible externally. Changing the consumer's alias alone requires a corresponding edit only in consumer references.

## Initialization and selection

An imported module contributes shared declarations and the definitions they require. Import does not run its tests or automatically perform its exported `Main`. Imported module initialization must be free of performed effects. Put executable script expressions in the root. Hiding a performed request behind a private binding cannot turn it into a valid imported initializer.

An implementation may retain just the reachable definitions of an imported module, including the private dependencies, laws and applicable cases of a requested verb. It must preserve module identity, capture semantics and the resulting interface. Importing two members of a module that owns a seal must preserve the identity of that seal.

The scope of [argument checking](18-functions.md#when-argument-forms-are-checked) follows this selection. A reference to `here.report.Report` retains its body, including a branch never taken by the caller. A reference to an unrelated member alone can leave `Report` out of the selected program. Check `report.hap` as the root to check its own definitions. Resolving an import does not certify every body in a package.

A call through `std` follows the additional [edition and binding rules](27-editions.md). The code shipped as a native implementation of a library operation is outside the package extension mechanism. A user package cannot declare an arbitrary native import by choosing a similar module name.

The installed library has its own workspace. Packages in it resolve sibling modules through `here` and imports through aliases in `needs`. An exposed module may be available only to other packages in that workspace. Only the edition registry makes a name public under `std`. An application workspace cannot replace an installed dependency by declaring a package of the same name.
