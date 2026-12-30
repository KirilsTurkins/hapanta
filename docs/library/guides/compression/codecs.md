# Compression

[Library](../../README.md) · [Guides](../README.md) · [std.compress](../../modules.md#compress) · [Compression packages](../../packages.md#compression)

Use `std.compress` for positional byte vectors. These operations need no grants. For named files, first choose an [archive format](../system/operations.md#stdioarchive). A compressed archive such as a gzip-wrapped TAR has two expansion budgets, one for each layer.

[Encodings](../formats/encodings.md) · [Archive containers](../system/operations.md#other-archive-containers) · [Media containers](../media/formats.md)

| Input or destination | Operation |
| --- | --- |
| A complete block, stream or file in a supported format | Choose a [codec](#single-call-codecs) and give `DecodeWithin` a maximum output size. |
| Two endpoints that agree on a length-prefixed protocol | Use [bounded records](#bounded-streams). Each record starts with a fresh history. |
| A peer expecting a standard compressed stream in chunks | Select a supported [native wire profile](#native-wire-profiles) and preserve state between calls. |

## Single-call codecs

`Encode` returns bytes directly. Where available, `Decode` accepts up to 16 MiB of decoded data. Give `DecodeWithin` a nonnegative byte count on the left to choose another budget.

```hapanta
"Read both gzip members under one budget" ⊨
    first ← std.compress.gzip.Encode b"hello"
    second ← std.compress.gzip.Encode b" world"
    data ← first , second
    ⟨bytes: b"hello world"⟩ ≡ 11 std.compress.gzip.DecodeWithin data
    ⟨limit: ⟨⟩⟩ ≡ 10 std.compress.gzip.DecodeWithin data
```

A successful decoder returns `⟨bytes: data⟩`. Malformed data yields `⟨invalid: ⟨⟩⟩`. Some unsupported features yield `⟨unsupported: ⟨⟩⟩`. A budget violation yields `⟨limit: ⟨⟩⟩`. A limit can be detected before a later error. A failed single-call decoder returns no partial bytes. The input and output both reside in memory.

| Module | Wire format and scope |
| --- | --- |
| `std.compress.deflate` | [RFC 1951](https://www.rfc-editor.org/rfc/rfc1951). Raw blocks with a 32 KiB history. Reads stored, fixed and dynamic Huffman blocks. Writes fixed codes or stored data. |
| `std.compress.zlib` | [RFC 1950](https://www.rfc-editor.org/rfc/rfc1950). One stream with checked header, window, optional preset dictionary ID and Adler-32. |
| `std.compress.gzip` | [RFC 1952](https://www.rfc-editor.org/rfc/rfc1952). Reads concatenated members and optional header fields. Checks CRC-32 and uncompressed size for each member. Writes one member with a zero timestamp. |
| `std.compress.zstd` | [RFC 8878](https://www.rfc-editor.org/rfc/rfc8878) with the [RFC 9659](https://www.rfc-editor.org/rfc/rfc9659) content-coding window of at most 8 MiB. Larger windows yield `limit` even with a larger output budget. Reads concatenated and skippable frames, raw, run-length and compressed blocks, and checks optional checksums. Writes checksummed frames using predefined sequence tables. |
| `std.compress.brotli` | [RFC 7932](https://www.rfc-editor.org/rfc/rfc7932). Ordinary windows, context maps, block switches, the built-in dictionary and its word transformations. |
| `std.compress.sharedbrotli` | [RFC 9841](https://www.rfc-editor.org/rfc/rfc9841). Unframed streams with a raw LZ77 prefix. The decoder also accepts large-window headers. See the supported dictionary and container profiles below. |
| `std.compress.lz4` | Use `Encode` and `DecodeWithin` for raw blocks. Use `EncodeFrame` and `DecodeFrameWithin` for one complete LZ4 frame. Validate descriptor, optional block and content checksums. Accept independent or linked blocks without a dictionary. The writer emits independent blocks of up to 64 KiB with content size and checksum. |
| `std.compress.snappy` | Raw Snappy blocks with a varint size and all three copy forms. No framed transport. |
| `std.compress.lzma` | `Encode` writes known-size LZMA-Alone with adaptive literal coding. `DecodeWithin` also handles unknown lengths with end markers. `EncodeChunks` and `DecodeChunksWithin` use raw LZMA2, including stored chunks. Decoding supports literal and match contexts with lc + lp ≤ 4. |
| `std.compress.xz` | Single XZ stream with LZMA2 as the only filter. Writes CRC32. Checks the index and reads unchecked, CRC32 and CRC64 blocks. |
| `std.compress.bzip2` | Writes BZh1 in 4 KiB input blocks with two canonical tables. Reads one non-randomized BZh1 through BZh9 stream. |

## Bounded streams

`std.compress.Start` takes a mode, codec, maximum block size (1 through 65,536)
and total decoded byte limit. Both endpoints agree on these options and any
Shared Brotli `dictionary` of up to 65,536 bytes. Codec names are the module
names above, plus `"lzma2"` for raw chunks.

The default `wire: "records"` format is specific to Hapanta. Each record starts with two unsigned big-endian 32-bit lengths, encoded then decoded, followed by an independent codec payload. Two zero lengths terminate the sequence. The header adds no integrity check. Use the single-call decoder for a complete external stream or check the [native profiles](#native-wire-profiles) for compatible streaming layouts.

1. Pass the current state and input to `Feed`. Each call consumes at most one record.
2. On success, drain `step.bytes`. Pass `step.state` to the next call and keep the suffix after `step.used`, even when the input came from a single read.
3. At end of input, call `Finish` to emit the encoder terminator or verify that the decoder consumed it. Treat unconsumed bytes after the terminator as trailing input.

A decoder retains at most one incomplete record and caps its encoded length at 1,024 plus three times the block size. The codec also uses temporary workspace during the call.

```hapanta
"Split the record header across reads" ⊨
    options ← ⟨codec: "gzip", mode: "encode", block: 128, limit: 5⟩
    encoder ← (std.compress.Start options).state
    sent ← (encoder std.compress.Feed b"hello").step
    decoder ← (std.compress.Start {"decode"}⌾_.mode options).state
    prefix ← (decoder std.compress.Feed 3 ↑ sent.bytes).step
    value ← (prefix.state std.compress.Feed 3 ↓ sent.bytes).step
    end ← (value.state std.compress.Feed (std.compress.Finish sent.state).bytes).step
    value.bytes ≡ b"hello"
    ⟨bytes: b""⟩ ≡ std.compress.Finish end.state
```

### Native wire profiles

Set `wire: "native"` on both endpoints to produce interoperable streams
without the Hapanta record header. The streaming decoder accepts the
profiles emitted here. Its block limit must accommodate each encoded
segment's decoded size. Use the single-call decoders for other layouts.

| Codec | Segment boundaries |
| --- | --- |
| `deflate`, `zlib` | Independent fixed-Huffman blocks with sync flushes. Finish writes the final block and, for zlib, the running Adler-32. |
| `gzip` | One BGZF member per feed. Input per call is capped at 57,344 bytes. |
| `zstd` | One checksummed single-block frame per feed. |
| `brotli`, `sharedbrotli` | Byte-aligned stored meta-blocks in a single stream. This profile preserves bytes without compressing them or referencing a prefix. |

A complete gzip or Zstandard member can end a stream. Other native profiles
need their final marker. As with record mode, consume only `step.used` and
call `Finish` at EOF. Previously emitted bytes cannot be recalled if a
later checksum fails.

The encoder below accepts only three of the five input bytes on its first call. Passing the unread suffix into the next call preserves the entire message. The single-call decoder checks the completed stream.

```hapanta
"Keep the unread suffix of a native zlib stream" ⊨
    input ← b"hello"
    options ← ⟨mode: "encode", codec: "zlib", wire: "native", block: 3, limit: 5⟩
    encoder ← (std.compress.Start options).state
    first ← (encoder std.compress.Feed input).step
    first.used = 3
    last ← (first.state std.compress.Feed first.used ↓ input).step
    wire ← first.bytes , last.bytes , (std.compress.Finish last.state).bytes
    ⟨bytes: input⟩ ≡ 5 std.compress.zlib.DecodeWithin wire
    ⟨limit: ⟨⟩⟩ ≡ 4 std.compress.zlib.DecodeWithin wire
```

## Dictionaries

DEFLATE, zlib and Zstandard take a preset dictionary on the left of `EncodeWith` and `DecodeWith`. Use `DecodeWithWithin` to combine the dictionary and a byte budget. Use raw history bytes for portable encoding. The Zstandard decoder also recognizes formatted dictionaries and verifies frame dictionary IDs when present.

```hapanta
"Dictionary bytes do not count toward the output budget" ⊨
    history ← b"the usual request header"
    encoded ← history std.compress.zlib.EncodeWith b"request header"
    options ← ⟨dictionary: history, limit: 14⟩
    ⟨bytes: b"request header"⟩ ≡ options std.compress.zlib.DecodeWithWithin encoded
```

Shared Brotli takes the prefix on the left of `Encode` and `Decode`. The two peers must agree on exactly the same bytes. Raw DEFLATE and Brotli carry no checksum to detect a wrong dictionary.

```hapanta
"Reuse a shared prefix" ⊨
    prefix ← b"category=hardware&region="
    encoded ← prefix std.compress.sharedbrotli.Encode b"category=hardware&region=eu"
    options ← ⟨dictionary: prefix, limit: 100⟩
    ⟨bytes: b"category=hardware&region=eu"⟩ ≡ options std.compress.sharedbrotli.DecodeWithin encoded
```

`EncodeDictionary` and `DecodeDictionary` exchange a section 5 dictionary containing a prefix and the built-in static lists. Custom word lists, transforms and context selection are unsupported. `Frame` writes one section 8 resource. `limit std.compress.sharedbrotli.Unframe container` reads one resource in a single chunk or in ordered parts. It accepts raw bytes, Brotli, Shared Brotli without dictionary references, continued compressed streams and zero padding. Metadata, footer directories, hashes and dictionary references inside a container are unsupported.

[Codec packages](../../../../library/packages/compression) · [Stream state](../../../../library/packages/compression/streams/compress.hap)

[Codec vectors](../../../../library/tests/cases/compression/codecs.hap) · [Chunk boundaries](../../../../library/tests/cases/compression/streams.hap) · [Truncated inputs](../../../../library/tests/cases/compression/truncation.hap) <!-- checkout -->
