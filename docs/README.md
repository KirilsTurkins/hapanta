# Hapanta 1 documentation

[Install Hapanta](../tools/installer/README.md#choose-a-download), then write and test [your first program](guides/tour.md). For a source build, follow the [build instructions](implementation/testing.md#build-the-compiler). Windows x64 is the release target. Check [platform and GPU support](implementation/README.md#release-targets) before deploying.

## Check the toolchain

```sh
hapanta --version
hapanta host
hapanta new --list
```

The first command prints `Hapanta 1` and the target. The second reports the hardware available to this process. The third lists the installed starters. Each [companion tool](../tools/README.md#check-tool-versions) belongs to the same release. The compiler supplies one [standard library](specification/27-editions.md#selecting-an-edition) to the whole workspace.

## Write a program

| I want to… | Start here |
| --- | --- |
| Learn from working code | [Starter templates](guides/starters/README.md), [benchmarker suites](guides/starters/README.md#explore-the-benchmarker-suites) and [small calculations](guides/examples.md) |
| Understand an expression | [Grammar](specification/03-grammar.md), [evaluation order](specification/05-evaluation-order.md), [glyph index](specification/30-glyphs.md) or [subject index](specification/31-index.md) |
| Choose a project structure | [Package walkthrough](guides/packages.md), [workspace builds and profiles](guides/builds.md) and [conventions](conventions.md) |
| Use the standard library | [Browse by task](library/guides/README.md), [look up a name](library/modules.md) or [check its contract](library/catalog/README.md) |
| Build a user interface | [Terminal applications](library/guides/ui/terminal.md), [native windows](library/guides/ui/interfaces.md) and [starter workflows](guides/starters/README.md#choose-a-starting-point) |
| Run a service or worker | [Launch grants](library/guides/application/host.md), [storage and recovery](library/guides/storage/recovery.md) and [backend starter](../tools/starters/templates/backend/README.md) |
| Distribute an application | [Build an installer](../tools/installer/README.md#build-your-first-installer), [pack an application](implementation/distribution.md), [inspect HIR](implementation/release-format.md) or [deploy with the Windows launcher](implementation/launcher.md) |
| Understand performance | [Hardware Adaptive Compilation](implementation/host.md), [SIMD](implementation/simd.md), [GPU placement](implementation/gpu.md) and [graphics](implementation/gpu-graphics.md) |
| Test a program | [First suite](library/guides/development/testing.md#a-first-suite), [fixtures](library/guides/development/testing.md#set-up-and-release-each-case) and [CI reports](library/guides/development/testing.md#reports-and-ci) |
| Diagnose an error | [Debugging exercises](guides/debugging.md) and [faults, alternatives and tests](specification/26-error-handling.md) |
| Restore or publish a dependency | [Exact library releases and offline restore](guides/packages.md#dependency-and-release-rules) |
| Configure an editor | [TextMate highlighting](../tools/textmate/README.md#use-it-in-an-editor), [language server](../tools/lsp/README.md) and [debug adapter](../tools/dap/README.md) |
| Call Hapanta from native code | [Export kernels and link a C++ caller](guides/embedding.md) |

## Look up a rule

The [language specification](specification/README.md) defines syntax, evaluation and faults. For a particular call, check [form and axis contracts](specification/07-type-system.md), [when argument checks run](specification/18-functions.md#when-argument-forms-are-checked), [memory and ownership](specification/24-memory-model.md) and the [required grants](library/guides/application/host.md#grant-reference).

## Work on Hapanta

- **Compiler and runtime.** Follow the [implementation map](implementation/README.md) and [verification guide](implementation/testing.md).
- **Standard library.** Find the [owning package](library/packages.md) and follow the [contribution workflow](library/maintainers/layout.md).
- **Performance.** [Inspect an optimization decision](implementation/optimizations.md#inspect-a-real-decision) or [compare saved runs](../tools/benchmarker/README.md#compare-saved-runs).
- **Release.** [Verify the toolchain](implementation/testing.md#verify-a-compiler-release), [check the release documentation](publishing.md#check-the-release-documentation) and [prepare the distribution](../tools/releaser/README.md).
- **Documentation.** [Check the documentation and publish the specification](publishing.md). Read the [licensing terms](licensing.md) before reusing code or prose.
