# Testing the standard library

[Library](../../docs/library/README.md) · [Maintenance](../../docs/library/maintainers/README.md) · [Test suites](../../docs/library/guides/development/testing.md)

Start in the same family as the [package](../packages) you changed. A test of `std.formats.xml` belongs under [cases/formats](cases/formats). A small program that gets its input from a test server belongs under [fixtures](fixtures). Keep these programs outside the installable source tree.

| Directory | What runs it | When to use it |
| --- | --- | --- |
| [cases](cases) | [compiler application harness](../../compiler/tests/app/fixtures_test.go) and `hapanta test` | Self-contained Hapanta files. Each file must have at least one passing assertion group. |
| [fixtures](fixtures) | A named [application test](../../compiler/tests/app) or [host driver](hosts) | A script or additional tests that need a peer, generated inputs, a particular grant, or an exact driver-specific count. |
| [benchmarks](benchmarks) | [`standard.benchmarks`](../../compiler/tests/app/standard_benchmarks_test.go) | Timed calls against the installed library, with coverage checked against `hapanta standard`. |
| [cookie-publication](cookie-publication/main.hap) | [Offline workspace tests](cookie-publication/workspace.hap) and an [optional online check](../../docs/library/guides/web/http.md) | Validate RFC Editor metadata and notify once per new replacement. |
| [catalog](catalog/main.hap) | `standard.catalog` | Ownership, member coverage, dependencies and access rules. |
| [hosts](hosts/main.hap) | The [standard test targets](standard.cmake) | Native dependencies, scoped services, databases, windows and complete projects. |

A file in `cases` can also define an application entry. The [HTTP suite](cases/web/http.hap) runs its assertions directly. The [HTTP driver](hosts/http.hap) also runs that entry against a local client. This keeps both checks on the same program.

## Choose the assertion

Keep a named `⊨` group for each behavior. A short flag can express a scalar
invariant directly. Use `std.dev.test.Require` to make a failed expectation
fail the group and report the difference.

```hapanta
"CSV keeps a comma inside a quoted field" ⊨
    ⟨rows: rows⟩ ↞ std.formats.csv.Parse b"\"a,b\",c\r\n"
    std.dev.test.Require (1‿2 ⍴ "a,b"‿"c") std.dev.expect.Equal rows
```

Use `Equal` for records and arrays, `Snapshot` for exact text and `Tag` when
only the outcome matters. Check offsets, limits and other promised payloads
explicitly. Pair a round trip with an independent expected value. For example,
the [CSV cases](cases/formats/json-csv.hap) combine wire examples with a
seeded property. The [stream cases](cases/compression/streams.hap) give
each codec a row name so a failure identifies the input.

Run fixtures through their drivers. For example, the
[certificate driver](../../compiler/tests/app/certificates_test.go) supplies
the certificates referenced by the [Hapanta groups](fixtures/security/certificates.hap).

For named rows, assertions, setup and teardown, follow the [testing guide](../../docs/library/guides/development/testing.md).
The [development cases](cases/development) test the framework itself. The
[compiler driver](../../compiler/tests/app/testing_framework_test.go) checks the
[system suite](fixtures/development/system.hap) against a real HTTP peer and a
child executable and parses the machine-readable reports independently.

The [learning cases](cases/ml) work alongside [autodiff](cases/math/autodiff.hap) and
the [model codecs](cases/formats). Run `standard.ml.learning` for independent
[numerical checks](../../compiler/tests/app/machine_learning_test.go),
`standard.ml.formats` for [independent wire fixtures](../../compiler/tests/app/model_formats_test.go)
and `standard.ml.guides` for the [runnable examples](../../compiler/tests/app/learning_guides_test.go).
All three exercise optimized and reference execution. The format fixture uses
the same nonsquare weights in each representation to catch reversed axes.

## Run one change

Run from the repository root with the [verification build](../../docs/implementation/testing.md) on your `PATH`.

```powershell
cmake --build --preset verify --target hapanta
hapanta test library/tests/cases/formats/xml.hap
hapanta test library/tests/cases/formats/xml.hap --no-opt
ctest --preset verify -R "^standard[.]cases[.]formats([.]reference)?$"
hapanta run tools/publisher --grant argv --grant stdout --grant files=read:. --grant "spawn=$((Get-Command hapanta).Source)" -- -impact "$PWD" std.formats.xml
```

The `-impact` command follows imports in both directions. Use it to choose additional families and integration tests. A change to a helper used by a reader and a server should exercise both routes. Read the [maintainer checks](../../docs/library/maintainers/checks.md) for catalog and publication checks.

## Measure a change

