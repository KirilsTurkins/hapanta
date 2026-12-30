# Native GPU execution in Hapanta

[Implementation](README.md) · [Compiler coordination](gpu-compiler.md) · [Device adapters](gpu-adapters.md) · [Graphics](gpu-graphics.md)

Use [`▦`](../specification/18-functions.md#gpu-placement) on a pure equation or around one expression. The application still has a locally compiled CPU implementation. On a suitable machine the compiler also emits GPU machine code. A caller supplies ordinary Hapanta values, including arrays with named axes, and gets an ordinary result.

## What a developer writes

Save this program as `main.hap`.

```hapanta
▦ x∷f32 Distance y∷f32 ← (x - y) × (x - y)

"Squared differences and a marked region" ⊨
    a ← 1f32‿2f32‿3f32
    b ← 4f32‿5f32‿6f32
    9f32‿9f32‿9f32 ≡ a Distance b
    3f32‿3f32‿3f32 ≡ ▦(b - a)

"Ordinary library call on a row of two pixels" ⊨
    pixels ← 1‿2‿4 ⍴ 10u8‿20u8‿30u8‿40u8‿0u8‿255u8‿1u8‿128u8
    negative ← std.graphics.shader.Invert pixels
    negative ≡ 1‿2‿4 ⍴ 245u8‿235u8‿225u8‿40u8‿255u8‿0u8‿254u8‿128u8
```

```powershell
hapanta check main.hap
hapanta explain main.hap --tests --ir
hapanta test main.hap --gpu-trace
hapanta test main.hap --gpu-probe
```

The first mark belongs to the selected equation, even if another module imports it or a caller passes the verb as a value. The second applies only to the subtraction. The [shader library](../../library/packages/graphics/drawing/shader.hap) owns the mark on `Invert`. The image caller never needs to know which execution adapter was selected.

`explain` shows compiled alternatives. In an eligible `Distance` plan, the device graph computes the difference once and reuses it for the multiplication. Two operations share one launch for each chunk. A module in a plan alone does not demonstrate execution. `--gpu-trace` describes placement on standard error. Look for an `executed` line naming the target to verify a successful submission. `--gpu-probe` asks for hardware execution of every eligible map and reports its result. Successful device traces also show queue wait, setup and the elapsed time for copies, commands and synchronization. Both diagnostics keep all safety checks. Use only one at a time.

## When does a marked call use the GPU?

A mark expresses a preference. It does not impose a minimum frame size or guarantee a launch. A single pixel, a large matrix and a series of repeated calls to the same equation can take different paths. The local compiler can also generate a fused CPU SIMD loop from the proven map. The original host implementation remains available for the full input domain.

[Placement](gpu-compiler.md#choosing-an-execution-path) counts the operations, inputs, broadcasts, chunks, output bytes and host conversion work. The runtime distinguishes opening an adapter, loading another module and reusing a resident module. It observes successful call times on this machine. Initial estimates and traffic from other programs can still cause a slower choice. Applications must not depend on a particular decision.

## How the compilers cooperate

```text
 source and packages
        ↓
 checked application ────── one portable .hir inside App.exe
        ↓                                 ↓
        └───────────── common local compiler on the destination
                                        ↓
                             rule and shape analysis
                                ┌───────┴────────┐
                                ↓                ↓
                        x64 HAC backend    device graph verifier
                                ↓                ↓
                        CPU implementation     local GPU emitter
                                └───────┬────────┘
                                        ↓
                            linked native generation
                                        ↓
                        ordinary selection and guards
                                ┌───────┴────────┐
                                ↓                ↓
                          CPU execution    driver submission
```

The publisher packs portable equations, their checked dependencies and placement marks. Both the development compiler and `hapanta-finalize.exe` select the target locally. Neither path passes shader source, a vendor SDK, an assembler or generated code through HIR. See [CPU and GPU compilation](gpu-compiler.md) for the interface.

## Placement and ordinary calls

| Case | Local execution |
| --- | --- |
| Unmarked application code | Normal CPU compilation. A call to a marked library equation can still reach the GPU. |
| Marked and proven dense map | The local backend can generate NVIDIA Turing `sm_75` instructions or Intel Xe-LP EU instructions. The matching adapter loads the native module through the installed CUDA Driver API or Level Zero. |
| No matching adapter | The same rule dispatches to CPU code. An ordinary unmarked program does not load a GPU driver at startup. |
| Empty frame, form query, unsupported storage or axis permutation | The normal CPU dispatcher handles the case. |
| Host effect or a dependency the compiler cannot prove independent | A direct request inside a region is a source error. Pure but unsupported work, including reductions and general control flow, stays on the CPU. |
| Device allocation, transfer, execution or result check fails | Discard the unpublished output and evaluate the original pure calculation on the CPU. The surrounding application continues from that call. |

For each kernel the compiler first considers a visible NVIDIA board if the Turing emitter supports the graph. Otherwise it can use a qualified Intel GPU. The same application can therefore contain both native module formats. For example, on a hybrid laptop a two-input formula can use NVIDIA and an eight-input region can use Intel. The CPU remains available for both. Set `HAPANTA_GPU` for the current process to `intel`, `nvidia` or `off` to limit that choice. Unset the variable or use `auto` to restore selection. This is a local visibility policy. It cannot target a device the application cannot use. An unsupported setting disables acceleration. A bundle preserves this choice when launching its local compiler.

The supported [adapter matrix](gpu-adapters.md#initial-target-matrix) is intentionally explicit. There is no Vulkan, DirectX, shader-language compiler or GPU driver bypass in this path. The current graphics path accelerates operations on image buffers. It still uses the normal host window and presentation facilities.

## Changes after distribution

One [application launcher](launcher.md) carries the release and the small compiler. It can rebuild a native generation when the CPU domain or a relevant GPU target changes. It never rewrites the distributed PE. The device code is embedded in the same generation as its matching host code. A target change currently rebuilds the generation as a unit. No developer toolchain or separate setup program is needed.

For a service, [prepare a managed generation](launcher.md#managed-services) under the service allocation and run the returned native path directly. There is no automatic hardware scan or recompile at service startup. A marked call still checks its adapter before any GPU submission. Reprepare when changing deployment hardware to use new acceleration.

## Verification

Run the [device tests](../../compiler/tests/app/device_test.go), [paired cases](../../compiler/tests/app/device_pair_test.go), [composition cases](../../compiler/tests/app/device_compose_test.go), [mixed formulas](../../compiler/tests/app/device_formula_test.go), [complete scene](gpu-graphics.md#a-complete-frame) and [graphics tests](../../library/tests/cases/graphics/shader.hap). The compiler tests compare a process with device visibility disabled to ordinary execution, require a hardware trace when the plan selected the GPU, and exercise a release after source and loose HIR have been removed. On a CPU-only host these tests qualify the fallback only.

Small individual calls can be slower on a discrete GPU. Driver initialization, transfers and synchronization all count. Prefer a single call on a frame of cells to a loop of calls on individual pixels. Measure cold and warm runs separately and include copies and CPU replay when comparing end-to-end times.
