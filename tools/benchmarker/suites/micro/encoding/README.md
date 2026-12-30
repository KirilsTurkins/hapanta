# Encoding and byte counts

[All workloads](../../../README.md#workloads) · [Hapanta](encoding.hap) · [C](encoding.c) · [C++](encoding.cpp) · [Rust](encoding.rs) · [Go](encoding.go) · [Java](Encoding.java)

Decimal parsing and JSON sizing consume packed bytes. Run lengths, deltas and Unicode widths operate on signed 32-bit input elements. Sizing tasks calculate the required length. For actual output construction see the [archive service](../../macro/compression/README.md) and [event gateway](../../macro/serialization/README.md).

| Case | Work | Small | Standard |
| --- | --- | ---: | ---: |
| [`decimal`](#decimal) | Fixed-width decimal decode | 1,024 records | 16,384 records |
| [`json_escape`](#json_escape) | JSON string sizing | 16,384 bytes | 262,144 bytes |
| [`runs`](#runs) | Run-length packet budget | 16,384 symbols | 262,144 symbols |
| [`delta`](#delta) | Delta varint budget | 16,384 samples | 262,144 samples |
| [`utf8_size`](#utf8_size) | UTF-8 sizing | 16,384 code points | 262,144 code points |

## `decimal`

Decode consecutive records of exactly eight ASCII digits each. The generator draws an integer from 0 through 99,999,999 and emits it with leading zeroes, without separators, signs or a final terminator in the payload. Every record is valid.

The timed function decodes every eight-byte field in base ten and adds the decoded values in a wide accumulator. An individual field fits a signed 32-bit integer, but a full batch can exceed that range. The reference parses each field with Go's base-ten integer parser. Error recovery, decimal fractions and variable-length parsing are outside this comparison.

**Worked example**  
The 16 bytes `0000004212345678` contain 42 and 12,345,678. The answer is **12,345,720**.

## `json_escape`

Measure byte classification and variable expansion. Draw independent bytes from the ASCII range 0 through 127. Begin with two bytes for the surrounding double quotes, then add the required length of each escaped character using this policy.

| Input | Decimal byte values | Output bytes each |
| --- | --- | ---: |
| Double quote or backslash | 34, 92 | 2 |
| Backspace, tab, newline, form feed or carriage return | 8, 9, 10, 12, 13 | 2 |
| Other controls | Remaining values below 32 | 6 |
| Everything else, including slash and DEL | Remaining values through 127 | 1 |

A control without a short escape uses the six-byte form `\u00XX`. The timed function returns the exact byte count. It allocates no output string by contract. UTF-8 validation and optional escaping of non-ASCII text are outside the workload. The reference accumulates the number of bytes each input byte would emit.

**Worked example**  
The input `[65, 34, 10, 1, 92, 47]` contributes `[1, 2, 2, 6, 2, 1]` bytes. Including the two quotes gives **16**.

## `runs`

Count packets for contiguous runs of equal symbols. A packet stores one symbol byte and one length byte. A run must start a fresh packet on a symbol change or after 255 occurrences. Its encoded cost is `2 * ceil(runLength / 255)` bytes.

The generator always changes the symbol between runs. It begins with runs of length 255 and 256, then draws lengths from 1 through 600, truncating the last run at the input boundary. The timed function detects boundaries, handles long runs and includes the last partial packet. The reference consumes one symbol at a time and starts a packet whenever none of its slots remain.

**Worked example**  
For 256 copies of 7 followed by two copies of 2 the packets hold `(7, 255)`, `(7, 1)` and `(2, 2)`. The answer is **6** bytes.

## `delta`

Count how much space a sequence of signed changes would occupy in a base-128 variable-length encoding. Begin with previous value zero. At each step draw a radius of 60, 8,000 or 200,000 with probabilities 6/8, 1/8 and 1/8. Add a uniform integer from minus that radius through the radius and wrap the reading modulo 2²⁰.

Inside the timed call subtract the previous reading from each current reading using ordinary signed subtraction, including at a wrap. ZigZag maps a nonnegative difference `d` to `2d` and a negative one to `-2d - 1`. Add one byte for every code, another if it reaches 128 and a third if it reaches 16,384. Every code is below 2²¹. The reference uses Go's signed varint encoder and adds its reported byte counts.

**Worked example**  
Readings `[0, 63, 127, 63, 8255]` have deltas `[0, 63, 64, -64, 8192]`. Their codes are `[0, 126, 128, 127, 16384]`. The lengths `[1, 1, 2, 1, 3]` sum to **8** bytes.

## `utf8_size`

Count the bytes required to encode a sequence of Unicode scalar values as UTF-8. Each scalar contributes one byte through U+007F, two through U+07FF, three through U+FFFF and four through U+10FFFF. The input excludes surrogates.

The generator mixes all four widths and inserts the boundary values 127, 128, 2,047, 2,048, 65,535, 65,536 and 1,114,111. This tests classification and accumulation. No output buffer, byte-order mark or terminator is required.

**Worked example**  
The code points 65, 233, 8,364 and 128,512 need 1, 2, 3 and 4 bytes, respectively. Their total is **10**.
