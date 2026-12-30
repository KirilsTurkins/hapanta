# GPU device adapters and native modules

[Implementation](README.md) · [Native GPU execution](gpu.md) · [CPU and GPU compilation](gpu-compiler.md) · [Graphics](gpu-graphics.md)

Hapanta emits the program instructions and executable container on the destination. The installed GPU driver allocates memory, loads the native module, schedules the work and synchronizes the result. See the [submission feasibility analysis](gpu-feasibility.md) for the distinction between writing instructions and driving a shared device.

## Initial target matrix

Hapanta 1 targets the Windows devices listed below. Native AMD GPU execution is planned for [Hapanta 2](README.md#release-targets). On an AMD-only host, marked calculations run on the CPU.

| Destination | Device compiler | Execution |
| --- | --- | --- |
| Windows x64, visible NVIDIA compute capability 7.5 with a working CUDA driver | First-party Turing encoder and ELF64 CUDA executable writer | Native SASS through the CUDA Driver API, with CPU fallback. Tested on an NVIDIA T1200 Laptop GPU. |
| No matching GPU, unavailable driver or process without device visibility | Keep the local CPU implementation and record a CPU target when the application contains a proven GPU map | CPU |
| Windows x64, Intel UHD Graphics device `8086:9a60` with Level Zero | First-party Xe-LP EU encoder and native Intel GPU ELF writer | Native SIMD8 instructions with bounded surface access. Tested on the integrated Tiger Lake GPU. |
| Other NVIDIA SM revisions, AMD GCN or RDNA and other Intel devices | No qualified emitter and adapter for these devices in this build | CPU |

An architecture name is insufficient to qualify a backend. The module format, entry metadata, calling convention, memory operations and instruction encodings must all match the driver and device. An AMD backend would require a matching native code object and [HIP module operations](https://rocm.docs.amd.com/projects/HIP/en/latest/how-to/hip_porting_guide.html). A target without hardware execution evidence must stay outside the production selection path.

## Four responsibilities

| Responsibility | Owner | Boundary |
| --- | --- | --- |
| Discovery | [Selection](../../common/device/select.hpp), [NVIDIA](../../common/device/nvidia.hpp) and [Intel](../../common/device/intel.hpp) | Load the system driver, enumerate visible devices and select a supported architecture. No full CUDA SDK, compiler or context is required for discovery. |
| Encoding | [Turing](../../compiler/gpu/nvidia/turing.cpp) and [Xe-LP](../../compiler/gpu/intel/xe_lp.cpp) | Assign registers, encode 128-bit operations, implement bounded accesses and schedule dependencies. |
| Packaging | [CUBIN](../../compiler/gpu/nvidia/cubin.cpp), [ZEBin](../../compiler/gpu/intel/zebin.cpp) and [host image](../../common/device/image.hpp) | Produce a native module containing one entry and attach a versioned, bounded read-only record to the host object. |
| Submission | [Execution dispatcher](../../runtime/device/execute.cpp) | Use a private driver context, bounded buffers and a small module cache. Return a status to the host map dispatcher. |

### Machine code and container format

On NVIDIA the generated kernel computes `128 × blockIdx.x + threadIdx.x` and exits before any memory access if that index is at least the current chunk count. A byte lane advances one byte. A word, float or packed RGBA lane advances four. A broadcast input has stride zero. Loads carry scoreboard dependencies, the arithmetic uses explicitly encoded operations and only the final value reaches global memory. The instruction stream is padded to the section alignment. No PTX text, shader source, driver JIT option or vendor compiler is required.

The ELF writer emits a symbol and string table, CUDA global and kernel attributes, the constant parameter bank, executable code and program headers. The declared register count, exit offsets and argument metadata are derived from the emitted entry. The monadic parameter buffer occupies 20 bytes and the dyadic buffer occupies 36 bytes.

For `n` inputs, slots zero and one carry the first input and output addresses. The remaining input addresses follow. A 32-bit lane count starts at byte `8 × (n + 1)`. For `n > 1` each input also supplies a 32-bit stride in input order.

| Byte offset | Monad | Dyad |
| --- | --- | --- |
| 0 | Input address | Right input address |
| 8 | Output address | Output address |
| 16 | Lane count | Left input address |
| 24 | Absent | Lane count |
| 28 | Absent | Right input byte stride |
| 32 | Absent | Left input byte stride |

The Turing schedule uses one scoreboard per load and registers R0 through R13. The compiler checks liveness and admits at most four sources. Wider regions or greater register pressure can use Intel when available. They retain the CPU implementation on every host. The [offline gate](../../compiler/tests/device.cpp) rejects such a schedule before native code generation.

The Intel backend emits uncompacted SIMD8 EU operations. A group owns eight lanes. The adapter rounds the final group up to eight, initializes all padding inside its private buffers and copies back only the requested bytes. The kernel uses bounded surface indices for the first input, result and up to seven more inputs. A scalar is broadcast by a memory fill. The EU encoder uses explicit dependencies for messages, applies a dataport fence and terminates the hardware thread. For a channel permutation the compiler groups bytes by shift distance, masks them and merges the results.

The Intel GPU ELF contains the entry, surface bindings, execution environment and compatibility information. It contains no SPIR-V, OpenCL or driver build options. The adapter requests [`ZE_MODULE_FORMAT_NATIVE`](https://oneapi-src.github.io/level-zero-spec/level-zero/latest/core/api/apis/module.html). It uses the hardware's compute queue, a private context and a synchronous [immediate command list](https://oneapi-src.github.io/level-zero-spec/level-zero/latest/core/api/apis/command_list.html).

The [host record](../../common/device/image.hpp) carries the format, target, lane, module length, diagnostic mode, input count, proved input bound, distance to the next specialization, work estimates and an optional relative reference to the fused CPU loop. Its payload is the native module, aligned to eight bytes. The last record has a zero distance. The runtime cannot take a module from an application value. `.hir` can describe only checked language operations. Publication therefore has no raw device code or executable callback field.

## The adapter contract

```text
 dense inputs and scalars → bounded copies → private execution
                                                    │
                                 complete ← copy and synchronize
                                      │
                  checked host result or CPU replay
```

The dispatcher supplies immutable input buffers, an unpublished output span and a count. Only the [execution adapter](../../runtime/device/execute.hpp) owns device addresses. It may return `complete`, `unavailable`, `rejected` or `lost`. A completed dispatch still needs host result checks.

### Device identity and HAC

The [probe](../../common/device/select.hpp) uses restricted system DLL resolution and queries visible hardware. The NVIDIA check requires compute capability 7.5, 128 threads per block and driver support for function attributes and parameter inspection. The Intel check requires the qualified device ID, SIMD width, allocation limit and a compute queue supporting the transfer operations. No process-local ordinal or pointer crosses a process boundary. `HAPANTA_GPU` limits selection, while `CUDA_VISIBLE_DEVICES` and `ZE_AFFINITY_MASK` are forwarded to the local compiler for their respective drivers.

The [startup record](../../common/device/targets.hpp) stores two choices. The first is for kernels that fit both emitters. It prefers a qualified NVIDIA device, then Intel. The second covers kernels outside the Turing register or input limits. It can select Intel even if other kernels in the same generation use NVIDIA. Selection runs after graph simplification. All variants of an equation share the choice. Each choice can be `unused` when no reachable kernel needs it or `cpu` if no supported adapter is visible. An application that only uses extended graphs never probes NVIDIA. Each probe runs at most once during one selection.

The 44-byte `HAP7` header stores the two local target words at offsets 36 and 40 before the machine receipt. The [launcher](launcher.md) can rebuild the generation on a change to either choice. A replacement board with the same instruction contract can reuse the code. A new process opens a fresh context and starts new cost estimates. A failed operation does not restart the process or rerun surrounding requests. The [multi-input release test](../../compiler/tests/app/device_region_test.go) checks the stored choices against actual dispatches.

### Verifying a loaded entry

The [Turing layout](../../common/device/turing.hpp) describes every address, count, stride, register bound and input limit. Both the encoder and the module writer reject a schedule outside the supported domain. After loading, the adapter checks the [driver-reported function attributes and parameter positions](https://docs.nvidia.com/cuda/cuda-driver-api/group__CUDA__EXEC.html) before submitting any work. The Intel adapter queries the [kernel properties](https://oneapi-src.github.io/level-zero-spec/level-zero/latest/core/api/apis/kernel.html) for the argument count, required work group, subgroup capacity and memory requirements. A mismatch discards the module and leaves the original calculation available.

### Session lifetime and errors

The [NVIDIA adapter](../../runtime/device/nvidia.cpp) resolves [module loading and function lookup](https://docs.nvidia.com/cuda/cuda-driver-api/group__CUDA__MODULE.html) and [kernel launch](https://docs.nvidia.com/cuda/cuda-driver-api/group__CUDA__EXEC.html) through the installed NVIDIA driver. It initializes its own context lazily and serializes that context's use. Pushing and popping the context preserves a caller's current context. The adapter never resets a primary context belonging to a renderer or another library.

The [Intel adapter](../../runtime/device/intel.cpp) queries queue groups and binds surface pointers to complete kernels. It initializes its own context on the first eligible call. A synchronous command list orders writes, execution and readback. A failed transfer invalidates the session. No device handle is shared with the windowing code.

Device scratch storage is bounded to one MiB per active input and one MiB for output. A chunk therefore covers at most 1,048,576 bytes or 262,144 four-byte lanes. On NVIDIA a scalar is copied once and read with zero stride. Intel fills the corresponding device buffer with that scalar. The session caches up to 16 loaded entries. A failed transfer, launch or synchronization invalidates the session. Context loss discards partial results. The runtime never publishes a mixture of CPU and device chunks.

The transfer limit bounds the work submitted at once. It does not impose a GPU utilization guarantee, reserve a percentage of the device or prevent contention with another program. Users choose GPU work explicitly through the mark or a library operation that carries it. No compiler pass moves arbitrary unmarked algorithms onto the GPU.

## Qualification

The [developer tests](../../compiler/tests/app/device_test.go) and [dyad tests](../../compiler/tests/app/device_pair_test.go) compare results and trace dispatch, including source, HIR, process visibility changes and launch recovery. A qualified backend needs a native hardware run with non-block-aligned lengths, scalar extension, multiple chunks, exact channel order and failures before observable result publication. Inspect a generated module and its launch metadata separately from timing. An emulated adapter or a successful CPU result cannot establish that the driver executed the generated code.
