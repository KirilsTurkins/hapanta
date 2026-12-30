# Hapanta tool builder

[All tools](../README.md) · [Build the compiler](../../docs/implementation/testing.md#build-the-compiler) · [Commands](#commands)

Use the compiler from **this checkout** to build the four companion programs or to check and test the Hapanta projects under `tools/`. The builder is itself a [workspace](workspace.hap). Run these commands from the repository root.

## Quick start

For a single workspace, the ordinary Hapanta commands work directly.

```sh
hapanta verify tools/formatter/workspace.hap --jobs 2
hapanta check tools/formatter/workspace.hap
hapanta test tools/formatter/workspace.hap
hapanta build tools/formatter/workspace.hap --list
hapanta build tools/formatter/workspace.hap --target check-layout --plan
hapanta build tools/formatter/workspace.hap --target check-layout --jobs 2
hapanta build tools/formatter/workspace.hap --target check-formatting --allow-run
hapanta build tools/formatter --resource toolVersion=VERSION.txt -o build/fmt-preview
```

`verify` checks, tests and builds the workspace with local output under `.hapanta/build`. A repeat build reuses matching artifacts. Use `--list` to discover project tasks and `--plan` to review the selected packages. The [formatter workspace](../formatter/workspace.hap) shows two kinds of tasks. `check-layout` checks the spacing rules independently. `check-formatting` runs the formatter on its own sources in read-only mode. Executing a run task requires `--allow-run`.

Use the builder for a group of tools. Give it a named compiler grant with the checkout as the child’s working directory. Supply the same absolute compiler path after `--` to locate its companions. **Build replaces the selected programs beside that compiler.** Use a local development build.

### PowerShell

These commands use the Visual Studio release preset. Adjust the compiler path for your build directory.

```powershell
$root = (Get-Location).Path
$hap = (Resolve-Path build/local/Release/hapanta.exe).Path
$bin = Split-Path -Parent $hap
$builder = @('run', 'tools/builder', '--grant', "spawn=set|compiler|$hap|$root")
& $hap @builder -- $hap build
& $hap @builder -- $hap verify
& $hap @builder -- $hap test
& $hap @builder --grant "files=manage:$bin" -- $hap cli
```

### Linux and macOS

These commands use a single-configuration release build.

```sh
root=$(pwd -P)
bin="$root/build/local"
hap="$bin/hapanta"
compiler="spawn=set|compiler|$hap|$root"
"$hap" run tools/builder --grant "$compiler" -- "$hap" build
"$hap" run tools/builder --grant "$compiler" -- "$hap" verify
"$hap" run tools/builder --grant "$compiler" -- "$hap" test
"$hap" run tools/builder --grant "$compiler" --grant "files=manage:$bin" -- "$hap" cli
```

## Commands

| Command | What it runs |
| --- | --- |
| `--version` | Read [the checkout release number](../README.md#check-tool-versions) with `--grant files=read:.`. Omit the compiler argument. |
| `build [projects...]` | `hapanta build` for `formatter`, `linter`, `lsp` and `dap` with the checkout’s [version resource](../../VERSION.txt). |
| `check [projects...]` | `hapanta check` on each selected workspace, including library members. |
| `test [projects...]` | Run the selected workspaces with the `release` and `dev` test profiles, using two jobs per workspace. |
| `verify [projects...]` | `hapanta verify` for each selected workspace. The publisher uses its [portable target](../publisher/README.md#build-and-test) on Linux and macOS. |
| `cli [projects...]` | The formatter and linter command suites, LSP and DAP integration profiles and publisher rejection cases. Build the selected companions first. |
| `edition STAGE [FONT_DIRECTORY]` | Verify a [private copy](../../cmake/Publisher.cmake) containing `VERSION.txt` and `docs/specification/`. The publisher writes to `STAGE/output/`. A supplied font directory needs a matching `files=read:` grant. |

Append project names to narrow a command, for example `test releaser publisher` or `build formatter linter`. The [project list](plan/targets.hap) includes `accounts`, `builder`, `installer`, `publisher`, `releaser` and `starters` for checks, tests and verification. Selecting `starters` includes the CLI, desktop and backend workspaces. Selecting `installer` includes the [Field Notes example](../installer/sample/README.md). The builder uses the example’s `package` target to test and pack the release, then runs the development tests. The [benchmarker](../benchmarker/README.md) has its own workflow.

The formatter, linter and publisher suites create isolated directories beside the compiler with `std.io.fs.WithTempDirectory`. Formatter and linter child processes start there, so testing `fmt -w .` leaves the checkout untouched. The [publisher tests](../publisher/tests/rejections.hap) compile one [fixture](../publisher/tests/invalid.hap) in that temporary directory and run each malformed input in a separate process. The LSP and DAP suites use the compiler’s integration profile. They need no extra file grant when selected alone.

## Project structure

- [command.hap](command.hap) uses `std.app.cli.Group` to validate arguments and generate help. [main.hap](main.hap) checks grants. Run `hapanta run tools/builder -- --help` without any extra grants.
- [Targets](plan/targets.hap), [commands](plan/commands.hap), [integration tests](plan/integration.hap) and [publication fonts](plan/edition.hap) turn inputs into argument vectors. [Unit tests](tests.hap) exercise these decisions without launching a process.
- The [runner](runner/compiler.hap) selects [isolated tests](runner/integration.hap) and [process handling](runner/process.hap) uses `std.app.process.Run` to launch the granted compiler, forward both output streams and stop at the first failed command.

Run `hapanta test tools/builder/workspace.hap` to check the builder itself. For a smaller example, `hapanta build tools/builder/workspace.hap --target check-plans` checks just the selection and argument logic. Use `--target preview-help --allow-run` to see the command list. The [native build](../../cmake/Tools.cmake) invokes the same builder after compiling the first compiler and staging its standard library.
