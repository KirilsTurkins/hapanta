# How Hapanta is implemented

[Documentation](../README.md) · [Language specification](../specification/README.md) · [License audit](license-audit.md)

Hapanta compiles source and checked HIR into machine-local programs. The compiler selects an x64 or ARM64 instruction generator after verifying the host. Windows uses a [local PE linker](../../compiler/link/native.cpp) with authenticated runtime support. [Linux](linux.md) uses the ELF64 object writer and the system link driver. [macOS](macos.md) uses Mach-O on Apple Silicon and Intel. A program can choose a shape or equation at runtime while executing code already generated for the local machine.

Use `hapanta --help` to check command arguments and the [specification](../specification/README.md) to determine the required observable result.

## Release targets

Hapanta 1 targets Windows x64. Full Linux, macOS and AMD GPU support is planned for Hapanta 2.

| Target | Current scope |
| --- | --- |
| Windows x64 | Native compilation, [application distribution](distribution.md) and the [Windows verification suite](testing.md). |
| [Linux x86-64](linux.md) | Developer preview with native CPU execution, ELF objects and development HIR. |
| [macOS on Intel and Apple Silicon](macos.md) | Developer preview with native CPU execution and Mach-O objects for the local architecture. |
| [GPU execution](gpu-adapters.md#initial-target-matrix) | Selected NVIDIA and Intel devices on Windows. Marked computations use the local CPU implementation on AMD GPUs and on the Linux and macOS previews. |

### Shared Linux and macOS services

The previews use the same public catalog as Windows. `check` and `pack` can succeed for a program that needs an unavailable provider. Before replacing an output, the [native linker](../../compiler/driver/posix/link.cpp) checks the references that remain after optimization.

| Area | Available on both previews |
| --- | --- |
| [Source tools](../../tools/README.md) | Workspace builds, offline restore, formatting, linting, LSP and DAP. Keep the four local tool executables beside `hapanta`. Debug commands and checkpoints use inherited pipes. |
| [Files and processes](../library/guides/system/operations.md) | Scoped file access, range locks, directory notifications, pipes, queues, shared regions, permits, process groups, lifecycle signals, host observations, terminals and serial devices. |
| [Networking](../library/guides/network/local.md) | TCP, UDP, multicast, Unix-domain streams and system DNS. ICMP echo needs permission to open a ping socket. HTTP clients and gateways support loopback and the [experimental TLS provider](tls.md) for HTTPS, local peers and sign-in. |
| [Persistence](../library/guides/storage/recovery.md) | Schema plans, migration, backups, restore to a fresh volume, job inspection and replay. The embedded storage format matches Windows. PostgreSQL requests TLS unless configured for explicit local development. |
| [Host services](../library/sources.md#cryptographic-inputs-and-results) | Hashing, authenticated encryption, DTLS key agreement, signature verification, offline certificate checks and FLAC. The OS supplies random bytes and credential storage. |

QUIC, audio devices, camera and screen capture, font services, some media codecs, online library restore and bundling applications remain outside the preview scope. The TLS provider needs native testing and security review. Toolchain [installers](../../tools/installer/README.md) and [development HIR](distribution.md#development-hir-on-linux-and-macos) serve different purposes.

See [verification on the native runners](testing.md#native-runners) for the HIR and code generation comparisons.

## Compilation pipeline

| Boundary | Code | Contract |
| --- | --- | --- |
| Syntax | [Lexer](../../compiler/syntax/source.cpp), [parser](../../compiler/syntax/parser.cpp), [source unit](../../compiler/syntax/unit.hpp) | Decode UTF-8, track source positions and parse statements |
| [Workspace and libraries](workspaces.md) | [Manifest reader](../../compiler/workspace/manifest.cpp), [project settings](../../compiler/workspace/project.cpp), [resolver](../../compiler/workspace/packages.cpp) | Validate local packages, restore exact release pins and select application and library targets |
| Checked HIR | [Binder](../../compiler/workspace/bind.cpp), [graph](../../compiler/hir/program.hpp), [admission](../../compiler/hir/program.cpp) | Close imports, assign sites and lexical slots, and reconstruct captures and obligations |
| Release | [Projection](../../compiler/release/project.cpp), [codec](../../compiler/release/graph.cpp), [file](../../compiler/release/file.cpp) | Verify a self-contained CPU-independent application and its lock |
| Source inspection | [Document](../../compiler/analysis/document.hpp), [snapshot](../../compiler/workspace/snapshot.hpp), [binding observer](../../compiler/semantics/frontend.hpp) | Return symbols, references and diagnostics for unsaved files using the [source analysis API](analysis.md) |
| Debug information | [Checkpoint table](../../compiler/ir/debug.hpp), [runtime frames](../../runtime/core/debug.cpp) | Relate source statements to verified native checkpoints by site number |
| Meaning | [Checks](../../compiler/semantics/check.cpp), [laws](../../compiler/semantics/laws.cpp), [equations](../../compiler/semantics/lower.cpp), [expressions](../../compiler/semantics/expression.cpp), [operators](../../compiler/semantics/verb.cpp) | Bind lexical names, track known forms and shapes, establish request boundaries, lower guards and build callable environments |
| Intermediate representation | [IR](../../compiler/ir/program.hpp), [verifier](../../compiler/ir/verify.cpp), [printer](../../compiler/ir/print.cpp) | Give each result one definition. Track value, literal, address and data arguments separately. Check forward control flow, graph dependencies and kernel signatures before and after the application passes |
| Array transformations | [Equation graphs](../../compiler/transform/kernel.cpp), [pass order](../../compiler/transform/optimize.cpp), [array regions](../../compiler/transform/regions.cpp) | Use type, axis, call target, data flow and use counts to decide when a whole expression has an equivalent loop |
| Scheduling | [Arithmetic plan](../../compiler/schedule/plan.cpp), [frame layout](../../compiler/machine/frame.cpp) | Choose operand locations, folded loads, unrolling, spills, return-register forwarding and reusable stack slots |
| Code generation | [Application calls](../../compiler/x64/application.cpp), [floating kernels](../../compiler/x64/kernel.cpp), [pack encoder](../../compiler/x64/pack.hpp), [target report](../../compiler/x64/generate.cpp) | Emit final x64 instructions and record the ISA actually required by all code paths |
| Object and link | [Image](../../compiler/object/image.cpp), [COFF writer](../../compiler/object/coff.cpp), [local linker](../../compiler/link/native.cpp), [PE writer](../../compiler/link/pe.cpp) | Resolve branches, helper calls, relocations and unwind tables and write the local image |
| Application launcher | [Publisher](../../compiler/driver/bundle.cpp), [worker](../../compiler/worker/main.cpp), [Go launcher](../../tools/launcher/main_windows.go) | Activate and launch a verified native generation or prepare a managed service |
| [Runtime](../../runtime/README.md) | [Calls](../../runtime/core/call.cpp), [cells](../../runtime/core/cells.cpp), [values](../../runtime/core/value.hpp), [arrays](../../runtime/array), [system calls](../../runtime/platform), [library adapters](../../runtime/standard) | Own values and closures, check dynamic agreement, run native operations, schedule parallel work and report faults at source locations |

The [stage interfaces](compiler.md#compiling-in-stages) let native clients inspect verified intermediate code on either side of whole-program optimization. The [driver](../../compiler/driver/main.cpp) routes commands. The [build options parser](../../compiler/driver/options.cpp) produces a typed request. [Build orchestration](../../compiler/driver/build.cpp) selects the installation and the [compilation pipeline](../../compiler/pipeline/compile.hpp) consumes explicit inputs. `inspect` emits a source report even while a statement is incomplete. `check` ends after semantic analysis and verification. `explain` selects machine code and prints its plan. `kernels` follows the pure export path and stops at an object. `build` links an application. `run` and `test` additionally start the corresponding executable.

Native compilation requires a validated `machine::LocalMachine`. The pipeline returns the verified program, an object image and a selection report. It never writes output files or starts a process. The driver owns [output publication](../../compiler/driver/link.cpp) and [process launching](../../compiler/driver/process.cpp). This keeps source inspection independent of the native target.

Two kinds of input determine the result. The source and package graph fix which values, errors and effects the program can expose. The host supplies the eligible CPU set, enabled instruction state and cache information. A different machine can select a different schedule while preserving the same observable result.

[Application distribution](distribution.md) keeps application compilation on the destination. A [Go launcher with the smaller C++ compiler](launcher.md) carries a [checked HIR payload](release-format.md) with the necessary standard-library equations. The publisher keeps the development sources and private diagnostic map.

## Follow a value through the system

### A pure library pipeline

Follow the [order pricing expression](compiler.md#resolving-a-file) through name resolution. In [the source](../../compiler/tests/regression/workspace/orders/price.hap), `Priced` pairs a quantity with a unit price, `Cost` multiplies them and `Bill` sums the line costs. The caller only needs the total. If the intermediate values do not escape, a single nest of native loops can read each quantity and price, accumulate the product and write one total per order. The calculation uses exact `ℤ`. An unqualified conversion to fixed-width SIMD would give the wrong semantics. The [numeric plan](simd.md#exact-integers) spells out the proof or recovery required.

A second example follows a [sliding window from library source to three packed loads](simd.md#optimizing-a-library-without-recognizing-its-name). It shows which facts an imported body adds beyond the public result form.

### An effectful service

```hapanta
⎕ store Submit edit ⇐
    Read ← store.read
    Commit ← store.commit
    ⟨found: plan⟩ ↞ ⎕ Read edit.id
    ⟨ready: next⟩ ↞ plan here.domain.Revise edit
    ⎕ Commit ⟨base: plan.version, next: next⟩
```

Calling `Submit` constructs a request. Performing it executes native control flow. A failed read returns before validation. A rejected edit returns before the write. The pure `Revise` step can contain optimized array regions. A conditional commit still occurs exactly once on the successful control path each time this request succeeds. Retrying is a separate application decision. The [runtime design](runtime.md#requests) details this boundary.

## Dynamic data with a finite program

AOT fixes the available code when the artifact is built. It need not fix every possible size of an image, number of orders or branch of a tagged result.

| Known when building | Learned while running | Native behavior |
| --- | --- | --- |
| Element form, named axes and exact sizes | Values | Direct specialized entry, possibly unrolled for small bound dimensions |
| Element form and rank | Extents and strides | Loops read parameters, check equalities and select contiguous or strided code |
| Closed set of record alternatives | Active tag | Native branch or jump table and the already compiled bodies |
| A compatible callback contract | Which callback was supplied | Direct call when known, otherwise a native function pointer plus environment |
| Array operation with a valid uniform contract | Rank or layout varies | A compiled loop walks a checked descriptor, with no traversal of source expressions |
| Required operation lacks a body or legal generic entry | No amount of runtime data can supply one | Fail the build with the unresolved call and package path |

A dynamic stride, a small matrix and the final three columns of a row may need scalar work. That code belongs to this machine's own build. If the machine no longer supports an emitted instruction, the separate launch check requests a rebuild before entering application code.

## Where to investigate a change

| Question | Engineering guide |
| --- | --- |
| Why does a call select a particular cell or report a particular error? | [Resolution, form analysis and lowering](compiler.md) |
| Why does this input materialize an array? | [Implemented transformations and their conditions](optimizations.md) |
| Can several outputs safely advance in parallel? | [SIMD and ordering](simd.md) |
| How do instructions, frame layout and relocation records fit together? | [Native backend](backend.md) |
| How do calls keep intermediate values alive and resume after effects? | [Value methods and recovery](value-methods.md) |
| Who owns a handle or a borrowed view? | [Runtime](runtime.md) |
| Which features are safe on a destination machine? | [Host inspection and deployment](host.md) |
| How does a marked verb run on a GPU? | [Native execution and examples](gpu.md), [CPU and GPU compilation](gpu-compiler.md), [device adapters](gpu-adapters.md) and [graphics](gpu-graphics.md) |
| Can a GPU run native instructions without a vendor driver API? | [Hardware evidence and Windows limits](gpu-feasibility.md) |
| Which tests and measurements should change? | [Verification](testing.md) and [benchmark protocol](../../tools/benchmarker/README.md#measurement-protocol) |

For library providers, follow the [release qualification checklist](../library/maintainers/evolution.md#qualification).
