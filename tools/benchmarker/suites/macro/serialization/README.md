# Event gateway

[Runnable examples](../README.md) · [All workloads](../../../README.md#workloads) · [Hapanta](serialization.hap) · [C](serialization.c) · [C++](serialization.cpp) · [Rust](serialization.rs) · [Go](serialization.go) · [Java](Serialization.java)

Parse an event stream, route warnings and errors, suppress repeated submissions, redact message digits and emit a JSON Lines feed. A final accounting record lets callers reconcile the published stream with the original input. The reader, retry index, classification policy, escaping, output buffer and counts are part of the call.

| Profile | Small | Standard | Severity distribution for fresh messages |
| --- | ---: | ---: | --- |
| `event_log` | 2,048 events | 32,768 events | Debug 2/9, information 5/9, warning 1/9, error 1/9 |
| `incident_log` | 2,048 events | 32,768 events | Information 1/8, warning 3/8, error 4/8 |

The incident profile puts more pressure on the retry index and output encoding. Every tenth event repeats the preceding line. Fresh events can also share an ID and severity by chance.

## Input and state

The input consists of LF-terminated ASCII lines such as `W|1234|disk9`. Byte 0 is the level, bytes 2–5 are the four decimal digits of an ID from 1000 through 9999, and byte 7 begins the message. The two separators are literal vertical bars. Generated messages have 6 through 29 characters drawn from a small alphabet of letters, spaces, punctuation, digits, double quotes, backslashes and tabs.

1. Count every `D` and `I` line as filtered. Filtered events never enter the retry index.
2. For `W` and `E`, keep only the first line for each pair of level and ID. Later matches count as duplicates even if their text is different. A warning and error with the same ID are independent.
3. Preserve arrival order. In the message only, replace ASCII digits with `*`, represent a tab as `\t` and escape double quotes and backslashes. Keep the ID numeric.
4. Write one compact JSON object per accepted event in the field order `id`, `level`, `msg`, then one object with `kept`, `filtered` and `duplicates`. Terminate each object with LF. The three counts must add up to the number of input lines.

The Hapanta implementation groups log offsets and escapes bytes in bulk. It uses the original input for IDs and levels. The controller builds the expected stream using its own set and the Go JSON encoder.

## Worked example

In the first line below, `<TAB>` represents a single tab byte. The backslash immediately before the line ending is literal.

```text
W|1234|a9"<TAB>b\
W|1234|retry
D|1234|debug
I|5678|info
E|1234|down2
E|1234|again
```

The warning and error both survive. The output is

```jsonl
{"id":1234,"level":"W","msg":"a*\"\tb\\"}
{"id":1234,"level":"E","msg":"down*"}
{"kept":2,"filtered":2,"duplicates":2}
```

A stream containing only two filtered events still produces one line, `{"kept":0,"filtered":2,"duplicates":0}`. The worked tests cover both cases.

## Run the example

From the repository root with `hapanta` on your `PATH`, run

```sh
hapanta run tools/benchmarker/suites/macro/serialization/serialization.hap
hapanta test tools/benchmarker/suites/macro/serialization/serialization.hap
```

`SampleLog` sends six lines through the gateway. Look for `down*` in the error message and `2` in each counter. The [example index](../README.md#experiment-with-an-input) suggests one change that lets another message through.
