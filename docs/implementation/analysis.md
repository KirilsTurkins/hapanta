# Source analysis and debug checkpoints

[Compiler architecture](README.md) · [Language server](../../tools/lsp/README.md) · [Debug adapter](../../tools/dap/README.md)

A source query answers questions about text, including a buffer that has never been saved. A checkpoint answers questions about a particular compiled program. A source change can move a binding or invalidate a breakpoint. Never carry a raw symbol index, site number or variable handle from one of these contexts into another.

| Tool | Compiler interface | What identifies a result | Build target |
| --- | --- | --- | --- |
| [Language server](../../tools/lsp/main.hap) | [`hap_analysis`](../../compiler/analysis/document.hpp), through `inspect --batch` | A binding within one consistent set of open and saved files | `lsp` |
| [Debug adapter](../../tools/dap/main.hap) | [`hap_pipeline`](../../compiler/pipeline/compile.hpp), through `build --debug --debug-map` and the [checkpoint channel](../../common/checkpoint.hpp) | A numbered site within one native build, plus a frame in the current pause | `dap` |
| [Linter](../../tools/linter/main.hap) | [`hap_analysis`](../../compiler/analysis/document.hpp), through a one-root batch | A declaration or use in the file being checked | `lint` |

Keep request handling in the relevant Hapanta tool. The [standard library](../library/guides/development/tools.md#editor-protocols-and-source-trees) handles framing, JSON and coordinate conversion. A compiler feature that changes the meaning of a name belongs in the [frontend](../../compiler/semantics/frontend.hpp). Expose the resulting fact to source queries through the observer. A feature that changes which statements can pause belongs with [checkpoint emission](../../compiler/semantics/lower.cpp) and [verification](../../compiler/ir/verify.cpp).

## Source report

`hapanta inspect FILE` writes one UTF-8 JSON object to stdout. For example, from a configured checkout in PowerShell, inspect a small program and look up the declarations and reads of a binding.

```powershell
$source = "tools/benchmarker/suites/macro/marketplace/marketplace.hap"
$report = hapanta inspect $source | ConvertFrom-Json
$report.diagnostics
$local = $report.symbols | Where-Object { $_.file -eq $report.file } | Select-Object -First 1
$report.references | Where-Object { $_.key -eq $local.binding }
```

An inspection does not execute the program, link it, or select CPU instructions. A successful process exit means the report was written. Read `diagnostics` to find source errors. Use `hapanta check` for a strict acceptance check. A missing root, invalid request or failed output stream is a command failure.

| Field in schema 1 | Meaning |
| --- | --- |
| `schema`, `file` | The numeric report version and resolved path of the root. |
| `tokens` | Physical tokens of the root, including comments. `name` gives the spelling of an identifier or glyph. `kind` is lexical. `semanticKind` and `modifiers` incorporate binding information. |
| `symbols` | Declarations, including parameters, dimensions, imported public names and known development grants. Each has a `role`, `file`, selection, full statement range, `signature`, `documentation` and `binding`. |
| `references` | One row per identified occurrence in the root. Join `key` to `symbols[].binding`. `declaration` distinguishes a definition from a read. |
| `calls` | Direct named calls within equations, in source order. `caller` and `callee` are binding keys. The position and spelling widths select the called name. `valence` is 1 or 2. |
| `aliases` | Visible module paths and qualified members paired with a binding key when its source is available. An empty key still permits completion. |
| `forms` | Built-in form names from the [literal definitions](../../common/literal.hpp). |
| `glyphs`, `glyphSource` | Readings, Unicode values, code examples and attribution for the glyphs in this file. Match a token's nonempty `glyph` field with `spelling`. |
| `dependencies` | Other file paths consulted, including missing imports and probed manifests. Opening or closing one of these buffers can change this report. |
| `diagnostics` | Source file, position, width, message and stage. Stages are `syntax`, `resolution` and `checking`. |

A symbol's `type`, `form`, `effect` and `shape` carry facts established by the checker. A known scalar shape has `knownShape` true and an empty shape string. Unknown shape has `knownShape` false. An empty type string means no type was established. Inspection can return partial results, particularly after a failed import or a check that stopped at an erroneous expression.

A binding key is opaque. It identifies the same declaration from a caller and from the defining module in a consistent snapshot. Multiple equations for an overload group share a binding. A separate local declaration gets a fresh identity even when both names denote the same runtime value. The `symbols[].key` field is empty for private names. Use `binding` to include those names.

`hapanta inspect --language` reports the language `version` as text, the JSON `schema` as an integer, and the glyphs, forms, token types and modifiers. An installed language server uses the same release string for `serverInfo.version` on initialization. A document’s edit version is independent. [CMake](../../cmake/Glyphs.cmake) extracts the readings and examples from the [glyph index](../specification/30-glyphs.md) when configuring the compiler. Editing that chapter triggers regeneration. An installed compiler works without the book. The [Go test](../../compiler/tests/app/language_test.go) checks the compiled entries against the published chapter.

### Coordinates

Internal [positions](../../compiler/syntax/source.hpp) count lines, Unicode scalars and UTF-16 code units starting at one. Both public formats use an exclusive end. The lexer consumes an initial UTF-8 byte order mark. The language server accounts for it when a client includes that character in its buffer.

| Format | Origin | Column units |
| --- | --- | --- |
| Source report | Zero | `column` and `width` count scalars. `utf16Column` and `utf16Width` count UTF-16 units on tokens, selections and references. |
| Statement range in a report | Zero | `startLine` and `endLine` are paired with `startColumn` and `endColumn` or `startUtf16` and `endUtf16`. The scope's line interval is `[from, until)`. |
| Debug map | One | `line`, `column`, `endLine` and `endColumn` use UTF-16. The adapter adjusts the origin for the client. |

A token's `glyph` names the entry used for help. When it is nonempty, `glyphOffset` gives the position of the mark within the token. This offset is zero except for byte literals, where the opening quote follows `b` at offset one. When `glyphAtEnd` is true, the last character is also a delimiter. Use `utf16Column + utf16Width - 1` for its UTF-16 position, even after a character such as `🚀`. The [hover test](../../tools/lsp/tests/glyphs.hap) checks the range of every glyph in the index, including both parts of paired entries.

The lexical kinds, in order from zero, are variable, function, keyword, comment, string, number and operator. The semantic classification additionally uses 7 for a parameter or dimension, 8 for a built-in type, 9 for a module and 10 for a grant. Modifier bits 1, 2 and 4 represent declaration, read-only and default library. The [LSP legend](../../tools/lsp/main.hap) uses the same order.

## Application resources

`hapanta inspect --resources DIRECTORY` reads the [package manifest](../../compiler/workspace/project.cpp) and prints a JSON object mapping resource names to package-relative paths. It validates the files without running the application or loading its development profile. A package without resources returns `{}`.

For example, `hapanta inspect --resources tools/installer/sample` prints `{"installer":"resources/installer.json"}` for [Field Notes](../../tools/installer/sample/package.hap).

## Batch input

`hapanta inspect --batch SNAPSHOT` accepts a binary request and writes a JSON array with one report per root in input order. The [Hapanta encoder](../../library/packages/development/protocols/analysis.hap) and [compiler reader](../../common/source_snapshot.hpp) use decimal ASCII counts terminated by one LF byte. A field consists of a byte count and exactly that many bytes, with no trailing separator.

1. Write the number of roots, then one UTF-8 path field per root.
2. Follow with pairs of UTF-8 path and UTF-8 source fields until end of file. A source may be empty. Each normalized path may occur in only one pair. The driver reads all requested roots before writing the opening bracket. A missing root fails the batch with an error on stderr and leaves stdout empty.
3. Use absolute paths to preserve package context across working directories. A supplied file shadows its disk contents for the request. Other files are read on demand.

The limit is 512 roots, 512 overlays, 32,768 bytes per path, 8 MiB per body and 32 MiB of fields in total. The [Go fixture](../../compiler/tests/app/inspection_test.go) demonstrates framing and missing-file handling.

External imports use the same locked graph as compilation. The query tracks `workspace.hap`, `workspace.lock`, the cached archive, its package records and the source files it reads. An IDE can discover the declarations with `hapanta workspace DIRECTORY --json` and restore them explicitly with `hapanta fetch DIRECTORY --locked --json`. After a successful restore, invalidate affected queries. See [the build guide](../guides/packages.md#dependency-and-release-rules).

The [language server](../../tools/lsp/protocol/diagnostics.hap) batches an edited document with its [open importers](../../tools/lsp/documents/overlays.hap), keeping their individual versions. It tracks dependencies separately even when several roots read the same cached module. The [reference provider](../../tools/lsp/features/navigation.hap) searches open documents and can include a declaration from a closed dependency. The client controls inclusion of declarations through the [LSP reference request](https://raw.githubusercontent.com/microsoft/language-server-protocol/gh-pages/_specifications/lsp/3.17/language/references.md).

### Working on the standard library

The language server and linter can inspect a library module directly in a source checkout. Below `library/packages`, the [catalog reader](../../compiler/workspace/catalog.cpp) compares the package-local `public.def` files of the compiled edition and `common/providers.def` with the compiler's staged copies. The check sees the same open documents as resolution. Rebuild the compiler after changing a declaration. The compiler derives the checkout location from the requested path.

The compiler and language server share a catalog of immediate children. Completing `std.` shows only the first level. Completing `std.http.` adds its child modules to the operations defined by HTTP itself. Browsing a namespace does not import each child. On a failed lookup, a source stem can suggest a public spelling when the catalog contains that exact member. Suggestions never introduce aliases or change resolution.

Each matching root resolves against its own tree. The workspace member list, package manifests, private `here` imports, declared dependency aliases and standard definitions participate in the same snapshot as the root. Only public standard modules can refer to native providers. An [inspection test](../../compiler/tests/app/library_inspection_test.go) checks that edits to a checkout helper stay separate from the installed copy in a mixed batch.

Application checks and builds always use the installed library. Run `hapanta check std.dev.analysis` after rebuilding to check the installed public module.

### Call hierarchy

Reference and call ranges use the spelling as written at the call site. The binding key still identifies the declaration. For example, the module segment in `std.dev.frames.Send` spans the six letters of `frames` even though its source is `devframes.hap`. A placement mark in `▦ Twice x∷i32 ⇐ x + x` belongs to the displayed signature. The declaration range starts at `Twice`. A [tooling test](../../compiler/tests/app/device_test.go) checks the marked signature, a call within `▦(…)` and the debugger's host-side checkpoints.

The compiler follows a direct call from its enclosing equation to the identity of the called name. Two calls on the same line retain separate positions. A nested equation owns its own calls, and a recursive call can lead back to the same binding. Storing a verb in a record creates a reference without a call. Top-level expressions, dynamic targets and applications through derived verbs have no direct equation edge.

The [LSP hierarchy provider](../../tools/lsp/features/hierarchy.hap) groups call sites by binding and returns the ranges in the caller, following the [call hierarchy protocol](https://raw.githubusercontent.com/microsoft/language-server-protocol/gh-pages/_specifications/lsp/3.17/language/callHierarchy.md). It can navigate to a closed dependency using a declaration from a report. A module's own outgoing calls are available when its document is open. The graph describes the source before inlining and other optimization passes.

## C++ boundaries

- `hap_terms` provides the shared [operator vocabulary](../../compiler/hir/terms.hpp), locations and immutable expressions. Releases use sites and bound identifiers without retaining a token stream.
- `hap_syntax` owns tokenization and parsing. The inspection path also keeps comments and statement boundaries. It discards malformed statements, resumes at a subsequent heading and limits syntax diagnostics to 64 per root. Ordinary parsing still fails on invalid syntax.
- `hap_catalog` builds the [public and private indexes](../../common/standard.cpp) from the two registries in one translation unit. Workspace resolution, semantic checks and code generation read the same immutable entries. Adding a registry row recompiles the index once on the compiler side. The [runtime exports](runtime.md) check their own modes separately. The [dependency audit](../../library/tests/hosts/dependencies.hap) checks the catalog archive itself and the libraries that each application imports.
- `hap_workspace` depends on `hap_syntax`, `hap_catalog`, the checked HIR binder and `hap_artifact` for archive reading and digest checks. The [manifest reader](../../compiler/workspace/manifest.cpp) validates literal records. The [project reader](../../compiler/workspace/project.cpp) selects entry modules, tests and development settings. The [resolver](../../compiler/workspace/packages.cpp) returns a dependency-ordered sequence of [source units](../../compiler/syntax/unit.hpp). Each unit carries its parsed statements, module identity, resolved aliases and file path. The [workspace test](../../compiler/tests/workspace.cpp) exercises the resolver without linking the machine backend.
- [Import reachability](../../compiler/workspace/reachability.cpp) groups each name’s laws and equations in source order. A worklist starts from the requested exports and visits each needed statement once. Its local names follow lexical scope and declaration order. An initializer can read the outer name, an equation can call itself and its arguments stay local. The native binding report uses the same module reads. For example, a callback called `Run` in a fixture no longer pulls in a separate test runner of the same name.
- [Snapshot inputs](../../compiler/workspace/snapshot.hpp) are shared by all roots in a batch. A `Snapshot` holds the open text and cached files. An individual `Query` records the paths it used. The [package graph](../../compiler/workspace/session.cpp) keeps the last verified workspace for roots in the same batch. Reuse adds its manifest, lock and archive paths to each report. It excludes other roots' source imports and completion requests. A package opened directly outside the member list has a separate view. The next batch verifies the dependencies again. The resolver can prune a copy of the statement list for each root. The [expression trees](../../compiler/syntax/tree.hpp) inside those statements are shared and read-only, so a change to one root's imports cannot rewrite another root's syntax. Imported sources and manifests always use strict parsing. An incomplete prefix such as `here.helper.` can request a public interface without adding an executable dependency. The resolver applies the same release lock, module visibility and package directory rules.
- The [frontend](../../compiler/semantics/frontend.hpp) emits optional declaration and read events as it resolves names. The observer copies the facts it needs before lowering releases its scopes. Inspection disables optimization. The frontend links `hap_specialization` for equation-local recognition during normal compilation. Whole-program transformations live in `hap_transform` and are selected separately by the native pipeline.
- `hap_analysis` owns the [document model](../../compiler/analysis/document.hpp). Call `analysis::inspect(path, standard, snapshot)` with the installed standard directory. `Document::line_at` locates a row of physical tokens. `Document::token_at` and `Document::reference` take the exact one-based scalar start of a token. The lexer must finish reading a comment before it can supply a declaration's documentation. `Document::definitions` returns matching declarations in source order. The document owns its data after the snapshot is destroyed.
- The [driver](../../compiler/driver/analysis_json.cpp) handles JSON. The [native API test](../../compiler/tests/analysis.cpp) links `hap_analysis` directly without the command driver, whole-program optimizer, linker or x64 backend.

## Tool capabilities

The [input port](../../runtime/standard/application/tool_port.cpp) reads the shared byte stream. Its [inspection adapter](../../runtime/standard/application/inspection.cpp) stages a bounded batch from Hapanta and launches the compiler beside the tool, preserving the caller's working directory. A source-only port has no child process slot. The [supervisor](../../runtime/standard/application/supervision.cpp) owns the debuggee, its output streams and the checkpoint channel. It also handles a run with debugging disabled.

The language server and linter request `analysis` and use [`std.dev.analysis`](../../library/packages/development/protocols/analysis.hap). The debug adapter requests `debug` and uses [`std.dev.debug`](../../library/packages/development/protocols/debug.hap). Each tool passes its own `Receive` operation into the shared wire loop. The [grant test](../../compiler/tests/app/protocols_test.go) checks that neither port can consume input or perform operations through the other module. A client that needs both capabilities must request each explicitly.

## Debug checkpoints

A `build --debug --debug-map PATH` request generates an unoptimized local program and a JSON array of executable statements. [Hardware Adaptive Compilation](host.md) still checks the local target. A normal optimized build emits no source checkpoints. Standard library implementation modules are skipped when emitting user checkpoints.

The driver checks for collisions with source and output files before staging the program. It writes the map in a temporary directory on its destination volume. Each finished file is published by rename. Renaming a set of files is not atomic, so a failed command can leave some completed outputs.

The [IR checkpoint table](../../compiler/ir/debug.hpp) records the source range with each runtime call. The [verifier](../../compiler/ir/verify.cpp) checks that the function and arguments match the table and that each site occurs exactly once. Executable statements in one equation must agree on the file, module and declaration. The top-level initializer can cover multiple files. The [map writer](../../compiler/driver/checkpoints.cpp) sorts by file and source position. The runtime sends the original one-based `site` value, independent of the order in the file.

Each row contains `site`, `file`, `module`, `name`, the statement range, `declarationLine`, `declarationColumn` and `entry`. The declaration points to the owning equation name, or uses zeroes outside one. The first executable statement of each equation has `entry` true. For a one-line equation the executable range starts at the expression. A range includes closing delimiters and excludes the trailing comment.

The [debug adapter](../../tools/dap/main.hap) joins line and function requests to site numbers. Its [module view](../../tools/dap/locations/sites.hap) maps each frame's site to a module ID. A fully qualified breakpoint can distinguish two packages whose files have identical stems. It retains all matching IDs when two requests name the same site. A pause uses the next checkpoint of the main Hapanta thread. [Snapshots](../../runtime/core/debug.cpp) distinguish locals and captures and limit previews to five levels, 64 array cells per level and 1,600 values across frames. Variable handles expire on resume. A watch reads an existing preview, without invoking user code. The adapter reports supported operations on initialization using the [DAP protocol](https://raw.githubusercontent.com/microsoft/debug-adapter-protocol/main/debugAdapterProtocol.json).

## Verification

Run the following checks after configuring a Windows build with testing enabled. The native tests exercise the model and reject malformed checkpoint tables. Hapanta tests drive the language server through stdio. Go tests drive the built compiler and debug adapter. The [tool source checks](../../compiler/tests/app/tool_sources_test.go) inspect the actual LSP, DAP and shared packages in one snapshot. They check the spelling and UTF-16 position of every reference, match imported signatures and comments to their declarations, check direct calls against their bindings and compare equation locations with the two compiled debug maps. The [LSP session test](../../tools/lsp/tests/session.hap) matches the semantic token legend advertised at initialization against both ordered tables in `hapanta inspect --language`.

```powershell
cmake --build --preset verify --target workspace_tests analysis_tests pipeline_tests invariant_tests syntax_tests protocol_tools
ctest --preset verify -R "^(syntax|invariants|compiler[.]pipeline|source[.].*|protocol[.]grants|debug[.].*|lsp[.].*|dap[.].*)$"
```
