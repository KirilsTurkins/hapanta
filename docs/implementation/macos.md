# Build and run Hapanta on macOS

[Implementation](README.md) · [Hardware selection](host.md) · [Object backend](backend.md) · [Runner](../../.github/workflows/posix.yml)

Use the [macOS preview](README.md#release-targets) in a native terminal on the Mac that will execute the program. The developer build supports Intel x86-64 and Apple Silicon arm64. Each build produces a single native architecture. The compiler rejects cross-compilation, universal output and a translated Intel process on Apple Silicon.

## Build the toolchain

Use macOS 15 or later with Xcode 26 or newer, CMake 3.24 or later, Ninja and Go 1.22 or later. Check `xcode-select -p` if multiple toolchains are installed. CMake checks the selected C++ library for C++20 threads. Where floating-point `from_chars` is unavailable, the [decimal reader](../../common/decimal.hpp) uses macOS’s locale-specific conversion functions with a fixed decimal point. Run these commands from the repository root.

```sh
uname -m
xcrun clang++ --version
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build --parallel 3
build/hapanta --version
build/hapanta host
ctest --test-dir build --output-on-failure --no-tests=error --parallel 2
```

## Compile and inspect a program

```sh
printf '%s\n' '⎕ std.io.console.Print +/ 1‿2‿3' > build/main.hap
build/hapanta build build/main.hap --object build/sum.o -o build/sum --verbose
xcrun otool -hv build/sum.o build/sum
xcrun lipo -archs build/sum
./build/sum
```

Expect a Mach-O object and a position-independent application for the current processor. The program prints `6`. The [object writer](../../compiler/object/macho.cpp) serializes machine code, symbols, relocations and unwind tables. The system C++ driver invokes the Apple linker with the local startup objects and support archives. An existing output requires `--force`.

For source builds keep `standard/`, `hapanta`, `libhap_core.a` and `libhap_shapes.a` together. To package the same source, follow [development HIR on Linux and macOS](distribution.md#development-hir-on-linux-and-macos).

## Hardware selection and coverage

The [probe](../../include/hapanta/detail/probe_macos.hpp) checks the native execution environment, logical CPU count, cache sizes and available instruction sets. The [receipt](../../include/hapanta/detail/receipt_macos.hpp) stores a derived digest. The local host identity stays on the Mac. Recompile on the destination when the deployment check fails.

- Intel uses the shared [x64 generator](../../compiler/x64/generate.cpp). Application calls, continuations and runtime helpers follow the native [System V convention](../../compiler/x64/host_call.hpp). The host unwinder can cross these calls without restoring Windows-only SIMD saves. Small stack adjustments have a compact unwind entry. DWARF records describe larger frames and saved registers. Nonthrowing leaf kernels retain the public `HAPANTA_CALL` contract.
- Apple Silicon uses the [ARM64 generator](../../compiler/arm64/generate.cpp). Calls use the Apple ABI, leave x18 untouched and preserve the frame chain for unwinding. Floating-point maps and byte reversals for 2-, 4- and 8-byte elements can use NEON with scalar tails. Checked 32-bit integer maps return the first failing index and operation. `--verbose` reports the number of kernels using NEON. `--scalar` disables generated vector loops.
- A floating-point moving sum can process four f32 windows or two f64 windows together. Each lane adds the elements of one window from left to right. The compiler unrolls fixed widths up to eight and emits a counted loop for wider or runtime-selected widths. A partition reads the overlapping inputs at its right edge and writes only its own results.
- The ARM64 backend checks each candidate map before selection. An unsupported reduction can run as an ordinary compiled equation while neighboring maps still use NEON. Both CPU backends decode captured values through the [same frame layout](../../compiler/machine/frame.cpp). Direct `kernels` exports currently cover fixed-width floating-point moving sums and a subset of pointwise f32, f64 and i32 maps. Unsupported export signatures produce a diagnostic.
- [File inspection](../../runtime/platform/posix/files.cpp) reports the link itself. Source tools skip links while walking a tree. The metadata includes the Mac birth time and treats a leading dot or the hidden flag as hidden. `readOnly` means that no write mode bit is set.
- [Host services](../library/guides/application/host.md) use Security.framework and Keychain. The desktop backend uses AppKit. See [shared preview services](README.md#shared-linux-and-macos-services) for provider limits and cross-platform checks.

## What the runners verify

The [Mac jobs](../../.github/workflows/posix.yml) check the architecture of each image, run the CLI starter and compare source and HIR compilation at each supported instruction ceiling. The [fault tests](../../compiler/tests/app/unwind_posix_test.go) compare optimized and unoptimized failures across ordinary and large frames. The [embedding tests](../../compiler/tests/machine/embedding/host.cpp) place the last input and output elements against protected memory to catch out-of-range vector access.
