# Compiling one application for the CPU and GPU

[Implementation](README.md) · [Native GPU execution](gpu.md) · [Execution adapters](gpu-adapters.md) · [Graphics](gpu-graphics.md)

A marker preserves one language operation. Its selected rule still owns its patterns, result law, captures, source site and CPU body. The GPU module is an additional implementation of the result calculation. Runtime selection, agreement and failure handling stay in the host language.

## Where the current pipeline changes

| Boundary | Owner | Information passed on |
| --- | --- | --- |
| Source | [Parser](../../compiler/syntax/parser.cpp) | Optional `▦` on an equation or `▦(expression)` on a non-verb expression. A request equation cannot carry the mark. |
| Checked graph | [Projection](../../compiler/release/project.cpp), [encoding](../../compiler/release/graph.cpp) and [validation](../../compiler/hir/verify.cpp) | Equation and expression placement flags survive release projection, rebinding and dependency closure. The target is unknown. |
| Local compilation | [Builder](../../compiler/semantics/device.cpp) | Run ordinary checks. Recognize an independent map and retain the original CPU implementation. Build a local kernel only after verifying its expression graph. |
| Optimization and storage | [IR](../../compiler/ir/program.hpp) and [verification](../../compiler/ir/verify.cpp) | A device symbol names a verified map. `hp_device_rule` associates it with its callable. Identical graphs share a module. Unreachable modules can be removed with their callers. |
| Machine code | [Object emission](../../compiler/x64/generate.cpp) and [device emission](../../compiler/gpu/emit.cpp) | The x64 assembler references a record in read-only object data. The GPU backend selects an adapter for each eligible kernel and emits its architecture-specific binary next to that record. One application can use both adapters. |
| Execution | [Rule selection](../../runtime/core/call.cpp) and [map dispatch](../../runtime/device/maps.cpp) | Check valence, overloads, cell constraints, storage and return requirements. Invoke the adapter or enter the original CPU rule. |

Both [source compilation](../../compiler/pipeline/compile.cpp) and [admitted HIR](../../compiler/pipeline/local.cpp) reach the same local lowering. The [small compiler](../../compiler/worker/main.cpp) contains the emitter. The launcher handles packaging and activation, with no GPU language frontend or device code generator of its own.

## What crosses the boundary

The [map graph](../../compiler/gpu/program.hpp) represents one lane of a dense result. Values 0 through 7 are reserved for inputs. A monad uses 0. A dyad uses 0 for the right argument and 1 for the left. A marked expression binds its free data in first-read order. Each step defines exactly one value, starting at 8. Operands reference earlier values or an immediate literal with an implicit lane type. The final value is the result. The graph contains no borrowed host pointers, callbacks, raw device instructions, effects or device addresses.

For example, consider this pure dyad.

```text
▦ x∷f32 Distance y∷f32 ← (x - y) × (x - y)

    v0  right input y
    v1  left input x
    v8  v1 - v0
    v9  v8 × v8
    store v9
```

Recognition visits operands from right to left. The two identical subtractions share one graph node. The GPU reads each operand once for that lane and writes only the final value. A register may be reused after its last read. A scalar argument uses a zero byte stride or a device-side broadcast. A vector input advances by its element width. The CPU keeps its own optimized body, including ordinary specialization where applicable.

For `▦(expression)` the compiler can outline the expression as a private host equation, binding the input values once. With three through eight inputs the CPU body and adapter share a private record in [positional order](../../common/device/inputs.hpp). This does not depend on private names surviving publication. Regions beyond the [adapter limits](gpu-adapters.md) stay on the CPU. A marked call to a visible ordinary helper can specialize that call without changing the helper's other callers. A region can also contain an operation that is unavailable on the device. It retains ordinary CPU evaluation.

### Which code is eligible

| Input | Admitted operations |
| --- | --- |
| `u8` or `u32` | Bitwise conjunction, disjunction, exclusive or, complement, minimum, maximum, checked addition, multiplication and supported subtraction when bounds prove all intermediates representable. |
| `ℤ` or `i32` | Addition, subtraction, multiplication, negation, absolute value and extrema under a proved input bound. Bitwise operations require a fixed integer kind. |
| `f32` | Addition, subtraction and multiplication with finite constants and ordinary inputs. Every operation rounds separately. |
| `u8[4]` | Constant four-channel selectors and bytewise masks. A positional frame of pixels becomes a single sequence of four-byte lanes. |

