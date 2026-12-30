# Runnable Hapanta examples

These eight programs are also the macro benchmark suite. Each file contains a service, a small input you can change, a test with expected results and a `Main` verb that prints a result. The benchmark calls the service directly with larger inputs. The examples require only a local Hapanta build.

## Run the marketplace

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/marketplace/marketplace.hap
hapanta test tools/benchmarker/suites/macro/marketplace/marketplace.hap
```

The eight requests produce this result.

```text
⟨customer: 7, gross: 18, receipts: [1 3 0 4 2 3 1 3], refunds: 1, returned: 12, sales: 2⟩
```

Start at `Main` in [marketplace.hap](marketplace/marketplace.hap). `SampleClose` builds the requests and calls `CheckoutFor` with a local payment verb. The customer starts with 13 cents. Two sales collect 18 cents and a refund returns 12, leaving 7. Follow the [request trace](marketplace/README.md#worked-example) to see how declines and duplicate messages affect the balance.

## Choose a program

| Guide | Hapanta source | What to follow |
| --- | --- | --- |
| [Event gateway](serialization/README.md) | [serialization.hap](serialization/serialization.hap) | A log message passes through filtering, retry suppression, redaction and JSON encoding. |
| [Warehouse](computation/README.md) | [computation.hap](computation/computation.hap) | A single restock can complete one order and partially fill the next. |
| [Transit planner](graph/README.md) | [graph.hap](graph/graph.hap) | A journey goes through a cache and a route planner that handles closures. |
| [Thumbnail service](image/README.md) | [image.hap](image/image.hap) | Sixteen PGM files become a contact sheet with a separate threshold per tile. |
| [Retail reporting](analytics/README.md) | [analytics.hap](analytics/analytics.hap) | Returns change a store's position between the daily and monthly close. |
| [Ledger recovery](database/README.md) | [database.hap](database/database.hap) | An overdraft rolls back a batch and a later posting uses recovered balances. |
| [Archive service](compression/README.md) | [compression.hap](compression/compression.hap) | A directory points to files with raw and compressed blocks. A reader restores them in reverse order. |
| [Marketplace](marketplace/README.md) | [marketplace.hap](marketplace/marketplace.hap) | A purchase splits into three transfers. A refund unwinds them in reverse order. |

Each `.hap` file works on its own. Copy just that file to experiment. The [benchmarker](../../drivers/worker.hap) connects the marketplace to the ledger, reporting and archive services in a temporary build directory. See [how the checkout uses both sets of services](marketplace/README.md#run-the-example).

## Experiment with an input

Try the [event gateway](serialization/serialization.hap). In `SampleLog`, change the ID of the second warning from 1234 to 1235. Run the file again. A third event now reaches the JSON stream. The counters change from `2, 2, 2` to `3, 2, 1` in the order kept, filtered, duplicates. The test still encodes the original contract, so restore the ID before checking it.

To run all eight tests in PowerShell, use

```powershell
Get-ChildItem tools/benchmarker/suites/macro -Directory | ForEach-Object {
    $source = Join-Path $_.FullName ($_.Name + ".hap")
    hapanta test $source
    if ($LASTEXITCODE) { throw "Test failed for $source" }
}
```

## Compare languages

The [benchmarker](../../README.md) runs two traffic or data profiles per system, each at two sizes. Every guide links directly to the C, C++, Rust, Go and Java implementations. To check all 32 system inputs against the independent reference, install the [six toolchains](../../README.md#requirements) and run

```sh
cmake -P cmake/RunComparison.cmake -- -case macro -verify
```

The measurement covers the entire in-memory request stream, including decoding, state updates and output encoding. Each invocation starts from the same fixture. No program uses a live network, database server or disk for its service data. That keeps external latency out of the comparison.
