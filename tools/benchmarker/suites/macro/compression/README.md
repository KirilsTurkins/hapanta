# Indexed archive and recovery

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](compression.hap) · [C](compression.c) · [C++](compression.cpp) · [Rust](compression.rs) · [Go](compression.go) · [Java](Compression.java)

Build a backup from a sequence of files and prove that every file can be restored using the index in the finished archive. The timed service owns the block codec, directory construction, file boundaries and restore checks. The output is a complete binary archive, including its directory.

| Profile | Small | Standard | Contents |
| --- | ---: | ---: | --- |
| `archive_runs` | 16 files, 16 KiB | 256 files, 256 KiB | Each 128-byte block is filled with random repeated symbols. |
| `archive_mixed` | 16 files, 16 KiB | 256 files, 256 KiB | Even-numbered blocks contain independent random bytes. Odd blocks use repeated symbols. |

The generator draws a symbol from 0 through 255 and a length from 1 through 32 for each repeated segment. It truncates the last segment to the block boundary. Adjacent segments with the same value become a single run. Every file occupies 1,024 uncompressed bytes.

## File format

The writer consumes files in input order. For each file it encodes eight consecutive blocks of 128 bytes. A run never crosses a block boundary.

| Frame | First byte | Remaining bytes |
| --- | --- | --- |
| Raw | 0 | All 128 original bytes |
| Run-length encoded | 1–63 | One pair of bytes per run, first the count and then the value |

A block with 64 runs would use 128 bytes for its pairs. The encoder chooses a raw frame at this tie and for any larger run count. Counts up to 128 fit in one unsigned byte.

The archive uses the following little-endian fields.

| Field | Length | Rule |
| --- | ---: | --- |
| Magic | 4 bytes | ASCII `HPA2` |
| File count `f` | 2 bytes | Number of 1,024-byte files |
| Directory | `4 × (f + 1)` bytes | Unsigned 32-bit offsets relative to the beginning of the payload |
| Payload | Variable | Encoded files concatenated in input order |

The first offset is zero. File `i` occupies the half-open interval from entry `i` to entry `i + 1`. The last entry is the total payload size.

## Recovery

Once the writer seals the archive, the reader parses its header and uses the encoded offsets to locate the last file first. It decodes eight frames per file, checks the exact end offset and compares the 1,024 restored bytes with the original. It repeats down to index zero. These checks are timed because recovery is part of the service.

The controller constructs its expected archive independently. It verifies all encoded bytes outside the clock. The [marketplace](../marketplace/README.md) calls the same backup service for the month-end close.

## Worked example

The first file contains 1,024 copies of 7. Each block encodes to `[1, 128, 7]`, for 24 bytes total. The second file starts with a 64-run block, then a 63-run block, then six constant blocks. It occupies `129 + 127 + 6 × 3 = 274` bytes.

The directory is `[0, 24, 298]`. Its three entries plus the magic and count add 18 bytes, for **316 bytes** total. The test checks the literal directory and verifies that the frame switches to raw at exactly 64 runs.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/compression/compression.hap
hapanta test tools/benchmarker/suites/macro/compression/compression.hap
```

`SampleBackup` opens the second file by offset. Its first six bytes decode to `[0 0 1 1 2 2]`. Inspect the two block sizes and the final directory offset of 298 to see why the service switches encodings.
