<p align="center">
  <img src="assets/hapanta-icon.svg" width="84" height="84" alt="">
</p>

<h1 align="center">Hapanta</h1>

<p align="center">
  <strong>Write the rule once. Run it across the whole dataset.</strong><br>
  A general-purpose array programming language.
</p>

<p align="center">
  <a href="#build-and-run"><strong>Try Hapanta</strong></a> ·
  <a href="#supported-platforms">Platforms</a> ·
  <a href="#benchmarks">Benchmarks</a> ·
  <a href="#what-you-can-build">Examples</a> ·
  <a href="docs/README.md">Documentation</a> ·
  <a href="tools/README.md">Tools</a>
</p>

## Why Hapanta?

- **Native performance.** Compile directly to [CPU](docs/implementation/backend.md) and [GPU](docs/implementation/gpu.md) instructions.
- **Array programming.** Write a pricing rule for one item and apply it to a whole catalog.
- **Memory management.** Automatic reference counting (ARC) with thread-local arenas.
- **Standard library.** Build APIs, query databases and create desktop apps with [built-in modules](docs/library/modules.md).
- **Packages and workspaces.** Share [packages](docs/guides/packages.md), pin dependencies and [check, test and build](docs/guides/builds.md) with `hapanta verify`.
- **Simple deployment.** Ship a [single executable](docs/implementation/launcher.md).

## Benchmarks

<div align="center">

