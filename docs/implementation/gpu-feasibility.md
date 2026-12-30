# Native GPU execution without a vendor driver API

[Implementation](README.md) · [Hapanta execution adapters](gpu.md) · Evidence reviewed on 28 December 2026

**Independent GPU execution has been demonstrated on selected hardware.** On the Windows 11 system examined here, no documented interface was found for an ordinary application to submit raw NVIDIA machine code (SASS) to the active T1200 without cooperation from its installed driver. Hapanta now generates native Turing binaries and submits them through the installed NVIDIA driver. Its CPU implementation remains available on every supported destination.

The question covers both instruction generation and submission. A GPU runs a binary for its specific instruction set. To start that binary, some software must establish GPU memory mappings, make code and data resident, describe the work, submit it to a queue and wait for completion. An independent driver can perform these tasks. Removing the vendor's application APIs leaves those responsibilities intact.

## Evidence from hardware

### Independently encoded NVIDIA instructions

The author of Mesa's NAK compiler [describes testing on Ampere and Maxwell](https://www.collabora.com/news-and-blog/blog/2024/08/15/a-shifty-tail-about-unit-testing/). The tests generate a small compute program, run it on the GPU with randomized inputs and compare the results with a CPU reference.

In Mesa 25.0.0, the [hardware tests encode the binary](https://github.com/chaotic-cx/mesa-mirror/blob/mesa-25.0.0/src/nouveau/compiler/nak/hw_tests.rs#L177-L264). The [runner submits work and waits for completion](https://github.com/chaotic-cx/mesa-mirror/blob/mesa-25.0.0/src/nouveau/compiler/nak/hw_runner.rs#L131-L218) through Nouveau, an independent Linux kernel driver. This specific test path operates without Vulkan, CUDA or NVIDIA's host driver API. The author also reports [earlier compute compiler tests on Turing](https://www.collabora.com/news-and-blog/news-and-events/nvk-update-enabling-new-extensions-conformance-status-more.html). Those separate tests used Vulkan.

### Independent PCI submission on AMD and NVIDIA

Both hardware jobs passed the cold-start vector test in tinygrad's [PCI test workflow at revision `9cd4239`](https://github.com/tinygrad/tinygrad/blob/9cd4239dcb76fd4be76a20f39908546b4ebd18ed/.github/workflows/benchmark.yml#L520-L562). The [vector test](https://github.com/tinygrad/tinygrad/blob/9cd4239dcb76fd4be76a20f39908546b4ebd18ed/test/test_tiny.py#L22-L24) adds two three-element vectors and checks for `[5, 7, 9]`. Each cold-start log identifies the selected device and shows two 12-byte input copies, the device kernel `E_3` and a passing test.

| Workflow runner | Device reported in log | Compilation library loaded |
| --- | --- | --- |
| [AMD `9070xt`](https://github.com/tinygrad/tinygrad/actions/runs/52233099208/job/161525178357) | `PCI+AMD::gfx1201` | [AMD COMGR](https://rocm.docs.amd.com/projects/llvm-project/en/amd-staging/) |
| [NVIDIA `5060`](https://github.com/tinygrad/tinygrad/actions/runs/52233099208/job/161525178147) | `PCI+NV::sm_120` | [NVIDIA NVRTC](https://docs.nvidia.com/cuda/nvrtc/index.html) |

The [runtime documentation](https://github.com/tinygrad/tinygrad/blob/9cd4239dcb76fd4be76a20f39908546b4ebd18ed/docs/runtime.md#L68-L81) identifies the independent PCI drivers. These runs establish the submission path. The loaded libraries prevent using them as proof of a vendor-free compilation toolchain. [Device firmware](https://download.nvidia.com/XFree86/Linux-x86_64/595.104.02/README/gsp.html) is a separate dependency.

AMD publishes [RDNA instruction encodings](https://gpuopen.com/machine-readable-isa/) and [earlier GCN instruction specifications](https://docs.amd.com/v/u/en-US/southern-islands-instruction-set-architecture). The AMD hardware result above covers one RDNA 4 target. It gives no execution result for GCN.

## What the Windows check established

Read-only inspection found both the Intel UHD and NVIDIA display drivers running. The NVIDIA T1200 Laptop GPU reported an active display under WDDM and compute capability 7.5, consistent with [NVIDIA's device list](https://developer.nvidia.com/cuda/gpus) and [Turing instruction reference](https://docs.nvidia.com/cuda/cuda-binary-utilities/index.html#turing-instruction-set). No unassigned adapter was available. No local kernel was launched and no device configuration changed.

Windows assigns [one function driver per device stack](https://learn.microsoft.com/en-us/windows-hardware/drivers/gettingstarted/device-nodes-and-device-stacks). Even Microsoft's [user-mode submission model](https://learn.microsoft.com/en-us/windows-hardware/drivers/display/user-mode-work-submission) requires the operating system and kernel driver to provision a queue and its notification mechanism. A process can then signal that queue directly. The documentation does not establish support for this feature on the T1200 or grant arbitrary programs their own queues.

## What would settle the remaining question

A conclusive trial needs an independently controlled adapter and an authorized device access path. On Linux, [VFIO](https://docs.kernel.org/driver-api/vfio.html) can give a user-space driver isolated access to an assigned device. Success there would establish Linux feasibility only. A Windows trial using a new kernel driver would also need to satisfy [Windows driver signing requirements](https://learn.microsoft.com/en-us/windows-hardware/drivers/install/kernel-mode-code-signing-policy--windows-vista-and-later-).

A convincing result would record the exact chip, driver, firmware, native bytes and loaded libraries. It would run independently encoded code on fresh inputs, observe device completion, read back and compare the result, then repeat with a changed instruction. With GPU submission disabled the test must fail, ruling out CPU fallback. A successful compute trial would still leave graphics pipeline setup and presentation to a desktop window unverified.