Each public module needs a workload under [benchmarks](benchmarks). Keep
related calls together. Use a short input and a larger one when setup and
throughput can move in opposite directions. Pass a verb taking the repetition
index to [`here.measure.Run`](benchmarks/measure.hap). Name the result after
the member and append `/scenario` to distinguish workloads in the same file.
Build inputs outside that verb. Check values and error alternatives in the
corresponding cases, including the boundary between short and long inputs.

Run a single pure program or the full benchmark suite from the repository root.
Enable `HAP_TEST_REFERENCE_STDLIB` in the build to include the reference suite.

```powershell
hapanta run library/tests/benchmarks/socket_frames.hap --grant timer --grant stdout
hapanta run library/tests/benchmarks/socket_frames.hap --no-opt --grant timer --grant stdout
ctest --preset verify -R "^standard[.]benchmarks([.]reference)?$" -V
```

The runner builds each program in a temporary directory. A leading `⍝ Grants`
line selects extra capabilities from the runner's allowlist. It supplies
fresh IPC names and a temporary file root for `scratch`. For `child` it builds
a grant-free program with a fixed exit status in the test directory. Keep local fixtures
independent of user data and external services. A scope, denied request or
range check measures that path alone. Hardware controller callbacks run in
memory. The [live host checks](#catalog-and-live-hosts) exercise providers.

Each line gives the name, median, minimum and maximum nanoseconds. The first
call warms up the program and the next seven are measured. Keep the file name
with each result. A member can appear in several files. Compare repeated runs
of the same inputs on one machine, alternating the two builds. CI checks the
labels and sample ranges. Timing thresholds depend on the machine.

## Add a case

1. Place the file under `cases/<family>/` and give it a name that describes the behavior. The first directory matches the top-level family under `library/packages`. More subdirectories are allowed. Keep input data deterministic and include the important failure boundary.
2. Build the toolchain. [CMake](standard.cmake) discovers the families and the driver runs every `.hap` file below the selected family. A new suite needs no list of filenames. A case that emits an empty or inconsistent test summary fails the run.
3. Run the relevant `standard.cases.<family>` target. Configure with `-DHAP_TEST_REFERENCE_STDLIB=ON` to register a matching `.reference` test for each family. Use the same input in both modes.
4. If the behavior needs a host, add a fixture and drive it from a Hapanta test with explicit grants and a scoped resource lifetime. Register the driver in [standard.cmake](standard.cmake). Keep compiler transformations and backend-specific plan checks with the [compiler tests](../../compiler/tests).

## Terminal UI

Run `ctest --preset verify -R '^standard[.]ui[.]terminal$'`. The driver compiles the [guide](../../docs/library/guides/ui/terminal.md) and [queue monitor](fixtures/ui/terminal.hap) in both modes. It checks invalid views and redirected output, then drives a private Windows console or POSIX pseudo-terminal through navigation, an insertion, a toggle and exit. It compares terminal settings before and after both normal exit and an application fault. Windows reads back the header, footer and every row of a scrolling region in both directions. POSIX checks the emitted line moves, resizes and sends bracketed paste.

The `tui*.hap` cases under [UI](cases/ui) compare plain rows, cursor positions, input events, update results and output bytes. Run `hapanta run library/tests/benchmarks/tui.hap --grant timer --grant stdout` for the [terminal benchmark](benchmarks/tui.hap). It compares a 32-row table with a million-row table at the same viewport, a cold selection change with row reuse and scrolling, full and partial output, burst input, Unicode clipping and a long paste. It also measures caret movement and typing in a 512-line draft. Each sample measures in-memory work. A terminal emulator and OS scheduling add their own latency.

To measure output volume, run `hapanta run library/tests/benchmarks/tui.hap --grant argv --grant stdout -- --bytes`. It replays 30,000 arrow keys on a million-row table in a 96 × 24 viewport. The report compares full frames, changed rows and terminal line moves. Both incremental runs must finish on the same screen.

## Desktop UI

Run the following on the target host. On Windows include the live `standard.window` tests. On Linux and macOS the native cases have a separate target so the desktop checks run independently of the browser and gateway services.

```sh
ctest --preset verify -R '^standard[.](ui[.](desktop|display|projects|framework|guide)|projects[.]staging|window([.]admission)?|cases[.]ui([.]desktop)?)([.]reference)?$'
```

`standard.ui.desktop` checks denied desktop services without touching the clipboard or opening a dialog. `standard.ui.display` drives the [input fixture](fixtures/ui/interaction.hap) in optimized and reference modes. It drives both public runners. It checks a pointer click, a shortcut, focused Enter, an application icon on both windows, a second window with a close veto, resizing, grapheme and word deletion, double-click word selection, triple-click line selection, Home and End on wrapped words, mixed Hebrew and number selection, local undo and redo, multiline selection, slider and switch input, a multi-select table, arrow navigation from an initially offscreen selection through a sort, Page Down after resizing to the minimum height, focus traversal and job completion. On Linux set `DISPLAY` to an X11 session with Xft and fonts for the input test. Without a display the test uses the system Xvfb server when installed. If neither is available it checks only the `unavailable` result. The X11 driver sends keys to its own unmapped test window. When Xvfb is installed it also copies and pastes UTF-8 text and checks the byte limit on a separate X server. It never uses the user's clipboard. With `dbus-daemon`, `dbus-send` and `at-spi2-registryd`, the test also starts a private accessibility bus. A reader checks character, word, sentence, line and paragraph ranges. It verifies that a combining accent shares its base letter’s rectangle and maps the centre of an emoji back to its offset in screen, window and parent coordinates. It then selects a word containing a non-ASCII letter. The next keystroke must replace exactly that word. The password has no text interface. The reader also checks bounds and step snapping on a slider and verifies that a progress indicator rejects writes. On macOS the test links an AppKit event source into the hidden application and delivers keys to its own first responder. It checks the AppKit labels, roles, protected values, numeric limits, slider adjustments, UTF-16 ranges, selection and marked text replacement. The reader and the input client must agree on the emoji’s on-screen position. AT-SPI and AppKit tests check that the keyboard cursor’s initial row is also the one described to a screen reader. Run it from a graphical session.

`standard.projects.staging` runs the [file operations used to create a desktop project](fixtures/system/staging.hap) with read and management grants. It checks cleanup after a failed move and after a successful one. On Linux and macOS it also checks a symbolic link leading out of the granted directory.

`standard.ui.projects` on Linux and macOS generates the [desktop starter](../../tools/starters/templates/desktop) with `hapanta new desktop`. It checks that an existing project survives a rejected second creation and that no temporary directory remains. It tests and builds the application in both modes. With Xvfb on Linux, the test samples the window before and after toggling navigation and resizing it. On macOS, the hidden AppKit test visits Settings and returns Home through accessibility actions. Neither driver sends events to other applications.

## Catalog and live hosts

Build the compiler and test port with `cmake --build --preset verify --target hapanta library_host`. The [catalog](catalog/main.hap) reads the checkout and queries that compiler. See [catalog options](../../docs/library/maintainers/checks.md) for a single member, a deployment or an older edition.

The [host suite](hosts/main.hap) uses the integration profile and its private scratch directory. The profile admits one executable for spawning. The test-only [process port](hosts/port.cpp) starts the compiler and the images created during the run, and reads short-lived connection files with Windows sharing flags. Its [control port](hosts/controls.cpp) drives only the supervised child's windows. Keep scenarios, protocol decisions and assertions in Hapanta.

Each starter has its own test result. The driver tests in [hosts](hosts/rules.hap) check which options the child compiler receives. The [catalog tests](catalog/rules.hap) check the source scanner and dependency selection. The [compiler program tests](../../compiler/tests/app/programs_test.go) cover the [runnable macro examples](../../tools/benchmarker/suites/macro/README.md).

Run the rule suites directly on any supported host. The following tasks run offline tests and check the corresponding drivers. They never contact the RFC Editor, start native windows or launch the catalog audit. Use `hapanta test WORKSPACE --profile dev` to repeat just the assertions without optimization.

```sh
hapanta build library/tests/hosts/workspace.hap --target check-drivers --jobs 2
hapanta build library/tests/catalog/workspace.hap --target check-catalog --jobs 2
hapanta build library/tests/cookie-publication/workspace.hap --target check-review --jobs 2
hapanta test common/support/workspace.hap --jobs 2
```

For the live Windows drivers, configure with `HAP_TEST_REFERENCE_STDLIB=ON` to register matching `.reference` tests. These run the Hapanta drivers with `--no-opt`. Host drivers also forward the mode when building, checking or running fixture programs. Project creation, packaging and installation keep their usual commands.

Run `ctest --preset verify -R '^standard[.]guides([.]|$)'` for the installed guides. The codec and network examples have their own time budgets. The base group includes every other subtest of `TestStandardGuides`, including newly added examples.

On Windows, use `cmake --preset verify -DHAP_TEST_TLS=ON` to include HTTPS, the TLS transport checks and the gateway. Set `HAP_POSTGRES_BIN` to the PostgreSQL binary directory for the disposable server. Only the gateway and PostgreSQL drivers require entropy. Each TLS run creates its own temporary localhost identity and removes it on exit.

```powershell
ctest --preset verify -R '^standard[.](catalog([.]rules)?|hosts[.]rules|dependencies|http|transport|gateway|postgres|window|starters[.].+)([.]reference)?$'
```

To run the registered standard checks on a fully built toolchain, use `ctest --preset verify -L standard`. The available platform checks depend on the configured host services.
