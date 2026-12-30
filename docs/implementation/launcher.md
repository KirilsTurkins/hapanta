# One launcher and two compiler builds

[Implementation](README.md) · [Publisher walkthrough](distribution.md) · [Release contract](release-format.md) · [Host guard](host.md)

A desktop user receives `App.exe`. Opening it verifies the release, builds the machine-specific application if needed and starts it. Reopening it on the same hardware skips unpacking, HIR admission, compilation and linking. The downloaded file remains byte-for-byte unchanged, even if it is read-only. The launcher writes to a private per-user cache. A managed service instead starts a prepared local executable directly.

## The two builds

| Product | Responsibilities |
| --- | --- |
| `hapanta.exe` | Source, workspaces, packages, tests, diagnostics, analysis, debug products, publication, bundling and direct local compilation of source or HIR |
| `hapanta-finalize.exe` | Admission of one staged HIR, checking support and local approvals, probing the host, compiling and linking one candidate or checking a saved machine descriptor |
| `hapanta-launcher.exe` | Go template for `bundle`. The publisher combines it with the release, finalizer and selected native support. Only the resulting application bundle goes to users. |

[The compiler targets](../../compiler/Targets.cmake) and [native support builder](../../cmake/NativeSupport.cmake) share a single local pipeline, optimizer, scheduler, object representation and Windows image writer. The worker keeps all of the code-generation paths. It omits source parsing, workspace search, language analysis, testing commands and the developer CLI. Building Hapanta itself requires Go 1.22 or newer and the Windows x64 C++ toolchain. A developer with a matching Hapanta installation can package a development release without invoking Go, MSVC or an external linker. Production signing also uses the SDK signing tool. The build [pins the worker in the template](../../cmake/BuildLauncher.cmake) and pins both in the full compiler. Use the template, worker and support archives from the same configuration.

### What has to be portable

The Go launcher targets Windows AMD64 with `GOAMD64=v1` and CGO disabled. The publisher sets the GUI subsystem for an application with a window role and the console subsystem otherwise. The launcher, compiler and platform startup must work on a baseline Windows x64 CPU. The application receives its own ISA and placement requirements only after the actual destination probe. `--scalar` and other developer ceilings never enable arbitrary cross-compilation.

## What goes inside the launcher