A pure monad or dyad can have a single expression or a sequence of immutable definitions followed by its result. Every operation must contribute to that result. A verb without a type annotation can have several verified specializations. Ordinary argument kinds decide which one applies at each call. A [verifier](../../compiler/gpu/verify.cpp) limits graphs to 32 operations. It rejects forward references, missing inputs, dead computations, invalid channel selectors, mismatched operand types and out-of-range intermediates. Requiring all operations to be defined preserves faults even when a later mask would hide an overflow. For example, two `u8` values masked with `15u8` may be added safely. An arbitrary `u8` plus `1u8` requires the CPU's checked implementation.

For a signed map the compiler uses interval arithmetic to find a safe input magnitude. A square, for example, admits every integer from `¯46340` through `46340`. A single larger element sends the entire operation to the CPU before submission. An exact array is narrowed only in private storage and the result is widened back to `ℤ`. This preserves arbitrary precision. An out-of-range `i32` operation retains its usual overflow fault. Use `explain` to see the bound beside each native specialization.

The [integer simplifier](../../compiler/gpu/optimize.cpp) collects coefficients across additions, subtractions and multiplications by constants. For example, summing six separate shifts of `x` by 1 through 6 becomes `(6 × x) + 21`. It accepts a cheaper expression only after checking every new intermediate over at least the original domain. Dispatch keeps the original bound. For `(x + 2147483600i32) - 2147483598i32` the replacement `x + 2i32` could accept a much larger input, but `48i32` must still fault on the first addition. Removing a dependency or reassociating floating-point operations would require different proofs.

A floating-point kernel does not implicitly contract multiply and add. If the returned values or input include infinities or NaNs, replay on the CPU preserves normal numerical behavior. A reduction with an order-dependent answer, an indirect lookup into an external table, mutation, recursion, dynamic dispatch within a lane or an operation without a verified translation cannot enter this graph.

### Fusing marked calls

A payload that immediately feeds another proved map can stay in a register. In this example the caller can ask for one placement decision, even though the two verbs come from a library.

```hapanta
NegativeBGRA pixels ← ▦(std.graphics.shader.Invert std.graphics.shader.SwapRB pixels)
```

The [semantic pass](../../compiler/semantics/device_calls.cpp) follows checked HIR binding slots. It recognizes closed marked monads and dyads inside a region or as the body of a marked equation. The body can combine calls, primitives and immutable local definitions. A direct alias or an imported name can lead to the same equation. A shared spelling alone proves nothing. An overload group, unknown callable, unmatched result law or extra shape condition retains the original calls. Scalar types must match, and packed pixels must be positional `u8[4]` cells. The ordinary path still checks empty input, exceptional values, frames and array views.

For example, the compiler can subtract two values with a library verb and use the difference twice in one kernel.

```hapanta
▦ x∷i32 Difference y∷i32 ← x - y
▦ Squared x∷i32 ← x × x
▦ a∷i32 Distance b∷i32 ←
    gap ← a Difference b
    Squared gap
```

[Composition](../../compiler/gpu/compose.hpp) substitutes caller values into the original graphs in evaluation order and proves the combined intermediates again. A repeated operation with the same operands can share its result. A named argument can supply both sides of a dyad. An untyped region can combine pixel verbs but cannot assume that indexing an entire array means selecting channels inside each pixel. A narrowed signed domain still guards a fault that an outer operation might hide. The shared graph limit and the register checks apply to the whole chain. The CPU and GPU backends can both use this graph. Each transfer-sized chunk needs a single dispatch with its inputs and one readback if it goes to the GPU. The CPU loop can avoid both. The [formula tests](../../compiler/tests/app/device_formula_test.go) count calls with one, two or three distinct inputs and verify operand order, overflow, row selection and broadcasts.

For a straight chain of pixel selectors and constant masks, track the source byte of each channel and two masks. Every output bit is constant, unchanged or inverted. A permutation routes the masks with the channels. At the end the expression is equivalent to `(permuted ∧∵ keep) ⊻∵ flip`. Emit a shorter expression only after checking it. For instance, swapping red and blue, inverting RGB, then swapping back simplifies to an RGB inversion. Alpha passes through. The [composition tests](../../compiler/tests/app/device_compose_test.go) count submissions and check overloads, axis failures and integer overflow.

## Choosing an execution path

