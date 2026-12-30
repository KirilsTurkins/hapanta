# Hapanta language server (LSP)

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Get diagnostics, completions and navigation as you edit Hapanta source. Use the [TextMate grammar](../textmate/README.md) for syntax highlighting and the [debug adapter](../dap/README.md) for breakpoints and stepping.

## Quick start

Configure your editor’s Language Server Protocol client with the following settings.

| Setting | Value |
| --- | --- |
| Executable | Full path to `hapanta` |
| Argument | `lsp` |
| Transport | Standard input and output (stdio) |
| Files | `.hap` with language ID `hapanta` |
| Position encoding | UTF-16 |

Open a Hapanta source file and hover over a glyph to check the connection.

## Usage

### Documents and dependencies

The server analyzes unsaved buffers in their package context and publishes diagnostics with the source version and compiler phase. When you change a helper, the server checks that helper and its open importers together.

The language server reads locked dependencies offline. A client can call `hapanta workspace DIRECTORY --json` to discover declarations and `hapanta fetch DIRECTORY --locked --json` to restore the committed set. Use `hapanta fetch DIRECTORY --json` when accepting a changed release list. A workspace report includes local package names, directories, aliases, exposed modules and declared application and test entries. Watch `workspace.lock` and the reported dependency files. Recheck affected files after the restore. See [library builds](../../docs/guides/packages.md#dependency-and-release-rules).

### Navigation and hover

The server provides completion, hover, definitions, references, document highlights, call hierarchy, folding, document symbols and semantic tokens. Completion prefers the innermost visible declaration. A reference follows the compiler's binding, including captures and overloads. A record field and a local with the same spelling stay distinct. Reference search covers open documents and can include a known declaration in a closed dependency. It does not scan unopened callers.

Use **Show Call Hierarchy** on an equation to follow direct incoming and outgoing calls in open documents. Each caller lists the places where it uses the selected equation, including recursive calls. Passing a function to another function as data creates a reference only. The [compiler report](../../docs/implementation/analysis.md#call-hierarchy) explains how overloads and indirect calls are handled.

Hover a glyph to see its reading, Unicode values and a source example from the [glyph index](../../docs/specification/30-glyphs.md). For a byte literal such as `b"ab"`, either quote gives help. The prefix and contents stay clear of quote hovers. Hover shows comments above a declaration or an introductory comment block at the start of a module. In `std.ui.Run`, hover `ui` for the module introduction or `Run` for the member documentation. [Comment conventions](../../docs/conventions.md#documentation-comments)

## Build and test

Run `build lsp` with [the tool builder](../builder/README.md#quick-start) to rebuild `hapanta-lsp` beside the compiler. Add that directory to `PATH` and run the [workspace tests](checks.hap) and [integration suite](tests/tests.hap) from the checkout root.

The [workspace](workspace.hap) offers two focused targets. `test-documents` exercises document changes and request handling. `test-jsonrpc` checks the editor client’s response and notification handling. Both run without starting a server.

```sh
hapanta check tools/lsp/workspace.hap
hapanta build tools/lsp/workspace.hap --target test-documents
hapanta test tools/lsp/workspace.hap
hapanta test tools/lsp/tests --profile integration --timings
hapanta test tools/lsp/tests --profile integration --no-opt -- --only=hierarchy
```

The [suite](tests/tests.hap) compiles once per invocation. Pass `-- --list` to discover scenarios, `-- --only=protocol` to isolate the editor session or `-- --format=junit` for machine-readable output. CTest runs the full suite once per compiler mode.

The [test client](tests/peer/wire.hap) uses `std.dev.peer.Run` to launch `hapanta lsp` and queue replies by request ID or diagnostics URI. Each scenario collects named, timed checks. On failure it includes up to 4 KiB of recent traffic from the generated fixtures. [Editor sessions](tests/session.hap) cover diagnostics, incremental edits, [navigation](tests/navigation.hap) and desktop grants. [Call hierarchy tests](tests/calls.hap) send prepared items back to the server. [Glyph tests](tests/glyphs.hap) probe every constituent in the compiler's published examples. The integration profile creates a temporary directory per invocation. Each selected scenario starts a separate server process.

[The entry point](main.hap) starts a JSON-RPC session with the [workspace grants](workspace.hap). The [request handler](protocol/requests.hap) dispatches queries. The [document buffer](documents/buffer.hap) tracks edits and [diagnostics](protocol/diagnostics.hap) sends snapshots to the compiler through the `analysis` grant. [Completion](features/completion.hap), [navigation](features/navigation.hap) and [call hierarchy](features/hierarchy.hap) share the [compiler's analysis](../../docs/implementation/analysis.md) and [standard document coordinates](../../docs/library/guides/development/tools.md#editor-protocols-and-source-trees).
