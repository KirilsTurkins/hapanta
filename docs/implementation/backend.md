# Hapanta's native object backend

[Architecture](README.md) · [Host facts](host.md) · [Compiler rules](compiler.md) · [Numerical contracts](simd.md) · [Inspect a plan](optimizations.md#inspect-a-real-decision)

Hapanta owns the path from a scheduled computation to a **relocatable object image** and a locally linked application. Linux uses an [ELF64 writer](../../compiler/object/elf.cpp), [DWARF unwind records](../../compiler/object/dwarf_frame.cpp) and the [system link driver](linux.md#compile-a-program). [macOS](macos.md) uses the [Mach-O writer](../../compiler/object/macho.cpp) and the system linker for Intel and Apple Silicon.

On Windows the backend can write COFF for development or pass the same object directly to the [local image writer](../../compiler/link/pe.cpp). A platform linker prepares [runtime contributions](launcher.md#a-small-native-link-step) when building the toolchain. The destination requires no LLVM, assembler, C compiler or Windows SDK.

The toolchain is built with C++20. The [x64](../../compiler/x64) and [Arm64](../../compiler/arm64) backends emit application functions and numerical kernels. The [object writers](../../compiler/object) encode sections, symbols, relocations and unwind data. Use the [embedding guide](../guides/embedding.md) to inspect a local object.

[Read a disassembly](#from-one-expression-to-bytes) · [Check the calling convention](#object-layout-and-abi) · [Review a new instruction](#evidence-required-for-a-new-instruction)

## What must survive until instruction selection

A loop plan supplies the input and result element forms, logical coordinates, signed strides, read and write spans, alias facts, allocation ownership, branch guards, data dependencies, effect order and required arithmetic. It also names each failure site and the enclosing order of cells. A target record supplies the ABI, accepted processor features, register files, placement constraints, instruction costs and object format.

Keep four levels distinct.

| Level | Example | Invariant on exit |
| --- | --- | --- |
| Typed program | `xs + ys × ys` with an agreed frame | Exact element semantics, form checks, fault and effect order |
| Scheduled loops | Independent packs of eight and a remainder | Valid addresses, valid active lanes, disjoint outputs, legal arithmetic order |
| Machine instructions | Vector loads, multiply, add, store, loop induction | Every operation has a supported encoding, registers and origin. Every call respects the ABI. |
| Object | Sections, symbols, alignment, relocations and metadata | Every reference is either resolved in range or has a valid relocation and target. |

A machine instruction record contains an opcode, typed operands, explicit and implicit uses and definitions, flags, memory behavior, required features, operand constraints, a source location and optional relocation. A value can be a virtual register, physical register, immediate, address, stack slot, label or named symbol. Keep encoding decisions separate from the cost of choosing that operation.

## From one expression to bytes

```hapanta
x∷f32 Bias y∷f32 ⇐ x + y × y
```

Assume two contiguous, equally long input spans and a fresh destination. The source requests a multiply followed by an add, with two roundings. An optimizer can share the second input load because both reads observe the same immutable value. Replacing the pair of arithmetic operations with a single fused instruction would change the contract.

Save the equation as `bias.hap`. In a Visual Studio Developer PowerShell, run

```powershell
hapanta kernels bias.hap -o bias.obj --ir
dumpbin.exe /disasm bias.obj
```

This excerpt shows one cached pack from a Windows x64 build on a host with AVX-512. Offsets are relative to the start of `hapanta_Bias`. Instructions, offsets and loop widths can differ on your machine.

```text
offset   bytes                  instruction                          role
048C     62 F1 7C 48 10 04 81   vmovups zmm0, [rcx+rax*4]           read sixteen x
0493     62 F1 7C 48 10 0C 82   vmovups zmm1, [rdx+rax*4]           read sixteen y
049A     62 F1 74 48 59 C9      vmulps  zmm1, zmm1, zmm1            y × y
04A0     62 F1 7C 48 58 C1      vaddps  zmm0, zmm0, zmm1            x + product
04A6     62 D1 7C 48 11 04 80   vmovups [r8+rax*4], zmm0            write sixteen answers
```

Here `rax` counts elements and the address scale converts the index to bytes. The [vector encoder](../../compiler/x64/pack.hpp) generated distinct multiply and add instructions. The compiler reported a masked tail and a separate streaming-store path for large outputs. On this host, recompiling with `--max256` selected eight lanes and retained the two arithmetic steps.

The same public operation could reach different code for a reverse view, shared scalar or repeated gather. Such wrappers must validate the descriptors and choose a legal local path before entering this dense loop. The [kernel ABI](../specification/28-interoperability.md#buffer-contract) exposes the dense case directly. Applications can enter through the runtime instead.

### Reading a generated loop

Two equations from the [object test suite](../../compiler/tests/kernels.hap) express the same work.

```hapanta
x∷f32 SquareSum y∷f32 ⇐ ×⍨ x + y
x∷f32 Share y∷f32 ⇐ (x + y) × (x + y)
```

On the measured host, `dumpbin /disasm` showed the following group of instructions in the regular cached 512-bit loop of each function. Addresses and byte columns are omitted.

```asm
vmovups  zmm0,zmmword ptr [rcx+rax*4]
vaddps   zmm0,zmm0,zmmword ptr [rdx+rax*4]
vmulps   zmm0,zmm0,zmm0
vmovups  zmmword ptr [r8+rax*4],zmm0
```

`RCX` and `RDX` point at the inputs, `R8` points at the output, and `RAX` is the element index. The addition reads its second operand directly from memory. Both factors of the square use the same sum in `ZMM0`. There is one output store for 16 elements. The main loop processes four such groups per iteration. A final [masked vector](https://www.felixcloutier.com/x86/movups) restricts reads and writes to the remaining elements. The mask also covers a load folded into the [arithmetic instruction](https://www.felixcloutier.com/x86/addps). To inspect your own build, compile `compiler/tests/kernels.hap` with `hapanta kernels` and disassemble the object as in [the native walkthrough](../guides/embedding.md). Look for `hapanta_SquareSum` and `hapanta_Share`.

A related case is `x -⍨ y`. Its arguments are reversed. The emitter can exchange the load order for immutable inputs, but general calls must preserve original evaluation order before exchanging the two already computed values. Sharing the evaluation of a duplicated expression also requires proof that omitting the second evaluation has no observable effect.

## Machine pipeline

1. **Legalize.** Lower unsupported forms to smaller operations, scalar loops or explicit native helpers. Widen checked intermediates when required. An arbitrary-precision operation may require an allocation and an error edge. Materialize those edges before assigning registers.
2. **Select.** Match typed operations and addressing modes against an instruction table. Each candidate states required feature bits, operand widths, rounding, implicit flags, tied operands, clobbers, displacement limits and approximate cost. Discard illegal candidates before comparing costs. Prefer a local scalar expansion if no legal packed expansion exists.
3. **Lower calls.** Classify arguments and results under the actual ABI. Assign physical inputs, return locations, hidden result pointers, environment parameters, outgoing call space, fault status and cleanup edges. A foreign call can invalidate an otherwise tempting code motion.
4. **Schedule.** Respect dependencies, fault priority and the memory effects of calls. Expose independent accumulators where arithmetic order permits it. Limit live values before unrolling another iteration. A wider vector or more live tiles can cause spills that lose the expected gain.
5. **Allocate.** Start with liveness over control-flow edges and a linear-scan allocator with separate integer, vector and predicate classes. Split ranges at calls, reserve implicit registers, coalesce safe moves and resolve parallel copies on block edges. Account for physical aliases such as XMM and YMM views of one register. Spill to typed, aligned frame slots. Re-run the verifier after reload insertion.
6. **Lay out.** Compute the final frame, stack alignment, saved-register set, outgoing arguments, stack probes and unwind actions. Place blocks, constants and jump tables. Solve all local branch lengths together. Update affected spans on each expansion. Verify final displacements before writing the body.
7. **Encode.** Pick the correct prefixes, register fields, addressing form, immediates and byte order. Resolve same-section local branches. Leave external and cross-section references as typed fixups. Refuse out-of-range displacements without a verified long form or linker-supported solution.
8. **Write and verify.** Serialize the target format with checked arithmetic. Preserve a deterministic symbol order and source map. Validate that the union of instruction and helper requirements is admitted by the local placement record. Run an independent object reader, link test and native differential tests.

The experiment replaces general allocation with a bounded register stack and rejects excessive pressure. That is a limitation of the experiment. Source nesting is not intended to dictate the number of hardware registers an application needs.

### Fitting local branches together

A short x64 jump occupies two bytes and reaches −128 through +127 bytes from its end. Consider two conditional jumps separated by 124 bytes. The first jumps just past the second, and the second jumps back to the first. If either occupies six bytes, the other cannot shrink alone. Together the two short displacements are +126 and −128. The body then occupies 128 bytes.

The [layout pass](../../compiler/x64/flow.cpp) validates every destination and indexes the original branch boundaries once. Adjacent jumps see the same flags. For example, a conditional jump over an unconditional jump can become one jump with the opposite condition. This requires the second jump to have no other entry. The pass also drops tests that lead to the same destination on either outcome and removes jumps to the following instruction, including chains of empty blocks.

Start all surviving edges at two bytes and compute the room each has left. A jump outside its range must grow. Each growth increases the distances of the branches crossing it and cannot make an earlier expansion unnecessary. Reconsider only the nearby edges. A short jump can cross at most 64 surviving jumps, since each takes at least two bytes. Continue until no expansion is required. This gives the smallest encodings for the chosen instruction order with fixed non-branch bytes. The last pass rewrites displacements and relocations before publishing the function length.

The [tests](../../compiler/tests/branches.cpp) independently decode targets, check signed distance limits and call relocations, propagate chains of 257 jumps and compare the selected sizes with all 512 encodings of each of 320 small programs. Another 400 programs compare the paths before and after branch folding for all 32 combinations of the five condition flags.

### Storage across a loop

A [verified loop](../../compiler/ir/loop.cpp) distinguishes input addresses, scalar values, private writable arrays and mutable locals. Scope checks disallow reads of a sibling branch's temporaries. [Register assignment](../../compiler/x64/loops/schedule.hpp) follows both successors of each branch and propagates live values through back edges until the sets stop changing. A copy can disappear when its two names can occupy the same location without interfering on any path. Nested uses carry more weight. A cold value can use a stack slot while an induction variable stays in a register. The backend records the offsets of saved nonvolatile general and vector registers in the same Windows unwind description.

Each call receives a [private workspace](../../runtime/array/loop.cpp) with source projections and checked dimensions. The object contains branches and arithmetic instructions. Its data section describes the inputs and results. The runtime can decline a plan before entering the loop, or discard a partial result and resume the original compiled body.

## Arithmetic and control flow

**Checked `i32` addition.** A legal scalar x86 selection can branch on signed overflow. Packed wrapping additions need a distinct failure mask. For two's-complement operands `a` and `b` and a wrapping candidate `s`, overflow occurs when the sign bit of `(a XOR s) AND (b XOR s)` is set. Both operands then had the same sign and the result changed sign. Track the mask in logical order, suppress inactive lanes and use the [cell nesting rule](compiler.md#fault-order-follows-the-cell-boundary) to choose which fault to report. Source-level overflow never becomes an optimizer assumption.

**Requests.** A successful conditional commit is an actual native call in one chosen block. The rejected branch returns its tagged value and never issues that call. Lower cleanups along every return path, including contract failures. Keep a source identity for the request site even if a wrapper is inlined.

**Exact types.** Preserve `ℤ` and `ℚ` across ABI boundaries. A local range proof can authorize narrow registers for a region. A helper returning an owned large integer needs the same calling, failure and release rules as any other native routine. See [exact arithmetic](simd.md#exact-integers).

### Exact scalar arithmetic between calls

Consider `((⊥ x) + 1) - 7` with `x` an `i64`. The [machine pass](../../compiler/machine/integers.cpp) follows the widening and the addition and subtraction in source order. The [frame allocator](../../compiler/machine/frame.cpp) reserves a pair of words for a temporary. One holds a signed integer. The other can instead refer to an ordinary value, including an array, a form or a number requiring more bits. A value with several consumers keeps its ordinary representation. Two uses in the same instruction, as in `x × x`, count as one consumer.

The [x64 emitter](../../compiler/x64/integers.hpp) selects checked addition, subtraction and multiplication or signed minimum and maximum. At `x = 9223372036854775807` the first addition overflows a machine word. Only that operation needs to enter the [ordinary arithmetic path](../../runtime/core/integers.cpp) to obtain the exact intermediate. The subtraction can consume the resulting handle. A later cleanup releases only the original owned temporaries. Two-word slots and ordinary handles have separate free lists. No pointer to a slot escapes the generated frame.

The same representation serves leading and trailing lengths, integer literals and immediate system projections. `hapanta explain` reports `local exact arithmetic` and the number of selected operations. [Go tests](../../compiler/tests/app/integer_slots_test.go) check the signed limit, unsigned values above it, widened vectors, a shared result and physical and logical reads. `--no-opt` leaves every calculation on its ordinary path.

A call through a function value can also write one of these slots. A scalar method finishes its computation at the source call. An arithmetic user can consume the machine word directly. A record with one to four single-use fields can construct each integer in its final location. An ordinary call can still supply an array, a large integer, a request or any other value through the handle. `hapanta explain` reports the selected calls and records under `local integer slots`. [Application tests](../../compiler/tests/app/call_slots_test.go) cover repeated operands, changing result forms, overflow and faults.

A [checked `i32` result](../../compiler/tests/app/typed_slots_test.go) keeps its type in the same two words. One word holds the signed value, and the other refers to a private, immutable type marker. Only a null first word permits unrestricted integer arithmetic. For instance, doubling `1073741824i32` must report overflow even when the value arrived from a function passed as an argument. An arithmetic user materializes the typed operand before performing that operation. A record user constructs the typed field directly. Cleanup skips the marker.
### Keeping temporary values across calls

A generated method can hold small scalars in a machine word and keep larger temporary values in scratch storage. Before calling a nested equation the compiler must establish which binding applies, where the arguments live and which values survive the return. The [guide to value methods](value-methods.md) maps the counters in `hapanta explain` to those decisions.

### Resuming after a request

A pure computation can retry through its ordinary entry. After a successful request, replaying the body could repeat an effect. The compiler records enough state to [continue from the saved reply](value-methods.md#resuming-after-a-request). A single ordinary recovery body can serve several requests. Its fourth argument identifies the last committed reply. The emitter restores each live destination in the ordinary stack layout, keeping the reply in RAX when the next instruction consumes it directly. A [tail call](value-methods.md#tail-calls-and-countdowns) can reuse the frame when the new arguments and the recovery point will survive.

## Object layout and ABI

| Local target | First supported surface | Additional work before qualification |
| --- | --- | --- |
| Windows x86-64 | AMD64 COFF `.obj`, platform x64 calling convention, Hapanta [local linker](../../compiler/link/native.cpp) | General frames, unwind records, external calls, imports, debug information and process entry |
| Linux x86-64 | Native ELF64 objects, DWARF frames, local PIE link and CPU admission | Extend native provider coverage |
| macOS x86-64 | Native Mach-O objects, System V calls, compact and DWARF frames | Extend native provider coverage |
| macOS arm64 | Native Mach-O objects, Apple calling convention, compact unwind and NEON maps | Additional specialized kernels and native providers |
| Linux Arm64 | Planned ELF64 `.o` and AAPCS64 | Separate instruction table, register constraints, branch ranges, vector state and native Arm qualification |
| Windows Arm64 | Future ARM64 COFF | Windows Arm64 ABI, unwind metadata, native loader and hardware checks |

The first four integer or pointer arguments on Windows x64 occupy `RCX`, `RDX`, `R8` and `R9`. In the example these are two input pointers, destination and element count. A caller supplies the ABI home area. A leaf that makes no calls, changes no nonvolatile register and leaves the stack alone needs no general prologue. A routine that saves registers or allocates a frame must describe its changes for stack unwinding. See [Microsoft's x64 calling convention](https://learn.microsoft.com/en-us/cpp/build/x64-calling-convention?view=msvc-170), [prolog and epilog rules](https://learn.microsoft.com/en-us/cpp/build/prolog-and-epilog?view=msvc-170) and [exception handling](https://learn.microsoft.com/en-us/cpp/build/exception-handling-x64?view=msvc-170).

The [literal pool](../../compiler/x64/value_literals.cpp) can store a fixed vector and its element descriptors in read-only memory. Each pointer field uses an eight-byte `IMAGE_REL_AMD64_ADDR64` relocation against the descriptor or an existing spelling symbol, with a byte offset as its addend. The linker and loader resolve the final addresses. The [object writer](../../compiler/object/coff.cpp) checks the full width of every field. [Relocation tests](../../compiler/tests/invariants.cpp) inspect the serialized types, offsets, addends and symbol indices, including a truncated pointer field.

In a minimal object, the [COFF writer](../../compiler/object/coff.cpp) must describe executable `.text` and immutable `.rdata`, relocations, symbols and a string table. Additional sections can carry unwind data. The function `hapanta_requirements` uses a RIP-relative address of its local descriptor. The displacement field contains zero in the object. Its `IMAGE_REL_AMD64_REL32` entry names the data symbol. The linker resolves the difference between the target and the address immediately after that field. Local conditional jumps within `.text` already have their final displacements. See the [Microsoft COFF specification](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format).

General objects may add mutable data, zero-initialized storage, imports, cold fault paths, platform unwind sections, alignment directives and source-level debugging information. Keep sections non-writable when executable. Never serialize host pointers or dump compiler structs as object records. A C-compatible entry uses an explicit public symbol and a versioned contract. Qualify internal symbols by package, module, declaration, valence and specialization to avoid cross-library collisions.

The [Linux serializer](../../compiler/object/elf.cpp) writes ELF sections, relocations, visibility and non-executable stack metadata. On Linux and Intel macOS, application code and runtime entries share the [System V x64 ABI](../../compiler/x64/host_call.hpp). The registers for the first six integer or pointer arguments are RDI, RSI, RDX, RCX, R8 and R9. A seventh argument occupies the first outgoing stack slot. This keeps throwing calls within the register set the system unwinder can restore. Nonthrowing leaf kernels use the [four-register public contract](../../include/hapanta/abi.h) across x64 hosts. The [Darwin serializer](../../compiler/object/macho.cpp) distinguishes x64 branch and address fixups, ARM64 branch and page relocations, and data pointers. Apple Silicon maps arguments directly to x0 through x5 and reserves x6 for a projected system reply.

## An executable is more than its hot loop

No specialized code may execute before the launch check. This includes transitive dependencies, TLS callbacks and library initialization. Some loaders invoke [DLL entry points](https://learn.microsoft.com/en-us/windows/win32/dlls/dllmain) before ordinary application entry. Use a separate compatible launcher and defer loading specialized modules until after it validates requirements, or prove that the entire precheck closure is compatible. Keep optimized code out of the launcher's startup objects. A callback registered with another component must retain its generation for its entire lifetime.

The link driver must check the actual object machine, runtime epoch, calling convention, external libraries, required features, symbol resolution, layout and unwind compatibility. Record instruction requirements separately for any deliberately confined worker pool. Build the restricted subgraph as a local module with checks on every entry. The default is one domain for the entire program.

## Evidence required for a new instruction

- Check at least one known encoding against an independent disassembler. Include high registers, signed displacement boundaries, immediates and illegal operand combinations where applicable.
- Exercise the instruction on a qualifying local host. Verify a missing feature prevents selection or launch without executing the instruction.
- Compare optimized answers and failures with a small independent oracle. Include tail sizes, aliasing, signed zeros, partial masks, integer limits and guarded invalid inputs.
- Link a separately compiled native caller, verify preserved registers and stack alignment, unwind through a non-leaf routine and inspect debugger locations.
- Reject corrupt object offsets, invalid relocation kinds, duplicate symbols and unsupported ABI revisions before activating a build. A parseable object alone proves little about its executable behavior.
