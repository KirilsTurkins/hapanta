# Call Hapanta from C++

[Guides](README.md) · [Native interoperability](../specification/28-interoperability.md)

On Linux x86-64, use the [ELF kernel and C++ caller instructions](../implementation/linux.md#call-an-exported-kernel-from-c).

Build a Windows x64 object, inspect its exported names and link it into a small C++ program. The example uses a floating-point map and a checked integer map. A kernel caller supplies typed buffers and an element count. For the complete set of signatures and obligations, see [native interoperability](../specification/28-interoperability.md).

Open an x64 Developer PowerShell for Visual Studio 2022 at the repository root after a [local build](../../README.md#build-and-run). The compiler and its installation files must be together. The example below uses a fresh directory so it can keep the kernel object, caller object and executable separate.

## Compile the exports

Read [geometry.hap](../../compiler/tests/machine/embedding/geometry.hap). The two shared equations act on pairs of `f32` and `i32` scalars. `Length` squares both coordinates, adds the squares and takes a square root. `Add` can overflow.

```powershell
New-Item -ItemType Directory -Path build/geometry
hapanta kernels compiler\tests\machine\embedding\geometry.hap -o build\geometry\geometry.obj --ir
dumpbin.exe /symbols /relocations build\geometry\geometry.obj
```

Look for `hapanta_Length`, `hapanta_Add` and `hapanta_requirements`. The first two are the callable entries. The last lets the caller check the execution requirements. A floating map also has a partition entry for a caller dividing up larger jobs. There is one requirements symbol per object. Keep the shared equations for this host together in one kernel object.

Read the graph printed by `--ir` before looking at instructions. In `Length`, two inputs feed two products, then a sum and a square root. In `Add` the addition consumes the first two terms. The local target determines the available vector widths and tail handling. To inspect the instructions, run `dumpbin.exe /disasm build\geometry\geometry.obj`.

## Link the host

Open [host.cpp](../../compiler/tests/machine/embedding/host.cpp). The `extern "C"` declarations pair each unmangled export with a function type from [abi.h](../../include/hapanta/abi.h). The scoped `hap::native::Context` from [native.hpp](../../include/hapanta/native.hpp) checks the execution domain and establishes the floating environment. Keep it alive on the calling thread across the batch.

```powershell
cl.exe /nologo /std:c++20 /EHsc /O2 /MT /fp:strict /Iinclude compiler\tests\machine\embedding\host.cpp build\geometry\geometry.obj crypt32.lib /Fobuild\geometry\host.obj /Febuild\geometry\host.exe
.\build\geometry\host.exe
$LASTEXITCODE
```

Expect the following output, followed by exit status zero.

```text
5
13
17
Overflow at index 1
```

The input pairs are `(3, 4)`, `(5, 12)` and `(8, 15)`. Their lengths occupy three output elements. A separate integer input contains `INT32_MAX` at position one. Adding one to that element exceeds the signed range. The host checks the packed error position, discards the failed result and checks that leaving the context restored the previous floating environment. Reporting this expected overflow is part of the successful test.

## Change one variable

Change the second integer input at index one from `1` to `0`. The operation should succeed, so the existing host assertion that expects an overflow now fails. Replace that assertion with a success check and inspect the sum. Recompile the caller after editing C++. Rebuild the kernel object and relink after editing Hapanta. Keep the `--ir` output with the object when interpreting [failure codes](../specification/28-interoperability.md#checked-integer-and-recurrence-status).

| Symptom | First check |
| --- | --- |
| An export is rejected | Inspect the [supported equation families](../specification/28-interoperability.md) and shared arrow. General applications use `build`. |
| An external name is unresolved | Compare `dumpbin /symbols` with the declarations and verify the host and objects target x64. |
| The context rejects the host | Check `hapanta host` and compile the object on the intended installation with the intended affinity. |
| The output is incorrect | Check pointer types, lengths, disjoint storage and returned status before reading any element. |

The repository's [embedding test](../../compiler/tests/machine/main.go) also exercises this program. With a test-enabled build, run `ctest --preset verify -R '^embedding$'`.
