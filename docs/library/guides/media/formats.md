# Image, audio and multimedia formats

[Library](../../README.md) · [Guides](../README.md) · [std.media](../../modules.md#media) · [Media packages](../../packages.md#media)

The codecs and container readers take positional byte vectors. Binary writers return `⟨bytes: data⟩`. Readers return a tagged record or `⟨invalid: ⟨⟩⟩` on malformed input. A decoding budget can produce `⟨limit: ⟨⟩⟩`. All processing is in memory. Variable-length sequences such as packets, frames and tracks are vectors of boxes.

[Audio](../../../../library/packages/media/audio) · [Containers](../../../../library/packages/media/containers) · [Images](../../../../library/packages/media/images)

[Codec cases](../../../../library/tests/cases/media/codecs.hap) · [Image cases](../../../../library/tests/cases/media/images.hap) · [Raster cases](../../../../library/tests/cases/media/rasterfiles.hap) <!-- checkout -->

For named arrays, color conversion, filters, portable maps, textures, icons, scientific rasters, SVG, HEIC and JPEG XL, see [pixels and image processing](pixels.md). For PCM files, compressed tracks, devices, metadata and rendering, see [audio, video and graphics](audiovisual.md).

## Checking a round trip

Choose a comparison that matches the representation. For lossless RGBA8,
compare dimensions and every sample after decoding. For a grayscale map,
compare against the projected grayscale image. For JPEG, check dimensions
and an error tolerance appropriate to the encoder settings. Encoders can
choose different filters, chunk boundaries and compression settings for
the same pixels.

The raster cases carry two distinct opaque colors from PPM through FITS,
KTX2, DDS and PNG.
The exact pixel budget succeeds and smaller budgets are exercised separately.
The codec cases check packet boundaries, sample counts and integrity failures.

## Work and allocation

Charge the output before expanding a compressed run. A 32-bit image costs
four bytes per pixel even when one input byte describes many pixels.
The [QOI encoder](https://qoiformat.org/qoi-specification.pdf) compares up to
62 pixels per run and the BMP decoder converts direct-color data a row at
a time. PNG can reuse the compressed bytes from a single `IDAT` chunk.
A pixel limit bounds the output area. It does not bound encoded input,
metadata, decompression scratch space or the cost of buffering an animation.
Set a separate input budget before reading an untrusted file.

[Operation benchmark](../../../../library/tests/benchmarks/operation_cost.hap) <!-- checkout -->

The operation benchmark uses retained inputs and reports median nanoseconds
per call after one warm-up.
Run `hapanta run library/tests/benchmarks/operation_cost.hap --grant stdout --grant timer`
from the checkout. Compare alternating runs on the same machine and compiler.
The uniform image exercises repeated runs. Same-rate resampling and a delay
equal to the track length measure the unchanged-output paths.

## Still images

Pass a byte vector to `Parse` for header and layout information in `info`. Parsing alone cannot establish that the compressed samples will decode. Use `Decode` to obtain `image`, with width, height and unassociated RGBA8 bytes in row order from top left. Use `Encode` with that record to obtain `bytes`. Choose the format explicitly. No file or network grant is needed.

```hapanta
"Convert a QOI image to PNG without losing transparent RGB" ⊨
    original ← ⟨width: 2, height: 1, rgba: 255u8‿0u8‿0u8‿255u8‿7u8‿8u8‿9u8‿0u8⟩
    qoi ← (std.media.qoi.Encode original).bytes
    png ← (std.media.png.Encode (std.media.qoi.Decode qoi).image).bytes
    original ≡ (2 std.media.png.DecodeWithin png).image
    ⟨limit: ⟨⟩⟩ ≡ 1 std.media.png.DecodeWithin png
```

For these seven modules the left argument of `DecodeWithin` can lower the 16,777,216-pixel ceiling. Apply a separate input byte limit in the caller. Indexes, filtered rows, compressed samples and intermediate arrays can require additional memory. A valid feature outside the supported profile can return `unsupported`. Pixel conversions do not preserve embedded metadata or apply color management.

| Module | Reader | Writer |
| --- | --- | --- |
| [std.media.qoi](https://qoiformat.org/qoi-specification.pdf) | QOI 1.0, all six chunk types. Parse retains channel and color space hints. | Four channels, sRGB with linear alpha. |
| [std.media.bmp](https://learn.microsoft.com/en-us/windows/win32/gdi/bitmap-storage) | Windows DIB sizes 40, 52, 56, 108 and 124. Indexed 1, 4 and 8 bit, 555, 565, BGR24 and standard BGRX or BGRA32 masks. Both row directions. | Top-down V4, sRGB, explicit 32-bit alpha masks. |
| [std.media.png](https://www.w3.org/TR/png-3/) | Default image, all five filter types, Adam7, palette and tRNS, grayscale, truecolor and alpha. Keeps the high byte of 16-bit samples. | Non-interlaced RGBA8, filter zero, one IDAT. |
| [std.media.gif](https://www.w3.org/Graphics/GIF/spec-gif89a.txt) | GIF87a and GIF89a with global and local palettes, interlace, transparency and graphic controls. | One GIF89a image. At most 256 distinct colors including transparency. Supply binary alpha. Transparent pixels become transparent black. |
| [std.media.tiff](https://www.itu.int/itudoc/itu-t/com16/tiff-fx/docs/tiff6.pdf) | First classic TIFF directory in either byte order. Top-left chunky strips. Uncompressed, PackBits, LZW and Deflate grayscale, RGB and straight RGBA8 in Hapanta, including horizontal differencing. Other strip pixel encodings depend on the Windows TIFF decoder. | Classic little-endian TIFF, one uncompressed straight RGBA strip. |
| [std.media.jpeg](https://www.itu.int/rec/T-REC-T.81/en) | Marker and scan inspection for sequential and progressive 8-bit JPEG. Windows decodes the pixels. | Opaque input, lossy Windows JPEG encoding. |
| [std.media.avif](https://aomediacodec.github.io/av1-avif/v1.2.0.html) | Primary av01 still with 16-bit item IDs and a single file extent. Parse returns config and sample. | Pack an encoded still, or use Encode for opaque pixels with an installed AV1 encoder. |

```hapanta
"Preserve alpha through Windows bitmap and TIFF storage" ⊨
    image ← ⟨width: 1, height: 1, rgba: 20u8‿40u8‿80u8‿120u8⟩
    bmp ← (std.media.bmp.Encode image).bytes
    tiff ← (std.media.tiff.Encode (std.media.bmp.Decode bmp).image).bytes
    (std.media.tiff.Decode tiff).image ≡ image
```

GIF returns `animation` for multiple frames or a rectangle smaller than the canvas. Its boxed images carry x and y offsets, dimensions, straight RGBA, duration in milliseconds and the numeric disposal method. A loop count of ¯1 means absent and zero means indefinite. The caller composites frames. The budget limits both the canvas and cumulative rectangle area. Plain text extensions are unsupported. PNG returns the default image only, including for APNG.

```hapanta
"Read the logical size before expanding a GIF palette" ⊨
    image ← ⟨width: 1, height: 1, rgba: 0u8‿255u8‿0u8‿255u8⟩
    gif ← (std.media.gif.Encode image).bytes
    info ← (std.media.gif.Parse gif).info
    1 = ≢ info.frames
    (std.media.gif.Decode gif).image ≡ image
```

For AVIF, `std.media.avif.Pack ⟨width, height, config, sample⟩` builds a new single-item file. Supply the av1C payload and matching AV1 sync sample with a sequence header. This path checks framing, profile and reduced-header dimensions but does not transcode the frame, validate its entropy or preserve auxiliary items. Grid images, timed sequences and HDR fidelity are outside this profile.

The [Windows HEIF codec](https://learn.microsoft.com/en-us/windows/win32/wic/heif-codec) requires separate AV1 capabilities for encoding and decoding. Missing codecs can yield `unavailable`. A host rejection of an individual image can yield `invalid`, even if its layout parsed. This includes some 1×1 AVIF inputs. No HEVC fallback is used.

## WebP

`std.media.webp.Parse` returns `info` with the canvas width and height, an animated flag, a frame count and ordered RIFF chunks. Each chunk has a four-byte `kind` and unpadded `data`. `Write` packs these chunks and recalculates lengths and padding. Both preserve unknown chunks. The parser inspects animation frame rectangles and embedded image dimensions. Decoding an animation returns `animation` with this metadata, the BGRA background, loop count and boxed `images`. Each image contains RGBA pixels, width, height, x and y offsets, duration in milliseconds, blend and dispose flags. The pixel budget bounds the canvas and the sum of all decoded rectangles. The caller composites the frames.

`Encode` writes lossless VP8L with constant or eight-bit literal channels. `Decode` returns `image` containing straight RGBA bytes in row order. The Hapanta reader accepts the writer’s output and simple two-symbol channels, including animation frames. It checks the full sample length before allocating pixels. Put a maximum pixel count on the left of `DecodeWithin`. The default is 16,777,216 pixels.

Lossy VP8, transforms, color caches, multiple prefix groups and other Huffman tables use the optional Windows WebP decoder. If that decoder is missing, these images can return `unavailable`. See [RFC 9649](https://www.rfc-editor.org/rfc/rfc9649).

```hapanta
"Two pixels" ⊨
    original ← ⟨width: 2, height: 1, rgba: 255u8‿0u8‿0u8‿255u8‿0u8‿0u8‿255u8‿128u8⟩
    data ← (std.media.webp.Encode original).bytes
    original ≡ (std.media.webp.Decode data).image
```

## FLAC

`std.media.flac.Encode` accepts a record with `rate` in Hz, `channels` from 1 through 8, `bits` of 8, 16, 24 or 32, and interleaved signed little-endian `pcm`. The writer selects constant, verbatim or first-order prediction with Rice coding. `Parse` reads STREAMINFO, the metadata block list and the byte offset of the first frame.

`Decode` returns `audio` with the same four fields. The decoder supports constant, verbatim, fixed and LPC subframes, wasted bits, both Rice methods and stereo decorrelation. It checks the header and frame CRCs, declared sample count and nonzero MD5. Sub-byte widths use sign extension to the next whole byte. The default 64 MiB limit applies to output PCM. Supply a different byte budget on the left of `DecodeWithin`. See [RFC 9639](https://www.rfc-editor.org/rfc/rfc9639).

## Opus and Ogg

`std.media.opus.Parse` returns a `packet` with `config`, `stereo`, `samples` at 48 kHz and boxed `frames`. `Pack` chooses framing from those frames and omits padding. The parser checks all four framing codes, maximum frame lengths, padding and the 120 ms duration bound. See [RFC 6716](https://www.rfc-editor.org/rfc/rfc6716) and [RFC 8251](https://www.rfc-editor.org/rfc/rfc8251).

`Encode` accepts exactly 960 signed 16-bit mono samples at 48 kHz as 1,920 little-endian bytes. The encoder uses 2.5 ms narrowband CELT frames with intra energy prediction and a 3.2 kHz passband. It has no SILK, hybrid, stereo or bitrate selection. For a complete recording use `EncodePackets`. It accepts a nonempty whole number of samples and returns a `stream` with overlapping windows flushed, `preSkip` and the final `granule`. A standalone packet has a 120-sample coding delay.

`Decode` initializes a decoder for a single packet. Use `channels std.media.opus.DecodePackets packets` to retain state across packets and select one or two output channels. Both use the Windows Media Foundation Opus decoder and return `audio` with 48 kHz signed 16-bit PCM. The Windows decoder determines bitstream support and the availability of decoder corrections. No packet loss recovery, output gain or container trimming is applied. The decoded sample budget is 16,777,216 per channel.

```hapanta
"Store a short recording with sample-accurate trimming" ⊨
    pcm ← [2000] ▽ [0u8]
    audio ← (std.media.opus.EncodePackets pcm).stream
    head ← ⟨channels: 1, family: 0, rate: 48000, preSkip: audio.preSkip, gain: 0⟩
    tags ← ⟨vendor: "Hapanta", comments: ["TITLE=Example"]⟩
    stream ← ⟨serial: 1, head: head, tags: tags, packets: audio.packets, granule: audio.granule⟩
    data ← (std.media.ogg.MuxOpus stream).bytes
    read ← (std.media.ogg.DemuxOpus data).stream
    1000 = read.granule - read.head.preSkip
```

`std.media.ogg.Read` verifies one page and returns `page` with `flags`, signed `granule`, `serial`, `sequence`, `lacing`, `data` and the number of bytes `used`. `Page` writes one page. `Encode` and `Decode` handle boxed pages in physical order. `Packets` joins pages from one complete logical stream. `MediaType` maps audio and video to their Ogg media types and defaults to `application/ogg`. See [RFC 3533](https://www.rfc-editor.org/rfc/rfc3533) and [RFC 5334](https://www.rfc-editor.org/rfc/rfc5334).

`OpusHead` and `ReadOpusHead` handle version 1 identification packets. The gain is a signed Q8 dB value. Nonzero mapping families include `streams`, `coupled` and a byte vector `table`. `OpusTags` and `ReadOpusTags` handle UTF-8 comments. `MuxOpus` writes one packet ending on each page and can split large packets across pages. Both directions check self-delimiting multistream frames for equal duration. The optional end granule trims the final packet. `DemuxOpus` reads a single logical stream and preserves the encoded audio packets. See [RFC 7845](https://www.rfc-editor.org/rfc/rfc7845).

## Ambisonics

`std.media.ambisonics.Layout` identifies the order and optional stereo suffix from the output count. `order Acn degree` returns an index and `Component` reverses it. `Mapping` validates the channel mapping fields of an Opus header. `head Demix samples` applies a family 2 index table with 255 for silence or a family 3 column-major little-endian Q15 matrix to one decoded vector. The result retains exact fractions. See [RFC 8486](https://www.rfc-editor.org/rfc/rfc8486).

## EBML and Matroska

`std.media.ebml.Vint` encodes a known size. `ReadVint` returns the marker-free value, width and all-ones flag. `Read` returns an `element` with integer ID including marker bits, binary data, unknown-size flag and bytes used. The enclosing buffer supplies the end of an unknown-sized element. `Element` writes one finite element. `Decode` and `Encode` process one level of boxed elements. `Unsigned` and `Integer` interpret a payload of up to eight bytes. The reader accepts ID 0x80 under the [RFC 9559](https://www.rfc-editor.org/rfc/rfc9559) update to [RFC 8794](https://www.rfc-editor.org/rfc/rfc8794).

`std.media.matroska.Parse` reads segment metadata, track descriptions and encoded clusters. `Decode` returns a `movie` with nanoseconds per tick in `scale`, boxed `tracks` and boxed `clusters`. `Encode` writes a finite segment. A track has `number`, `uid`, numeric `kind`, `codec` and `private` bytes. Video adds width and height. Audio adds rate, channels and bits with optional delay and preroll. A cluster has a timestamp and boxed blocks. Add each signed block time to the cluster timestamp to obtain track time in ticks.

`Block` and `ReadBlock` process SimpleBlock payloads with `track`, relative `time`, `flags` and boxed `frames`. Bits 1 and 2 select no lacing, Xiph, fixed-size or EBML lacing. Decoded BlockGroup entries also include their raw group children. This is a track and cluster subset. Re-encoding does not preserve unrelated segment metadata, indexes, attachments, chapters or all track options. The reader also accepts unknown-sized segments and clusters and locates sibling elements at EBML boundaries. These APIs do not transcode track codecs or implement the complete Matroska schema.