The graph has two uses. A [host emitter](../../compiler/x64/device_map.cpp) can lower its dense loop to AVX2 or AVX-512F. A device emitter can generate a native module. Both preserve lane kinds, operand order, proven bounds and input positions. If the host exceeds its volatile register budget, it tries loading inputs at first use and scheduling the most demanding independent subtree first. Each shared node is still computed once per vector. The host loop is optional. Its operands and unpublished destination need no copy to GPU memory. An unaligned tail may compute the final vector twice at overlapping positions. The result is identical because source and destination are disjoint. Shorter arrays use local padded vectors and publish only their real lanes.

AVX2 has a low-word multiply. For a proved `u8` product, the low eight product bits of each pair depend only on the two low bytes. The emitter computes the high-byte products independently, masks the low bytes and joins the results. This needs an extra temporary register. A schedule that cannot fit keeps the ordinary CPU rule. The [byte product test](../../compiler/tests/app/device_host_test.go) checks the masks, squares, literals, broadcasts and tails for all 65,536 input pairs. The [binary32 test](../../compiler/tests/app/device_float_test.go) compares encoded result bits with a Go reference across positive and negative zeros, gradual underflow, rounding boundaries and finite random values.

The [cost model](../../runtime/device/cost.hpp) compares two estimates after argument selection and before device staging. The compiler records work per lane and the host vector width. The runtime knows the actual frame, which inputs extend as scalars, the transfer chunk size and which host implementation is available. The host can have a proven byte table, an existing parallel map, a fused SIMD loop, an ordinary array operation or a call per cell. In particular, account for table lookup when a byte equation has already been evaluated for all 256 possible inputs. It counts every input and the result, including range validation and conversions for exact integers. A CPU choice needs no GPU allocation, context creation or module load.

A cold adapter incurs both initialization and module loading. An open adapter with an absent module still needs the latter. An already resident module needs neither. The benefit must exceed a margin of uncertainty. A series of expensive CPU calls can justify one-time setup only if the expected warm device call is also cheaper. Single vectors stay on the CPU.

[Per-process observations](../../runtime/device/placement.cpp) refine conservative estimates for an equation, a range of similar sizes, a number of vector inputs and a host path. Each thread keeps a bounded table. A collision loses a sample. No timing is part of the HIR or object bytes. Timing starts before input packing and ends after the result has been built and checked. A cold launch does not train the estimate for a warm launch. A slow warm launch defers another attempt while the host gets new samples. The runtime never executes an extra application call to obtain a timing. A new process starts with estimates again. There is no calibration run at service startup.

An isolated scheduling pause can make the CPU look much slower than it is. One faster host sample lowers its estimate immediately. Two consecutive slower samples are needed to raise the estimate and earn additional setup credit. A recovery that removes the expected gain also clears accumulated credit. After 64 successful warm GPU calls, if the model still places the CPU within twice the GPU time, one ordinary call runs on the CPU to check for recovery. A larger expected gap keeps the GPU in use. These are scheduling heuristics. Neither the number of array elements nor a device name determines a fixed crossover.

A successful hardware call also measures waiting for this process's session lock, acquiring the context and binding the module and buffers, and issuing commands through synchronous readback. The command interval covers host-to-device copies, dispatch, synchronization and device-to-host copies together. It is not a GPU core timer. For a warm module, a second bounded table compares this interval with the initial estimate. Another graph on this thread can use the correction if the adapter, input and broadcast counts, byte range per stream and chunking agree. A more specific whole-call observation takes priority. The transfer correction expires after 16 comparable choices without a fresh observation. No input data or timing leaves the process.

This policy cannot know future load. It can miss a good first GPU call, choose a slow device or keep using the CPU without sampling an accelerator. A transfer-limited discrete device, an integrated GPU under display load and a host with a wide vector loop can prefer different paths for the same input. A universal crossover length would ignore these differences.

### Concurrent calls

Each adapter serializes commands on its session. A fast GPU can be the slower choice if another thread is already using it. [Reservations](../../runtime/device/queue.hpp) track estimated work in this process, separately for each adapter. A prospective caller accounts for queued work before staging any inputs. When the expected gain survives that wait, the call reserves the estimated service and setup time. The actual session lock still protects the driver. Leaving the map releases the reservation on every path, including a failed range check. The estimate is conservative while the first call is completing. It cannot see another application's queue.

A warm measurement includes the time spent waiting for the local lock when deciding whether to defer new submissions. The per-lane rate excludes that wait. Otherwise the next caller would pay for both an old queue and the new one. The history also separates a frame that fits one transfer from a frame with one more element that needs another launch.

Use `--gpu-trace` to see the predicted wait in `queued`, setup savings in `credit` and the reason for the choice. Times use nanoseconds. The separate `measured` line reports actual local wait, setup and commands on a successful device call.

