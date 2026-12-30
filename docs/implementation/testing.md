# Build and verify the toolchain

[Implementation](README.md) · [Library test suites](../../library/tests/README.md)

## Build requirements

These tools build the Hapanta compiler from source. To write programs with a published compiler, follow the [installer guide](../../tools/installer/README.md).

Install CMake 3.24+, Go 1.22+ and the native tools for your platform.

| Build host | Native tools |
| --- | --- |
| Windows x64 | Visual Studio 2022 with Desktop development with C++ and the Windows SDK |
| [Linux x86-64](linux.md) | GCC 13+, G++ 13+ and GNU binutils |
| [macOS 15+](macos.md) on Apple Silicon or Intel | Xcode 26+ |

## Build the compiler

Run from the checkout root with CMake and Go on your `PATH`. CMake uses your default generator. You can select Ninja with `cmake --preset release -G Ninja` on the first configuration.

```sh
cmake --preset release
cmake --build --preset release --parallel 4
```

Add `build/local/Release` for Visual Studio or `build/local` for Ninja or Make to your `PATH`. Check the installation with `hapanta --version`.

[CMake](../../cmake/Tools.cmake) runs the [tool builder](../../tools/builder/main.hap) with the freshly built compiler. Its [build command](../../tools/builder/plan/commands.hap) embeds [VERSION.txt](../../VERSION.txt) in the formatter, linter, language server and debug adapter. Moving those executables to a project with its own version file leaves their reported release unchanged.

### Work on a Hapanta tool

Once the compiler and standard library are available, use the [Hapanta builder](../../tools/builder/README.md) to rebuild companions or run their suites. For a single project, run `hapanta check tools/formatter/workspace.hap` and `hapanta test tools/formatter/workspace.hap`. A workspace includes the tests declared in its members. Use `hapanta verify tools/formatter/workspace.hap --jobs 2` to check, test and build it in one step. Append `--plan` to review the work before running it. To reproduce the two CI profiles, run `hapanta test tools/formatter/workspace.hap --profile release --jobs 2` and repeat with `--profile dev`.

The [formatter](../../tools/formatter/tests/cli.hap) and [linter](../../tools/linter/tests/cli.hap) exercise real compiler processes in temporary directories. The language server and debug adapter use the [integration profile](../library/guides/development/testing.md). CTest registers these same Hapanta programs alongside the native compiler and platform tests.

## Run the tests

The `verify` preset builds the compiler and tests in a separate directory. Run the suites registered for your host from the checkout root.

```sh
cmake --preset verify
cmake --build --preset verify --parallel 4
ctest --preset verify
```

For commands that use `hapanta` directly, put `build/verify/Release` for Visual Studio or `build/verify` for Ninja or Make first on your `PATH`. To inspect or repeat tests, use

```sh
ctest --preset verify -N
ctest --preset verify --rerun-failed
```

See `build/verify/Testing/Temporary/LastTest.log` for failures. The [Linux](linux.md) and [macOS](macos.md) guides describe the preview suites.

## Windows x64

Run `ctest --preset verify -R "^standard[.]"` for the standard library suites. The Go test drivers use the Go standard library. The [documentation publisher](../publishing.md) and its checks run in Hapanta. Rendering a PDF also uses local TrueType fonts.

The Visual Studio generator schedules C++ translation units across targets with MultiToolTask and shares the MSBuild process limit. Set it with `cmake --build build/verify --config Release --parallel 8`. The largest targets precompile a private group of stable standard headers. Use `-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON` at configure time to audit header independence. A change to these settings forces a first rebuild. Later builds still verify generated catalogs, installed source files, launch support and documentation.

`compiler.libraries` exercises release metadata, anonymous and authenticated requests, redirect isolation, digest checks, archive limits and an atomic dependency restore without contacting GitHub. It also checks that targets share the original parsed inputs within one command and pick up edits in the next command. Batch inspections verify the same archive once, preserve per-document file probes and keep unlisted packages isolated. `workspace.libraries` and `workspace.validation` use the real compiler to publish and consume libraries through an isolated offline cache. `workspace.repository` opens all workspace manifests in the checkout and checks every declared alias. The generated backend is checked for its database operator, empty account profile and private state directory. `workspace.commands` checks two applications with identical entry filenames, isolated outputs and a shared local library. See the [package walkthrough](../guides/packages.md).

