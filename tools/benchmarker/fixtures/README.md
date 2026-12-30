# Benchmark reference data

[Benchmarker](../README.md) · [Catalog](../design/catalog.json) · [Measurement protocol](../README.md#measurement-protocol)

## Micro and Macro

The [Micro](../capture/micro.hap) and [Macro](../capture/macro.hap) generators use version 1 of `std.math.random`. Each column has a stream derived from the seed, benchmark ID, dimension and column index. A filtered run produces the same inputs as the complete suite.

[answers.json](answers.json) stores the independent reference results for seed 517 at both catalog sizes. These came from running the original reference algorithms against the new Hapanta inputs during migration. The controller checks the SHA-256 of the four LF-terminated input lines before starting a worker. For numeric cases `answer` is the exact result. For systems it is the byte count, `response` hashes the actual bytes and `wire` hashes the bracketed decimal representation before its newline.

To extend the catalog, compute the new answer independently, then add a row keyed by ID and size and verify all six programs. Changes to input generation change the input digest. Keep a saved run with its original dataset when comparing earlier releases.

## Giga

[desk.json.gz](desk.json.gz) is a gzip-compressed JSON reference transcript. It holds the independent ticket and watch scenarios, expected HTTP replies, SQL traces and ordered database projections. To inspect the materialized exchanges, run the following command at the checkout root.

```sh
hapanta run tools/benchmarker -- -dataset build/benchmarker/desk.json
```

The [dataset builder](../capture/dataset.hap) derives synthetic credentials, binds the signatures of the [JWT inputs](tokens.json), computes the expected state digest from the projection and seals the request and response streams. The default export reproduces the published version 3 transcript. The reference data lives separately from replaceable reports.
