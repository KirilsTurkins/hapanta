# Testing Hapanta programs

[Library](../../README.md) · [Guides](../README.md) · [std.dev](../../modules.md#dev) · [Development packages](../../packages.md#development)

Start with a named `⊨` test. Use `std.dev.expect` when an assertion should explain
what differed. Use `std.dev.test` to give individual examples names, run them with
fixtures and collect their outcomes. Both modules ship with the standard
library. They run locally without a separate test service.

[Launch grants](../application/host.md#grant-reference) · [First suite](#a-first-suite) · [Select cases](#select-and-run-cases) · [CI runner](#build-a-suite-runner) · [Fixtures](#set-up-and-release-each-case) · [Integration](#integration-tests) · [Properties](#properties-and-counterexamples) · [System tests](#system-tests)

## A unit test

Save this as `sensor.hap` and run `hapanta test sensor.hap`. A named
declaration can check a result directly without building a suite.

```hapanta
"Read and display a sensor value in tenths of a degree" ⊨
    sample ← ℤ std.math.number.Parse "216"
    std.dev.test.Require "number" std.dev.expect.Tag sample
    degrees ← sample.number ÷ 10
    tolerance ← ⟨value: 21.6f64, absolute: 1 ÷ 1000000⟩
    std.dev.test.Require tolerance std.dev.expect.Near degrees
    line ← "sensor=" , (⍕ sample.number) , "\n"
    std.dev.test.Require "sensor=216\n" std.dev.expect.Snapshot line
```

In a package, put test declarations in `tests.hap`, set `tests: "tests"`
in `package.hap` and run `hapanta test` with the package directory.
Use `here` to call the other modules in that package. Keep host grants
on the test application that needs them.

## A first suite

Save this as `prices.hap` and run `hapanta test prices.hap`. Change the second
expected total to 9 to see a failure with the label `total` and the case name
`price/discount`. Each row is independently selectable.

```hapanta
Price order ← order.units × (order.price - order.discount)

Quote row ←
    total ← Price row
    std.dev.expect.All ⟨total: row.expected std.dev.expect.Equal total, nonnegative: total ≥ 0⟩

regular ← ⟨units: 2, price: 5, discount: 0, expected: 10⟩
discount ← regular ∪ ⟨discount: 1, expected: 8⟩
rows ← [⟨name: "regular", input: regular⟩ ⋄ ⟨name: "discount", input: discount⟩]
pricing ← ⟨name: "price", tags: ["fast"], rows: rows, run: Quote⟩
shop ← ⟨name: "shop", tests: [pricing]⟩

"Every example agrees with the price list" ⊨
    ⟨report: report⟩ ↞ ⎕ std.dev.test.Run shop
    std.dev.test.Require report
    report.checks = 4
```

`hapanta test` counts the outer declaration once. The suite counts two cases and
four checks. A successful `Run` request returns `⟨report: report⟩` even when
some checks failed. Always inspect `report.ok` or call `Require`. A run with
invalid settings or no selected cases returns `⟨invalid: reason⟩`.

### Choose a check

Each check returns `⟨ok, checks, errors, message⟩`. You can assert it immediately
with `std.dev.test.Require`, return it from a case or combine it with other checks.

| Expression under `std.dev.expect` | Meaning |
| --- | --- |
| `label Check value` | Label a flag or a nested check. Use a short description of the behavior. |
| `expected Equal actual` | Compare structurally with `≡`, including record fields, shape and numeric type. Text gets a snapshot difference. A mismatch follows the first differing field or array cell for up to 16 levels. Cell indices are zero-based in ravel order. |
| `spec Near actual` | Compare finite scalars. Supply `value` and optional nonnegative `absolute` and `relative` tolerances, both defaulting to zero. The inclusive limit is the larger of the absolute tolerance and the relative tolerance times the larger magnitude. |
| `name Tag reply` | Require exactly one field, with the supplied name. Its contents stay out of the diagnostic. |
| `expected Snapshot actual` | Compare exact text and locate the first difference by line and Unicode scalar column. Both start at one. LF advances the line. CR, spaces and final line breaks matter. |
| `All checks` | Collect every failure in a record of labeled checks or a vector of checks. Positions start at zero. An empty group is an error. |
| [`Property spec`](#properties-and-counterexamples) | Check generated inputs as one assertion and optionally reduce the first counterexample. |

For a snapshot stored on disk, read the expected text through your file grant.
Review updates like code. The comparison never rewrites the expectation. Keep
credentials and personal data out of labels, expected values and actual values.
Diagnostics can include value previews.

## Select and run cases

Use `std.dev.test.Plan shop` to preview the [price suite](#a-first-suite).
A valid plan returns `⟨plan: plan⟩` without calling any test. Each entry in
`plan.entries` has a `name`, `kind`, source `index`, `row`, `skip` and `xfail`.
Indices start at zero. Both prices come from test 0, with rows 0 and 1.
A test without rows has `row: ¯1`. The plan omits callbacks and inputs,
so pass the original options to `Run`.

### Declare the cases

Give `tests` a vector of `⟨name, run⟩` records. When records have different
fields, box each one, as in `(⊂ pricing)‿(⊂ another)`. A case without a
fixture receives `input` or the empty record. For a table, supply `rows`
instead of `input`. Each row supplies its own name and input.

The one-argument `run` verb returns a flag, a check or one request for either
result. The suite awaits the request. Unhandled result tags and other invalid
replies count as errors. Use `kind` to label cases as `"unit"` (the default),
`"integration"` or `"system"`. The label grants no access to ports.

Give `skip` a reason to leave a case unstarted. Use `xfail` with a reason for
a known failing assertion. Either can be set on a test or row. An unexpected
pass fails the suite. A fixture error stays an error.

### Predict the selection

| Step | Rule |
| --- | --- |
| Expand and validate | Check every declaration, including cases a filter would exclude. Reject unknown fields, conflicting reasons, empty row tables, duplicate expanded names and more than 4,096 cases. |
| Filter | Supply `tags` as a vector of text. `include` accepts any matching tag and `exclude` vetoes a match. Combine these with `kinds`, a `prefix` on the expanded name and exact names in `only`. All active filters must pass. |
| Order | `shuffle: 0` keeps declaration order. Seeds 1 through 2,147,483,646 use version 1 of `std.math.random.Shuffle`. Both the plan and report retain the seed. |
| Shard | `shards` defaults to 1 and accepts 1 through 4,096. `shard` defaults to 0 and must be smaller than `shards`. Keep positions whose remainder on division by `shards` equals `shard`. |

Names are case-sensitive. Names (including `test/row`), tags and reasons
must fit in 512 Unicode scalars. Empty strings, strings of spaces and ASCII
characters below 32 are invalid.

With `shards: 2` and no shuffle, shard 0 gets `price/regular` and shard 1 gets
`price/discount`. Filter to `price/discount` alone and it moves to position 0,
still with `row: 1`. Shard 1 now lists no cases and `Run` returns
`⟨invalid: "no tests selected"⟩`. Use the same source, filters and seed on
every shard.

### Control execution

`workers` defaults to 1 and accepts 1 through 256. Parallel cases may finish
in any order. Reports preserve plan order. Give each case its own mutable
state. Use one worker and the recorded shuffle seed to investigate order
dependencies. `failFast: true` requires one worker and marks unstarted cases
`blocked` after the first unexpected failure or error.

`timeoutMs` is a cooperative suite deadline from 1 to 86,400,000 ms,
defaulting to 30,000. It covers the selected work. A language fault or expired
deadline stops the run and retains the original diagnostic. Resource scopes
still release their handles. For an independent process boundary use
[`Command`](#system-tests).

### Reports and CI

Use `std.dev.test.Summary report` for text, `std.formats.json.Encode report`
for JSON bytes or `std.dev.test.JUnit report` for UTF-8 XML. `report.total`
counts all expanded cases, `selected` counts the rows in `results` and
`checks` counts individual assertions. The remaining totals are `passed`,
`failed`, `errors`, `skipped`, `blocked`, `xfailed` and `xpassed`.
`report.ok` requires at least one `passed` or `xfailed` result and zero
`failed`, `errors` and `xpassed`. A suite with only skipped cases fails.

To include durations, grant the runner `timer` or borrow the timer from
`WithTime`. Read `⟨ticksPerSecond: hz⟩ ↞ ⎕ env.timer std.time.Frequency ⟨⟩`
and set `timing: ⟨ticksPerSecond: hz, counter: env.timer std.time.Counter ⟨⟩⟩`
on the suite. Supply the counter request itself so it can be performed before
and after each case.

With timing enabled, read `elapsed.nanoseconds` only when `timed` is true on
the suite or a case. Duration includes setup and release. Suite duration
measures the entire execution, so it need not equal the sum of overlapping
cases. A skipped or blocked case has no measurement. A missing or decreasing
counter leaves the result intact with `timed: false`. Summaries and JUnit
give measured durations in seconds. There are no timing fields by default.

JUnit maps `failed` and `xpassed` to failures, `error` to an error and
`skipped`, `blocked` and `xfailed` to skipped cases. The detail type preserves
the precise status. The class name combines suite and kind. Shuffled runs
include a `hapanta.shuffle` property. Each detail has a short first-line
message and a full text body. XML-incompatible characters become U+FFFD.
Preserve the process exit code in CI even if a report viewer treats skips as success.

### Build a suite runner

Append this entry to `prices.hap` to turn the same suite into an executable
runner. `Cli` receives an explicit argument vector. It never writes to the
terminal itself. The following switches belong to the runner executable.
The compiler's `hapanta test` command still runs the named `⊨` declarations.

```hapanta
⎕ Main env ⇐
    reply ← ⎕ shop std.dev.test.Cli env.argv
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write reply.stdout
    ⟨written: _⟩ ↞ ⎕ env.sink std.io.Write reply.stderr
    reply.status
```

```powershell
hapanta build prices.hap -o prices.exe --grant argv --grant stdout --grant sink=stderr
.\prices.exe --help
.\prices.exe --list --include=fast
.\prices.exe --only=price/discount --format=json
.\prices.exe --shuffle=47 --workers=1
.\prices.exe --kind=unit --shards=2 --shard=0 --format=junit
```

Use `--kind`, `--include`, `--exclude` or `--only` multiple times to supply a
vector. Other switches include `--prefix`, `--workers`, `--fail-fast` and
`--timeout-ms`. Write values with `=`. Supplied settings replace the
corresponding fields on the suite. `--list` prints selected names or a JSON
plan with `--format=json`. The default format for execution is `summary`.
An executed suite returns status 0 on success or 1 on failure. Invalid usage
returns 2. A failing run sends the human summary to stderr. JSON and JUnit
stay on stdout even on failure. The default summary appears only once.

## Set up and release each case

Set `fixture` on a suite to open a fresh resource for each selected case.
A fixture on an individual test replaces the suite fixture for all its rows.
Listing, skipping and stopping before a case never open its resource.

```hapanta
OpenCart row ← ⟨opened: row.input⟩
count AddUnits n ← ⟨next: count + n, reply: count + n⟩
ReleaseCart _ ← ⟨closed: ⟨⟩⟩

⎕ CheckCart row ←
    Add ← row.use
    total ← ⎕ Add 2
    (row.input + 2) std.dev.expect.Equal total

"Each basket starts with its own quantity" ⊨
    cart ← ⟨open: OpenCart, step: AddUnits, release: ReleaseCart⟩
    baskets ← [⟨name: "empty", input: 0⟩ ⋄ ⟨name: "full", input: 8⟩]
    add ← ⟨name: "add", run: CheckCart, rows: baskets⟩
    ⟨report: report⟩ ↞ ⎕ std.dev.test.Run ⟨fixture: cart, tests: [add], workers: 2⟩
    std.dev.test.Require report
    report.passed = 2
```

1. `open` receives `⟨name, kind, input⟩`. Return `⟨opened: resource⟩` on
   success. Any other reply records a setup error. To include a public
   reason in the report, return `⟨openFailed: textReason⟩`. Clean up partial work in
   the opener if it cannot complete.
2. The case receives that context plus a borrowed `use` operation. Supply a
   pure `state step argument` to replace state and reply atomically, as above.
   For an external resource, supply `resource use argument` instead. It may
   return a request. Exactly one of these two methods is required.
3. After revoking the operation, `release` receives the final resource, even
   if the case faults. Return `⟨closed: ⟨⟩⟩` or `⟨closeFailed: reason⟩`.
   A failed release keeps the case diagnostic and changes its status to
   `error`. A text reason is included in the report. An uncaught fault
   propagates after cleanup.

## Integration tests

Use scoped fixtures to give a case fresh state. A fixture calls `run` with a
borrowed port and revokes it on exit. Capture owned replies inside the
callback. Inspect the trace after release.

```hapanta
⎕ Health _ ← 200 std.http.Json ⟨ready: true⟩
⎕ Inspect client ←
    query ← ⟨method: "GET", path: "/health", body: b""⟩
    ⟨received: response⟩ ↞ ⎕ client std.http.Send query
    200 std.dev.expect.Equal response.status

"Read a real route through a local client" ⊨
    route ← "/health" std.http.Get {Health ⍵}
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithServer ⟨routes: [route], grants: [], run: Inspect⟩
    std.dev.test.Require session.reply
    session.trace[¯1].event ≡ "release"
```

`WithServer` exercises route dispatch without opening a listening socket.
Use `WithDatabase` around it to let a handler share the test database.
`WithGateway`, `WithBrowser`, `WithQueue` and `WithWindow` exercise application
behavior. `WithSource` and `WithSink` let a test script partial I/O.
Use `std.task.Using` for application-specific resources that need unconditional
release, including on a fault.

[Fixture contracts](../../catalog/practice.md#testing-the-same-program-in-different-environments) · [HTTP and database example](../../../../library/tests/cases/development/integration.hap) <!-- checkout -->

### Spy on a dependency

`WithSpy` lends a serialized `call` operation. The pure `respond` verb gets
`⟨index, input⟩` and returns the reply. The result holds the client reply,
a trace and a vector of individually boxed arguments. Indexing starts at zero.

```hapanta
Respond call ← call.index = 1
⎕ Deliver spy ←
    Send ← spy.call
    accepted ← ⎕ Send "parcel"
    accepted : true
    ⎕ Send "parcel"

"Retry the same parcel after a refusal" ⊨
    spec ← ⟨respond: Respond, run: Deliver, traceLimit: 4⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithSpy spec
    session.reply
    session.calls ≡ (⊂ "parcel")‿(⊂ "parcel")
    session.trace.event ≡ "acquire"‿"call"‿"call"‿"release"
```

The trace budget includes acquisition and release. A limit of 4 allows two
calls. The default is 4,096 events and the default deadline is 30 seconds.

### Poll for readiness

Repeat a read-only observation. Perform the state change once after readiness
has been established. A probe gets its zero-based attempt index and returns
a flag or check, directly or through a request. `attempts` is in 1 through
32,767. `consecutive` defaults to 1. A failure resets the streak.
The optional `pause` callback runs only between attempts and receives the
preceding attempt index. Return `true` or `⟨slept: ⟨⟩⟩`. Without a pause the
next probe starts immediately. Choose a real timer or use `WithTime` for a
deterministic test. The default `timeoutMs` is 30,000.

```hapanta
⎕ Ready ports ←
    Probe i ← 200 std.dev.expect.Equal (503‿200‿200)[i]
    Pause _ ← ports.timer std.time.Sleep ⟨nanoseconds: 10000000⟩
    ⎕ std.dev.test.Eventually ⟨attempts: 3, consecutive: 2, probe: Probe, pause: Pause⟩

"Service needs two healthy observations" ⊨
    clock ← ⟨start: ⟨unixNanoseconds: 0⟩, run: Ready⟩
    ⟨observed: session⟩ ↞ ⎕ std.dev.test.WithTime clock
    std.dev.test.Require session.reply
```

### Properties and counterexamples

Use `std.dev.expect.Property` in a case to collect a replayable failure.
Pass a fresh stream from `std.math.random.Seed`, a `count` of 1 through
32,767, a pure `generate` verb receiving a substream and a pure `check`
returning a flag or check. The framework counts one property assertion.
With a `smaller` verb it also tries simpler inputs in order. Only supply
`limit` with `smaller`. It defaults to 64 reductions and accepts integers
from 0 through 32,767.
Keep generators and predicates pure because replay and reduction evaluate
them again. Counterexamples appear in reports, so use synthetic data.

For direct access to the data, use the two operations below with a flag
predicate. The example reproduces the first failure at index 0 and reduces
71 to the smallest failing integer for `{⍵ < 50}`.

| Operation | How to read the result |
| --- | --- |
| `std.dev.test.ForAll` | Accepts 0 through 32,767 examples. Zero returns `⟨passed: 0⟩`. On failure, apply the generator to `seed std.math.random.Split index` from the first failing case to reconstruct `input`. |
| `std.dev.test.Shrink` | Give `smaller` candidates that preserve the input constraints. Each step takes the first failing candidate. A negative `limit` returns `invalid`. For a failing input, `minimal` becomes true only after a step finds no failing candidate. Exhausting the budget alone leaves it false. |

```hapanta
Generate seed ← 100 ∣ (seed std.math.random.Take 1).values[0]
"Replay and reduce a deliberately false property" ⊨
    seed ← std.math.random.Seed ⟨version: 1, seed: 1⟩
    check ← {⍵ < 50}
    spec ← ⟨count: 8, seed: seed, generate: Generate, check: check⟩
    valid ← std.dev.expect.Property spec ∪ ⟨check: {⍵ < 100}⟩
    std.dev.test.Require valid
    ⟨failed: first⟩ ↞ std.dev.test.ForAll spec
    first.input = Generate first.seed std.math.random.Split first.index
    smaller ← {[(⌊ ⍵ ÷ 2) ⋄ ⍵ - 1]}
    diagnosis ← std.dev.expect.Property spec ∪ ⟨smaller: smaller⟩
    ("found" ⍙ "index 0, input 71" std.text.Find diagnosis.message).exists
    ⟨failed: reduced⟩ ↞ std.dev.test.Shrink ⟨input: first.input, check: check, smaller: smaller, limit: 32⟩
    reduced.minimal
    reduced.input = 50
```

## System tests

Grant exactly one executable to a runner. `program std.dev.test.Command spec`
runs it through scoped pipes and returns one check group for exit status,
stdout and stderr. The child receives literal `args` and an optional
`environment` record of text values or vector of `⟨name, value⟩` pairs.
The default is an empty
argument list and no inherited environment variables. `stdin`, `stdout` and
`stderr` are byte vectors, defaulting to empty. Expect `status` zero by
default. The byte limit defaults to 65,536 per stream and is capped at
1,048,576. The child deadline defaults to 10 seconds, with a maximum
`timeoutMs` of 3,600,000. If the child exceeds either limit the process
port stops it and reports `childFailed`. The check records an error with
both configured bounds. The port does not distinguish the two causes.
Use `std.dev.test.WithSession` for a framed protocol or `std.app.process.WithPipes` for direct access to the child pipes.

Save these two snippets as separate programs, `echo.hap` and `system.hap`.

```hapanta
⎕ Main env ⇐
    ⟨bytes: data⟩ ↞ ⎕ env.stdin std.io.ReadAll 1024
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write data
    0
```

```hapanta
⎕ Main env ⇐
    ⎕ Echo _ ← ⎕ env.spawn std.dev.test.Command ⟨stdin: b"hello", stdout: b"hello"⟩
    test ← ⟨name: "echo bytes", kind: "system", run: Echo⟩
    reply ← ⎕ ⟨tests: [test]⟩ std.dev.test.Cli env.argv
    ⟨written: _⟩ ↞ ⎕ env.stdout std.io.Write reply.stdout
    ⟨written: _⟩ ↞ ⎕ env.sink std.io.Write reply.stderr
    reply.status
```

```powershell
hapanta build echo.hap -o echo.exe --grant stdin --grant stdout
hapanta run system.hap --grant "spawn=$pwd\echo.exe" --grant argv --grant stdout --grant sink=stderr -- --format=junit
```

[System case with an HTTP origin, child program and temporary directory](../../../../library/tests/fixtures/development/system.hap) <!-- checkout -->

## Run a granted integration suite

Run `hapanta test tools/lsp/tests --profile integration --timings` to compile
the package's test module once and run its exported request equation
`Main`. A file path works too. Without the profile, `hapanta test` runs
named `⊨` declarations with no host grants. The integration profile is for
trusted code. Its spawn grant can run the compiler, including programs
built by the compiler.

The runner creates a private working directory and supplies `files` with
read and write access there. It prepends the absolute directory name to
`env.argv` and forwards arguments after `--` unchanged. The other slots are
`stdout`, `sink` for stderr, `timer` and `spawn` for the installed compiler.
Use `--grant spawn=PATH` to select a different peer. The runner reserves
the files slot and temporary image, and removes the directory after the
process exits, including nonzero exits. `--timings` prints separate
compile, link and execute durations to stderr.

Pass `1 ↓ env.argv` to `suite std.dev.test.Cli` for selection, discovery
and reports. For example, append `-- --only=glyphs --format=json`.
Use `--no-opt` before the separator to run the reference client.

## Collect steps and independent checks

Use `std.dev.test.WithSteps ⟨name, run, timing⟩` inside a case. Its
callback receives a context. Call `ctx std.dev.test.Verify check` to
record a flag or expectation, then keep checking independent results.
The request returns a success flag. Use that flag to guard dependent
operations. `ctx std.dev.test.Step ⟨name, run⟩` supplies its callback with
a child context. Use the child context for its assertions. Run child
steps sequentially within a case. Different cases can run concurrently.

Direct `Verify` and `Step` calls carry the source file, line and column.
A callback can return a final check or return true after recording its
checks. A successful return flag after recorded checks adds no extra
count. Check failures are data. A language fault still ends
the program. The optional `timing` record uses the same counter as
`Run`. The result contains `check` and completion-ordered `steps`.
Parent counts include descendants, while totals count each assertion
once. Return this result from a case and set `steps: true` on the suite
to include step details in the summary, JSON and JUnit output.

## Drive a framed child

Pass `program std.dev.test.WithSession ⟨args, extract, run⟩` a pure frame
decoder and a callback. The decoder takes buffered bytes and returns
`⟨waiting: ⟨⟩⟩` for a partial frame or `⟨packet, rest⟩` after consuming
a nonempty prefix. Any other result is an error. The callback receives
`send` for bytes and `receive` for `⟨match: Predicate⟩`. A send returns
`⟨written: count⟩`. A receive returns `⟨received: packet⟩` and preserves
unmatched packets in arrival order. A transport failure returns
`⟨sessionFailed: reason⟩`. The session closes input, waits for exit and
checks the configured `status` (default zero). Send any application-level
shutdown request before returning a check or step report.

The optional `environment` is explicit. The byte limit defaults to
65,536 per stream (maximum 1,048,576), and `timeoutMs` defaults to 10,000
(maximum 3,600,000). The `inbox` holds 64 unmatched packets by default,
with a permitted range of 0 to 4,096. Only enable `traceBytes` for
non-sensitive test traffic. It retains a rolling suffix of at most
65,536 bytes including direction markers and child stderr for failed
checks. The default is zero. Raw bytes that cannot be decoded as UTF-8
are rendered numerically.

## Design choices

These comparisons explain the tradeoffs behind the interface. The libraries
linked here are design references. Running a Hapanta suite requires none of them.

| Practice | Advantage and tradeoff | Hapanta choice |
| --- | --- | --- |
| [Go subtests](https://pkg.go.dev/testing#hdr-Subtests_and_Sub_benchmarks) | A named row is easy to isolate. Pattern matching can also select siblings unintentionally. | Exact `only` names and explicit prefix selection. |
| [Go test shuffling](https://pkg.go.dev/cmd/go#hdr-Testing_flags) | Different orders reveal accidental dependencies. Reproducing a failure needs the same seed. | Opt in with an explicit seed recorded in each report. |
| [JUnit tags](https://docs.junit.org/current/writing-tests/tagging-and-filtering.html) | Tags separate slow tests from a fast feedback loop. Overlapping tags can make inclusion ambiguous. | Exclusions always win. Inspect the plan before execution. |
| [pytest parametrization](https://docs.pytest.org/en/stable/how-to/parametrize.html) and [fixture cleanup](https://docs.pytest.org/en/stable/how-to/fixtures.html#safe-teardowns) | Reusing an arrangement saves work. Sharing state or failing halfway through setup can leak changes. | Explicit rows and per-case scopes with release on exit. |
| [pytest expected failures](https://docs.pytest.org/en/stable/how-to/skipping.html#strict-parameter) | Known defects stay executable. A silent unexpected pass can leave stale exemptions in place. | Require reasons and fail unexpected passes. |
| [Hypothesis shrinking](https://hypothesis.readthedocs.io/en/latest/reference/api.html#hypothesis.Phase) and [replay](https://hypothesis.readthedocs.io/en/latest/tutorial/replaying-failures.html) | Small counterexamples help isolate a defect. Replaying a serialized example can depend on library version. | Report the versioned stream, index, input and bounded reduction. |
| [Jest mocks](https://jestjs.io/docs/mock-functions) and [snapshots](https://jestjs.io/docs/snapshot-testing) | Call histories and approved output expose regressions. Large snapshots invite unreviewed updates. | Bounded spies and exact, read-only snapshot comparison. |
| [Playwright polling](https://playwright.dev/docs/test-assertions#expectpoll) and [retries](https://playwright.dev/docs/test-retries) | Retrying an observation tolerates scheduling variance. Retrying an entire test can repeat a side effect. | Poll an explicit probe. The runner executes a case once. |
| [Testcontainers readiness](https://java.testcontainers.org/features/startup_and_waits/) | An open port alone can be a weak readiness signal. A service-specific check takes more setup. | The caller supplies the health check and stability threshold. |
| [GitLab test reports](https://docs.gitlab.com/ci/testing/unit_test_reports/) | A common XML format works with existing CI tools. Duplicate test names can disappear from the report. | Validate expanded names before filtering and preserve exit status. |

See [developer tools](tools.md) for coverage-guided fuzzing, replay and profiling.