**Gold marks the best result.** Runtime and memory scores sum [weighted ratios](tools/benchmarker/README.md#reading-the-bar-charts) across all inputs. Shorter bars are better.

[![Runtime, memory and compile time across six languages. Shorter bars are better.](./tools/benchmarker/results/overview.svg)](./tools/benchmarker/results/overview.svg)

[**Micro** · Operations](./tools/benchmarker/results/charts/micro.svg) · [**Macro** · Applications](./tools/benchmarker/results/charts/macro.svg) · [**Giga** · HTTP services](./tools/benchmarker/results/charts/giga.svg)

</div>

<details>
<summary><strong>Micro</strong> · See every operation and input size</summary>

![Micro time ratios for all measured inputs](./tools/benchmarker/results/charts/micro.svg)

[Explore the operations by category](tools/benchmarker/README.md#micro-operations)

</details>

<details>
<summary><strong>Macro</strong> · See every application and workload</summary>

![Macro time ratios for all measured inputs](./tools/benchmarker/results/charts/macro.svg)

[Explore the application source](tools/benchmarker/suites/macro/README.md)

</details>

<details>
<summary><strong>Giga</strong> · Compare the single-client and concurrent support desks</summary>

![Giga time ratios for all measured HTTP replays](./tools/benchmarker/results/charts/giga.svg)

[Explore the HTTP service and database workload](tools/benchmarker/suites/giga/README.md)

</details>

<p align="center">
  <a href="tools/benchmarker/results/report.pdf"><strong>Read the PDF</strong></a> ·
  <a href="tools/benchmarker/results/report.md">Full report</a> ·
  <a href="tools/benchmarker/results/samples.csv">Raw samples</a> ·
  <a href="tools/benchmarker/results/report.zip">Download ZIP</a> ·
  <a href="tools/benchmarker/README.md#run-a-comparison">Run it yourself</a>
</p>

## What you can build

Generate a working application from a [starter template](tools/starters/README.md). For larger examples, the [benchmarker suites](tools/benchmarker/README.md#workloads) include small array kernels, eight runnable programs and a multi-package HTTP service.

| Build | Try it in Hapanta |
| --- | --- |
| Terminal applications | [Build a command with an interactive picker and scriptable options](tools/starters/templates/cli/README.md) |
| Desktop applications | [Build a native window](tools/starters/templates/desktop/README.md) and [customize its appearance](tools/starters/templates/desktop/views/settings.hap) |
| Web services | [Start a service with identity and storage](tools/starters/templates/backend/README.md) or [trace a ticket through the Giga support desk](tools/benchmarker/suites/giga/README.md) |
| Data pipelines | [Filter and redact an event stream](tools/benchmarker/suites/macro/serialization/README.md) or [close a retail reporting period](tools/benchmarker/suites/macro/analytics/README.md) |
| Numerical models | [Work with signals, images and matrices](docs/guides/examples.md) or [differentiate a calculation](docs/library/guides/math/autodiff.md) |
| Reusable libraries | [Publish and fetch an exact release](docs/guides/packages.md#dependency-and-release-rules) or [call Hapanta from C++](docs/guides/embedding.md) |

[**Choose a starter**](tools/starters/README.md) · [Browse worked examples](docs/guides/examples.md) · [Find a standard library feature](docs/library/guides/README.md)

## Supported platforms

| Platform | Processors | Support |
| --- | --- | --- |
| Windows | x64 | **Release target** |
| [Linux](docs/implementation/linux.md) | x86-64 | Developer preview |
| [macOS 15+](docs/implementation/macos.md) | Apple Silicon and Intel | Developer preview |

**Running a compiled app?** You don’t need to install Hapanta or a C++ toolchain. All three platforms support native CPU execution. See [GPU support](docs/implementation/README.md#release-targets) for device availability.

## Build and run

### 1. Install Hapanta

[Download Hapanta 1](https://github.com/KirilsTurkins/hapanta/releases) and [choose the installer for your platform](tools/installer/README.md#choose-a-download). Setup can add `hapanta` to your `PATH` and includes the formatter, linter, language server and debug adapter by default.

```sh
hapanta --version
```

To build from source, follow the [platform requirements and CMake commands](docs/implementation/testing.md#build-requirements).

### 2. Launch your first desktop app

In a desktop session, create a project in a new `studio` directory and open its native window. For a terminal-only environment, follow the [CLI quick start](docs/guides/starters/README.md).

```sh
hapanta new desktop studio
hapanta run studio
```

In **Workspace**, click **Customize appearance**, choose **Jade** and switch on **Dark mode**. Go back to **Home** to see your changes.

Close the window, then run `hapanta test studio`. The [desktop starter](tools/starters/templates/desktop/README.md) tests the same interactions without opening another window.

### 3. Try the calculation

How many deliveries can each depot still take this week? Subtract the scheduled deliveries from each depot’s limit. The same equation works for one depot, three depots or a year of weekly schedules.

<div align="center">

![The same capacity rule gives one result for one depot, three for three depots, and 2,080 for 40 depots over 52 weeks.](./assets/hapanta-arrays.svg)

</div>

The gold row shows East’s schedule. It can handle ten deliveries and already has three on Monday, one on Tuesday and six on Wednesday. **Can it take one more?**

Copy this example into a UTF-8 file named `plan.hap`.

```hapanta
limit∷ℤ Remaining loads∷ℤ[day] ⇐ limit - +/@day loads

capacity ← (15‿10‿17)@[depot]
loads ← [4‿7‿2 ⋄ 3‿1‿6 ⋄ 2‿4‿9]@[depot,day]
⎕ std.io.console.Print capacity Remaining loads
```

```sh
hapanta run plan.hap
```

The result is `[depot:3] [2 0 2]`.

**East is full.** North and West can each take two more deliveries. Read the equation from the right. `+/@day` adds the daily loads, then `limit -` subtracts that total from capacity. Each depot gets one result.

**Try one edit.** In `capacity`, change East’s limit from **10** to **11** and run the file again. The middle result changes to **1**.

<details>
<summary><strong>Scale to 2,080 results</strong> · Test the dimensions without generating data</summary>

Add this test to `plan.hap` and run `hapanta test plan.hap`.

```hapanta
"A year of weekly plans" ⊨
    limits ← ℤ[week:52,depot:40]
    schedule ← ℤ[week:52,depot:40,day:7]
    (limits Remaining schedule) ≡ ℤ[week:52,depot:40]
```

The test uses [forms](docs/specification/19-laws.md) to check the result’s type and dimensions. The *day* dimension disappears. The 52 weeks and 40 depots remain.

</details>

[**Take the language tour**](docs/guides/tour.md) · [Look up a glyph](docs/specification/30-glyphs.md) · [Enable syntax highlighting](tools/textmate/README.md) · [Enable editor hovers](tools/lsp/README.md)

## Ship an application

Run `hapanta build plan.hap` to compile the example for the current machine.

**Windows desktop.** [Bundle a release](docs/implementation/distribution.md#try-a-development-release) that compiles locally on first launch. The bundled release preserves algorithms and constants, so keep secrets out of it.

**Windows service.** Choose [managed deployment](docs/implementation/launcher.md#managed-services) to compile during deployment and start the prepared executable directly.

## Explore

| <img src="assets/hapanta-icon.svg" width="32" height="32" alt=""> | <img src="assets/hapanta-package-icon.svg" width="32" height="32" alt=""> | <img src="assets/hapanta-workspace-icon.svg" width="32" height="32" alt=""> |
| :---: | :---: | :---: |
| [**Source**](tools/starters/templates/backend/services/users.hap) | [**Package**](tools/starters/templates/backend/services/package.hap) | [**Workspace**](tools/starters/templates/backend/workspace.hap) |
| Write equations in `.hap` files | Export modules in `package.hap` | Connect packages in `workspace.hap` |

- **Learn** · [Guides](docs/guides/README.md) · [Language specification](docs/specification/README.md) · [Build the PDF](docs/publishing.md)
- **Develop** · [Tools](tools/README.md) · [Packages](docs/guides/packages.md) · [Debug adapter](tools/dap/README.md) · [Compiler diagnostics](docs/implementation/analysis.md) · [Testing](docs/library/guides/development/testing.md)
- **Contribute** · [Project conventions](docs/conventions.md) · [Compiler and runtime](docs/implementation/README.md) · [Standard library source](library)

## Licensing

[Apache-2.0](LICENSE) covers project code, [CC BY 4.0](docs/LICENSE) covers documentation, charts and reports, and [MIT-0](LICENSES/MIT-0.txt) covers original illustrative snippets and designated fixtures. Original raw benchmark datasets use [CC0 1.0](LICENSES/CC0-1.0.txt). See [license scope, icon terms and third-party notices](docs/licensing.md).
