# Build and run Hapanta on Linux x86-64

[Implementation](README.md) · [Hardware selection](host.md) · [Object backend](backend.md) · [CI workflow](../../.github/workflows/posix.yml)

Use the [Linux x86-64 preview](README.md#release-targets) on the machine that will run your program. Set its intended CPU allocation before building. Linux and Windows share the parser, workspace resolver, checked HIR, optimizer and x64 instruction selector.

## Build the toolchain

Start from the repository root on x86-64 Ubuntu 24.04 with GCC and G++ 13 or later, the matching C++ development files, CMake 3.24 or later, Ninja, GNU binutils and Go 1.22 or later. A native Linux filesystem is recommended for the source and build directories. Run the tests on the same host.

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel 2
build/hapanta --version
build/hapanta host
ctest --test-dir build --output-on-failure --no-tests=error --parallel 2
```

Keep the compiler, `libhap_core.a`, `libhap_shapes.a` and the staged `standard/` directory together for source builds. The compiler invokes the configured host C++ driver for the system startup files, libraries and final ELF link. The [Hapanta backend](../../compiler/x64) emits the application instructions itself.

## Compile a program

```sh
printf '%s\n' '⎕ std.io.console.Print +/ 1‿2‿3' > build/main.hap
build/hapanta build build/main.hap --object build/sum.o -o build/sum --verbose
readelf --file-header build/sum.o build/sum
./build/sum
```

Expect an ELF64 relocatable object, a position-independent executable and the result `6`. The executable runs independently of the compiler, source and archives. Keep the system libraries used at link time available. Existing outputs require `--force`.

Use `build/hapanta explain tools/benchmarker/suites/macro/marketplace/marketplace.hap --tests` to inspect a [complete program](../../tools/benchmarker/suites/macro/marketplace/README.md). Run its test with `build/hapanta test tools/benchmarker/suites/macro/marketplace/marketplace.hap --no-opt` to compare the reference path.

To package the same source, follow [development HIR on Linux and macOS](distribution.md#development-hir-on-linux-and-macos).

## Call an exported kernel from C++

```sh
sample=compiler/tests/machine/embedding
build/hapanta kernels "$sample/geometry.hap" -o build/geometry.o
g++ -std=c++20 -O2 -Iinclude "$sample/host.cpp" build/geometry.o -o build/geometry
./build/geometry
```

Use [the public header](../../include/hapanta/abi.h) for function and callback declarations. Application functions, continuations and runtime helpers use the [System V x64 calling convention](../../compiler/x64/host_call.hpp). The first six pointer or integer arguments travel in registers. `HAPANTA_CALL` selects the separate four-register contract for nonthrowing leaf kernels. The [ELF writer](../../compiler/object/elf.cpp) emits symbols and relocations. The [frame writer](../../compiler/object/dwarf_frame.cpp) emits DWARF unwind information for faults that cross generated code.

## Hardware checks and platform coverage

- The [Linux probe](../../include/hapanta/detail/probe_linux.hpp) samples eligible CPUs, intersects usable features and reads cache and topology information. A changed affinity mask invalidates a prepared program. Rebuild under the new allocation. Diagnostic ceilings such as `--scalar` still require local admission.
- The [receipt](../../include/hapanta/detail/receipt_linux.hpp) binds an application to the local installation and CPU allocation. Hosts without a usable machine ID fall back to the boot ID and require a rebuild after reboot. This check is for deployment compatibility. It does not authenticate a publisher.
- The current Linux build uses `/proc`, `/sys` and `openat2` for rooted file access. Containers need to expose these services. Receipts and package verification share a [first-party SHA-256 implementation](../../include/hapanta/detail/sha2.hpp) with the runtime. They work with the [kernel hash socket interface](https://www.kernel.org/doc/html/latest/crypto/userspace-if.html) disabled. Toolchain builds reject cross-compilation.
- [File inspection](../../runtime/platform/posix/files.cpp) reads the link itself. Listings reject names that cannot be represented as a Hapanta path segment. A leading dot marks a hidden name. `readOnly` means that no write mode bit is set. Times use 100 ns ticks since 1601. `created` is zero when the filesystem cannot supply [birth time](https://man7.org/linux/man-pages/man2/statx.2.html).
- [Host services](../library/guides/application/host.md) use `getrandom` and the session keyring. The desktop backend needs an X11 display. See [shared preview services](README.md#shared-linux-and-macos-services) for provider limits and cross-platform checks.

## What the runners verify

The [Linux job](../../.github/workflows/posix.yml) inspects ELF sections and exported symbols, exercises a C++ caller, compares source and HIR output, checks reference and optimized behavior, runs workspace and library tests and checks CPU admission when multiple CPUs are available. GPU hardware qualification requires a separate run on a supported device.