## Native runners

[`workspace.codegen`](../../compiler/tests/app/libraries_test.go) builds the Giga support desk against both its local packages and the same API restored from a published archive. Development builds embed source paths in fault messages, so the test compares COFF instructions and relocation records before linking. It also packs both applications to HIR, finalizes them for the same host and compares the complete objects and executables outside each fresh Windows installation receipt. This checks code generation without running a server or timing requests.

The [native workflow](../../.github/workflows/native.yml) runs the [Linux x86-64 suite](linux.md#what-the-runners-verify) and [macOS suites](macos.md#what-the-runners-verify) for Apple Silicon and Intel. All hosts exercise the compiler pipeline and the offline device encoders. Each host runs `compiler.hir` to check machine code, references and unwind information from source and packaged graphs on that machine. The [portability check](../../compiler/tests/portability/main.go) publishes and runs two programs on each host. One reduces a short vector. The other is the CLI starter with two workspace dependencies and an argument passed through to the application. The final job compares both HIR digests across all four hosts.

Every pull request, merge queue entry, push to `main` and manual run uses the same plan. The [POSIX workflow](../../.github/workflows/posix.yml) runs the full CTest registration on each host. The [Windows workflow](../../.github/workflows/windows.yml) distributes tests labelled `application` or `standard` across parallel jobs by CTest index. Its core job takes the complement, including tests without labels. CTest supplies the fixtures required by each job.

CI compares the tracked Go modules with the [workspace and standalone application suite](#go-tools-and-tests). Register new Go modules in the workspace so the native jobs discover their checks.

The Linux job runs the [TextMate grammar tests](../../tools/textmate/README.md#test-the-grammar) against the checkout and the language catalog exported by the compiler it just built. The corpus run includes the scope and Markdown examples.

Register new tests in the owning CMake suite. The [CTest action](../../.github/actions/ctest/action.yml) compares the selected names with the executed cases in its JUnit report. It lists skips within Go tests separately in the job summary. The final job combines the application test lists from all four hosts and checks that each test has a CTest selector on a supported host. The private console child runs through its parent test. Six historical timing comparisons require external source archives and stay outside the normal suite.

The [Windows setup](../../.github/actions/windows/action.yml) enables reference library runs, temporary certificates, disposable PostgreSQL servers and [pinned Unicode conformance data](../../.github/actions/windows/Unicode.cmake). Each runner builds locally for its hardware admission record and compiler tracking logs. CI sets `HAPANTA_GPU=off`, so `device_release` tests CPU recovery. Qualify hardware execution on a supported device separately.

The [Windows workflow](../../.github/workflows/windows.yml) verifies the Microsoft signatures of both MSVC tools. The launcher test uses the signer's certificate from the exact linker it opens. The GitHub-hosted runner enables Microsoft Defender before packaging. The installer builder requires a clean scan for every executable, including the finished setup program.

A separate Windows job [checks the benchmarks](../../.github/actions/benchmarks/action.yml). It runs one iteration of the device placement and launcher startup benchmarks and verifies all six languages with the [Giga database fixture](../../tools/benchmarker/suites/giga/README.md#h2-setup). On commits with a parent, it also builds the first parent for a short [release comparison](#compare-performance-against-a-snapshot). The checks require results for each supported mode. Use a quiet machine for performance conclusions.

The [development starter and its test driver](../../.github/actions/starter/action.yml) go to a second Windows runner. That runner verifies the publisher's digest and tests installation without checking out the repository.

`installer.rules` tests the setup options and paths. `installer.sample` tests and packs the [Field Notes example](../../tools/installer/sample/README.md). All four build hosts also run the [native installer checks](../../.github/actions/installer/action.yml), which [install a complete kit](../../tools/installer/tests/verify.hap) with PATH changes disabled. Only a promotion push to `main` retains installers.

## Select the tests for a change

| Owner | Scope |
| --- | --- |
| [Compiler](../../compiler/tests) | Syntax, native code, application behavior, diagnostics and regression programs. `invariants` checks [branch encodings](../../compiler/tests/branches.cpp), [transition tables](../../compiler/tests/transition_blocks.cpp) and [value leaves](../../compiler/tests/value_leaves.cpp). `compiler.pipeline` exercises the verified IR stages and machine-local object emission. |
| [Staged sources](../../compiler/tests/app/staging_test.go) | `standard.staging` checks separate Debug and Release inventories, installed guide links, the preservation of local edits and the archival of unchanged files after a move. |
| [Runtime](../../runtime/tests) | Run [`values.recovery`](../../runtime/tests/recovery.cpp) for publication limits and [`values.snapshot`](../../runtime/tests/snapshot.cpp) for [state snapshots](runtime.md#state-snapshots), retained replies and failed updates. |
| [Temporary values and recovery](value-methods.md#verify-a-change) | The `value_methods.*` groups cover direct calls, guarded arguments, byte windows, tail calls and fallback. The [test driver](../../compiler/tests/app/value_methods_test.go) lists individual subtests. |
| [Archives and compression](../../compiler/tests/app/archives_test.go) | `standard.archives` runs the [compression examples](../library/guides/compression/codecs.md) in both modes and compares encoded data with independent readers and writers. Pair it with `standard.cases.compression` and `standard.cases.system`. |
| [Images and media](../library/guides/media/formats.md) | `standard.pixels` exercises [image operations](../../compiler/tests/app/pixels_test.go). `standard.audiovisual` checks [media containers, device scope and fonts](../../compiler/tests/app/audiovisual_test.go). Use `standard.cases.media` for the underlying operations. |
| [Test suites](../library/guides/development/testing.md) | [`standard.testing`](../../compiler/tests/app/testing_framework_test.go) runs the guide listings in both modes and checks child commands, JUnit output, diagnostics and fixture release. Run `standard.cases.development` for the [selection, lifecycle and property cases](../../library/tests/cases/development). |
| [Application workflows](../../compiler/tests/app/workflow_vectors_test.go) | `standard.cases.<area>` runs the [library tests](../../library/tests/README.md) with optimization. Configure with `-DHAP_TEST_REFERENCE_STDLIB=ON` to add `standard.cases.<area>.reference` for the same tests without optimization. `standard.workflows.vectors` checks query and form codecs, URL Base64, dates, rolling and segmented totals, joins and JSON projection against Go expectations. It selects programming faults after launch to check their diagnostics. |
| [Documents and tables](../../compiler/tests/app/documents_test.go) | Rebuild mixed JSON documents by navigating their cursors. Compare indexed lookup and iteration across wide objects, adjacent empty containers and deeply nested arrays. Check fixed integer boundaries, quoted CSV fields, reordered columns and typed round trips. The [report guide](../guides/reports.md) is built and exercised against valid and invalid input in both modes. |
| [Files and frames](../../compiler/tests/app/reader_test.go) | Compare published files byte for byte, exercise arbitrary chunk boundaries and try a delayed read after a buffered cursor expires. |
| [Typed client pages](../../library/tests/cases/web/api-pages.hap) | Check declared statuses, continuation queries, counts at page boundaries and connection retries using a gateway and a simulated timer. The [loopback client test](../../compiler/tests/app/pages_test.go) checks the [guide](../guides/pages.md) in both modes, including escaped cursors, redirects and a truncated response. |
| [XML documents](../../compiler/tests/app/xml_test.go) | Compare expanded names, attribute order, text and byte ranges against a separate Go reader. Include every single byte in character data, invalid markup, references, depth limits and long values. Decode the generated XML with Go as well, including attributes, CDATA terminators, vectors and integer limits. Exercise invalid constructor calls after launch. Run the [typed and mixed-content cases](../../library/tests/cases/formats/xml.hap) and the [supplier guide](../guides/xml.md) in both modes. |
| [Byte state transitions](../../compiler/tests/app/byte_states_test.go) | `byte_states` checks the table size against the host L1 data cache. A second scanner has a possible overflow on an unobserved input and must keep its checked loop. |
| [CSV batches](../../compiler/tests/app/csv_batches_test.go) | Compare record starts against Go’s CSV reader. Move the split point through every byte, including partial scalars, doubled quotes, a header, an invalid value and a row limit. The [delivery importer](../guides/imports.md) runs against real files with and without optimization. |
| [Exact statistics](../../compiler/tests/app/paired_samples_test.go) | Compare ten statistics per sample with Go rational arithmetic, including mixed scales, population and sample estimates, and values near `2 ⋆ 254`. |
| [Stock dashboard](../guides/dashboard.md) | `standard.guides` checks the table cells and file failures in both modes. `standard.window` reads the same listing and CSV, runs a [hidden native window](../../library/tests/hosts/widgets.hap) and drives paging, filtering and clearing through its controls. |
| [Block encoders](../../compiler/tests/app/block_text_test.go) | `block_text` checks the IR for a complete block proof for each of Hex, Base64 and Base64Url. It also compares the results with Go and exercises inputs and equations that require the fallback. |
| [Library](../../library/tests) | [`standard.sources`](../../compiler/tests/app/sources_test.go) links every public declaration in one program. `standard.sources.modules` checks public paths and compiles each module. `standard.sources.helpers` checks manifests and compiles the private helpers. [`standard.projects`](../../compiler/tests/app/projects_test.go) generates every starter and tests the whole workspace in both compiler modes. The [program tests](../../compiler/tests/app/programs_test.go) also run the [macro examples](../../tools/benchmarker/suites/macro/README.md). `standard.entry` checks manifest selection after renaming an executable module. `account_command` checks the [profile tool](../../tools/accounts/README.md) in a temporary directory. [`standard.process.lifetime`](../../compiler/tests/app/child_lifetime_test.go) checks that a blocked child releases its socket after the supervisor is terminated. |
| [Analysis](analysis.md) | `source.workspace` exercises package resolution without the native backend. `source.model` exercises the document API. [`source.library`](../../compiler/tests/app/library_inspection_test.go) checks checkout and installed sources in one query, including private imports and edited manifests. The remaining `source.*` tests check diagnostics, snapshots, malformed input, glyphs, dimensions, completion and direct calls in fixtures and the [tool packages](../../compiler/tests/app/tool_sources_test.go). `protocol.grants` checks access boundaries. |
| [Language server](../../tools/lsp/tests) | `lsp.protocol` covers diagnostics, completion, hover, references, highlighting and folding. The `hierarchy` case covers callers, callees and partial imports. The `glyphs` case checks glossary hovers, exact UTF-16 ranges and literal delimiters. The [Hapanta builder](../../tools/builder/runner/integration.hap) runs both compiler modes. Run all three cases with `hapanta test tools/lsp/tests --profile integration --timings`. |
| [Debug adapter](../../tools/dap/tests) | `debug.map` and `debug.publication` check the native map and protect existing output files. `dap.protocol` covers launch, breakpoints, stepping and variables. The `coordinates` case covers zero-based UTF-16 ranges, URI paths and captured variables. The `modules` case checks module IDs and qualified breakpoints across files. The same three cases run again with `--no-opt`. Use `hapanta test tools/dap/tests --profile integration --timings` to run the full suite in one compilation. |
| [Tool rules](../../compiler/tests/Source.cmake) | Each `.rules` suite runs the release profile. The matching `.rules.dev` suite runs the same workspace without optimization. For example, `starters.rules` checks the generator's package names, dependencies and file selection. |
| [Formatter](../../tools/formatter/README.md) | Native tool build on every host, blank lines, file selection, check and write modes, invalid input and exit codes |
| [Rooted files](../../compiler/tests/app/host_test.go) | Unicode ordering, links, bounded reads and staged writes on every host. [Unix checks](../../compiler/tests/app/directory_posix_test.go) cover timestamps, named pipes, repeated listings and write-only grants. |
| [Linter](../../tools/linter/README.md) | Compiler diagnostics, binding scopes, rule selection, source positions and JSON Lines. `linter.discard` checks the suggestion for an unused local value and verifies the suggested edit. |
| [Native support profiles](launcher.md#a-small-native-link-step) | `support.profiles` and `support.profiles.dev` check parsing, order, exact lookup and archive names in the [support workspace](../../common/support/workspace.hap). `support.inventory` compares the launcher catalog with the Hapanta generator’s output. |
| [Benchmarker](../../tools/benchmarker/README.md) | Hapanta tests for catalog selection, scheduling, fixtures, measurement records and reports. The launcher checks installation and repair separately. |
| [Portable releases](release-format.md) | `compiler.hir` checks deterministic round trips, graph changes with recomputed module digests, and COFF equality. `compiler.signature` uses an isolated in-memory test identity. `release` and `release.closure` exercise real source and offline release commands. `release.edition` checks every public standard member. `release.fma` removes source before comparing fused and fallback code against exact single-rounding results. |
| [Device compiler](gpu.md) | [Offline tests](../../compiler/tests/device.cpp) check both emitters and the graph verifier. The `device_*` application tests exercise both scalar and framed inputs, type and overflow guards, [triangle rendering](../../compiler/tests/app/device_raster_test.go), actual module contents, source-free HIR and changes in available hardware. Run with `HAPANTA_GPU=off` for the CPU path. On a qualified host, `nvidia` and `intel` restrict the choice. Confirm a device execution in the test trace before claiming hardware coverage. |
| [Application launcher](launcher.md) | `launcher.worker` checks local compilation, exception unwinding and eligibility. `launcher.desktop` covers first and cached launch, managed services, application status, concurrent startup, incompatible execution, repair and rollback. `launcher.contracts` checks platform, index and generation integrity. `launcher.programs` compares Micro, Macro and Giga applications and their native images. `device_maps` and `device_release` exercise CPU recovery and available GPU execution. |
| [Documentation](../publishing.md#check-changes-across-the-documentation) | The publisher checks headings, links, [glyphs](../../tools/publisher/checks/glyphs.hap) and both book editions. `standard.guides` verifies the installed handbook and runs the [workspace tutorial](../guides/builds.md). The [release checklist](../publishing.md#check-the-release-documentation) includes the guide, catalog and specification suites. |

The [call contract tests](../../compiler/tests/app/call_contracts_test.go) accompany the [argument checking rules](../specification/18-functions.md#when-argument-forms-are-checked). Run `specification.calls` to check branch selection, imports, aliases and changes to a file between executions of one binary. The named source examples in `specification.verbs` distinguish a rejection in an imported call from a fault through a callback.

The [dependency audit](../../library/tests/hosts/track.hap) checks the MSBuild read logs for every compiler target on Visual Studio builds. If you add a library, add its target to `track` so the audit covers its sources and linked inputs. Generated includes are listed individually.

## Run focused checks

The [Go application suite](../../compiler/tests/app) has its own module. CTest supplies paths to the compiler, test binaries and fixtures. From the checkout root, this command selects both versions of the archive and media case suites when the reference tests are enabled.

```powershell
ctest --preset verify -R '^standard[.](archives|pixels|audiovisual|cases[.](compression|system|media)([.]reference)?)$'
```

Use the [documentation audit](../publishing.md#check-changes-across-the-documentation) for links and glyphs. Run the catalog with `ctest --preset verify -R "^standard[.]catalog$"`. See [catalog diagnostics](../library/maintainers/checks.md#diagnose-a-failed-check) if the declarations and installed sources disagree.

Report optional configurations separately.

| CMake setting | What it enables |
| --- | --- |
| `HAP_TEST_REFERENCE_STDLIB` | Register reference runs of the source suites, catalog and live host tests. Host drivers also pass `--no-opt` to fixture builds and runs. |
| `HAP_UNICODE_DATA` | Use a local Unicode conformance data directory. |
| `HAP_POSTGRES_BIN` | Select PostgreSQL tools for a disposable database. |
| `HAP_TEST_TLS` | Use a temporary CurrentUser certificate. Enable this only where the change is authorized. |

The `byte_objects` test links generated COFF directly to a [small native caller](../../compiler/tests/native/byte_caller.cpp). [Go](../../compiler/tests/app/byte_examples_test.go) generates the equations and checks expected bytes and failure positions. Protected pages bound both buffers. It exercises byte maps, packs of one to eight bits per digit, checked counts, folds and scans in four instruction profiles.

Run `cmake --build build/verify --config Release --target benchmark_check` to build the six current workers and verify all answers. The timed `benchmark` target uses the same [driver](../../tools/benchmarker/README.md) with its standard settings. These two optional targets also need the peer toolchains.

## Go tools and tests

The [Go workspace](../../tools/launcher/go.work) includes the Windows launcher, its generated [support catalog](../../tools/launcher/support/catalog.go) and the compiler test drivers. CMake and CI select it explicitly. Go discovers it automatically from `tools/launcher` unless `GOWORK` overrides it. The [application suite](../../compiler/tests/app/go.mod) runs separately under CTest because it needs the compiler and test fixtures.

For direct Go commands from the checkout root, select the workspace in the current shell. The [workspace checks](../../.github/actions/go-tests/action.yml) run on each native host so platform-specific files take part.

```powershell
$env:GOWORK = (Resolve-Path tools/launcher/go.work).Path
$packages = @(go list -m -f '{{.Dir}}/...')
go test -count=1 @packages
go vet @packages
$env:GOWORK = 'off'
go -C compiler/tests/app vet ./...
```

In a POSIX shell, use `export GOWORK="$PWD/tools/launcher/go.work"` from the checkout root. To work directly in `compiler/tests/app`, unset the override or set `GOWORK=off`. Use CTest to execute checks that need the compiler, fixtures or native test binaries.

## Verify a compiler release

Run these checks in a fresh build directory. CTest uses the `application.compile` fixture to compile the Go runner once for all selected application cases. Each case starts a separate process with the current compiler and its own test filter. The fixture runs automatically for a single selected case as well. Keep the checkout and C++ binaries consistent throughout a run.

```powershell
ctest --preset verify -R '^(source[.]language|tools[.]versions|compiler[.](hir|signature|pipeline)|release([.].*)?|launcher[.].*|deployment)$'
```

Check [tool versions](../../tools/README.md#check-tool-versions) against [VERSION.txt](../../VERSION.txt). `source.language` compares the compiler's version and language metadata. The HIR language revision follows the toolchain release. The graph schema, protocol revisions and the application's own version have separate meanings.

[Check the release documentation](../publishing.md#check-the-release-documentation) against this build before running the [releaser](../../tools/releaser/README.md#promote).

[`tools.versions`](../../compiler/tests/app/installation_test.go) checks installed commands and native companions in a directory with a conflicting `VERSION.txt`. It runs the formatter from source with and without its embedded version resource. It also checks the builder, portable publisher and [support catalog generator](launcher.md#a-small-native-link-step) with read-only file access. Windows adds the provisioner, launcher, finalizer, system-font publisher, benchmarker and releaser.

`release` includes the [publisher walkthrough](../../compiler/tests/app/release_test.go). It reads the first Hapanta program from [the distribution guide](distribution.md#try-a-development-release), passes `Ada` through the direct HIR and installed application, checks launcher inspection and removes the installation.

[The equivalence test](../../compiler/tests/equivalence.hpp) compares symbol bindings, effect and instruction order, operand values, kernel expressions and fallback functions. Projected names have to agree with the slot or extent table. Every fault location must resolve through the developer's private site map. It also checks byte tables, recurrence states, transitions, ordered kernel fault sites, specialization metadata, relocation targets, unwind data and host requirements. After applying only the verified private name and source location substitutions to a copy of the source IR, it re-emits and compares every COFF byte. A changed lookup table or changed data byte must fail even when the instructions agree. [The installation test](../../tools/launcher/internal/qualification/release_windows_test.go) checks the entire installed image against the full compiler's HIR build. Only the freshly protected Windows receipt bytes can differ.

### Publish and install a real starter

[The starter test](../../tools/launcher/project_windows_test.go) creates the CLI starter in a temporary project. It checks the HIR, bundles it, removes the source, inspects the launcher, installs it with only `argv` and `stdout`, removes the staged launcher and runs `--version`. The installed command prints `1`.

The same launcher suite packages the [Hapanta formatter](../../tools/formatter/main.hap) with its [standard source walker](../../library/packages/development/protocols/devsources.hap). It removes the temporary publisher workspace before installation, grants read and write access to one temporary directory, then checks detection, replacement and a clean second pass on `λ.hap`. The desktop starter also exercises hidden Win32 controls through [the standard host tests](../../library/tests/hosts/window.hap).

From the checkout root, [select the Go workspace](#go-tools-and-tests). To retain both CLI starter artifacts, give the test a new absolute directory. Without `-release-sample` the test uses temporary files.

```powershell
$bin = (Resolve-Path build/verify/Release).Path
$sample = Join-Path $PWD 'build/text-size-demo'
go test ./tools/launcher -count=1 -v -run '^TestPublishedStarter$' -args `
    -toolchain $bin -release-sample $sample
```

The default example is unsigned. To exercise production signing with an authorized publisher identity, add `-sign-starter-with $publisher` after the test arguments and choose a new output directory. This signs the fixture HIR, a staged copy of the compiler and the finished launcher. Use the lowercase certificate SHA-256 fingerprint and the [production signing prerequisites](distribution.md#publish-a-signed-build). The test requires the same publisher through inspection and installation. It never selects a certificate automatically. Run the [independent machine checks](launcher.md#clean-machine-acceptance) on the resulting signed launcher before deployment.

### Repeat the starter check on another machine

The publisher test prints a SHA-256 digest of the complete launcher. Build the [Go test executable](../../tools/launcher/project_windows_test.go) once in the test lab.

```powershell
go test -c ./tools/launcher -trimpath -buildvcs=false -o build/destination.test.exe
```

Copy just `destination.test.exe` and the previously published `CommandLauncher.exe` to an independent Windows x64 test machine. Supply `$expectedDigest` and `$publisher` as lowercase SHA-256 values from the trusted publisher build. For an explicitly unsigned development fixture set `$publisher` to `development`. Never derive the expected digest from an unverified copy on the test machine.

```powershell
.\destination.test.exe '-test.run' '^TestReceivedStarter$' '-test.v' `
    -received-launcher .\CommandLauncher.exe -received-sha256 $expectedDigest `
    -received-publisher $publisher
```

The check compares the launcher bytes before launching a temporary copy. It requires the expected publisher, verifies the activated image against its generation record, removes the staged launcher and runs the same CLI example. Compare the release, compiler and support identities across destinations. The application code hash and reported machine requirements can differ. The Go test executable is a lab tool. A customer only needs the bundled application.

### Compare performance against a snapshot

The [optional Go test](../../tools/launcher/internal/qualification/release_performance_windows_test.go) recompiles the same applications with a trusted previous source compiler and the current toolchain. Prepare a complete previous Release build with its matching libraries. Supply the existing [benchmarker prerequisites](../../tools/benchmarker/README.md) for the Giga database fixture, including the pinned H2 jar. These tools run in the test lab. Customers do not need them to run an application.

```powershell
$bin = (Resolve-Path build/verify/Release).Path
$baseline = (Resolve-Path build/baseline/Release/hapanta.exe).Path
$artifacts = Join-Path $PWD 'build/distribution-measurement'
go test ./tools/launcher/internal/qualification -run '^TestReleasePerformance$' -v -count=1 -timeout=160m -args `
    -release-compiler "$bin/hapanta.exe" -release-verifier "$bin/hir_tests.exe" `
    -release-baseline $baseline -release-artifacts $artifacts `
    -release-cpu 1 -release-passes 2 -release-rounds 24 -release-ms 5 -release-warm 50
```

Choose a new output directory for each run. The test binds its own process and descendants to the selected logical CPU, with one application worker. It builds the previous source, current source, decoded HIR and installed application in this domain. Each pass starts fresh processes for each input. A [balanced order](../../tools/launcher/internal/qualification/release_timing_windows_test.go) gives each build each position once and every adjacent pair once per four rounds. All four run the same number of calls. Giga checks HTTP responses and service behavior using the existing database and conformance fixtures.

- `artifacts.json` records compiler and application digests, source fingerprints, launch options, file sizes, separate build, bundle, first preparation and repair durations, [worker stage timings and peak working set](launcher.md#staging-compilation-and-recovery) for both activations, and [per-function object differences](../../tools/launcher/internal/qualification/release_objects_windows_test.go) against the snapshot. The diagnostic matches uniformly renumbered compiler-generated bodies only when symbol counts, emission order, name families and suffixes agree. It compares instructions and symbolic calls after that alignment. The stricter comparison between current source and decoded HIR uses the original object offsets. The two compiler installations must remain unchanged.
- `pass-*/` holds the input and result identities, startup measurements, clock rates, per-round ticks, worker cycles and system load. `ReadyNS` measures wall time through initialization and the initial benchmark handshake. It includes `LaunchNS`, the time the controller spent inside `Cmd.Start`. `ReadyCycles` is the worker's cumulative cycle count just after that handshake, before service conformance or warm-up. The process can already be running during the launch call. Worker cycles exclude the separate database and test controller. Each trial also records the worker memory counters after warm-up and at the end of the run. The peak working set includes process startup and service conformance checks.
- `comparison.json` gives the [paired median ratios](../../tools/launcher/internal/qualification/release_score_windows_test.go) per input and the geometric mean across equally weighted inputs and passes. Each group and input also includes the range of its ratios across complete passes and its median worker readiness time in nanoseconds. Memory summaries give median peak working set and final private bytes. Individual inputs report median throughput in calls per second or HTTP requests per second for Giga. The range describes variation between passes on this machine. A ratio above 1 means the first build took more time or cycles. The installed and full HIR builds provide a same-code control for timing noise.
- `bounds.json` reports [simultaneous intervals](../../tools/launcher/internal/qualification/release_bounds_windows_test.go) for the median across process groups. Within a pass the suite ratio is the geometric mean of its input ratios. Each pass counts once, regardless of how many rounds, calls or HTTP requests it contains. The report covers every input and suite, both elapsed time and worker cycles, and both installed versus snapshot and installed versus direct HIR.

The short command above checks correctness and the measurement path. For a longer local qualification use `-release-passes 24 -release-rounds 32 -release-ms 8 -release-warm 100` and allow `-timeout=8h`. The two-sided sign intervals use binomial tails with a Bonferroni correction across all reported comparisons. With 116 inputs, three suites and 24 completed passes, the bounds are the third and twenty-second ordered ratios for a nominal simultaneous confidence of at least 95%. This assumes independent passes from the same distribution. Shared machine load and temperature drift can compromise that assumption.

By default each process starts from the original build or installation path. For a separate experiment, add `-release-fresh-images` and choose a pass count divisible by four. Each pass uses [new copies](../../tools/launcher/internal/qualification/release_images_windows_test.go) of all four executables in equal-length paths on the same host. The test verifies their full file digests, including receipts, before and after the pass. It rotates the four paths independently of round order. In `artifacts.json`, each row of `ImageSlots` maps path slots to build indices in `Modes` for one pass. Copying is outside the measurement. Compare this experiment separately if a persistent difference between the two HIR builds suggests a bias tied to an individual file or path.

The working margins are 1% at suite level and 3% per input. The upper bound must be below the slowdown margin and the control interval inside the reciprocal and positive margins. A wide interval, a noisy control or too few passes leaves the result unresolved. This measurement tests repeatability on the selected host and does not establish zero overhead. Investigate a repeatable slowdown even if it is small.

Use the `RepeatCases` list or `-release-cases tickets,live_desk` to repeat specific inputs, optionally with `-release-size standard`. A four-round pass is useful for checking the harness. For timing, run without competing builds and repeat changes of 5% or more, checking the same-code control before drawing conclusions. Keep the results separate from the benchmarker's language rankings.

## Working on the toolchain

Follow [project conventions](../conventions.md) in Hapanta code. Keep tests beside the component they exercise. Use Go for process orchestration, native tests for runtime and ABI behavior and Hapanta fixtures for language behavior. Keep the build independent of absolute paths on a developer's machine.

Run `hapanta fmt` from the checkout root to check `library` and `tools`. Review the list before applying `hapanta fmt -w`. See the [formatter guide](../../tools/formatter/README.md) for exclusions and narrower checks. Preserve literal lookup tables, diagnostic positions and quoted bytes. Use the root clang-format configuration for native code and gofmt for Go. Explain local formatter exclusions.

Separate mechanical edits from algorithm changes. If a change can affect numerical grouping, conversions, traversal or request order, check the observable results before comparing [benchmark runs](../../tools/benchmarker/README.md#compare-saved-runs). Inspect the generated loops and allocation paths on the same target. Keep the measurements with the configuration that produced them.