[The publisher](../../compiler/driver/bundle.cpp) verifies the HIR, checks component digests, chooses the native support profile and builds a temporary copy in the output directory. It uses [Windows Compression](https://learn.microsoft.com/en-us/windows/win32/cmpapi/using-the-compression-api) with LZMS and [PE resource updates](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-updateresourcew). A Windows manifest requests normal caller privileges. The staged resource bytes are verified before the final same-volume move.

| Resource | Content |
| --- | --- |
| `51001` | Canonical index with format, worker protocol, architecture, application identity, publisher, development flag, support profile, deployment mode and the three component descriptors |
| `51002` | Pinned local C++ finalizer, including its trusted standard edition and [component notices](../../cmake/LauncherNotices.cmake) |
| `51003` | The exact application `.hir`, including the transitive dependency closure, locked resources and publisher notices |
| `51004` | One compatible `.hps` support archive covering every declared role, even optional ones, and all required native providers |

The [Go reader](../../tools/launcher/internal/bundle/index_windows.go) requires canonical JSON for the index, including field order, known values and unique fields. It validates packed and expanded sizes and digests before each fixed-name file is staged. It rejects inconsistent release identities and holds the verified inputs open against modification during compilation. Limits include 16 KiB for the index, 32 MiB for each tool or platform component and 256 MiB for the release or finished bundle.

### Trust and publishing

Sign the HIR during publication with `pack --sign-cert`. The argument is the lowercase 64-digit SHA-256 fingerprint of the certificate in `CurrentUser\My`. The signer needs silent access to its private key. The [Windows signature adapter](../../compiler/artifact/trust.cpp) uses [CryptSignMessage](https://learn.microsoft.com/en-us/windows/win32/api/wincrypt/nf-wincrypt-cryptsignmessage) and [detached verification](https://learn.microsoft.com/en-us/windows/win32/api/wincrypt/nf-wincrypt-cryptverifydetachedmessagesignature) with a single SHA-256 signer. It verifies the code-signing certificate chain with cached revocation evidence.

For a signed release, `bundle --sign-cert` requires the same certificate. The publisher uses the SDK signing tool to sign and verify a staged copy of the worker and finally the complete launcher. The SHA-1 store thumbprint selects the certificate for that tool. Publisher identity uses the full certificate's SHA-256 fingerprint. The customer needs neither the signing tool nor a key. An organization's signing process must account for certificate lifetime, revocation cache freshness and renewal. This version offers no timestamp service, delegated signing, key rotation or online revocation fallback.

[The launcher verifies the Authenticode signer](../../tools/launcher/internal/bundle/trust_windows.go) with [WinVerifyTrust](https://learn.microsoft.com/en-us/windows/win32/api/wintrust/nf-wintrust-winverifytrust) and checks the actual signer fingerprint of both the launcher and the staged worker. A worker from another toolchain is also rejected. The compiler independently verifies the embedded signed HIR. An unsigned development package requires explicit publication consent and an interactive warning or explicit unattended opt-in. A damaged signature never becomes an unsigned package by policy.

A signature authenticates the publisher. It cannot certify application behavior or force Windows application-control policy to permit locally generated code. The resulting local executable has a machine receipt and a recorded file digest. It does not carry the publisher's Authenticode signature. Qualify deployment under the destination's actual policy.

## Desktop startup and service deployment

`hapanta bundle App.hir -o App.exe --deployment desktop` selects the default policy. Supply a signing identity or explicit development option as in the [walkthrough](distribution.md#try-a-development-release). The mode belongs to the publisher's final envelope. No launch argument can switch it. The direct developer command `hapanta build main.hap --deployment managed` also prepares a local native image.

### Desktop

1. [Validate the bundle](../../tools/launcher/internal/bundle/index_windows.go) and take a short-lived lock under `%LOCALAPPDATA%\Hapanta\desktop\<publisher>\<id>`. Development builds use a separate `development` directory. Concurrent launches share one compilation.
2. [Find the active generation](../../tools/launcher/launch_windows.go) using publisher, release, version, compiler digest, support digest, profile and local policy. Verify the sealed record, the notices and the executable. Hold the private executable open against replacement until process creation. Preserve arguments, streams, working directory and exit status.
3. On a miss, the [bootstrap](../../tools/launcher/main_windows.go) stages the release and checks the requested rights. Interactive launches can propose simple required roles for confirmation. Configured bindings need an explicit policy. Reuse earlier approvals only for the matching release and compiler. A different explicit policy requires a fresh `prepare`.
4. The [native entry point](../../runtime/platform/start.cpp) checks the machine receipt, allowed CPU set, feature mask and scheduling caches. When the application has GPU maps, a launcher start also checks the [selected adapters](gpu-adapters.md#device-identity-and-hac) for the classes of maps it uses. This includes a change to the second device on a hybrid system. A driver update or adapter replacement with the same supported instruction contracts needs no recompilation. Applications without a device plan skip both GPU drivers.
5. On an incompatible profile, the native guard signals a private inherited event **before** entering user code. The event and status 3 indicate a CPU mismatch. The same event and status 4 indicate a GPU target change with a compatible CPU. The launcher reports the hardware change, rebuilds with the approved settings and retries once. An application exit code on its own can never cause a second invocation. A failed build leaves the last committed generation intact. If only the GPU changed and temporary storage for staging is unavailable, the launcher can use the verified previous generation with its CPU implementation. This fallback requires unchanged permissions and full CPU admission. A direct, unwrapped desktop executable rejects an incompatible CPU. An unavailable GPU at dispatch keeps the computation on the CPU.

The ten-minute preparation limit does not bound application lifetime. The launcher releases the generation lock after creating the native process. The signed launcher remains the path to open on later launches. Copying that file to a new machine causes a new local build.

### Managed services

Bundle with `--deployment managed` and invoke `App.exe --hapanta prepare` during deployment on the target machine with the CPU set the service will use. The operator or supervisor starts the returned `path` on each service start. No launcher, cache lookup, hardware probe, compiler, update or recovery dialog runs on that path. The native entry still validates the local Windows receipt. Device execution acquires its driver only when a marked operation needs it. Preparation and rollback always check native CPU eligibility.

Moving the service, changing CPU allocation or switching host features requires a fresh preparation **before** launch. Managed code trusts the operator to preserve the permitted instruction set. Violating that contract can cause an illegal instruction. An unavailable GPU falls back to the CPU. Rerun preparation to take advantage of newly supported hardware. The example below runs a console process under the chosen supervisor.

### Launcher commands

Ordinary arguments belong to the application. Only a leading `--hapanta` enters the launcher interface. Use `App.exe --hapanta run -- --hapanta` to pass a literal first argument named `--hapanta`.

| Command after `--hapanta` | Effect |
| --- | --- |
| `--version` | Print the embedded Hapanta release number on standard output and exit before inspecting or installing the application. |
| `run [options] -- [arguments]` | Run a desktop application, automatically compiling when necessary. |
| `prepare` | Build and activate this exact release. A new approved policy replaces previous approvals. |
| `inspect` | Verify and describe the release, mode and component digests without creating a cache. Starts the pinned worker. |
| `repair` | Recompile the same release with the same approved policy. Also recovers a missing activation link when there is a unique matching record. |
| `rollback` | Reactivate the previous eligible generation with unchanged approvals. A newer launcher still requests its own release. |
| `uninstall` | Remove recognized local generations and links. Keep the downloaded executable and personal data. |

`--root DIRECTORY` selects an absolute directory on a local fixed drive. `--quiet` suppresses dialogs. Management commands then return JSON on stdout and errors on stderr. A run leaves stdout to the application. `--grant ROLE` approves a default binding. `--policy FILE.json` accepts one UTF-8 object up to 1 MiB and rejects duplicate roles. `--allow-unsigned` is for a trusted development fixture. An unsigned bundle requires explicit consent on every launch.

### Prepare a CLI starter

The [CLI starter](../../tools/starters/templates/cli/README.md) declares roles for arguments, standard output and terminal input. Build a development bundle on the publisher machine.

```powershell
hapanta new cli example
hapanta pack example --project-roles -o Command.hir
hapanta bundle Command.hir --deployment managed --allow-unsigned -o Command.exe
```

Copy `Command.exe` to the destination and prepare a local generation.

```powershell
$root = Join-Path $PWD 'applications'
$app = .\Command.exe --hapanta prepare --quiet --allow-unsigned --root $root --grant argv --grant stdout --grant terminal | ConvertFrom-Json
if ($LASTEXITCODE) { throw 'Preparation failed' }
& $app.path --version
```

Keep secrets out of bindings. Approved settings can enter the local program. The generation record holds them under user-scoped Windows data protection so a desktop rebuild needs no external policy file. A changed policy invalidates rollback to a differently approved generation. Protect deployment folders and the service account independently.

### Staging, compilation and recovery

1. Validate trust and sizes. Create a random private directory on a fixed drive. Check the [owner and protected ACL](../../tools/launcher/internal/platform/folders_windows.go) for the current account and SYSTEM. Stage only `hapanta-finalize.exe`, `application.hir` and `platform.hps`.
2. Run the [bounded request protocol](../../tools/launcher/internal/compiler/protocol.go) over pipes. Each request starts with `HPW2`. Inspect and build requests identify the graph and support by digest and specify the signed deployment mode. Only build carries sorted local grants. An eligibility request carries just a bounded startup descriptor from a verified file.
3. [Supervise the worker](../../tools/launcher/internal/compiler/job_windows.go) with a Windows job limited to one process and 2 GiB of process memory. Assign it before sending the request. The worker receives a minimal environment, a private working directory and an OS-only search path. It preserves `HAPANTA_GPU`, `CUDA_VISIBLE_DEVICES` and `ZE_AFFINITY_MASK` so the worker and the application see the same allowed devices. The launcher applies a ten-minute operation deadline. Preparation runs without a shell, external linker or application launch.
4. Under the per-application lock, [authenticate existing state](../../tools/launcher/internal/generation/record_windows.go). Refuse to overwrite an unrelated file. The worker creates `candidate.exe` and `NOTICE.txt`. Verify size and digest, copy into an exclusive generation directory, flush and seal the installation record using [per-user Windows data protection](https://learn.microsoft.com/en-us/windows/win32/api/dpapi/nf-dpapi-cryptprotectdata). The application receipt is separately provisioned for the local Windows installation.
5. [Activate](../../tools/launcher/internal/generation/transaction_windows.go) only after verifying the candidate, permissions and native eligibility. The commit point is a same-volume replacement of `<ID>.exe` with a hard link to the new generation. The old file remains active until that change. The executable's file identity determines which sealed record is current.
6. Retain the previous compatible generation for rollback. Remove verified obsolete files. Preserve unknown or modified material and report cleanup warnings. An interrupted operation can leave private staging or incomplete generation directories. They do not become active just because they exist.


The private store is `.hapanta-<ID>\g-<random>` under the chosen root. It contains `application.exe`, `NOTICE.txt` and `commit.bin`. The activation link names the same file. Quiet management reports the paths, CPU features, mask, cache sizes and instruction digests. `native.Managed` reports the startup policy. `native.Device` is 0 for no device work, 1 for CPU-only device maps, 75 for NVIDIA Turing or `0x10009a60` for Intel Xe-LP. Management returns 0 for success, 1 for an error and 2 for cancellation.

The [worker](../../compiler/worker/main.cpp) also reports the installation cost in `native.Build`. On rollback these measurements describe the generation being restored. The launcher never uses them to choose an optimization or decide whether a program may run.

| Field | Measurement |
| --- | --- |
| `AdmissionNS` | Read and authenticate HIR, reconstruct the checked application and verify the requested grants |
| `SupportNS` | Check pinned runtime support, decode its owned sections and check OS imports |
| `MachineNS` | Inspect the local execution domain and provision its receipt |
| `CompileNS` | Apply local lowering, transformations, specialization and machine code generation |
| `LinkNS` | Release the optimizer IR and link the native image |
| `OutputNS` | Hash, stage and recheck the application before returning the candidate |
| `PeakWorkingSet` | [Windows peak working set](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters) of this worker in bytes, or zero when unavailable |

The time fields are elapsed nanoseconds for the build request. Wall time for the whole preparation also covers process startup, unpacking, preflight inspection, activation and cleanup. The worker releases the raw support archive before building the optimizer IR. It releases that IR before allocating the final executable. [Memory accounting](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessmemoryinfo) and clocks are local diagnostics. They do not enter the portable graph or the installed image.

### Measuring startup

The [startup benchmark](../../tools/launcher/benchmark_windows_test.go) measures fresh desktop launches, launches through an existing cache, direct desktop execution and direct managed execution. All four run the same application, read an embedded resource and exit. It excludes publication and post-test cleanup. Each sample includes process creation and the wait for exit. Use a completed toolchain build in its own directory.

```powershell
$env:GOWORK = (Resolve-Path tools/launcher/go.work).Path
$build = Split-Path (Get-Command hapanta.exe).Source
go test ./tools/launcher -run '^$' -bench '^BenchmarkApplicationStartup$' -benchtime=7x -args -toolchain $build
```

This uses an unsigned development release with explicit approval on an isolated local profile. Production measurements also need publisher verification, the real workload and representative endpoint policies.

## Remove destination prerequisites

The release contains all reachable Hapanta equations. Trusted metadata in the worker authenticates them. The support archive contains the compiled platform implementation, including static runtime dependencies and the OS import list. Required Windows components are checked before activation. A service still needs its operational resources, such as a database directory or permitted network endpoint.

Some development APIs intentionally need a sibling developer compiler. QUIC exchange requires an external MsQuic installation. [Release inspection](../../compiler/release/file.cpp) reports these requirements from verified operation references. The offline bundler rejects those applications before publication. Pure functions in the same packages remain usable. User-controlled process launches and external services are governed by application policy and cannot be provided by the compiler.

### A small native link step

The [Hapanta generator](../../common/support/main.hap) reads the [profile declarations](../../common/support/profiles.def) and writes the [Go catalog](../../tools/launcher/support/catalog.go) used by the launcher and its release qualification tests. This checked-in table lets Go build the launcher before the new compiler exists. The [installer](../../tools/installer/kit.hap) asks the generator for the archive names to include. To inspect that list, run `hapanta run common/support --grant argv -- --archives` from the checkout root.

After changing a profile, regenerate the table and run `support.inventory` to check it against the declarations.

```sh
hapanta run common/support --grant argv --grant files=replace:tools/launcher/support -- --write
ctest --preset verify -R '^support[.](inventory|profiles|reference)$'
```

Each support profile combines runtime capabilities such as security operations, sockets, local storage, USB, fonts, media capture or window services. [The root enumerator](../../compiler/link/roots.cpp) reads the first-party runtime archive's COFF index once for the entire inventory. It retains every general optimizer helper, the Windows host imports and the CRT stack probe, then filters role and standard-provider entry points according to [the profile contract](../../compiler/link/profiles.hpp). Profiles marked for windows carry the required application manifest. The linker selects the first profile in declaration order covering the requested providers and manifest. Broad fallback profiles cover combinations that have no dedicated entry. The compiler checks that the build and runtime catalogs agree, that each profile can actually be selected and that both manifest variants have a complete fallback.

An argument or timer grant alone selects `core`. File metadata, file handles and disk I/O belong to `files`. Security operations and entropy use `secure`. A specialized byte-pair call and its regular provider share a capability group, so either implementation is available when the customer compiler chooses a calling convention. The runtime build uses [MSVC global data sections](https://learn.microsoft.com/en-us/cpp/build/reference/gw-optimize-global-data?view=msvc-170) and [function-level linking](https://learn.microsoft.com/en-us/cpp/build/reference/gy-enable-function-level-linking?view=msvc-170). This lets the linker drop unused functions and tables even when their translation unit supplies a shared helper. Both settings apply to Debug and Release. The [import check](../../library/tests/hosts/dependencies.hap) limits the CLI starter to Kernel32 and Crypt32.

Windows setup uses `setup` for the terminal and `setupui` for the windowed installer. The `deploy` grant and `std.app.deployment` calls both select the deployment provider group. A local database or job queue can use `local` without importing `Amsi.dll` or the window API for PATH notifications.

Both ordinary clock access and named time zones work with the core profile. A program that uses `Europe/Berlin` reaches the [standard library’s transition index](../../library/packages/time/civil/transitions.hap) through its calendar calls. A service that borrows a socket and uses security operations can select the sockets profile without pulling in local storage. These decisions depend on the verified program, including optional roles and dynamic branches.

The Microsoft linker runs when building Hapanta. It resolves the platform, CRT and Windows SDK contributions with no application and no PE entry point. [The collector](../../compiler/link/collect.cpp) extracts the sections, import and directory metadata, runtime symbol RVAs and two unresolved entry bridges. Archive digests are compiled into the local linker. Neither a generic application nor a destination SDK command is distributed.

During preparation the [local linker](../../compiler/link/native.cpp) checks the selected archive, places the locally emitted object, resolves PC-relative calls and image-relative references and binds both bridges. [The PE writer](../../compiler/link/pe.cpp) emits a new PE32+ application. It combines the sorted x64 exception tables, retains TLS, load configuration, relocation and import data, and separates executable `.htext` from read-only `.hdata`. The same writer links direct builds. The developer may also request an ordinary [COFF object](../../compiler/object/coff.cpp).

### Why the publisher must include fallback support

A narrow destination may need a generic helper for a computation that inlines on a wider CPU. A release must include support for every legal destination choice. Profile selection covers all required and optional roles and the verified provider set, including calls inside dynamic branches. An unknown reference fails linking. The selection never depends on which ISA is available on the publisher's computer.

### Control size without weakening optimization

The launcher contains a compiler even for very small programs. Measure compressed HIR, worker size, support size, cold preparation, cached startup and application work independently. [Testing](testing.md) describes the release measurements.

## Clean-machine acceptance

[Launcher tests](../../tools/launcher/lifecycle_windows_test.go) exercise a real bundle in a private environment with an OS-only search path. They remove loose inputs before preparation and verify that the generated native program runs independently. [Desktop tests](../../tools/launcher/adaptive_windows_test.go) launch the same downloaded file repeatedly and verify single compilation across concurrent launches, CPU affinity changes, unchanged bytes and correct application exit status. [Worker tests](../../tools/launcher/internal/compiler/worker_windows_test.go) check the PE layout, hardware descriptor, exclusive output creation and native behavior. [Offline report tests](../../tools/launcher/report_windows_test.go) ship a private dependency and check a table read from the destination. They cover changed row widths, permuted axes and a dynamically selected shape fault. A separate test checks the full compiler's release entry points in an isolated folder. [The starter test](testing.md#publish-and-install-a-real-starter) produces a reusable setup for [independent destination tests](testing.md#repeat-the-starter-check-on-another-machine). [The desktop starter test](../../library/tests/hosts/window.hap) installs with a local hidden-window policy and exercises native edits, validation, reset, closing and uninstallation. [CPU-set tests](../../tools/launcher/domain_windows_test.go) narrow the test process and its descendants, compare the HIR bytes, exercise the startup guard, reject a stale rollback and repair the same release. [Signature tests](../../compiler/tests/signature.cpp) use an ephemeral key and a process-local memory store. None changes Windows trust settings.

The [starter suite](../../tools/launcher/starters_windows_test.go) checks the declared roles and prepares the CLI, desktop and backend applications with destination-specific settings.

Before deployment, repeat the following checks on independent clean Windows x64 machines.

- Test the signed product with the intended publisher, fresh and stale revocation caches, offline operation and the actual application-control policy.
- Start without a developer compiler, source directory, standard library, Go, SDK, Visual Studio, runtime redistributable or development environment on the destination. Check both interactive and managed policy flows.
- Exercise narrow and wide CPUs, changed affinity, absent optional OS components, a foreign receipt and recovery through repair. A diagnostic ceiling on one CPU cannot qualify different hardware.
- Interrupt staging, compilation and activation. Check simultaneous preparation, modified artifacts, missing disk space, a locked executable, update, role changes, rollback and removal. Preserve unrelated user files.
- Measure bundle size, memory, cold compilation, local link, startup, application work and service responses separately. Compare against direct builds as described in [performance qualification](distribution.md#performance-is-a-release-condition).
