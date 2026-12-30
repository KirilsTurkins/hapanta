# Hapanta benchmark comparison

[All tools](../../README.md) · [Quick start](#quick-start) · [Usage](#usage) · [Build and test](#build-and-test)

Compare Hapanta across two saved [benchmark runs](../README.md) and see how it performed against the other five languages.

## Quick start

From the checkout root, pass the earlier run first and the later run second.

```powershell
hapanta run tools/benchmarker -- before/run.json after/run.json
```

Replace the paths with your saved files. The command reads the measurements and prints a comparison without rerunning the workloads.

## Usage

Use the benchmarker’s `-out` option to keep separate result directories. Select the same workloads and [measurement settings](../README.md#selection-and-longer-runs) for both runs. The [matching code](../analysis/compare.hap) checks the saved inputs and round order before comparing results.

To save the matched quartiles in nanoseconds, put `-csv` before the two input paths. Choose a new filename because the [command](../main.hap) refuses to overwrite an existing CSV.

```powershell
hapanta run tools/benchmarker -- -csv comparison.csv before/run.json after/run.json
```

## Build and test

The comparison uses the [same analysis](../analysis/session.hap) as report generation. From the checkout root run

```sh
hapanta test tools/benchmarker/tests
```
