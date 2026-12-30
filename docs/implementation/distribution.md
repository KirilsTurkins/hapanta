# Ship one Hapanta application and compile it locally

[Implementation](README.md) · [Compiler stages](compiler.md) · [Release format](release-format.md) · [Go launcher](launcher.md) · [Local deployment](host.md)

**Ship one `App.exe` on Windows.** The desktop user opens it directly. On first launch the embedded Go launcher verifies the release and the small C++ compiler turns its checked `.hir` into a locally optimized native application. The original bundle stays intact. A warm start verifies and reuses the native generation. A [managed service](launcher.md#managed-services) prepares it once during deployment. Neither path requires source, an installed standard library, a development SDK or a package download.

On [Linux and macOS](#development-hir-on-linux-and-macos), developers can test HIR using the local compiler.

The HIR reader checks the [file format](release-format.md#a-single-release-file), language revision, producer, provider contract and standard library identity. Keep the matching toolchain and private site map with each release. The implementation and the [qualification work](#performance-is-a-release-condition) cover different questions. Before a production rollout, run the [clean-machine checks](launcher.md#clean-machine-acceptance) for the actual publisher and deployment environment.

For an application with optional components, a custom install directory or user PATH settings, use the [Hapanta installer](../../tools/installer/README.md). Its `deploy` grant permits [staging and running software](../library/catalog/execution.md#software-deployment) as the current user. Grant it only to trusted setup programs.

## What a customer receives

The launcher supplies the [Hapanta component notices](../licensing.md#what-to-redistribute). For a native binary or raw HIR shipped separately, include `standard/NOTICE.txt` from the matching installation and the notices for additional dependencies and resources.

The application author can keep the original `.hap` files, comments, test cases and private build environment. The HIR still reveals computation, constants, public names, data relationships and packaged resources. Someone with the launcher can study these. Keep secrets and any algorithm that must remain confidential on a controlled service.

The portable component is the **checked algorithm**. The Windows launcher envelope contains baseline Windows x64 code so that it can unpack and run the compiler. Every application image is built locally for the actual process CPU set. There is no generic application target.

```text
Developer                                       Destination
  .hap and locked dependencies                    App.exe
  ↓ strict parse, resolve, bind                       ↓ verify, unpack and inspect
  checked program → project, check and sign → one .hir file
       │                                             ↓ decode, authenticate and rebind
       └────────────── verified application graph ───┘
                                ↓
               approved launch roles + local machine
                                ↓
                  recognize and lower equations
                                ↓
              verify → optimize → verify → schedule
                                ↓
              custom x64 + eligible GPU modules → local PE
                                ↓
                      native startup guard
```

### Try a development release

Save the following as `main.hap`. An application can choose a different entry file.

```hapanta
⎕ Main env ⇐ ⟨status: 0, help: env.argv[0]⟩
```

Run these commands in a new directory with the full compiler on `PATH`. The private site map stays with the developer.

```powershell
hapanta pack main.hap -o Welcome.hir --require argv --app-version 1.0.0 --source-map Welcome.private.json
hapanta inspect-release Welcome.hir
hapanta check Welcome.hir --allow-unsigned
hapanta run Welcome.hir --allow-unsigned --grant argv -- Ada
hapanta bundle Welcome.hir -o Welcome.exe --allow-unsigned
```

Copy **only `Welcome.exe`** to the destination. For a trusted development build use the explicit opt-in below. The second launch reuses the approved settings. The launcher leaves stdout to the application.

```powershell
.\Welcome.exe --hapanta inspect --quiet --allow-unsigned | ConvertFrom-Json
.\Welcome.exe --hapanta run --quiet --allow-unsigned --grant argv -- Ada
.\Welcome.exe --hapanta run --quiet --allow-unsigned -- Grace
```

The two runs print `Ada` and `Grace`. A signed desktop release can be called as `.\Welcome.exe Ada`, with a first-use prompt when grants need approval. After a hardware change the same launcher can rebuild from its embedded release. See [launcher commands](launcher.md#launcher-commands) for preparation, local policy changes and recovery.

### Development HIR on Linux and macOS

Use the `build/main.hap` and local compiler from the [Linux](linux.md#compile-a-program) or [macOS](macos.md#compile-and-inspect-a-program) walkthrough. From the repository root, run these commands with a fresh output name.

```sh
build/hapanta pack build/main.hap -o build/sum.hir
build/hapanta inspect-release build/sum.hir --json
build/hapanta check build/sum.hir --allow-unsigned
build/hapanta run build/sum.hir --allow-unsigned
```

The example prints `6`. Restrict `--allow-unsigned` to development artifacts you trust. Both previews require the matching compiler, local support archives and system link tools. The compiler embeds the trusted standard library identity. The HIR carries the selected definitions. A missing [provider](README.md#shared-linux-and-macos-services) can still prevent native linking. The previews reject signatures they cannot verify. Publisher signing and self-compiling application bundles require Windows.

### Publish a signed build

Use your code-signing certificate's lowercase SHA-256 fingerprint in `$publisher`. A signed release requires the corresponding private key in the publisher's Windows certificate environment and the Windows SDK signing tool on the packaging computer. The customer needs appropriate trust and current offline revocation evidence. No option in a release can add a trusted root.

```powershell
hapanta pack main.hap -o Welcome.hir --require argv --app-version 1.0.0 --sign-cert $publisher
hapanta bundle Welcome.hir -o Welcome.exe --sign-cert $publisher
```

The publisher rejects output paths that would replace input resources or notice files. Use fresh output paths or pass `--force` to replace intentional outputs. The HIR signature, staged compiler signature and outer launcher signature belong to the same publisher. Local compilation does not transfer the publisher's private key or an Authenticode signature to the generated application. Check local application-control policy before choosing this deployment path.

### Choose the application inputs

| Command or option | Contract |
| --- | --- |
| `pack FILE.hap -o App.hir` | Resolve a file and its imports. Preserve root statements in execution order and the optional exported request `Main`. Imported modules never supply a second application entry. |
| `pack DIRECTORY -o App.hir` | Select the package's declared `module.Main`. An explicit source path also works. |
| `--id ID` and `--app-version VERSION` | Default to the output filename stem and `1`. The application version is independent of the compiler release. Use an ASCII letter or digit first, followed by letters, digits, dot, underscore or hyphen, up to 80 characters. Consecutive or final dots and reserved application device names are invalid. Keep a stable ID for updates. |
| `--require ROLE` and `--optional ROLE` | Declare the maximum set of launch slots. Configuration comes from the operator at local compilation. Grant names may appear only once in each set, and the sets must be disjoint. |
| `--project-roles` | With a directory, make the development profile's grant names required and preserve the transactional queue constraint. This opt-in keeps development provider settings out of a release. Review the roles before shipping. |
| `--resource NAME=FILE` | Include the exact file bytes as `env.resources.NAME`. Repeat for more resources. Application launch resources and role declarations require an exported request `Main`. |
| `--notice FILE` | Include publisher-supplied UTF-8 notices. Repeat in order for dependency attributions. The launcher adds component notices and reports the resulting `NOTICE.txt` path. |
| `--source-map FILE.json` | Write a separate private mapping from release identity and site IDs to source files, locations and available names. Keep this file out of public artifacts. |
| `inspect-release App.hir [--json]` | Verify and describe a file without a CPU probe or launch. It identifies unsigned development releases and still verifies every signed release. Review the lock, resources, requested roles and external requirements. |
| `check App.hir` | Verify a publisher release without compiling it. With explicit grants, also check the supplied approval set. An unsigned development input requires `--allow-unsigned`. |
| `build`, `run` or `explain` with `App.hir` | Use the same validated graph as the launcher, an explicit local approval set and the current machine. Developer diagnostics may impose instruction ceilings. `build` can also write a local COFF file with `--object`. |
| `bundle App.hir -o App.exe` | Select compatible offline support based on the verified dependency closure and all declared roles. Choose `--sign-cert` for production or `--allow-unsigned` for a development fixture. |
| `--deployment desktop` or `--deployment managed` | Use with `bundle` or a local application `build`. Desktop checks CPU compatibility on each launch. Managed services rely on operator-controlled placement after preparation. |

The role list is a launch contract. The compiler does not infer a complete policy from arbitrary record access, callbacks, network input or data read from files. A required role must be approved. A missing optional field can still fault if the program reads it without a presence check. A provider can reject an invalid setting when initialized. Review local grants independently of the release signer.

Keep tests, integration profiles, source inspection, native kernel exports and debug builds on the source side. A release supplies a closed application. It has no importable binary-library ABI. See [the verified graph](release-format.md) for what crosses this boundary.

## Where the compiler splits

| Boundary | Code and invariant |
| --- | --- |
| Source resolution | [Workspace](../../compiler/workspace/packages.cpp) resolves and prunes the closure. [Binding](../../compiler/workspace/bind.cpp) removes test-only references, detaches owned terms, assigns site IDs and closes import edges. |
| Semantic checks | [Resolution](../../compiler/semantics/passes.cpp) records lexical slots, captures, form obligations and native dependencies with target rewrites disabled. It discards the checking IR. [Admission](../../compiler/hir/program.cpp) repeats resolution on a submitted public graph and verifies the entire claimed edge stream. |
| Publication | [Projection](../../compiler/release/project.cpp) removes source locations and private names. The [writer and reader](../../compiler/release/file.cpp) share canonical records. The publisher reads back the bytes before publishing. |
| Local compilation | [The shared pipeline](../../compiler/pipeline/local.cpp) requires a verified graph and `LocalMachine`. [Lowering](../../compiler/semantics/lower.cpp) specializes with the actual FMA and AVX2 capabilities. [Optimization](../../compiler/transform/optimize.cpp) and [code generation](../../compiler/x64/generate.cpp) retain the ordinary pass order. |
| Local link | [The same linker](../../compiler/link/native.cpp) consumes the generated object image in both compiler builds. A separately requested COFF file is a local development product. |

In-memory source builds skip publication and serialization. `--ir-before` is a useful diagnostic **after** local lowering. Its selected helper calls, addresses, guards, launch bindings and specialized plans belong to a particular compilation. Shipping it would freeze some of the important decisions too early.

### A small counterexample

This equation follows the compiler's [FMA regression test](../../compiler/tests/app/fma_test.go).

```hapanta
a∷f64 Keep b∷f64 ←
    z ← std.math.number.Fma ⟨x: a, y: b, add: a + b⟩
    (z + a) - b
```

On a machine with FMA and AVX-512, an unrestricted build inserted `hp_guarded_map` in the verified functions printed by `--ir-before` and selected a masked eight-lane `f64` loop. `--max256` retained the same wrapper and selected four lanes. `--sse2` and `--scalar` omitted that wrapper already at the earlier print point. The same HIR feeds all four builds. See [the bound form of this call](release-format.md#a-recognizer-that-crosses-the-release-boundary). It expresses a single-rounding fused operation, its inputs, guard behavior and continuation. The target can choose a supported vector instruction or the exact fallback. Ordinary multiplication followed by addition keeps its separate roundings.

The `release.fma` test packages one program, removes the source and checks 388 results against independently rounded values on every diagnostic ceiling and with optimization disabled. It checks the generated instructions for FMA on eligible targets. The launcher then compiles the same HIR with an OS-only search path. Its linked instructions must match the full compiler's local build. The test removes the launcher and loose HIR before running the installed application.

## Current HAC behavior

Hardware Adaptive Compilation already changes generated code. The local execution rule also prevents a program from silently running in an incompatible environment. Those two properties have different evidence.

| Decision | Current implementation |
| --- | --- |
| Where execution is allowed | The [host probe](../../include/hapanta/detail/probe.hpp) requires native Windows x64 and a single processor group. It temporarily places a thread on each allowed logical processor, checks CPU and OS register support and intersects capabilities. A process pinned to one logical CPU is compiled for that domain. |
| Which code is legal | [LocalMachine](../../compiler/machine/local.cpp) validates the installation receipt and selects usable AVX, AVX2, FMA, AVX-512F, AVX-512VL and POPCNT features subject to diagnostic limits. Legal availability does not force the widest path. |
| Which algorithms are emitted | FMA maps, AVX2 product norms, [statistics](../../compiler/x64/statistics.cpp), [transposed sums](../../compiler/x64/loops/scans.hpp), bounded numerical helpers and other operations can take different implementations. The selected algorithm can matter much more than instruction width. |
| How to schedule them | The [scheduler](../../compiler/schedule/plan.cpp) uses L1 data capacity for cache-resident maps, L2 for axis tiles and L3 for streaming thresholds. The [value backend](../../compiler/x64/values.cpp) uses an L1-dependent batch limit. [Runtime work sharing](../../runtime/platform/work.cpp) also uses visible cores, problem size and a worker limit. |
| Whether a local product still runs | The [emitter](../../compiler/x64/generate.cpp) records requirements, cache sizes, the observed CPU features and allowed mask, device target and local receipt. [Desktop startup](../../runtime/platform/start.cpp) checks [compatibility](../../include/hapanta/native.hpp) before application entry. Managed startup checks the machine receipt and relies on deployment to enforce placement. |


The toolchain builder derives [native support archives](launcher.md#a-small-native-link-step) from the runtime. Local application builds use these archives directly. Costs inside the compiled runtime, external services and I/O can dominate wall time. Fleet provisioning and centralized rollback policy remain separate deployment concerns.

The [benchmarker](../../tools/benchmarker/capture/build.hap) normally selects `--max256` and one Hapanta worker. The [measurement engine](../../tools/benchmarker/capture/experiment.hap) pins compilation and execution to one logical CPU. That exercises a subset of HAC. The same benchmark also sets instruction ceilings for the other languages. A lead over another compiler cannot be attributed solely to destination compilation.

`--max256` disables AVX-512 while retaining eligible 256-bit paths and FMA. `--sse2` disables AVX and FMA selection. `--scalar` selects scalar numerical paths. These switches impose diagnostic limits. They do not model an entire processor. POPCNT has an independent capability check. The linked runtime has its own choices. `--no-opt` changes many algorithmic transformations at once. All of these still enforce local eligibility. Comparing ceilings measures the combined effect of instructions and the implementations enabled by them. It does not isolate cache tuning, worker scaling, or a separate benefit from prohibiting a generic executable. A separately built executable with identical instructions, data and layout would have the same steady-state work.

### Measure the effect of host selection

Run `hapanta host` in the intended CPU allocation. Compare `hapanta explain` for the same program and inputs at the default setting and with a diagnostic ceiling such as `--scalar`. On x64, `--sse2` and `--max256` restrict instruction choices further than an unrestricted build on a wider host. The generated plan can change its algorithm as well as its vector width.

For a reproducible comparison, record the compiler and input identities, worker count, CPU affinity, cache sizes and instruction set. [Compare generated code](../../tools/benchmarker/machine-code.md) before attributing an elapsed-time difference to the compiler. If both builds select identical instructions, compare host load and data movement. For Giga include the HTTP clients and database in end-to-end measurements. The [four-build check](testing.md#compare-performance-against-a-snapshot) separates machine selection from the cost of packaging.

## Performance is a release condition

Use independent comparisons. Two routes through a shared optimizer can agree even if both lost an opportunity relative to a previous compiler.

| Comparison | Required checks |
| --- | --- |
| Previous source compiler and current source compiler | Freeze the source, dependencies, fixtures, options, access settings, environment and CPU set. Compare outputs, diagnostics, functions, kernel choices and fallbacks. Investigate changed instructions. |
| In-memory public graph and decoded graph | Require identical canonical bytes and module locks after a round trip, followed by identical local COFF objects. [Compiler tests](../../compiler/tests/hir.cpp) cover native, 256-bit, SSE2 and scalar ceilings. |
| Direct source and decoded HIR | Preserve computation and fault order. Match raw instructions, relocation locations and kinds, code and external targets, and unwind data. Source paths and private names change literal storage and its offsets. After checking those substitutions against binding tables and the private site map, [re-emit the source IR](../../compiler/tests/equivalence.hpp) with only those substitutions and compare the entire object including data and references. |
| Full compiler and launcher worker | Match the entire linked executable for the same HIR, approved settings and machine. Exclude only the bytes of the freshly sealed Windows receipt, keeping the offset, size and requirement flags. [The benchmark application test](../../tools/launcher/internal/qualification/release_windows_test.go) checks the real runner and Giga service after first installation and repair. |

For runtime comparisons use the [repeatable four-build comparison](testing.md#compare-performance-against-a-snapshot) with the [current benchmark inputs](../../tools/benchmarker/README.md), identical seeds, fixed affinity and worker limits. Check answers, HTTP replies and persisted state before timing. Rotate run order, repeat with fresh processes and include identical-code controls. Separate time in the application from time in setup, compiler, services and the test controller. Report uncertainty at suite and workload level. Use a prespecified noise threshold and repeat any apparent regression. A compiler comparison on one host cannot establish performance on another processor.

Desktop startup checks the release and reuses a compatible native image without invoking the compiler. Managed startup goes directly to that image. Neither application executes HIR during its workload.

### Main trade-offs

| Concern | Operational consequence |
| --- | --- |
| Confidentiality | Private source maps stay with the publisher. Treat constants, structure, resources, public names and required module identities as visible. |
| Installation cost | The Go bootstrap, C++ compiler and runtime support add a fixed cost. Local compilation takes time and may be restricted by machine policy. |
| Versioning | A standard-library change requires repacking with the corresponding edition. Record both the HIR identity and compiler and platform digests. Plan testing and updates for each supported target. |
| Hardware changes | Changed affinity, unavailable instructions or a different Windows installation may require local repair. Narrowing a diagnostic ceiling never removes the machine requirement. |
| Release quality | A successful build establishes neither cross-machine compatibility nor universal speed. Qualify deployment, recovery and performance independently. |
