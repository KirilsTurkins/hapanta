# Hapanta tools

[Hapanta](../README.md) · [Documentation](../docs/README.md) · [Build and run](../README.md#build-and-run)

Choose a tool by the task you want to complete. Each guide includes a first command, usage details and tests.

## Check tool versions

The compiler and its tools share the release number in [VERSION.txt](../VERSION.txt). For Hapanta 1 the compiler prints `Hapanta 1` followed by the target. The selected tools print `Hapanta 1`.

```sh
hapanta --version
hapanta fmt --version
hapanta lint --version
hapanta lsp --version
hapanta dap --version
```

`hapanta new --version` and `hapanta account --version` identify the bundled commands. To check the tools developed in this checkout, run these from its root.

```sh
hapanta run tools/builder --grant files=read:. -- --version
hapanta run tools/publisher/portable --grant argv --grant stdout --grant files=read:. -- --version
hapanta run tools/benchmarker -- --version
hapanta run tools/releaser -- --version
hapanta run common/support --grant argv --grant files=read:. -- --version
hapanta run tools/installer --grant files=read:. -- --version
node tools/textmate/bundle.js --version
```

These checks exit before starting a session, changing files or measuring a workload. For a direct source run, supply the version resource that the tool builder and installer embed, for example `hapanta run tools/formatter --resource toolVersion=VERSION.txt -- --version`. The companions, account manager and starter generator use [`std.app.cli.Version`](../docs/library/catalog/formats.md#command-applications). Without that resource, `--version` reports how to supply it. An unrelated `VERSION.txt` in the working directory cannot change an installed tool’s version. On Windows, `provision.exe --version` and `hapanta-finalize.exe --version` identify the support tools. Use `App.exe --hapanta --version` for the [launcher](launcher/README.md). Plain `App.exe --version` belongs to the application.

## Write and debug code

| Tool | Use it to | Command |
| --- | --- | --- |
| [Project starters](starters/README.md) | Choose a template for a new project | `hapanta new --list` |
| [Formatter](formatter/README.md) | Preview blank-line changes before writing them | `hapanta fmt .` |
| [Linter](linter/README.md) | Find unused names, shadowed bindings and layout issues | `hapanta lint .` |
| [TextMate grammar](textmate/README.md) | Highlight Hapanta source and Markdown examples in an editor | `node tools/textmate/bundle.js` |
| [Language server](lsp/README.md) | Get diagnostics, completion and navigation in an editor | `hapanta lsp` |
| [Debug adapter](dap/README.md) | Step through a saved program and inspect values | `hapanta dap` |

Run the formatter and linter in your project directory. Configure your editor to start the language server and debug adapter as separate processes over standard input and output.

## Run and distribute applications

| Tool | Use it to | Command |
| --- | --- | --- |
| [Account profiles](accounts/README.md) | Inspect or edit a local JSON profile | `hapanta account list team.json` |
| [Native support profiles](../docs/implementation/launcher.md#a-small-native-link-step) | Check the generated catalog used by the launcher and its release qualification tests | `hapanta run common/support --grant argv --grant files=read:tools/launcher/support` |
| [Application installer](installer/README.md) | Package HIR and native applications for desktop or terminal setup | [Build an installer](installer/README.md#build-your-first-installer) |
| [Windows launcher](launcher/README.md) | Bundle a trusted development release for local compilation on the destination machine | `hapanta bundle App.hir -o App.exe --allow-unsigned` |

## Measure performance and publish documentation

| Tool | Use it to | Command |
| --- | --- | --- |
| [Benchmarker](benchmarker/README.md) | List workloads or measure six language implementations | `hapanta run tools/benchmarker -- -list` |
| [Benchmark comparison](benchmarker/README.md#compare-saved-runs) | Compare two saved runs with matching inputs | `hapanta run tools/benchmarker -- before/run.json after/run.json` |
| [Specification publisher](publisher/README.md) | Build the language specification in Markdown and PDF | [Windows and portable commands](publisher/README.md#quick-start) |
| [Release tool](releaser/README.md) | Check and publish the next numbered release from a promotion branch | [Run the Hapanta releaser](releaser/README.md#promote) |

Run these commands from the checkout root. Building the Windows launcher requires Go 1.22 or later and the [launcher workspace](../docs/implementation/testing.md#go-tools-and-tests). You can [read the latest results](benchmarker/results/report.md) without installing any toolchains.

## Build and test

Start with the [Hapanta tool builder](builder/README.md) to rebuild the companions, check every tool workspace or run their tests in both compiler modes. To work on one example, point the compiler at its workspace.

```sh
hapanta verify tools/lsp/workspace.hap --jobs 2
hapanta build tools/lsp/workspace.hap --list
hapanta build tools/lsp/workspace.hap --target test-documents --jobs 2
hapanta test tools/lsp/tests --profile integration
```

Use `--target` to run a task from the workspace you are changing. For a task that launches a program, use `--plan` to review its arguments and grants, then `--allow-run` to execute it.

| Workspace | Tasks for a focused change |
| --- | --- |
| [Accounts](accounts/workspace.hap) | Check the account model and store with `check-profiles`. |
| [Benchmarker](benchmarker/workspace.hap) | Check data collection with `check-capture` or charts and comparisons with `check-reports`. |
| [Giga support desk](benchmarker/suites/giga/hapanta/src/desk/workspace.hap) | Check ticket operations with `check-workflows` or HTTP routing with `check-api`. |
| [Builder](builder/workspace.hap) | Check project selection with `check-plans` or print the commands with `preview-help`. |
| [Debugger](dap/workspace.hap) | Test stepping and stack frames with `test-stepping` or client events with `test-messages`. |
| [Formatter](formatter/workspace.hap) | Check spacing rules with `check-layout` or report files that would change with `check-formatting`. |
| [Installer](installer/workspace.hap) | Run `test-installation` or `test-interfaces` without installing anything. Build the packager with `build-packager`. Use the [`ui` or `tui` task](installer/README.md#build-your-first-installer) to create an installer. The [Field Notes workspace](installer/sample/workspace.hap) has its own `package` task. |
| [Linter](linter/workspace.hap) | Check diagnostic definitions with `check-rules` or print their codes with `list-rules`. |
| [Language server](lsp/workspace.hap) | Run `test-documents` for document changes or `test-jsonrpc` for client messaging. |
| [Publisher](publisher/workspace.hap) | Run `test-book` for specification layout, `test-catalog` for the library reference or `portable` to check, test and build the portable publisher. |
| [Releaser](releaser/workspace.hap) | Check release decisions with `check-policy` or the GitHub client with `check-github` offline. |
| [Starter generator](starters/workspace.hap) | Check template and package handling with `check-generation` or print the catalog with `list-templates`. |

Read `workspace.hap` for the member list, build targets and development grants, then `package.hap` for imports, the entry point and the test module. The [formatter](formatter/README.md#build-and-test) separates a pure rule from file access. The [backend starter](starters/templates/backend/README.md#request-flow) shows how the same structure scales to a service.

Follow the [build instructions](../README.md#build-and-run) to put `hapanta` on your `PATH`. With a compiler installed, run the workspace commands directly. The [verification build](../docs/implementation/testing.md) also exercises native runtime and platform integration. The [platform guides](../README.md#supported-platforms) cover preview limitations.
