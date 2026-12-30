# Inspecting Giga machine code

Start with the [request flow](suites/giga/README.md#follow-a-request) and the [contract](suites/giga/SPECIFICATION.md). Match an operation across all six servers, including the validation and error paths that each implementation actually takes. A source method, an inlined block and a library call can implement the same operation.

## Save a clean comparison

Run from the repository root. Choose a logical CPU allowed on the measuring machine. These examples use CPU 1.

```powershell
cmake -P cmake/RunComparison.cmake -- -case giga -verify -cpu 1 -isa avx2 -seed 517
cmake -P cmake/RunComparison.cmake -- -case giga -size both -cpu 1 -isa avx2 -seed 517 -rounds 18 -out build/benchmarker/desk-before
```

Record the compiler digest, tool versions, source and configuration digests, H2 version, affinity, host activity and settings from the saved run. Repeat with a fresh output directory for each candidate. The [comparison command](README.md#compare-saved-runs) checks whether two reports use the same workload and measurement protocol. Use a compiler built on the measurement host. With `-hapanta`, keep its runtime and staged standard library together and unchanged for the whole experiment.

## Locate the emitted instructions

The [runner](capture/experiment.hap) pins compilers and workers before they execute and removes its temporary directory on return. A saved report contains measurements. For a separate diagnostic capture, keep a local copy of the build products before that cleanup. Use [Prepare](capture/prepare.hap) and [Compile](capture/build.hap) so the files, grants, packaged settings and flags match. Keep the compiler process under the same CPU mask. A separate compilation of just a router can change inlining, code ordering and HAC decisions.

| Worker | Identify code boundaries | Check the capture |
| --- | --- | --- |
| Hapanta | Save the application object with `build --object` and the matching `explain --ir` output. Find the named body and its compact value method. | Compare the COFF code bytes, relocation offsets, types and target symbols. Check the linked code outside relocation fields. Different lengths of diagnostic paths can shift references. |
| C and C++ | Request a [linker map](https://learn.microsoft.com/en-us/cpp/build/reference/map-generate-mapfile?view=msvc-170) for the diagnostic link. Resolve each address against the loaded image base. | Compare the executable code section with a clean build. Follow out-of-line comparisons and parsing calls. |
| Rust | Use the map from the MSVC linker for the optimized, stripped worker. Check enclosing callers for inlined methods. | Keep the target CPU and stripping policy. Verify the executable code section. |
| Go | Match names and ranges in the executable's Go line table using `debug/pe` and `debug/gosym`. | Check that ranges lie in executable code. Account for stack-growth paths and calls into the HTTP and map implementations. |
| Java | Capture compiled application methods and inlining data from [JVMTI compilation events](https://docs.oracle.com/en/java/javase/25/docs/specs/jvmti.html#CompiledMethodLoad) during a separate, warmed replay of each profile. | Match class files. Retain the compilation identity and method length for each version. A method can have several compiled versions. |

From a Visual Studio developer shell, [DUMPBIN](https://learn.microsoft.com/en-us/cpp/build/reference/disasm?view=msvc-170) can decode a saved native object or executable. Use the actual path of the captured file.

```powershell
dumpbin /nologo /symbols /relocations equations.obj
dumpbin /nologo /disasm:nobytes equations.obj
dumpbin /nologo /disasm:nobytes rust.exe
```

Report offsets from a named method. Distinguish application instructions, setup, cold recovery, padding and library calls. A YMM move may copy a structure. Look for actual parallel arithmetic or comparison before crediting vectorization.

## Choose a change to test

* **Routes.** Track how often the dispatch block checks the same length and reloads the same bytes. Compare a first match, a later match, a miss and a parameterized route. Retain the URI and component checks.
* **Validation.** For a closed interval with ordered endpoints, unsigned subtraction in the same width gives `unsigned(x − low) ≤ unsigned(high − low)`. Values below the lower bound wrap above the span. Check the language's representation, width, array behavior and fault ordering before applying this identity.
* **Watch state.** Trace lookup, replacement, append and removal separately. Check whether a previous version can still be observed. An in-place update and an immutable update have different obligations.
* **Request costs.** Separate CPU work in the server from the controller, database host and time waiting for I/O. If collecting process cycles, bracket the [exchange](capture/desk.hap) and keep reset, verification and audit outside the sample. In Live Desk a measured exchange covers both clients. Assigning the whole cost to the watch operation would double-count the ticket work.

Keep diagnostics separate from the timed worker. Count how often each path runs and weight the cost by that frequency. Verify responses, SQL traces, final state and the held-insert concurrency check. Repeat the ordinary six-language comparison before claiming a service improvement. Report any slowdown and any difference in host activity, compilation inputs or statistical uncertainty.