| Reason | What decided the call |
| --- | --- |
| `one-vector` | One CPU vector covers the batch. |
| `host-cost` | The predicted CPU time is at most the warm device time. |
| `margin` | There is too little predicted gain to cover uncertainty. |
| `setup` | The warm estimate looks favorable but device or module setup is still too expensive. |
| `queue` | Work already promised to this session consumes the expected gain. |
| `cooldown` | A slow warm submission gave the CPU a new observation window. |
| `unavailable` | The adapter cannot run the map. |
| `recheck-host` | A long run of modest GPU wins left the host estimate stale. This call supplies a new CPU measurement. |
| `device-cost` | The expected gain covers transfer, outstanding work, setup and the margin. |

## Host contract and result publication

1. Resolve the ordinary callable. Apply patterns, cell selection, valence, repeated dimension variables and overload ambiguity checks before trying a device.
2. Keep forms, empty frames, incompatible views, mixed kinds and nontrivial permutations on the ordinary path. All nonscalar input frames must have the same shape. A scalar cell extends across that frame. The host chooses the output shape before handing any buffer to the adapter.
3. Choose the execution path. Stage only contiguous concrete payloads of the exact admitted element kind. Allocate a separate result and retain all source values. Submit a bounded number of lanes per chunk. An empty frame needs no launch.
4. Commit after the final copy and result checks succeed. A device failure discards every completed chunk. Ordinary host execution can then evaluate the same pure rule. It must never replay an enclosing request.
5. Apply the result law. For lifted calls, bypass cell assembly only when the device result has the same guaranteed cell form. Keep the CPU implementation if proving that requires extra information.

The layer above the adapter can observe completion and failure. It cannot observe a partial output buffer. Bounds checks and synchronization inside [the adapter](gpu-adapters.md) implement that contract.

## Diagnostics and verification

`check` and `pack` validate source without consulting a GPU. `explain --ir` shows the device symbols and CPU alternatives. `--gpu-trace` observes normal choices for `build`, `run` and `test`. An estimated time is a prediction. An `observed` time covers one successful call. `--gpu-probe` requests each eligible hardware path for qualification, including small arrays. It cannot change visibility, architecture support, register bounds, numerical checks or the result law. Neither flag enters published HIR. Source debugging preserves the host path for ordinary breakpoints and source sites. No release can supply a module, a loader path or an executable instruction string.

The [simplification tests](../../compiler/tests/app/device_simplify_test.go) cover intermediate overflow, large integers, and noncommutative eight-input host scheduling. The [offline tests](../../compiler/tests/device.cpp) check both emitters and input limits even on a CPU-only builder. The [region tests](../../compiler/tests/app/device_region_test.go) cover multi-input expressions, frames, private bindings and adapter limits. The [integer tests](../../compiler/tests/app/device_integer_test.go) compare generic and typed equations, outliers, arbitrary precision, dead definitions, checked overflow and closed releases. The [pair tests](../../compiler/tests/app/device_pair_test.go) cover scalar extension in both directions, repeated operands, noncommutative arithmetic, integer range proofs, RGBA masks, unequal frames, direct and packaged calls. The [single-input tests](../../compiler/tests/app/device_test.go) cover module boundaries, taking a verb value, named cells, aliases, empty frames and hardware changes. When device execution is selected, tests assert actual dispatch counts in addition to results.

### Measuring a local crossover

The [Go benchmark](../../compiler/tests/app/device_benchmark_test.go) builds the same [Hapanta workload](../../compiler/tests/app/testdata/placement.hap) in CPU-only, adaptive and diagnostic device modes. From `compiler/tests/app` set `HAPANTA` to the absolute path of the local `hapanta`, then run the following command.

```powershell
go test -run '^$' -bench '^BenchmarkDevicePlacement$' -benchtime=1x -count=1 -v
```

Read the per-map microseconds in each table. The first column of times covers the first call for that size in the sequence. Only one call per process can incur the first successful context opening. The second reports the median of the next six calls. Frame construction and independent output checks fall outside the timer. Diagnostic output can add overhead to the probe. The Go sequence time includes the process, all frames and validation. Compare runs with the same power state and background work.

## Further optimization boundaries

Unmarked calls across statements and persistent device buffers need additional lifetime and observability proofs. Today a fused region still materializes its ordinary result when it returns. A future pass may keep a temporary on the GPU only when every path to inspection, failure, cancellation and CPU replay can still reconstruct the original language result.
