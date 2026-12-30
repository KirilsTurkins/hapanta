# Hapanta benchmarker

[All tools](../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Compare Hapanta, C, C++, Rust, Go and Java across 40 micro cases, 16 macro profiles of eight in-memory systems and two profiles of the [Giga support desk](suites/giga/README.md) served over HTTP with H2 persistence. The 58 workloads at two sizes give **116 matched inputs**. The [Hapanta application](main.hap) plans each experiment, calibrates six resident workers and turns the measurements into a portable report.

To investigate a timing difference, [inspect the compiler plan](../../docs/implementation/optimizations.md#inspect-a-real-decision) for the same source and destination.

## Quick start

The [benchmark notice](results/BENCHMARK-NOTICE.txt) covers reuse. Original raw datasets use [CC0 1.0](../../LICENSES/CC0-1.0.txt), and reports and charts use [CC BY 4.0](../../LICENSES/CC-BY-4.0.txt). The benchmark programs and renderer use [Apache-2.0](../../LICENSE).

List the workloads from the checkout root.

```powershell
hapanta run tools/benchmarker -- -list
```

To explore the [published results](#published-results) without building the six programs, generate a local copy of the report.

```sh
hapanta run tools/benchmarker -- -render tools/benchmarker/results/run.json -out build/benchmarker/replay
```

Open `build/benchmarker/replay/report.md` or `report.pdf`. Check the [requirements](#requirements) before measuring a workload.

## How the application fits together

Start at [Main](main.hap) and follow one input from the [shared catalog](design/catalog.json) to a chart.

| Package | Responsibility |
| --- | --- |
| [design](design/catalog.hap) | Parse options, select rows in catalog order and [generate balanced blocks](design/schedule.hap) with an independent random stream per input. |
| [capture](capture/experiment.hap) | Assemble sources, build six programs, calibrate from worker clocks and validate each measured reply. |
| [analysis](analysis/session.hap) | Validate saved samples and compare runs. [Statistics](analysis/statistics.hap) keeps ratios exact and reduces the input axis of a language matrix. |
| [publication](publication/publish.hap) | Turn those rows into Markdown, CSV, SVG, PDF and an archive. [One set of vector marks](publication/canvas.hap) feeds both graphics formats. |

Hapanta builds and drives the six programs through [scoped process ports](../../docs/library/guides/system/operations.md#stdappprocess). The [CMake entry point](../../cmake/RunComparison.cmake) locates the toolchains, provisions the build directories and grants access to specific executables. Go is needed to compile the Go entry in the comparison. Listing, dataset export, analysis and publication only require Hapanta.

## Usage

[Run a Hapanta example](suites/macro/README.md) · [Run a comparison](#run-a-comparison) · [Workloads](#workloads) · [Report files](#report-files) · [Measurement protocol](#measurement-protocol)

### Published results

[Saved report](results/report.md) · [PDF](results/report.pdf) · [Samples](results/samples.csv) · [Complete archive](results/report.zip)

The [release tool](../releaser/README.md#promote) runs all 116 inputs with the candidate compiler before publication.

Timed runs and `-render` replace the previous report in `tools/benchmarker/results`. A filtered run replaces the full report and removes individual charts for omitted cases. Pass `-out` to keep an experiment separate. Listing, dataset export and verification leave the report alone.

#### Reading the bar charts

The [project README](../../README.md#benchmarks) uses the generated [overview](results/overview.svg). Each column has its own scale. Shorter bars are better and gold marks the lowest value, including ties.

- **Runtime.** Divide each language’s median time by the fastest median for the same workload and input size.
- **Memory.** Divide each language’s median resident working set by the smallest one for that input. This includes the language runtime and excludes the shared H2 process.
- **Compile time.** Sum elapsed seconds for the builds that actually ran. Micro and Macro share one worker build per language. Giga adds one server build. The timer includes resource compilation, linking and JAR packaging. It excludes toolchain setup, version checks, the shared database host and JVM warm-up. Compiler caches and host load can affect these single measurements.

For runtime and memory, multiply each ratio by its suite weight and add the results. **Micro counts once, Macro twice and Giga ten times.** Both input sizes count when measured. Ratios stay unrounded until display. Two Micro ratios of 1.00 and 1.20 contribute 2.20 points. Compare scores only for the same set of inputs. A large slowdown on one input can outweigh many smaller gains.

The detailed timing charts show ratios for each input. Gold marks the fastest median (1.00x). A value of 2.00x means twice the elapsed time. An asterisk marks high host CPU usage. Filtered runs label omitted suites as unmeasured.

### Run a comparison

From the repository root, use an x64 Developer PowerShell with Hapanta, CMake and Go on `PATH`. The [CMake script](../../cmake/RunComparison.cmake) grants the compilers and measured programs in separate stages.

```powershell
cmake -P cmake/RunComparison.cmake -- -case suites/macro/marketplace -verify
cmake -P cmake/RunComparison.cmake -- -case giga -verify
cmake -P cmake/RunComparison.cmake -- -case matvec,matmul -out build/benchmarker/matrix
cmake -P cmake/RunComparison.cmake --
```

The last command measures the complete suite, including Giga. Set up [H2](suites/giga/README.md#h2-setup) first or use `-case micro,macro` for in-memory workloads only. Allow time for 116 Java application warm-ups and 12,528 timed batches at the defaults. Close competing jobs, use stable power settings and compare results on the same machine. The program prints the workload key before calibration. Each child has a one-hour deadline. Use `-case` or `-size` to run a smaller selection on slower machines. A failed build, failed worker, invalid time or mismatched answer stops publication.

#### Which compiler runs

The script uses the same Hapanta executable for the application and the measured worker. Select an explicit compiler with `cmake "-Dcompiler=path/to/hapanta.exe" -P cmake/RunComparison.cmake -- -verify`. The record identifies the compiler and support files used for measurement. Worker builds and calibration stay outside the measured intervals.

After [configuring the verification build](../../docs/implementation/testing.md) on Windows, `cmake --build --preset verify --target benchmark_check` checks all answers. Running `cmake --build --preset verify --target benchmark` times the full suite and publishes to the same [results directory](results) as the CLI. Both targets build `hapanta` first and pass its exact path with `-Dcompiler` to avoid a second build.

### Requirements

- Windows x64, Visual Studio 2022 with Desktop development with C++ and the Windows SDK. The Giga applications use C17 with `<threads.h>`, C++20 and the SDK resource compiler `rc.exe`. Use an initialized x64 Developer PowerShell.
- CMake 3.24 or later for building the checkout. The C++ CMake tools in Visual Studio provide `cmake.exe` in the developer environment.
- Go 1.22 or later and `rustc` with the Windows x64 MSVC target. The Rust sources use slice `chunk_by` and integer `div_ceil`. This checkout was exercised with rustc 1.91.
- A 64-bit HotSpot JDK. Giga uses JDK 17 or newer with its `jar` tool and a [local H2 2.4.240 JDBC jar](suites/giga/README.md#h2-setup). The runner looks for `javac` on `PATH` and then in `JAVA_HOME\bin`. It prefers `java` beside that compiler so an earlier runtime on `PATH` cannot accidentally run newer class files. The Java sources use records and switch expressions. This checkout was exercised with JDK 25.
- A processor that supports the selected instruction profile. The default uses AVX2 and the x86-64-v3 targets of Go and Rust. Use `-isa sse2` for the baseline profile.

If Go is installed under `build/tools/go` in this checkout, add `build/tools/go/bin` to `PATH`. No Cargo workspace, Java build system, separate Go modules, external plotting tool or PDF converter is needed.

#### Run from an IDE

Use the repository root as the working directory. Run `hapanta` with `run tools/benchmarker -- -list`, or configure CMake with `-P cmake/RunComparison.cmake -- -case checkout -size small -verify` to check a single input in all six languages.

The runner honors `-rustc` first and the `RUSTC` environment variable second. An invalid explicit selection stops the build. With neither set, it checks the local Cargo installation and `PATH`. A default rustup installation works even when the IDE inherited an older `PATH`. For a custom installation, set the program arguments to include the compiler path, for example `-rustc "D:\Rust Tools\bin\rustc.exe"`.

### Compare saved runs

Use the [comparison command](compare/README.md) to check two saved reports against the current suite and compare Hapanta with its earlier build and the five peer languages. Both inputs must cover the same workloads under matching measurement settings. The command checks each input and the order in every round before reporting a difference.

```powershell
hapanta run tools/benchmarker -- build/benchmarker/before/run.json build/benchmarker/after/run.json
```

### Selection and longer runs

```powershell
hapanta run tools/benchmarker -- -case suites/macro/graph -list
cmake -P cmake/RunComparison.cmake -- -case micro,decimal -size standard -verify
cmake -P cmake/RunComparison.cmake -- -case prefix -size small -rounds 6 -out build/benchmarker/quick
cmake -P cmake/RunComparison.cmake -- -cpu 4 -rounds 30 -target-ms 40 -warmup-ms 400 -java-warmup-ms 3000
```

The last command needs an allowed CPU 4. The default is CPU 1 on multiprocessor hosts and CPU 0 on single-processor hosts. Supply `-cpu` if that CPU is outside your process affinity mask. Each measurement includes all six languages. Filtering changes neither the data nor the order schedule of a retained workload and size.

| Option | Default | Effect |
| --- | --- | --- |
| `-list` | off | List IDs, paths and dimensions without invoking compilers. |
| `-case` | `all` | Comma-separated IDs, category names, suite paths or `micro`, `macro` or `giga`. An optional `suites/` prefix is accepted. |
| `-h2` | auto | Point to the pinned JDBC jar. The runner also reads `H2_JAR` and searches local caches. Only Giga needs it. |
| `-dataset` | empty | Write the [Giga corpus](suites/giga/README.md#run-it) to the named JSON file or `-` for standard output. Select either profile with `-case tickets` or `-case live_desk`. By default this exports both without building. |
| `-size` | `both` | Select `small`, `standard` or `both`. |
| `-verify` | off | Build and check one answer per language and input. Skip warm-up, sampling and publication. |
| `-out` | `tools/benchmarker/results` | Use a checkout-relative output directory. |
| `-render` | empty | Validate a saved `run.json` and regenerate all report files without invoking workers. |
| `-hapanta` | CMake compiler | Passed by the launch script. Use `-Dcompiler=...` to select it. |
| `-rustc` | auto | Select the Rust compiler executable. See [compiler lookup](#run-from-an-ide). |
| `-isa` | `avx2` | Use the AVX2 profile or `sse2`. |
| `-cpu` | `-1` | Select a logical CPU in the current affinity mask. |
| `-seed` | `517` | Fix the input and order streams. |
| `-rounds` | `18` | Measure a positive multiple of six batches per language and input. |
| `-target-ms` | `20` | Aim for this much timed work in one batch. A slow call can exceed the target. |
| `-warmup-ms` | `200` | Minimum accumulated warm-up time for each native worker in milliseconds. |
| `-java-warmup-ms` | `2000` | Minimum JVM warm-up time in milliseconds. Must be at least 1,000. |

### Workloads

Every guide names the measured input sizes, defines the result, walks through a small example and links to the six sources. Choose a group, a category or an individual ID with `-case`.

#### Giga service

The [support desk](suites/giga/README.md) compares six applications with the [same project layout](suites/giga/README.md#project-layout) under `suites/giga/<language>/src/desk/`. Start in `app/` and follow each request through `api/` and `controller/`. All six implement API-key login, HS256 bearer tokens, role and tenant checks, two controllers, services, repositories and H2 transactions. Their shared `domain/` layout places ticket commands in `tickets/` and subscription filters in `watches/`. Use `-case giga` to run both profiles or select one by name.

| Case | Requests per replay | What it exercises |
| --- | ---: | --- |
| `tickets` | 64 or 512 | Login, ticket transitions, summaries, duplicate events and rollback on one active connection. |
| `live_desk` | 128 or 1,024 | The same ticket traffic paired with another client adding, matching and deleting agent notification filters. |

Each Giga project has a [packaged configuration](suites/giga/README.md#packaged-configuration) under `resources/` alongside `src/`. The build compares all six properties files. Each server reads its own bundled watch limit before listening. The run record includes the configuration digest. The size of each application includes its resource.

Each client sends a [mix of JSON and XML](suites/giga/README.md#choose-the-response-format). `Content-Type` describes the request. `Accept` selects the response independently, even on GET, DELETE and errors. The runner checks 53 untimed requests per server before each input.

Before measuring `live_desk`, the runner [holds an H2 insert](suites/giga/README.md#how-the-runner-proves-concurrency) and requires 16 correct watch responses on the second connection. The [contract](suites/giga/SPECIFICATION.md) defines the HTTP, JSON and XML profiles, isolation, error precedence, SQL operations, database audit and timers.

[Inspect Giga machine code](machine-code.md) to trace equivalent paths in the six workers, check the compiled artifacts and distinguish worker cycles from HTTP elapsed time.

#### Macro systems

The [eight Hapanta examples](suites/macro/README.md) run and test directly with the compiler. Each system has two benchmark profiles that exercise the same implementation under different conditions. For example, the checkout mix changes the number of refunds. The benchmark calls the ledger, sales books and archiver to settle and back up the entire month.

Every category contains only one implementation per language and its README. Copy any single `.hap` file to run or test its built-in example. The [builder](capture/build.hap) stages the system files as sibling modules in a temporary directory. The [Hapanta worker](drivers/worker.hap) supplies the marketplace with the other services before the timer starts.

| System and sources | First profile | Second profile |
| --- | --- | --- |
| [Retail reporting](suites/macro/analytics/README.md) | `sales_report` · Regular trading | `refund_audit` · Concentrated returns |
| [Block archiver](suites/macro/compression/README.md) | `archive_runs` · Repeated symbols | `archive_mixed` · Mixed entropy |
| [Warehouse fulfillment](suites/macro/computation/README.md) | `fulfillment` · Steady supply | `backorders` · Backlog surge |
| [Ledger recovery](suites/macro/database/README.md) | `ledger` · Distributed accounts | `ledger_hot` · Contended accounts |
| [Transit planner](suites/macro/graph/README.md) | `transit` · Open network | `closures` · Station closures |
| [Thumbnail service](suites/macro/image/README.md) | `photo` · Photographs | `scans` · Document scans |
| [Event gateway](suites/macro/serialization/README.md) | `event_log` · Routine traffic | `incident_log` · Incident traffic |
| [Marketplace](suites/macro/marketplace/README.md) | `checkout` · Checkout traffic | `chargebacks` · Return surge |

Each timed macro call starts with the original byte payload. It parses the business records, constructs the service's state, processes the entire stream and serializes the result. The controller checks the full bytes of the returned CSV, image, archive, journal, manifest or JSON Lines stream. All services work in memory. Their times include internal consistency checks such as backup restoration and account recovery.

#### Micro operations

These cases isolate one operation or a short algorithm. They return exact integers, including for the deliberately bounded binary64 inputs. Weighted sums make many ordering errors visible. The guides specify which copies, indexes or temporary buffers the workers must create during a call.

| Category and sources | Cases | Workload IDs |
| --- | ---: | --- |
| [Algorithms](suites/micro/algorithms/README.md) | 14 | `lower_bound`, `sort_keys`, `linear_search`, `merge_sorted`, `unique_keys`, `inversions`, `kadane`, `sieve`, `edit_distance`, `knapsack`, `substring`, `intervals`, `lis`, `relax` |
| [Arithmetic and reductions](suites/micro/arithmetic/README.md) | 5 | `quadratic`, `dot`, `circle`, `covariance`, `gcd` |
| [Array processing](suites/micro/array/README.md) | 6 | `filter_sum`, `prefix`, `group_total`, `join_prices`, `ranges`, `rule90` |
| [Matrices and image stencils](suites/micro/matrix/README.md) | 5 | `matvec`, `matmul`, `box_blur`, `sobel`, `transpose` |
| [Memory access](suites/micro/memory/README.md) | 5 | `stream`, `gather`, `walk`, `scatter`, `stride` |
| [Encoding and byte counts](suites/micro/encoding/README.md) | 5 | `decimal`, `json_escape`, `runs`, `delta`, `utf8_size` |

### Report files

| Output | How to use it |
| --- | --- |
| `report.md` | Check the measured compiler, dates and host activity. Follow a case link to its time distribution and memory use, or use the repeat command to measure the selection. Keep the report beside its charts. |
| [`overview.svg`](results/overview.svg) | Compare weighted runtime and memory scores and total compile time across all measured inputs. |
| `charts/*.svg` | Open the time and resident memory overviews for each suite, one time distribution per workload and the resource comparison. Each Giga profile adds a throughput chart and two latency matrices, one by operation and one by request and reply format. The concurrent profile also compares ticket and watch latencies in `live-controllers.svg`. The full suite produces 72 detailed charts plus the overview. The three timing overview paths remain available for every selection. |
| `report.pdf` | Use the bookmarks to jump to a suite or case. Long tables repeat the column headings and number their pages. |
| `samples.csv` | Inspect each batch's order, clock ticks, calls, answer, memory counters, build size and host utilization. |
| `run.json` | Preserve the complete measurement record including seeds, timer frequencies, build flags, source digests, warm-up totals and process snapshots. |
| `http-dataset.json` | Giga runs include the public credentials, untimed checks, exact HTTP requests, expected replies and state fingerprints. |
| [`BENCHMARK-NOTICE.txt`](results/BENCHMARK-NOTICE.txt) | Keep the attribution for the report and charts and the dedication for the original raw measurements. |
| `report.zip` | Share all the above with the relative paths intact. |

The launcher checks the compiler and installed support files before and after each build. New runs store the compiler digest in `CompilerSHA256`. For `SupportSHA256` the launcher hashes an ordered list of native archive and standard package digests with relative file names. Saved reports keep their original fingerprints.

Use the [quick start](#quick-start) to render the saved measurements in a separate directory. The current renderer preserves the recorded run and uses the current report layout.

Keep `http-dataset.json` beside `run.json` for the HTTP breakdown by operation, format and client. Without the replay data the request latency percentiles and throughput are still available. The renderer validates the recorded samples and ordering. The [reference data](fixtures/README.md) describes how live verification checks default and custom seeds.

### Measurement protocol

Micro and macro share one resident worker per language. Giga builds standalone HTTP applications. Its [measurement boundary](suites/giga/SPECIFICATION.md#8-replay-and-measurement) includes the client, loopback socket and common H2 host. Each sample records raw completion intervals in `RequestTicks`, in units of `1 / Hz` seconds. For `live_desk` both completions use the same start. Each pair contributes the larger interval to elapsed time. The common warm-up and round ordering apply to both kinds of programs.

1. **Build the complete workers**  
    For micro and macro the controller assembles the same complete set of kernels for every language. For Giga it builds each application with its original directory structure and compiles the shared JDBC host separately. The temporary build directory is removed at the end. The process provider pins compilers and workers to the requested CPU before their first instruction. The Go runtime uses one application processor, Hapanta uses one numerical worker and HotSpot sees one processor with Serial GC. The two Giga connections share the same logical CPU.
2. **Prepare one input**  
    For micro and macro [the generator](capture/micro.hap) derives a separate deterministic stream from the seed, ID and size. The controller sends the same bytes to all six processes. Each receives the workload ID and input mode as arguments. Decoding, reshaping and conversion to binary64 or byte storage finish before the worker announces its timer frequency.
3. **Verify the first answer**  
    The default seed uses [independent reference answers](fixtures/answers.json). Each input must match its recorded digest. Every Micro result must match the reference integer. For Macro, the first complete response from each program must match the reference byte sequence by digest. Each worker checks subsequent responses against its accepted copy. For exploratory seeds the six implementations must agree on every result. The [Giga controller](capture/desk.hap) checks HTTP responses, database state and the SQL trace against the [reference transcript](fixtures/README.md).

4. **Warm each resident process**  
    One worker stays alive per language for the entire workload and size. The JVM starts once for that pair. The program exercises the same call site for validation, warm-up, calibration and sampling. Native workers complete at least five calls and their time minimum. Java completes at least 64 calls and its longer time minimum with `-Xbatch`. JVM launch, class loading during startup and all warm-up intervals are excluded. Later JIT or GC activity inside a measured call still counts.
5. **Calibrate the batch size**  
    Three further batches estimate how many complete calls meet the target. Use the median estimate, between 1 and 65,536 calls, for every round of that series. A fast worker may make more calls, each over the same immutable input. The problem size is identical for every worker.
6. **Interleave the languages**  
    A seeded, relabeled six-row Williams design gives each language every position once and every other immediate predecessor once within the rows of each block. Only one worker receives a request at a time. This distributes drift and ordering effects. There is no explicit cache flush.
7. **Measure and verify**  
    Each micro or macro driver brackets one kernel invocation with monotonic clock reads. Work buffers, copies required by the task, reductions, checks inside the algorithm and any pauses during the call count. Protocol I/O and answer comparison occur outside the timer. For Giga the controller sums high-resolution Windows performance-counter ticks for each sequential request or concurrent pair in one replay. Resets, idle connection checks, audits and comparisons stay outside those intervals. All repeated answers must agree, and the controller checks each reply against the reference before accepting a batch.

#### Read the statistics

Each point in a series is the batch's accumulated ticks divided by the clock frequency and the number of calls. C, C++ and Go use the Windows [performance counter](https://learn.microsoft.com/en-us/windows/win32/sysinfo/acquiring-high-resolution-time-stamps) and report its frequency at startup. Hapanta uses `std.time.Counter`, Rust uses `Instant` and Java uses `System.nanoTime`. The report converts to microseconds per complete call. The CSV also records nanoseconds per call.

The median, P25 and P75 interpolate between adjacent sorted batch means at zero-based index `p × (rounds - 1)`. Every round is retained. The detail charts show the three quartiles in microseconds. The overview divides each median by the lowest median for that same input. A value of 1.20x means 20% more elapsed time. The overview scores use the [suite weights](#reading-the-bar-charts).

The **Timing variation** section compares the spread within each input. A median of 10 µs with P25 at 9 µs and P75 at 11 µs gives a relative interquartile range of `(11 − 9) / 10 = 20%`. The summary takes the median and 90th percentile of those percentages separately for each language. Open the linked row with the widest spread for each language to check the original times and host activity. The overlap count describes how often the two lowest median times had intersecting P25–P75 ranges. It is descriptive, with no claim about statistical significance.

The time charts mark an input with an asterisk when host CPU utilization exceeds 80% across its measured rounds. The Markdown tables label it **busy**. This threshold is a prompt to repeat a measurement under quieter conditions. The report retains every input and round. A low host average can still hide interruptions on the selected CPU.

These comparisons describe particular implementations, inputs, compiler settings and a single process per language and input. Different library algorithms, memory layouts, instruction selection, checked arithmetic and garbage collection are part of the observations. The ISA profiles coordinate compiler targets, while runtime dispatch can still differ. The measurements include call and clock overhead. They exclude launch speed and multicore scaling. Only Giga measures end-to-end HTTP latency. Close medians and overlapping quartiles call for repeat runs before drawing conclusions.

#### Memory, binary size and host activity

The controller reads [Windows process memory counters](https://learn.microsoft.com/en-us/windows/win32/api/psapi/ns-psapi-process_memory_counters_ex) once after warm-up and after each recorded batch. Each read is outside the worker's stopwatch. The raw counters are in bytes. Tables use MiB, where 1 MiB equals 1,048,576 bytes.

| Column | Per language and input | Summary across inputs |
| --- | --- | --- |
| WS | Median of post-batch working sets. These are currently resident pages, including shared pages. | Median of those medians |
| Private | Largest observed post-batch private commit. Some committed pages may be absent from RAM. | Largest such observation |
| Peak WS | Process lifetime high-water mark, including startup, initial response and warm-up | Largest lifetime peak |
| Artifact bytes | Native executable, Java worker class files or complete uncompressed Giga JAR | The combined micro and macro worker, the Giga application with its properties, or both for a mixed run |

These are process-level footprints with the runtime, input data, verified response, heap and allocator overhead. The snapshots can miss short-lived allocations. Artifact size excludes installed dependencies such as the JVM and shared system libraries. The Java class total is uncompressed. The other workers can include statically linked runtime code. Selecting any micro or macro case includes the full combined worker. Giga builds only the standalone applications and host. Mixed runs show the worker and server artifacts separately in the resource table.

The host percentage uses [GetSystemTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getsystemtimes) over an input's entire measured phase. It includes all activity in the Windows processor group, including the benchmark. This gives context for unusually busy runs. It is repeated in each CSV row for that input and left blank if the counters cannot resolve the interval. No batch is adjusted or discarded based on it.

#### Wire format

Giga uses the [HTTP wire contract](suites/giga/SPECIFICATION.md#2-http11-wire-contract) and [JDBC channel](suites/giga/SPECIFICATION.md#6-h2-and-the-jdbc-channel). The following line protocol applies to micro and macro.

The header holds `n lenA lenB lenC`. The next three lines are the space-separated signed decimal elements of A, B and C. Empty columns still get a newline. All four lines use ASCII and LF. The SHA-256 in the report covers these exact bytes. For example, the small hand-calculated `filter_sum` demonstration is

```text
4 4 4 0
7 9 10 5
0 64 63 255

```

For a macro workload, A contains the byte values of the service's original input. The first worker reply is its entire binary result as a bracketed list of decimal bytes, for example `[0 1 255]`. Only after matching it against the reference does the controller accept the worker's immutable comparison copy. Micro workloads skip that first message.

Each worker announces its timer frequency in ticks per second. A positive decimal command requests that many calls. The reply contains `total_ticks answer` on one line. Here the answer must be `17` for any repetition count. A command of zero closes the worker. Timing metadata can differ across languages. For a macro case, the answer field carries the byte count. The worker compares every response byte against the accepted copy after timing each call. The report also includes the SHA-256 of the response itself.

## Build and test

For changes to the compiler or launcher, use the [four-build comparison](../../docs/implementation/testing.md#compare-performance-against-a-snapshot). It compares a previous build, the current source compiler, direct HIR compilation and the installed application on these suites. It records timings separately from language rankings. To check for differences tied to individual files, repeat in a fresh directory with `-release-fresh-images`. This rotates verified copies through equal-length paths each pass.

```powershell
hapanta test tools/benchmarker/tests
hapanta test tools/benchmarker/tests --no-opt
cmake -P cmake/RunComparison.cmake -- -verify
cmake -P cmake/RunComparison.cmake -- -case giga -verify -seed 424242
```

To check the packaged settings, run `cmake -Dcheck_settings=ON -P cmake/RunComparison.cmake`. This rebuilds each Giga server with room for one watch, removes the staged properties and checks capacity and isolation over two sockets without H2 running.

The Hapanta tests cover selection, schedule balance, calibration, fixtures, result validation and report generation. Use `-verify` to exercise all six compilers and workers without publishing results. The [launcher tests](../launcher/internal/qualification) check installation, repair and executable equivalence separately.

To add a micro or macro case, register its ID, category, sizes and description in [the catalog](design/catalog.json), then add its [Micro](capture/micro.hap) or [Macro](capture/macro.hap) generator, [reference data](fixtures/README.md), worked example and six implementations under `suites/`. A system uses a shared category entry for its profiles. Its Hapanta file also needs a runnable small example and a test. Document the contract in the category README. Explain which inputs and operations distinguish each profile in its report description. The [assembler](capture/assembly.hap) derives C, C++ and Rust names in snake case, Go and Java names in lower camel case and Hapanta names in upper camel case. The [drivers](drivers/) own parsing and timers. Micro and macro Go workload files use `//go:build ignore` so package discovery skips the mixed-language source folders. The assembler invokes the Go compiler with explicit file names.
