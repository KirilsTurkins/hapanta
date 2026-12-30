# Compile on the machine that runs the program

[Overview](README.md) · [Custom backend](backend.md) · [SIMD](simd.md) · [Packages](../guides/packages.md) · [Probe implementation](../../include/hapanta/detail/probe.hpp)

A machine is the **execution environment the application can actually use**. A VM sees its guest CPU contract. A container sees the CPUs, quotas, memory and devices granted to the service on its current node. A development shell on the same computer may see more. Compile with the intended service restrictions in force. Desktop launches recheck the execution domain. Managed services rely on an operator keeping their prepared CPU allocation stable.

For [Linux x86-64](linux.md#hardware-checks-and-platform-coverage), the compiler checks the process affinity mask and provisions a receipt in memory. On [macOS](macos.md), the compiler checks the native process architecture and the system-wide CPU contract. An executable checks its deployment before entry. The managed deployment and launcher details here apply to Windows.

## Inspect this installation

Run `hapanta host` and compare the reported features with `hapanta explain compiler/tests/regression/numerics.hap --tests`. The [probe](../../include/hapanta/detail/probe.hpp) supplies execution eligibility. For Windows source development keep `hapanta.exe`, the matching `hapanta-*.hps` archives, `hapanta.local` and the entire `standard` directory together. Bundling also requires the matching worker and Go template. The application links its runtime statically. Its launch checks run even when the compiler and original source are absent.

### Hardware Adaptive Compilation (HAC)

HAC starts with the algorithm. Which results are observable? Can a sum consume a map directly? Can a recurrence carry differences between adjacent cells? The [optimizer](optimizations.md#changing-the-algorithm) answers these questions using the equations and their forms. The local backend chooses how to run each legal algorithm using the available instructions, cache sizes and CPU set. A wider vector only helps if that implementation saves work on this machine.

The [object generator](../../compiler/machine/generate.cpp) requires a [local machine](../../compiler/machine/local.cpp). Constructing it validates the installation receipt, inspects usable features and reads the cache topology. The generator checks the process CPU set against that observation. The [build driver](../../compiler/driver/build.cpp) reports the selected ceiling and the [application startup code](../../runtime/platform/start.cpp) checks compatibility before starting a program.

Every native application targets the local execution domain. `--max256`, `--sse2` and `--scalar` limit the numerical paths for experiments. `--no-opt` disables optional transformations. All still produce local artifacts with the same deployment checks. [Deployment tests](../../compiler/tests/app/deployment_windows_test.go) exercise these settings on objects and linked programs.

Publishers can [ship one application](distribution.md) in a [Go launcher](launcher.md) containing the checked `.hir`, the finalizer and the required platform support. The [release contract](release-format.md) leaves CPU features, device selection, the receipt and local role settings to the destination. The launcher carries a desktop or managed deployment policy.

The rest of this page distinguishes the current per-user launcher from wider deployment goals for a fleet. Multi-node activation, hardware calibration, container orchestration and a release registry remain deployment design work.

## Deployment protocol

1. **Resolve.** Freeze the exact input identities, application entry, transitive packages, library edition, language revision, compiler and runtime versions, required external interfaces and test inputs. The signed application launcher must contain all the materials for an offline local build on a clean supported OS.
2. **Stage.** Take a per-installation build lock and create a fresh generation. Keep the currently active generation available. The compiler parses metadata as data. It does not evaluate arbitrary package installation scripts.
3. **Observe.** Start a probe in the same placement and resource domain the service will use. Record the provenance and scope of each fact. Missing information stays unknown. A failed device query grants no permission to use that device.
4. **Compile.** Check the graph and its laws. Reuse only verified products of this installation. Compile changed Hapanta code, including dependencies and reachable library modules, with the local target. Generate the object image directly. Use the bundled linker, matching runtime support and permitted OS facilities. Reject unresolved external dependencies.
5. **Verify.** Check object headers, feature requirements, symbol closure, runtime compatibility, image layout and startup metadata. Perform application smoke tests in a separate restricted qualification environment. A privileged launcher must never run the application to establish validity.
6. **Commit.** Write and flush the manifest and files before switching a single active-generation reference. Readers acquire one generation as a unit. Recheck hardware requirements before activation. A changed hard assumption invalidates the candidate. A failed build never partially upgrades a running process.
7. **Launch.** Desktop startup checks local eligibility and requests a rebuild before user code if needed. Managed startup checks the receipt and relies on the operator to preserve the CPU allocation.

After preparation the local generation needs no staged worker or unpacked HIR. Keep the signed launcher as the desktop entry point. A managed service uses the verified generation path directly. See [startup policy](launcher.md#desktop-startup-and-service-deployment).

## Which hardware facts matter

Scan every supported hardware class through documented, unprivileged interfaces. Gather facts with a defined consumer. Serial numbers, unrelated personal devices, user files and inventory identifying a particular owner have no role in the optimizer.

| Observation | Used for correctness | Used for tuning |
| --- | --- | --- |
| Native process architecture, OS ABI, endianness, pointer width, page and allocation constraints | Object format, calling convention, representable offsets and valid mappings | Allocation granularity, buffer pools and page policy |
| Per-CPU instruction features and enabled register state | Which instructions and register families may execute | Choice among legal instructions, vector width and unroll factor |
| Eligible CPU sets, processor groups, hardware threads, cores and core classes | Scope of a safe instruction intersection or an enforced placement | Worker count, work sharing and preference for physical cores |
| Cache levels, sharing groups, line sizes and memory nodes | Correctness never relies on estimated cache capacity | Tile shape, buffer placement, avoiding false sharing and panel reuse |
| Effective CPU quota, process memory limits and available working space | Checked allocation and admission to a resource-bounded operation | Task grain, queue depth, bounded scratch and streaming instead of materialization |
| Visible devices for [marked computations and graphics](gpu.md) | Device instruction set, verified module and compatible execution adapter. Every function has a CPU path. | Compare host execution with GPU work, transfers, conversion, setup and observed times for comparable calls. |
| Storage, network and I/O interfaces a module actually uses | Required alignment, supported operations and availability at the point of use | Read size, queue depth, asynchronous batching and preferred transport |

Page size, for example, is a hard assumption only if generated code depends on a particular value. A buffer pool that reads the page size at initialization has no such requirement. Current free RAM, instantaneous frequency, battery level, thermal readings and transient network speed cannot make a binary permanently incompatible. Treat transient load through runtime resource management.

Useful platform interfaces include [Windows processor topology](https://learn.microsoft.com/en-us/windows/win32/api/sysinfoapi/nf-sysinfoapi-getlogicalprocessorinformationex), [processor groups](https://learn.microsoft.com/en-us/windows/win32/procthread/processor-groups), [DXGI adapter enumeration](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_6/nf-dxgi1_6-idxgifactory6-enumadapterbygpupreference), [Linux CPU topology](https://docs.kernel.org/admin-guide/cputopology.html), [affinity](https://man7.org/linux/man-pages/man2/sched_getaffinity.2.html) and [cgroup v2 resource controls](https://docs.kernel.org/admin-guide/cgroup-v2.html). Enumerating a device cannot establish that its drivers can run a particular kernel.

## The instruction safety rule

For a piece of code `K`, let `E` be every processor on which its thread can execute during that piece of work. For each CPU, intersect hardware support, guest exposure, enabled OS context state, thread permissions and process policy.

```text
usable(cpu) = hardware ∩ guest ∩ enabled state ∩ permission ∩ policy
safe(E)     = intersection of usable(cpu) for every cpu in E
legal(K,E)  = E is nonempty and requirements(K) ⊆ safe(E)
```

An unavailable instruction is never a performance hint. An unknown feature is excluded. On a homogeneous host this often results in one instruction family for the whole application. The selected width still depends on the work. A shorter vector or a scalar loop can win on small, strided or bandwidth-limited inputs.

**x86-64.** Check available CPUID leaves and subleaves. For AVX require XSAVE, OSXSAVE, AVX and OS-enabled XMM and YMM state. Execute `XGETBV` only after the enabling checks. Require the independent AVX2 bit for operations that need it. FMA is a separate feature and requires explicit source permission. AVX-512 needs the exact instruction subsets and enabled mask and extended vector state. Large state such as AMX may also require per-thread permission. See the [Intel architecture manuals](https://www.intel.com/content/www/us/en/developer/articles/technical/intel-sdm.html), [Windows extended state API](https://learn.microsoft.com/en-us/windows/win32/api/winbase/nf-winbase-getenabledxstatefeatures) and [Linux extended state rules](https://docs.kernel.org/arch/x86/xstate.html).

**Arm64.** Start from the operating system's hardware capabilities. A scalable-vector plan must tolerate every admitted thread vector length, or establish and check a specific length for each worker before entry. The current thread's width cannot become a public form. See [Linux Arm64 capabilities](https://docs.kernel.org/arch/arm64/elf_hwcaps.html) and [SVE thread state](https://docs.kernel.org/arch/arm64/sve.html).

**Mixed cores.** Suppose six eligible cores support an instruction and two do not. Code reachable by an ordinary migrating thread uses the common set. A future pinned pool may compile a separate local kernel if it has an enforceable placement guarantee for its whole lifetime. It must include callbacks and helper functions in the same check. A scheduler preference such as a [Windows CPU Set](https://learn.microsoft.com/en-us/windows/win32/procthread/cpu-sets) is insufficient as proof of confinement. Start with one common set. Add narrower execution domains only when their benefit and safety are demonstrated.

**After startup.** A point-in-time scan cannot protect an already executing instruction from an incompatible live migration. Require stable ISA exposure for the lifetime of a process or an OS or orchestration guarantee that workers are stopped before an incompatible change. For planned changes, drain requests, stop workers, re-probe and restart. Without such a guarantee, restrict the build to the platform's stable contract or reject that placement. Periodic polling alone cannot close this race.

## From facts to a decision

This example combines measurements from an early [packed arithmetic loop](backend.md#from-one-expression-to-bytes) with a proposed explanation of the decision. Its precise fields are illustrative. The current `host` and `explain` commands report the machine and object separately.

```text
Bias                 f32 scalar dyad, independent across the frame
eligible processors  16 logical, 8 cores, 1 NUMA node
visible caches       largest L2 1280 KiB, largest L3 24576 KiB
usable               AVX, AVX2, FMA
required by loop     AVX and enabled XMM/YMM state
selected             8 f32 values, unaligned loads, scalar remainder
declined             FMA would change rounding
irrelevant           AVX2 integer instructions, cache tiling for this simple map
```

The interaction with source structure matters. For a matrix product, a first tile estimate can bound the working set of an `m × k` panel, a `k × n` panel and an `m × n` output by `4 × (m×k + k×n + m×n)` bytes for `f32`. A tile of 32 rows, 128 terms and 64 columns occupies 57,344 bytes before packing, padding or extra buffers. Use the cache shared by the actual workers and reserve headroom for other data. This estimate generates candidates. Only measurement can establish which one wins. Tiles of the contracted dimension must preserve the carry in source order.

Optional calibration runs only bounded, deterministic compiler-owned kernels under an explicit installation policy, with limits on time, memory, threads and devices. Keep the samples and the chosen plan in the local record. Noise or a disabled calibration phase falls back to documented heuristics. No user workload or permission-bearing request is run to tune the machine.

## Reuse and invalidation

Keep three records separate.

- **Release lock.** Immutable package contents, edition, transitive versions, source maps, relevant tool versions, arithmetic semantics and build settings. Identical across destinations.
- **Local build receipt.** Installation namespace, actual ABI and toolchain, exact consumed input identities, selected layouts, placement promises, per-object requirements, linked dependency identities and test outcome. Cache lookup is local to the installation. A matching CPU model on a second machine never authorizes reuse.
- **Tuning record.** Observed cache sharing, effective quota, memory budget, chosen block shapes, policy and any measured samples. Record a chosen plan as an input when reproducing a build. A fresh measurement may legitimately choose different code.

| Change | Decision before application code runs |
| --- | --- |
| Same local release, same hard requirements and compatible local receipt | Reuse the locally built generation. No compilation on routine launch. |
| First install, copied files on another host, a new VM clone or a service moved to another node | Build on the destination. Provision a fresh local namespace even for a clone. |
| A required instruction or OS state disappears | Reject the old image before any specialized initializer. Build a legal local replacement or report the missing capability. |
| New ISA support or a different core topology with all requirements still legal | Re-plan affected regions locally. A verified old image remains usable while a better one is staged. |
| CPU quota or memory budget falls | Recompute worker and scratch limits. Rebuild only code that baked in an invalid assumption. |
| A rendering device becomes unavailable | Use a supported rendering fallback if the application allows it, or report the missing device. Never compile during a request. |
| An imported private body changes | Invalidate downstream specializations that read that body. Relink affected images. |
| Incomplete application bundle or failed candidate verification | Keep a previously verified compatible generation if allowed. Otherwise stop and explain the missing input or failed test. |

Provisioning owns the local namespace. It has no role in hardware fingerprinting or licensing. Restoring a disk image on a new host requires the provisioning system to mark the installation new. No set of CPU flags can reliably distinguish two identical VMs.

## Operating a fleet

- **Desktop.** Opening the signed launcher checks the current generation, handles a hardware mismatch and starts the locally compiled program.
- **Service.** Distribute a managed bundle. Run `--hapanta prepare` on the node under the intended allocation before starting the returned native path. Repeat preparation before changing the allocation. A managed start performs no hardware discovery or self-update.
- **Containers.** Keep the launcher carrying the portable release in the image. An initialization step compiles on the assigned node under the workload's actual CPU and memory constraints. Share outputs only with that installation on that node. A rescheduled workload repeats the destination step. Provision enough startup time and local storage.
- **Restricted devices.** A device that forbids local native builds needs an approved on-device installation environment. Without one it cannot support this edition's deployment model. Making a broadly compatible application elsewhere would change the design.

First installation takes time. Machine-specific failures need reproducible diagnostics, and every destination must allow native code generation. Record setup size, cold and warm installation cost separately from application throughput. One HIR gives a fleet the same program to build. Bit-for-bit reproducibility applies only with the same normalized local inputs and deterministic toolchain settings.
