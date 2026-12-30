# Library editions and entry points

A language revision specifies the source rules. A **library edition** selects a set of public definitions available under `std`. A **host profile** supplies implementations of interactions such as clocks, files and task scheduling. These choices affect different parts of execution. A module being present in an edition does not imply a particular capability has been supplied at launch.

## Selecting an edition

The installed toolchain supplies one standard library for the complete build. Standalone files, workspace packages and imported libraries see the same public definitions. Record the compiler distribution when reproducing a build. The application release records the trusted standard library identity once. The native finalizer checks that identity before accepting the graph.

A trial mark in an inventory describes the stability of the interface. It is omitted in source. A program relying on a trial contract should identify its distribution as well as the edition. The compiler's `standard` listing and `source` lookup expose the installed definitions. The inventory can change independently of the language grammar.

## Resolving a library reference

Resolve the complete module path in the toolchain's standard library. For example, `std.array.Windows` names a member of `std.array`, and `std.http.cookie.Parse` names a member of `std.http.cookie`. Check accessibility and the requested valence, locate the installed source and retain its required definitions. The [module rules](06-modules.md) govern sharing and local helpers. A user package cannot claim the reserved `std` alias.

A source equation and a provider-backed definition have the same invocation rules at the public boundary. The interface includes the parameter order, cell axes, permitted element forms, result tags and any requirements on capabilities. An implementation that specializes an operation must preserve these properties and its observable faults. The source of a library definition can call implementation services that are unavailable as ordinary imports.

```hapanta
"A library operation contributes ordinary array cells" ⊨
    blocks ← 2 std.array.Windows 10‿11‿12‿13
    blocks ≡ [10‿11 ⋄ 11‿12 ⋄ 12‿13]
    (+/@1 blocks) ≡ 21‿23‿25
    (∷ 4 std.array.Windows 1‿2) ≡ ℤ[0,4]
```

The result here has positional axes for the window start and the position within the window. It can be consumed by an ordinary [axis reduction](21-reduction.md). A short input still determines the second extent.

## Scripts, applications and tests

The entry module determines the execution mode. A source script can directly perform requests at top level. An application entry is a **shared monadic request** named `Main` in the selected root. The launcher evaluates root declarations and script expressions, supplies a launch record, applies the builder and performs its request. Supplying a dyadic `Main` as the entry is an error. A private or pure definition of that name does not declare this application entry.

A directory invocation selects the project entry or test module according to the [manifest](06-modules.md#manifest-language). Importing an application module does not automatically launch its `Main`. Test mode executes the selected [test declarations](26-error-handling.md#test-declarations) without automatically invoking the application entry. Top-level actions in the selected script are distinct from the body of `Main`.

```hapanta run
⍝ ready
⎕ Main env ⇐
    env ≢ ⟨⟩ : ⟨status: 2, diagnostic: "unexpected fields"⟩
    ⟨status: 0, help: "ready\n"⟩
```

As a standalone file run without grants or resources, this entry receives `⟨⟩` and writes one line. The first comment records the expected output. The same source used with additional launch fields takes the diagnostic branch.

## Bundled resources

An application may declare `resources: ⟨icon: "resources/app-icon.svg"⟩` in `package.hap`. A directory run, build or pack includes each named file as if supplied by `--resource`. Names must be unique across both sources. Paths are relative to the application package and cannot traverse parent directories or symbolic links. The bytes are available at `env.resources.icon`. Tests can pass fixture data directly.

The native driver accepts repeated `--resource NAME=FILE` options for an application. It resolves each path from the invoking process's working directory and reads the file at compilation. The first equals sign separates the name and path. Each name must be a distinct, nonempty [record field name](11-records.md), so a name cannot contain a period. A missing file, unreadable file or duplicate name fails the build.

With one or more resources, the launch record has a `resources` field. Its value is a record mapping each name to a rank-one `u8` vector. The bytes retain their original order, including zero bytes and line endings. An empty file yields an empty vector. For example, `--resource settings=resources/application.properties` supplies `env.resources.settings` to `Main env`. Decoding and validation belong to the application.

The executable carries the data. Reading it requires no file grant. Editing or removing the input after compilation leaves the executable unchanged. The field is absent when no resource is supplied. Resources require an exported request entry and are unavailable to test builds and kernel exports.

## Launch capabilities

The host adds one field to the launch record for each granted slot. The grant's configuration determines the supplied value. With no grants or resources the record is `⟨⟩`. Passing grants to a program without an exported request entry is an error. A project development profile can select default slots for a directory launch. An explicit setting can override its corresponding slot. Direct file execution does not load those project defaults.

| Slot | Example of the supplied value |
| --- | --- |
| `argv` | Positional vector of text arguments after the program argument separator |
| `clock` | Wall-clock capability accepted by `std.time.Now` |
| `timer` | Monotonic timer for durations and scoped deadlines |
| `files` | File access constrained by a configured root and mode |
| `database` | Database port for the selected provider and address |

A builder accepting one kind of clock need not accept another. A missing slot is a missing field under [record access](11-records.md). Where a slot is optional, a program can probe for its presence or accept a smaller port supplied by its caller. The console operations and `std.app.process.Arguments` use the process's own standard handles and argument list directly. A launch record specifies the language-level interface. Operating system permissions on the process still apply.

## Process completion

The Windows host interprets the concrete reply from `Main` after performance. An ordinary script expression that merely computes an integer does not set the process status.

| Reply | Host observation |
| --- | --- |
| One `ℤ` from zero through 255 | Use it as the process exit status |
| A record with `status` | Check that field as the status. Write optional text `help` to standard output and show optional `diagnostic` on standard error. |
| `⟨⟩` or a reply containing `stopped`, `closed` or `completed` without `status` | Successful completion |
| Other reply | Report unsuccessful completion, including the tag for a single-field alternative, and use status one |

An explicitly supplied invalid status violates the host contract. It cannot be reduced modulo 256. A request result that represents a handled failure can be converted to a deliberate status and diagnostic in the entry body. An uncaught fault instead follows the [fault rules](26-error-handling.md).

```hapanta fault
⍝ Main status outside 0 through 255
⎕ Main _ ⇐ 256
```
