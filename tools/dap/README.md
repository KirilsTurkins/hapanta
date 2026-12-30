# Hapanta debug adapter (DAP)

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Debug a saved Hapanta program with breakpoints, stepping and variable inspection. For diagnostics while editing, use the [language server](../lsp/README.md).

## Quick start

Configure your editor’s Debug Adapter Protocol client to start `hapanta dap` over standard input and output. Send a `launch` request with the following arguments, replacing the example path with a saved file or a package directory.

```json
{
  "program": "C:/projects/cart/main.hap",
  "stopOnEntry": true
}
```

The adapter compiles the program before the client configures breakpoints. With `stopOnEntry` enabled, inspect the first executable statement before continuing.

## Usage

### Launch options

| Argument | Meaning |
| --- | --- |
| `args` | Array of strings to pass to the program |
| `grants` | Array of launch slots such as `["argv"]` |
| `cwd` | Working directory, defaulting to the source file’s parent or the package directory |
| `stdin` | File to read as standard input. Without it, the program receives EOF immediately. |
| `noDebug` | Set to `true` to capture output from an ordinary build without checkpoints. |

Launch validation is shared with [`std.dev.debug.Prepare`](../../docs/library/catalog/execution.md#local-tool-transport). After a failed launch you can correct the request in the same session.

### Stepping and inspection

Save the source before a debug launch. You can stop at an executable line, step in, over and out of source equations, inspect the stack and expand local values. The variables pane separates locals from captured bindings. Watch a name, field path such as `cart.total`, or previewed array element such as `cart.items[1]`. Watches only look up values in the paused snapshot. They cannot run an expression. Program stdout and stderr appear as DAP output events.

The current debugger follows the main Hapanta thread at statement boundaries. A pause takes effect at the next checkpoint. Array previews show up to 64 cells per level. Breakpoints are unconditional. Choose a statement by source position or enter a function name such as `Double` or `arithmetic.Double`. A function breakpoint covers the first executable statement of each matching equation. If several breakpoints coincide, the adapter reports all their IDs in one stop. Clearing the function list leaves source breakpoints in place.

### Modules and locations

The modules view lists each source module with executable code. Every stack frame has a `moduleId`. To restrict a function breakpoint to a particular module, append a dot and the equation name to this ID. For example, `$file/ops.Double` targets `Double` in `ops.hap` of a standalone program.

`loadedSources` lists the files with executable statements in the current debug build. `breakpointLocations` and stack frames report UTF-16 ranges, respecting the client's line and column bases. The adapter accepts native paths and file URIs for source locations. A normal `noDebug` launch has no checkpoint map.

## Build and test

Run `build dap` with [the tool builder](../builder/README.md#quick-start) to rebuild `hapanta-dap` beside the compiler. Add that directory to `PATH` and run the [workspace tests](checks.hap) and [integration suite](tests/tests.hap) from the checkout root. Each case starts a fresh adapter. The [protocol case](tests/adapter.hap) deliberately reuses its adapter across failed launches, stepping, redirected input, argument quoting, shared breakpoints and termination. The [coordinates case](tests/coordinates.hap) checks file URIs, zero-based UTF-16 ranges, overloads and captured variables. The [modules case](tests/modules.hap) checks paging and qualified breakpoints across files.

The [workspace](workspace.hap) provides `test-stepping` for stepping, stack frames and source coordinates. Use `test-messages` for the client’s response and event checks. Both run without starting a debug session.

```sh
hapanta check tools/dap/workspace.hap
hapanta build tools/dap/workspace.hap --target test-stepping
hapanta test tools/dap/workspace.hap
hapanta test tools/dap/tests --profile integration --timings
hapanta test tools/dap/tests --profile integration --no-opt -- --only=coordinates
```

The integration command compiles all three cases once. Pass `-- --list` to discover cases or `-- --format=json` or `-- --format=junit` for machine-readable results. CTest runs the full suite once per compiler mode. The integration profile creates and removes the scratch directory. On failure the client includes up to 4 KiB of recent fixture traffic.

The [entry point](main.hap) starts the adapter with the [workspace grants](workspace.hap) and [standard framing](../../docs/library/guides/development/tools.md#editor-protocols-and-source-trees). Follow [execution requests](protocol/execution.hap) and [stop events](protocol/events.hap) through the session. The [site index](locations/sites.hap) maps [compiler checkpoints](../../docs/implementation/analysis.md#debug-checkpoints) to source locations. [Breakpoints](locations/breakpoints.hap) select those sites, and the adapter exposes [stack frames](inspection/stack.hap) and [variables](inspection/variables.hap) while paused.
